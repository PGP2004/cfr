#pragma once
#include <cstdint>
#include <random>

#include "match.h"
#include "policy.h"

// Plays a trained Policy. It follows the hand on its own betting tree; actions
// that aren't on the tree (e.g. a human's odd raise size) are mapped to the
// nearest tree edge, and its own tree actions are adjusted to be legal at the real table.
class PolicyBot : public Player {
public:
    PolicyBot(const Policy& policy, uint32_t seed) : policy(policy), rng(seed) {}

    void new_hand(int seat) override;
    Action act(const Betting& betting, const std::vector<uint8_t>& cards) override;
    void observe(const Betting& before, const Action& action) override;

private:
    const Policy& policy;
    std::mt19937 rng;
    int seat = 0;
    size_t cur_node = 0;  // where the hand is on our betting tree
    size_t last_edge = 0; // the tree edge our last act() chose
};
