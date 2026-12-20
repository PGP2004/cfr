#include "stages.h"
#include "l1_k_means.h"
#include "matrix_io.h"
#include "evaluator.h"
#include "indexer.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>

// Histogram of this turn hand's river strengths over every possible river card, bucketed into
// num_buckets equal slices of 0-100 and accumulated into a CDF (counts, at most 46 per entry).
void get_strength_cdf(const std::array<uint8_t, 6>& cards, size_t num_buckets,
                      const std::vector<l1::Value>& strengths, std::span<l1::Value> cdf) {
    std::array<bool, 52> used{};
    for (uint8_t c : cards) used[c] = true;

    std::array<uint8_t, 7> river;
    std::copy(cards.begin(), cards.end(), river.begin());

    std::fill(cdf.begin(), cdf.end(), 0);
    for (int c = 0; c < 52; ++c) {
        if (used[c]) continue;
        river[6] = static_cast<uint8_t>(c);
        size_t strength = strengths[index_hand(3, river.data())]; // 0-100
        ++cdf[strength * num_buckets / 101];
    }
    for (size_t i = 1; i < cdf.size(); ++i) cdf[i] += cdf[i - 1];
}

void run_turn_cdfs(const ClusterJob& cfg) {
    std::vector<l1::Value> strengths = load_matrix<l1::Value>(cfg.dir.river_strengths());

    const int turn = 2;
    const size_t total_turns = num_hands(turn);

    const size_t n = cfg.params.turn_buckets;
    std::vector<l1::Value> cdfs(total_turns * n);

    #pragma omp parallel for schedule(dynamic, 1 << 14)
    for (size_t i = 0; i < total_turns; ++i) {
        std::array<uint8_t, 6> cards;
        unindex_hand(turn, i, cards.data());
        get_strength_cdf(cards, n, strengths, std::span(cdfs).subspan(i * n, n));
    }
    write_matrix(cfg.dir.turn_cdfs(), cdfs, n);
}

void run_turn_clusters(const ClusterJob& cfg) {
    auto [cdfs, cdf_header] = load_matrix_and_header<l1::Value>(cfg.dir.turn_cdfs());

    l1::ClusteringParams params{
        .num_clusters = cfg.params.turn_clusters,
        .num_pts = static_cast<size_t>(cdf_header.num_rows),
        .dim = static_cast<size_t>(cdf_header.num_cols),
        .max_iters = cfg.params.turn_max_iters,
        .rng = std::mt19937{cfg.params.seed},
    };

    auto [assignments, centers] = l1::k_means(params, cdfs);

    write_matrix(cfg.dir.turn_cdf_centers(), centers, cdf_header.num_cols);
    write_matrix(cfg.dir.turn_assignments(), assignments);
}

// L1 distance between every pair of turn centers (the edge weights EMD uses for the flop).
std::vector<float> get_dist_matrix(const std::vector<l1::Value>& centers, size_t vector_dim, size_t num_centers) {
    std::vector<float> dist_matrix(num_centers * num_centers);

    for (size_t i = 0; i < num_centers; ++i) {
        size_t c_i0_idx = vector_dim * i;
        dist_matrix[num_centers * i + i] = 0;

        for (size_t j = 0; j < i; ++j) {
            size_t c_j0_idx = vector_dim * j;

            std::span<const l1::Value> ctr_i_span(&centers[c_i0_idx], vector_dim);
            std::span<const l1::Value> ctr_j_span(&centers[c_j0_idx], vector_dim);

            float d = static_cast<float>(l1::distance(ctr_i_span, ctr_j_span));
            dist_matrix[num_centers * i + j] = d;
            dist_matrix[num_centers * j + i] = d;
        }
    }
    return dist_matrix;
}

void run_turn_distance_matrix(const ClusterJob& cfg) {
    auto [centers, center_header] = load_matrix_and_header<l1::Value>(cfg.dir.turn_cdf_centers());
    size_t num_centers = static_cast<size_t>(center_header.num_rows);
    size_t num_buckets = static_cast<size_t>(center_header.num_cols);

    std::vector<float> distance_matrix = get_dist_matrix(centers, num_buckets, num_centers);
    write_matrix(cfg.dir.turn_distance_matrix(), distance_matrix, num_centers);
}
