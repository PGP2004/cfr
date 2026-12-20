#include "holdem.h"
#include "evaluator.h"

#include <algorithm>
#include <numeric>
#include <stdexcept>

// ---------------------------------------------------------------- the deal

Deal Deal::random(std::mt19937& rng) {
    std::array<uint8_t, 52> deck;
    std::iota(deck.begin(), deck.end(), 0);
    for (int i = 0; i < 9; ++i) { // partial Fisher-Yates: only the 9 cards we need
        std::uniform_int_distribution<int> pick(i, 51);
        std::swap(deck[i], deck[pick(rng)]);
    }

    Deal d;
    d.cards[0][0] = deck[0]; d.cards[0][1] = deck[1];
    d.cards[1][0] = deck[2]; d.cards[1][1] = deck[3];
    for (int i = 0; i < 5; ++i) d.cards[0][2 + i] = d.cards[1][2 + i] = deck[4 + i];

    uint32_t s0 = evaluate(d.cards[0]);
    uint32_t s1 = evaluate(d.cards[1]);
    d.winner = (s0 > s1) ? 0 : (s1 > s0) ? 1 : -1;
    return d;
}

std::vector<uint8_t> Deal::visible(int player, int street) const {
    static constexpr int board_cards[] = {0, 3, 4, 5}; // by street
    const auto& c = cards[player];
    return std::vector<uint8_t>(c.begin(), c.begin() + 2 + board_cards[street]);
}

// ---------------------------------------------------------------- the betting

Betting::Betting(int starting_stack, int big_blind, int small_blind)
    : starting_stack(starting_stack), big_blind(big_blind), small_blind(small_blind),
      stacks{starting_stack - big_blind, starting_stack - small_blind},
      pips{big_blind, small_blind},
      pot(big_blind + small_blind) {}

std::pair<int, int> Betting::raise_bounds() const {
    int to_call = pips[1 - active_player] - pips[active_player];
    int cur_bet = std::max(pips[0], pips[1]);
    int min_raise_to = cur_bet + std::max(big_blind, to_call);
    int max_raise_to = std::min(pips[0] + stacks[0], pips[1] + stacks[1]);
    return {min_raise_to, max_raise_to};
}

bool Betting::is_legal(const Action& action) const {
    if (over) return false;
    int to_call = pips[1 - active_player] - pips[active_player];
    bool facing_bet = to_call > 0;

    switch (action.type) {
        case ActionType::Fold:  return facing_bet && action.amt == 0;
        case ActionType::Check: return !facing_bet && action.amt == 0;
        case ActionType::Call:  return facing_bet && action.amt == 0 && to_call <= stacks[active_player];
        case ActionType::Raise: {
            auto [lo, hi] = raise_bounds();
            return action.amt >= lo && action.amt <= hi;
        }
        case ActionType::None:  return false;
    }
    return false;
}

Betting Betting::apply(const Action& action) const {
    if (over) throw std::logic_error("the hand is already over");
    Betting next = *this;

    int to_pay = 0;
    if (action.type == ActionType::Call) to_pay = pips[1 - active_player] - pips[active_player];
    else if (action.type == ActionType::Raise) to_pay = action.amt - pips[active_player];
    next.pips[active_player] += to_pay;
    next.stacks[active_player] -= to_pay;
    next.pot += to_pay;

    next.last_action = action;
    next.active_player = 1 - active_player; // after a fold, this is the winner

    // The street ends on a call of a raise, check-check, or the big blind checking a limp.
    bool street_over = (last_action.type == ActionType::Raise && action.type == ActionType::Call) ||
                       (last_action.type == ActionType::Check && action.type == ActionType::Check) ||
                       (last_action.type == ActionType::Call && action.type == ActionType::Check);

    if (action.type == ActionType::Fold || (street_over && street == 3)) {
        next.over = true;
    } else if (street_over) { // next street: the big blind (seat 0) acts first
        next.street += 1;
        next.pips = {0, 0};
        next.active_player = 0;
        next.last_action = {};
    }
    return next;
}

int Betting::fold_winner() const {
    return (over && last_action.type == ActionType::Fold) ? active_player : -1;
}

double Betting::reward(int player, const Deal& deal) const {
    if (!over) throw std::logic_error("cannot get reward before the hand is over");
    int winner = (fold_winner() != -1) ? fold_winner() : deal.winner;
    return terminal_reward(player, winner, {payoff(0), payoff(1)});
}

double terminal_reward(int player, int winner, const std::array<double, 2>& payoffs) {
    if (winner == -1) return 0.0;
    return (winner == player) ? payoffs[player] : -payoffs[1 - player];
}
