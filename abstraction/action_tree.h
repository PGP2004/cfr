#pragma once
#include <array>
#include <cstddef>
#include <vector>

#include "holdem.h"

// One betting situation. Everything CFR needs is precomputed here, so training
// walks the tree by index and never has to replay the betting rules.
struct Node {
    int street = 0;                     // 0 preflop .. 3 river
    int active_player = 0;              // whose turn
    int fold_winner = -1;               // end node reached by a fold: the player who won; otherwise -1
    std::array<double, 2> payoffs{};    // each player's payoff if they take the pot here
    size_t parent = 0;
    std::vector<Action> actions;        // actions[i] leads to children[i]
    std::vector<size_t> children;

    bool is_terminal() const { return children.empty(); }
};

// The betting abstraction: every betting sequence reachable when raises are limited
// to the configured pot fractions, as a flat array of nodes. Cards play no part.
// nodes[0] is the root; a node's children always come after it.
class ActionTree {
public:
    // bet_sizes[street] = raise sizes as pot fractions (0.33 = 1/3 pot)
    ActionTree(const Betting& root, const std::vector<std::vector<float>>& bet_sizes);

    static constexpr size_t root = 0;
    std::vector<Node> nodes;

    const Node& operator[](size_t i) const { return nodes[i]; }
    size_t size() const { return nodes.size(); }

    size_t depth() const;         // nodes on the longest root-to-leaf path
    size_t max_branching() const; // most actions at any node
};
