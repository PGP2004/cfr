#include "policy.h"
#include "config.h"
#include "evaluator.h"
#include "indexer.h"
#include "info_sets.h"
#include "matrix_io.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <stdexcept>
#include <string>

template <class Real>
Policy::Policy(AbstractGame game, const std::vector<Real>& strategy_sum)
    : game(std::move(game)), strategy(strategy_sum.size(), 0.0f) {
    if (strategy_sum.size() != this->game.num_slots())
        throw std::runtime_error("strategy sums do not match the abstract game");

    // The average strategy: each infoset's strategy sums, normalized (uniform if never reached).
    const ActionTree& tree = this->game.tree;
    for (size_t node = 0; node < tree.size(); ++node) {
        size_t n = tree[node].actions.size();
        if (n == 0) continue;
        size_t num_buckets = this->game.buckets->num_buckets[tree[node].street];

        for (size_t b = 0; b < num_buckets; ++b) {
            size_t off = this->game.offsets[node] + b * n;
            normalize_positive(strategy_sum.data() + off, n, strategy.data() + off);
        }
    }
}

template Policy::Policy(AbstractGame, const std::vector<double>&);
template Policy::Policy(AbstractGame, const std::vector<float>&);

Policy Policy::load(const RunDir& run) {
    TrainConfig cfg = load_train_config(run.config());
    AbstractGame game{cfg.game, AbstractionDir{cfg.abstraction}};

    std::vector<size_t> offsets = load_matrix<size_t>(run.offsets());
    game.check_offsets(offsets, "strategy in " + run.root.string());

    if (cfg.precision == Precision::Fp32) return Policy{std::move(game), load_matrix<float>(run.strategy())};
    return Policy{std::move(game), load_matrix<double>(run.strategy())};
}

void write_preflop_csv(const std::filesystem::path& path, const Policy& policy) {
    static const std::array<std::string, 13> rank = {
        "2","3","4","5","6","7","8","9","T","J","Q","K","A"};

    const ActionTree& tree = policy.game.tree;
    const size_t root = ActionTree::root;

    std::ofstream out(path);
    if (!out) throw std::runtime_error("cannot open " + path.string());

    out << "hand";
    for (const Action& a : tree[root].actions) out << ',' << a.to_string();
    out << '\n';

    auto record = [&](const std::string& name, uint8_t c0, uint8_t c1) {
        uint8_t cards[2] = {c0, c1};
        out << name;
        for (double p : policy.probs(root, index_hand(0, cards))) out << ',' << p;
        out << '\n';
    };

    for (uint8_t r = 0; r < rank.size(); ++r)
        record(rank[r] + rank[r], make_card(r, 0), make_card(r, 1)); // pairs

    for (uint8_t hi = 1; hi < rank.size(); ++hi)
        for (uint8_t lo = 0; lo < hi; ++lo) {
            const std::string base = rank[hi] + rank[lo];
            record(base + "s", make_card(hi, 0), make_card(lo, 0)); // suited
            record(base + "o", make_card(hi, 0), make_card(lo, 1)); // offsuit
        }

    if (!out) throw std::runtime_error("write failed: " + path.string());
}
