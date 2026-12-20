#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "match.h"

// A person at the terminal. Moves are typed as f / k / c / r <amount>.
// Typing q (or closing stdin) checks/folds out of the current hand and ends the match.
class HumanPlayer : public Player {
public:
    void new_hand(int seat) override { this->seat = seat; history.clear(); }
    Action act(const Betting& betting, const std::vector<uint8_t>& cards) override;
    void observe(const Betting& before, const Action& action) override;
    void hand_over(const Betting& final_betting, const Deal& deal) override;
    bool wants_to_quit() const override { return quit; }

private:
    int seat = 0;
    bool quit = false;
    std::vector<std::string> history; // this hand so far, e.g. "Bot: raise to 6"

    void draw(const Betting& betting, const std::vector<uint8_t>& cards,
              const std::vector<std::string>& footer) const;
};
