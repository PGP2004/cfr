#include "stages.h"
#include "matrix_io.h"
#include "L1_k_means.h"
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
void get_flop_multiset(const std::array<uint8_t, 5>& cards, const std::vector<L1::ClusterId>& turn_buckets,
                       std::vector<emd::Vertex>& multiset) {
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
    std::vector<L1::ClusterId> turn_buckets = load_matrix<L1::ClusterId>(cfg.dir.turn_assignments());

    const int flop = 1;
    const size_t total_flops = num_hands(flop);
    const size_t multiset_size = 47; // one turn card per card left in the deck
    MatrixWriter<emd::Vertex> out(cfg.dir.flop_multisets(), total_flops, multiset_size);

    std::vector<emd::Vertex> multiset(multiset_size);
    std::array<uint8_t, 5> cards;
    for (size_t i = 0; i < total_flops; ++i) {
        unindex_hand(flop, i, cards.data());
        get_flop_multiset(cards, turn_buckets, multiset);
        out.write_rows(multiset.data());
    }
    out.close();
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


    auto [assignments, ctrs] = emd::emd_k_means(params, multisets);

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


void cdfs_to_pdfs(size_t num_centers, size_t num_buckets, std::vector<L1::Value>& cdfs) {
    //write over the cdfs to get pdfs;
    for (size_t c = 0; c < num_centers; ++c) {
        for (size_t i = num_buckets - 1; i >= 1; --i) {
            size_t idx = num_buckets * c + i;
            cdfs[idx] = cdfs[idx] - cdfs[idx - 1];
        }
    }
}

std::pair<float, float> get_ev_and_sdev(size_t num_buckets, std::span<const emd::Vertex> multiset,
                                        const std::vector<L1::Value>& centers, std::vector<float>& buff) {
    buff.resize(num_buckets);
    for (size_t i = 0; i < num_buckets; ++i) buff[i] = 0.0;

    //num buckets is the number of buckets over which we chop up the [0,100] strength interval.
    //Bucket sizes are uniform.
    //the multiset is a sparse representation of a distribution over the centers
    //Aggregate the distribution over turns into just a distribution over strengths

    float total = 0.0;
    for (emd::Vertex c : multiset) {
        size_t ctr_idx = c * num_buckets;
        for (size_t i = 0; i < num_buckets; ++i) {
            buff[i] += static_cast<float>(centers[ctr_idx + i]);
            total += static_cast<float>(centers[ctr_idx + i]);
        }
    }

    float ev = 0;
    float sdev = 0;
    //get the std_dev by first computing E(X^2) then subtracting E(X)^2 and taking sqrt root.

    for (size_t i = 0; i < num_buckets; ++i) {
        float prob = buff[i] / total;
        float wt = (100.0f / static_cast<float>(num_buckets)) * (static_cast<float>(i) + 0.5f);
        ev += wt * prob;
        sdev += wt * wt * prob;
    }

    sdev += -(ev * ev);
    return {ev, std::sqrt(sdev)};
}

void run_flop_ev_sdev(const ClusterJob& cfg) {
    const size_t num_centers = cfg.params.turn_clusters;
    const size_t num_buckets = cfg.params.turn_buckets;

    auto [centers, centers_header] = load_matrix_and_header<L1::Value>(cfg.dir.turn_cdf_centers());
    if (centers_header.num_rows != num_centers || centers_header.num_cols != num_buckets)
        throw std::runtime_error("turn_cdf_centers shape does not match config: " + centers_header.to_string());

    cdfs_to_pdfs(num_centers, num_buckets, centers);

    auto [multisets, multisets_header] = load_matrix_and_header<emd::Vertex>(cfg.dir.flop_multisets());
    size_t num_flops = static_cast<size_t>(multisets_header.num_rows);
    size_t multiset_size = static_cast<size_t>(multisets_header.num_cols);

    std::vector<float> prob_buff(num_buckets, 0.0f);
    std::vector<float> output(2 * num_flops, 0.0f);

    for (size_t i = 0; i < num_flops; ++i) {
        std::span<const emd::Vertex> multiset(&multisets[multiset_size * i], multiset_size);
        auto [ev, sdev] = get_ev_and_sdev(num_buckets, multiset, centers, prob_buff);
        size_t o_idx = 2 * i;
        output[o_idx] = ev;
        output[o_idx + 1] = sdev;
    }

    write_matrix(cfg.dir.flop_ev_sdev(), output, 2);
}