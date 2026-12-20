#include "human.h"
#include "evaluator.h"

#include <algorithm>
#include <format>
#include <iostream>
#include <optional>
#include <span>
#include <sstream>

namespace {

using Section = std::vector<std::string>;

// Clears the screen and draws the sections in one box, with a rule between sections.
void draw_box(const std::vector<Section>& sections) {
    size_t width = 0;
    for (const Section& sec : sections)
        for (const std::string& line : sec) width = std::max(width, line.size());

    const std::string rule = "+" + std::string(width + 2, '-') + "+\n";
    std::string out = "\033[2J\033[3J\033[H" + rule;
    for (const Section& sec : sections) {
        if (sec.empty()) continue;
        for (const std::string& line : sec) out += "| " + line + std::string(width - line.size(), ' ') + " |\n";
        out += rule;
    }
    std::cout << out << std::flush;
}

std::string join_cards(std::span<const uint8_t> cards) {
    std::string s;
    for (uint8_t c : cards) s += (s.empty() ? "" : " ") + card_string(c);
    return s;
}

// "f", "k", "c" or "r <amount>"; nullopt if it doesn't parse. Legality is checked separately.
std::optional<Action> parse_action(const std::string& line) {
    std::istringstream in(line);
    std::string cmd;
    int amt = 0;
    in >> cmd;
    if (cmd == "f") return Action{ActionType::Fold};
    if (cmd == "k") return Action{ActionType::Check};
    if (cmd == "c") return Action{ActionType::Call};
    if (cmd == "r" && in >> amt) return Action{ActionType::Raise, amt};
    return std::nullopt;
}

Section legal_moves(const Betting& state) {
    Section moves;
    if (state.is_legal({ActionType::Fold}))  moves.push_back("f        fold");
    if (state.is_legal({ActionType::Check})) moves.push_back("k        check");
    if (state.is_legal({ActionType::Call}))  moves.push_back("c        call");
    auto [lo, hi] = state.raise_bounds();
    if (lo <= hi) moves.push_back(std::format("r <amt>  raise to {}-{}", lo, hi));
    moves.push_back("q        quit");
    return moves;
}

// What a player who has quit does: get out of the hand as cheaply as possible.
Action check_or_fold(const Betting& state) {
    return state.is_legal({ActionType::Check}) ? Action{ActionType::Check} : Action{ActionType::Fold};
}

} // namespace

void HumanPlayer::draw(const Betting& state, const std::vector<uint8_t>& cards, const Section& footer) const {
    const int opp = 1 - seat;
    Section table = {
        std::format("Pot: {}", state.pot),
        std::format("You | bet: {} | stack: {}", state.pips[seat], state.stacks[seat]),
        std::format("Bot | bet: {} | stack: {}", state.pips[opp], state.stacks[opp]),
    };
    Section hand = {"Hand:  " + join_cards(std::span(cards).first(2))};
    if (cards.size() > 2) hand.push_back("Board: " + join_cards(std::span(cards).subspan(2)));

    draw_box({table, hand, history, footer});
}

Action HumanPlayer::act(const Betting& betting, const std::vector<uint8_t>& cards) {
    if (quit) return check_or_fold(betting);
    draw(betting, cards, legal_moves(betting));

    std::string line;
    while (std::getline(std::cin, line) && line != "q") {
        std::optional<Action> action = parse_action(line);
        if (action && betting.is_legal(*action)) return *action;
        std::cout << "not a legal move, try again: " << std::flush;
    }
    quit = true;
    return check_or_fold(betting);
}

void HumanPlayer::observe(const Betting& before, const Action& action) {
    history.push_back((before.active_player == seat ? "You: " : "Bot: ") + action.to_string());
}

void HumanPlayer::hand_over(const Betting& final_betting, const Deal& deal) {
    // The street stays where the hand ended, so after a fold only the board dealt so far is shown.
    bool folded = final_betting.fold_winner() != -1;
    const auto& opp_cards = deal.cards[1 - seat];
    double won = final_betting.reward(seat, deal);

    Section result = {
        folded ? "Bot hand: (not shown)" : "Bot hand: " + join_cards(std::span(opp_cards).first(2)),
        won > 0 ? std::format("You won {:.0f}", won) : won < 0 ? std::format("You lost {:.0f}", -won) : "Split pot",
    };
    if (!quit) result.push_back("enter: next hand   q: quit");
    draw(final_betting, deal.visible(seat, final_betting.street), result);

    std::string line;
    if (!quit && (!std::getline(std::cin, line) || line == "q")) quit = true;
}
