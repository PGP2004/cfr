#pragma once
// Heads-up no-limit hold'em. A hand has two independent halves:
//   Deal    - the random part: both players' hole cards and the board. Decided once, hidden.
//   Betting - the public part: stacks, pot, whose turn, what's legal. Knows nothing about cards.
// They only meet at showdown, where the Deal says who holds the better hand.
// The solver relies on this split: it builds every Betting sequence once (the betting tree)
// and samples a fresh Deal each iteration.

#include <array>
#include <cstdint>
#include <random>
#include <string>
#include <utility>
#include <vector>

// ---------------------------------------------------------------- actions

enum class ActionType { None, Fold, Check, Call, Raise };

struct Action {
    ActionType type = ActionType::None;
    int amt = 0; // only used by Raise: the total amount raised to

    bool operator==(const Action&) const = default;

    std::string to_string() const {
        switch (type) {
            case ActionType::Fold:  return "fold";
            case ActionType::Check: return "check";
            case ActionType::Call:  return "call";
            case ActionType::Raise: return "raise to " + std::to_string(amt);
            case ActionType::None:  return "none";
        }
        return "unknown";
    }
};

// ---------------------------------------------------------------- the deal

struct Deal {
    // [player] = 2 hole cards followed by the 5 board cards (the board is shared)
    std::array<std::array<uint8_t, 7>, 2> cards{};
    int winner = -1; // who wins at showdown: 0 or 1, or -1 for a split pot

    static Deal random(std::mt19937& rng);

    // A player's hole cards plus the board cards visible on `street` (0 preflop .. 3 river).
    std::vector<uint8_t> visible(int player, int street) const;
};

// ---------------------------------------------------------------- the betting

class Betting {
public:
    // A new hand: blinds posted, small blind (seat 1) to act. The big blind is seat 0
    // and acts first on every later street.
    Betting(int starting_stack, int big_blind, int small_blind);

    int starting_stack, big_blind, small_blind;
    std::array<int, 2> stacks;
    std::array<int, 2> pips; // chips put in on the current street
    int pot;
    int street = 0;          // 0 preflop .. 3 river; stays where it was when the hand ends
    bool over = false;
    int active_player = 1;
    Action last_action;

    bool is_legal(const Action& action) const;
    Betting apply(const Action& action) const;
    std::pair<int, int> raise_bounds() const; // min and max legal raise-to amounts

    // If the hand ended in a fold: the player who won. Otherwise -1.
    int fold_winner() const;

    // What `player` nets if they take the pot right now.
    double payoff(int player) const { return (stacks[player] - starting_stack) + static_cast<double>(pot); }

    // Chips won (or lost, if negative) by `player` once the hand is over.
    double reward(int player, const Deal& deal) const;
};

// Chips won by `player` given the winner (0, 1, or -1 for a split) and each player's payoff.
double terminal_reward(int player, int winner, const std::array<double, 2>& payoffs);
