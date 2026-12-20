#pragma once
// Kuhn poker: a 3-card deck (J, Q, K), one card each, ante 1. Player 0 checks or
// bets 1; facing a bet you fold or call; higher card wins at showdown.
// Small enough to solve exactly (player 0's equilibrium value is -1/18), so it's
// useful for checking that CFR converges correctly.

#include <algorithm>
#include <array>
#include <cstddef>
#include <random>

#include "info_key.h"

class KuhnGame {
public:
    struct Deal { std::array<int, 2> cards{}; }; // 0 = J, 1 = Q, 2 = K

    // The whole game tree. `decision` numbers the 4 decision nodes (for strategy
    // storage); end nodes have `fold_winner` (-1 = showdown) and the `stake` won.
    struct Node {
        int player;                      // -1 at end nodes
        int decision;
        std::array<int, 2> children;
        int fold_winner;
        double stake;
    };
    static constexpr const char* action_names[4][2] = {
        {"check", "bet"}, {"check", "bet"}, {"fold", "call"}, {"fold", "call"}};
    static constexpr std::array<Node, 9> nodes = {{
        // player decision children  fold_winner stake
        {0,  0,  {1, 2},   -1, 0}, // 0: P0 acts
        {1,  1,  {3, 4},   -1, 0}, // 1: check            -> P1 acts
        {1,  2,  {5, 6},   -1, 0}, // 2: bet              -> P1 acts
        {-1, -1, {-1, -1}, -1, 1}, // 3: check, check     -> showdown for 1
        {0,  3,  {7, 8},   -1, 0}, // 4: check, bet       -> P0 acts
        {-1, -1, {-1, -1},  0, 1}, // 5: bet, fold        -> P0 wins 1
        {-1, -1, {-1, -1}, -1, 2}, // 6: bet, call        -> showdown for 2
        {-1, -1, {-1, -1},  1, 1}, // 7: check, bet, fold -> P1 wins 1
        {-1, -1, {-1, -1}, -1, 2}, // 8: check, bet, call -> showdown for 2
    }};

    // --- What CFR needs (see cfr.h) ---
    void deal(Deal& d, std::mt19937& rng) const {
        std::array<int, 3> deck = {0, 1, 2};
        std::shuffle(deck.begin(), deck.end(), rng);
        d.cards = {deck[0], deck[1]};
    }
    size_t root() const { return 0; }
    size_t max_depth() const { return 4; }
    bool is_terminal(size_t n) const { return nodes[n].player == -1; }
    int player(size_t n) const { return nodes[n].player; }
    size_t num_actions(size_t n) const { return is_terminal(n) ? 0 : 2; }
    size_t child(size_t n, size_t a) const { return static_cast<size_t>(nodes[n].children[a]); }
    size_t num_slots() const { return 4 * 3 * 2; } // decisions * cards * actions

    InfoKey infoset(size_t n, const Deal& d) const {
        int card = d.cards[nodes[n].player];
        return {static_cast<size_t>((nodes[n].decision * 3 + card) * 2), 2};
    }

    double utility(size_t n, const Deal& d, int player) const {
        int winner = nodes[n].fold_winner;
        if (winner == -1) winner = (d.cards[0] > d.cards[1]) ? 0 : 1;
        return (winner == player) ? nodes[n].stake : -nodes[n].stake;
    }
};
