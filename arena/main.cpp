// Usage:
//   arena <run_dir>                  play against the bot
//   arena <run_dir> <other_run_dir>  the two bots play each other
//
// Paths are relative to the current directory; run from the repo root.

#include <exception>
#include <format>
#include <iostream>
#include <random>
#include <string>

#include "human.h"
#include "layout.h"
#include "match.h"
#include "policy.h"
#include "policy_bot.h"

static constexpr const char* USAGE = "usage: arena <run_dir> [other_run_dir]\n";

static void print_result(const std::string& a, const std::string& b, const MatchResult& r, int big_blind) {
    auto bb100 = [&](double chips) { return r.hands ? chips / r.hands / big_blind * 100.0 : 0.0; };
    std::cout << std::format("{} hands\n", r.hands)
              << std::format("{}: {:+.0f} chips ({:+.1f} bb/100)\n", a, r.chips[0], bb100(r.chips[0]))
              << std::format("{}: {:+.0f} chips ({:+.1f} bb/100)\n", b, r.chips[1], bb100(r.chips[1]));
}

int main(int argc, char** argv) {
    try {
        if (argc != 2 && argc != 3) throw std::runtime_error(USAGE);
        std::mt19937 rng(0);

        Policy policy = Policy::load(RunDir{argv[1]});
        const GameConfig& game = policy.game.config;
        PolicyBot bot{policy, 1};

        if (argc == 2) {
            HumanPlayer human;
            MatchResult r = play_match(policy.game.new_hand(), human, bot, 1000, rng);
            print_result("You", "Bot", r, game.big_blind);
            return 0;
        }

        Policy other = Policy::load(RunDir{argv[2]});
        const GameConfig& g2 = other.game.config;
        if (g2.starting_stack != game.starting_stack || g2.big_blind != game.big_blind || g2.small_blind != game.small_blind)
            throw std::runtime_error("the two runs were trained with different stacks/blinds");

        PolicyBot other_bot{other, 2};
        MatchResult r = play_match(policy.game.new_hand(), bot, other_bot, 10000, rng);
        print_result(argv[1], argv[2], r, game.big_blind);
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
