#pragma once
// The game the solver actually solves and the bot actually plays:
//   action abstraction  - the betting tree built from the configured bet sizes
//   card abstraction    - hands grouped into buckets per street
//   infoset indexing    - where each (tree node, bucket)'s per-action values live in a flat array
// Training (CFR) and playing (Policy) both go through this one object, so they
// can never disagree about which array slot an infoset maps to.

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include <random>

#include "action_tree.h"
#include "card_buckets.h"
#include "config.h"
#include "holdem.h"
#include "indexer.h"
#include "info_key.h"
#include "layout.h"

// One CFR iteration's cards, plus each player's hand_index on every street
// (precomputed once per deal, since every infoset lookup needs one).
struct IndexedDeal {
    Deal deal;
    std::array<std::array<size_t, 4>, 2> hand_index; // [player][street]
};

class AbstractGame {
public:
    AbstractGame(const GameConfig& game, const AbstractionDir& abstraction);

    // `hand_index` is index_hand(street, cards) for the acting player on this node's street.
    InfoKey infoset(size_t node_idx, size_t hand_index) const {
        size_t n = tree[node_idx].actions.size();
        size_t bucket = buckets->bucket(tree[node_idx].street, hand_index);
        return {offsets[node_idx] + bucket * n, n};
    }

    // --- What CFR needs (see cfr.h). A Deal is one iteration's cards. ---
    using Deal = IndexedDeal;
    void deal(IndexedDeal& d, std::mt19937& rng) const {
        d.deal = ::Deal::random(rng);
        for (int p = 0; p < 2; ++p)
            for (int street = 0; street < 4; ++street)
                d.hand_index[p][street] = index_hand(street, d.deal.cards[p].data());
    }
    size_t root() const { return ActionTree::root; }
    size_t max_depth() const { return tree.depth(); }
    bool is_terminal(size_t node) const { return tree[node].is_terminal(); }
    int player(size_t node) const { return tree[node].active_player; }
    size_t num_actions(size_t node) const { return tree[node].children.size(); }
    size_t child(size_t node, size_t action) const { return tree[node].children[action]; }

    InfoKey infoset(size_t node_idx, const IndexedDeal& d) const {
        const Node& node = tree[node_idx];
        return infoset(node_idx, d.hand_index[node.active_player][node.street]);
    }

    // At an end node: chips won by `player`. A fold decides it; otherwise the dealt cards do.
    double utility(size_t node_idx, const IndexedDeal& d, int player) const {
        const Node& node = tree[node_idx];
        int winner = (node.fold_winner != -1) ? node.fold_winner : d.deal.winner;
        return terminal_reward(player, winner, node.payoffs);
    }

    size_t num_slots() const { return total_slots; }

    // Throws if `loaded` offsets (e.g. from a checkpoint) came from a different abstract game.
    void check_offsets(const std::vector<size_t>& loaded, const std::string& source) const;

    Betting new_hand() const { return Betting{config.starting_stack, config.big_blind, config.small_blind}; }

    GameConfig config;
    ActionTree tree;
    std::shared_ptr<const CardBuckets> buckets; // large (river ~500MB) and read-only: shared between copies
    std::vector<size_t> offsets;                // per node: first slot of bucket 0
    size_t total_slots = 0;
};
