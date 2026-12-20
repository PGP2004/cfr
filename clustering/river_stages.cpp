#include "stages.h"
#include "matrix_io.h"
#include "l1_k_means.h"
#include "evaluator.h"
#include "indexer.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <random>
#include <stdexcept>
#include <vector>

// Percent (0-100) of opponent hole cards this 7-card hand beats on its board, ties counting half.
l1::Value get_strength(const std::array<uint8_t, 7>& cards) {
    const uint32_t mine = evaluate(cards);

    std::array<bool, 52> used{};
    for (uint8_t c : cards) used[c] = true;

    std::array<uint8_t, 7> opp; // the board, then the opponent's two hole cards
    std::copy(cards.begin() + 2, cards.end(), opp.begin());

    double score = 0.0;
    int num_opps = 0;
    for (int c1 = 0; c1 < 52; ++c1) {
        if (used[c1]) continue;
        for (int c2 = c1 + 1; c2 < 52; ++c2) {
            if (used[c2]) continue;
            opp[5] = static_cast<uint8_t>(c1);
            opp[6] = static_cast<uint8_t>(c2);
            uint32_t theirs = evaluate(opp);
            score += (mine > theirs) ? 1.0 : (mine == theirs) ? 0.5 : 0.0;
            ++num_opps;
        }
    }
    return static_cast<l1::Value>(100.0 * score / num_opps);
}

void run_river_strengths(const ClusterJob& cfg) {
    const int river = 3;
    std::vector<l1::Value> strengths(num_hands(river));

    #pragma omp parallel for schedule(dynamic, 1 << 16)
    for (size_t i = 0; i < strengths.size(); ++i) {
        std::array<uint8_t, 7> cards;
        unindex_hand(river, i, cards.data());
        strengths[i] = get_strength(cards);
    }
    write_matrix(cfg.dir.river_strengths(), strengths);
}


void run_river_clusters(const ClusterJob& cfg) {
    auto [strengths, strength_header] = load_matrix_and_header<l1::Value>(cfg.dir.river_strengths());

    l1::ClusteringParams params{
        .num_clusters = cfg.params.river_clusters,
        .num_pts = static_cast<size_t>(strength_header.num_rows),
        .dim = 1,
        .max_iters = cfg.params.river_max_iters,
        .rng = std::mt19937{cfg.params.seed},
    };

    auto [assignments, centers] = l1::k_means(params, strengths);

    write_matrix(cfg.dir.river_centers(), centers);
    write_matrix(cfg.dir.river_assignments(), assignments);
}