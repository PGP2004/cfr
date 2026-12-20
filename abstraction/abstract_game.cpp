#include "abstract_game.h"

#include <stdexcept>

AbstractGame::AbstractGame(const GameConfig& game, const AbstractionDir& abstraction)
    : config(game),
      tree(new_hand(), game.bet_sizes),
      buckets(std::make_shared<const CardBuckets>(abstraction)) {

    // Each decision node gets num_buckets(street) * num_actions consecutive slots.
    offsets.reserve(tree.size());
    for (const Node& node : tree.nodes) {
        offsets.push_back(total_slots);
        total_slots += buckets->num_buckets[node.street] * node.actions.size();
    }
}

void AbstractGame::check_offsets(const std::vector<size_t>& loaded, const std::string& source) const {
    if (loaded != offsets)
        throw std::runtime_error(source + " was built for a different game tree / abstraction than its config describes");
}
