#pragma once
// A trained strategy: the abstract game plus, for every infoset, the average
// strategy (normalized strategy sums). Read-only; this is what bots play and
// what reports inspect. Knows nothing about CFR.

#include <filesystem>
#include <span>
#include <vector>

#include "abstract_game.h"
#include "layout.h"

class Policy {
public:
    // From in-memory strategy sums (e.g. a CFR that just finished training), stored as float or double.
    template <class Real>
    Policy(AbstractGame game, const std::vector<Real>& strategy_sum);

    // From a run dir: rebuilds the abstract game from its config.toml and reads its strategy sums
    // (in whatever precision the run was trained with).
    static Policy load(const RunDir& run);

    // Action probabilities at `node_idx` for a hand with index_hand(street, cards) == hand_index.
    std::span<const float> probs(size_t node_idx, size_t hand_index) const {
        InfoKey k = game.infoset(node_idx, hand_index);
        return {strategy.data() + k.offset, k.num_actions};
    }

    AbstractGame game;

private:
    std::vector<float> strategy; // average strategy, laid out like the strategy sums; float is plenty for probabilities
};

// One row per starting hand (AA, AKs, AKo, ...) with the first-to-act action probabilities.
void write_preflop_csv(const std::filesystem::path& path, const Policy& policy);
