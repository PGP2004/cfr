#include "match.h"

#include <stdexcept>

std::array<double, 2> play_hand(const Betting& start, std::array<Player*, 2> seats, std::mt19937& rng) {
    seats[0]->new_hand(0);
    seats[1]->new_hand(1);

    Deal deal = Deal::random(rng);
    Betting betting = start;
    while (!betting.over) {
        int p = betting.active_player;
        Action action = seats[p]->act(betting, deal.visible(p, betting.street));
        if (!betting.is_legal(action))
            throw std::runtime_error("seat " + std::to_string(p) + " chose an illegal action: " + action.to_string());

        seats[0]->observe(betting, action);
        seats[1]->observe(betting, action);
        betting = betting.apply(action);
    }

    seats[0]->hand_over(betting, deal);
    seats[1]->hand_over(betting, deal);
    return {betting.reward(0, deal), betting.reward(1, deal)};
}

MatchResult play_match(const Betting& start, Player& a, Player& b, int hands, std::mt19937& rng) {
    MatchResult result;
    for (int h = 0; h < hands && !a.wants_to_quit() && !b.wants_to_quit(); ++h) {
        bool a_first = (h % 2 == 0);
        std::array<Player*, 2> seats = a_first ? std::array<Player*, 2>{&a, &b} : std::array<Player*, 2>{&b, &a};

        std::array<double, 2> won = play_hand(start, seats, rng);
        result.chips[0] += a_first ? won[0] : won[1];
        result.chips[1] += a_first ? won[1] : won[0];
        result.hands += 1;
    }
    return result;
}
