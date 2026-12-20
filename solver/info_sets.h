#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

#include "info_key.h"

// The positive part of values[0..n) scaled to sum to 1, or uniform if nothing is positive.
// Used for regret matching and for the average strategy.
template <class In, class Out>
void normalize_positive(const In* values, size_t n, Out* out) {
    double total = 0.0;
    for (size_t i = 0; i < n; ++i) total += std::max(double(values[i]), 0.0);
    for (size_t i = 0; i < n; ++i)
        out[i] = static_cast<Out>(total > 0.0 ? std::max(double(values[i]), 0.0) / total : 1.0 / n);
}

// Picks an index with probability probs[i].
size_t sample_action(std::mt19937& rng, const std::vector<double>& probs);

// Cumulative regrets and strategy sums for every infoset slot, plus the counters used for
// discounting. Real is their storage type (double or float, see Precision in config.h).
template <class Real>
struct InfoSets {
    std::vector<Real> regret_sum;
    std::vector<Real> strategy_sum;
    int64_t last_discount_iter = 0;
    int64_t cur_iter = 0;

    explicit InfoSets(size_t num_slots) : regret_sum(num_slots, Real(0)), strategy_sum(num_slots, Real(0)) {}

    void update_regret(const InfoKey& ikey, const std::vector<double>& action_deltas);
    void update_strategy(const InfoKey& ikey, const std::vector<double>& cur_strat);

    // Regret matching: the current strategy at this infoset.
    void get_regret_strategy(const InfoKey& ikey, std::vector<double>& output) const {
        output.resize(ikey.num_actions);
        normalize_positive(regret_sum.data() + ikey.offset, ikey.num_actions, output.data());
    }

    void discount(int64_t t);
};

extern template struct InfoSets<double>;
extern template struct InfoSets<float>;
