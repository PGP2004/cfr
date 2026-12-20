#include "stages.h"
#include "matrix_io.h"
#include "l1_k_means.h"
#include "emd_k_means.h"
#include "indexer.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <random>
#include <vector>

// The turn bucket of this flop hand after each of the 47 possible turn cards.
// That list is the flop hand's "multiset": its distribution over turn buckets.
void get_flop_multiset(const std::array<uint8_t, 5>& cards, const std::vector<l1::ClusterId>& turn_buckets,
                       std::span<emd::Vertex> multiset) {
    std::array<bool, 52> used{};
    for (uint8_t c : cards) used[c] = true;

    std::array<uint8_t, 6> turn;
    std::copy(cards.begin(), cards.end(), turn.begin());

    size_t count = 0;
    for (int c = 0; c < 52; ++c) {
        if (used[c]) continue;
        turn[5] = static_cast<uint8_t>(c);
        multiset[count++] = turn_buckets[index_hand(2, turn.data())];
    }
}

void run_flop_multisets(const ClusterJob& cfg) {
    std::vector<l1::ClusterId> turn_buckets = load_matrix<l1::ClusterId>(cfg.dir.turn_assignments());

    const int flop = 1;
    const size_t total_flops = num_hands(flop);
    const size_t multiset_size = 47; // one turn card per card left in the deck
    std::vector<emd::Vertex> multisets(total_flops * multiset_size);

    #pragma omp parallel for schedule(dynamic, 1 << 12)
    for (size_t i = 0; i < total_flops; ++i) {
        std::array<uint8_t, 5> cards;
        unindex_hand(flop, i, cards.data());
        get_flop_multiset(cards, turn_buckets, std::span(multisets).subspan(i * multiset_size, multiset_size));
    }
    write_matrix(cfg.dir.flop_multisets(), multisets, multiset_size);
}


void run_flop_clusters(const ClusterJob& cfg) {
    auto [multisets, multisets_header] = load_matrix_and_header<emd::Vertex>(cfg.dir.flop_multisets());
    auto [dist_matrix, dist_header] = load_matrix_and_header<float>(cfg.dir.turn_distance_matrix());

    emd::Params params{
        .num_clusters = cfg.params.flop_clusters,
        .num_verts = static_cast<size_t>(dist_header.num_rows),
        .center_support = cfg.params.flop_center_support,
        .multiset_size = static_cast<size_t>(multisets_header.num_cols),
        .num_multisets = static_cast<size_t>(multisets_header.num_rows),
        .weight_matrix = std::move(dist_matrix),
        .max_iters = cfg.params.flop_max_iters,
        .rng = std::mt19937{cfg.params.seed},
    };


    auto [assignments, ctrs] = emd::k_means(params, multisets);

    std::vector<float> wts;
    std::vector<emd::Vertex> verts;
    wts.reserve(ctrs.size() * cfg.params.flop_center_support);
    verts.reserve(ctrs.size() * cfg.params.flop_center_support);

    for (const emd::Center& ctr : ctrs) {
        for (size_t i = 0; i < ctr.verts.size(); ++i) {
            wts.push_back(ctr.wts[i]);
            verts.push_back(ctr.verts[i]);
        }
    }

    write_matrix(cfg.dir.flop_ctrs_wts(), wts, cfg.params.flop_center_support);
    write_matrix(cfg.dir.flop_ctrs_verts(), verts, cfg.params.flop_center_support);
    write_matrix(cfg.dir.flop_assignments(), assignments);
}


// Turns each center's cumulative histogram back into a plain histogram, in place.
void cdfs_to_pdfs(size_t num_centers, size_t num_buckets, std::vector<l1::Value>& cdfs) {
    for (size_t c = 0; c < num_centers; ++c)
        for (size_t i = num_buckets - 1; i >= 1; --i) cdfs[c * num_buckets + i] -= cdfs[c * num_buckets + i - 1];
}

// EV and std dev of equity for one flop hand: the turn-center histograms of its 47 turns,
// summed into one histogram over equal buckets of [0, 100].
std::pair<float, float> get_ev_and_sdev(size_t num_buckets, std::span<const emd::Vertex> multiset,
                                        const std::vector<l1::Value>& center_pdfs, std::vector<float>& hist) {
    hist.assign(num_buckets, 0.0f);
    float total = 0.0f;
    for (emd::Vertex c : multiset)
        for (size_t i = 0; i < num_buckets; ++i) {
            hist[i] += static_cast<float>(center_pdfs[c * num_buckets + i]);
            total += static_cast<float>(center_pdfs[c * num_buckets + i]);
        }

    float ev = 0.0f, second_moment = 0.0f;
    for (size_t i = 0; i < num_buckets; ++i) {
        float prob = hist[i] / total;
        float midpoint = (100.0f / static_cast<float>(num_buckets)) * (static_cast<float>(i) + 0.5f);
        ev += midpoint * prob;
        second_moment += midpoint * midpoint * prob;
    }
    return {ev, std::sqrt(second_moment - ev * ev)};
}

void run_flop_ev_sdev(const ClusterJob& cfg) {
    const size_t num_centers = cfg.params.turn_clusters;
    const size_t num_buckets = cfg.params.turn_buckets;

    // (No structured bindings here: Apple clang crashes when OpenMP regions use them.)
    std::pair<std::vector<l1::Value>, MatrixHeader> loaded_centers = load_matrix_and_header<l1::Value>(cfg.dir.turn_cdf_centers());
    std::vector<l1::Value>& centers = loaded_centers.first;
    if (loaded_centers.second.num_rows != num_centers || loaded_centers.second.num_cols != num_buckets)
        throw std::runtime_error("turn_cdf_centers shape does not match config: " + loaded_centers.second.to_string());

    cdfs_to_pdfs(num_centers, num_buckets, centers);

    std::pair<std::vector<emd::Vertex>, MatrixHeader> loaded_multisets = load_matrix_and_header<emd::Vertex>(cfg.dir.flop_multisets());
    const std::vector<emd::Vertex>& multisets = loaded_multisets.first;
    size_t num_flops = static_cast<size_t>(loaded_multisets.second.num_rows);
    size_t multiset_size = static_cast<size_t>(loaded_multisets.second.num_cols);

    std::vector<float> output(2 * num_flops, 0.0f);

    #pragma omp parallel
    {
        std::vector<float> hist;
        #pragma omp for schedule(static)
        for (size_t i = 0; i < num_flops; ++i) {
            std::span<const emd::Vertex> multiset(&multisets[multiset_size * i], multiset_size);
            std::pair<float, float> ev_sdev = get_ev_and_sdev(num_buckets, multiset, centers, hist);
            output[2 * i] = ev_sdev.first;
            output[2 * i + 1] = ev_sdev.second;
        }
    }

    write_matrix(cfg.dir.flop_ev_sdev(), output, 2);
}