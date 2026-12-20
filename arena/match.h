#pragma once
#include <array>
#include <cstdint>
#include <random>
#include <vector>

#include "holdem.h"

// Anything that can sit at the table: a bot, a human at the terminal, a baseline.
// Players see the public betting and only their own cards until the hand is over.
struct Player {
    virtual ~Player() = default;

    // A new hand starts and this player sits in `seat` (0 or 1).
    virtual void new_hand(int seat) { (void)seat; }

    // Choose an action. `cards` = this player's hole cards + the board visible so far.
    virtual Action act(const Betting& betting, const std::vector<uint8_t>& cards) = 0;

    // Every action taken by either player (including this one), with the betting before it.
    virtual void observe(const Betting& before, const Action& action) { (void)before; (void)action; }

    // The hand is over; the whole deal is revealed.
    virtual void hand_over(const Betting& final_betting, const Deal& deal) { (void)final_betting; (void)deal; }

    // Checked between hands; lets a human stop a match early.
    virtual bool wants_to_quit() const { return false; }
};

// Plays one hand starting from `start`, with seats[0] in seat 0 and seats[1] in seat 1.
// Returns chips won (negative = lost) by each seat.
std::array<double, 2> play_hand(const Betting& start, std::array<Player*, 2> seats, std::mt19937& rng);

struct MatchResult {
    std::array<double, 2> chips{0.0, 0.0}; // total chips won by a and b
    int hands = 0;
};

// Plays up to `hands` hands between a and b, swapping seats every hand so both
// play each position equally often. Stops early if either player wants to quit.
MatchResult play_match(const Betting& start, Player& a, Player& b, int hands, std::mt19937& rng);
