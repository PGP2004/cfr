#include "policy_bot.h"
#include "indexer.h"

#include <algorithm>
#include <cstdlib>
#include <optional>
#include <stdexcept>
#include <vector>

namespace {

std::optional<size_t> find_type(const std::vector<Action>& edges, ActionType type) {
    for (size_t i = 0; i < edges.size(); ++i)
        if (edges[i].type == type) return i;
    return std::nullopt;
}

// Maps a real action onto one of the tree's edges at this node.
// Raises go to the tree raise with the nearest raise-to amount.
// TODO: pseudo-harmonic mapping (randomize between the two neighbouring sizes).
size_t nearest_edge(const std::vector<Action>& edges, const Action& action) {
    if (action.type == ActionType::Raise) {
        std::optional<size_t> best;
        for (size_t i = 0; i < edges.size(); ++i) {
            if (edges[i].type != ActionType::Raise) continue;
            if (!best || std::abs(edges[i].amt - action.amt) < std::abs(edges[*best].amt - action.amt)) best = i;
        }
        if (best) return *best;
    }
    if (auto i = find_type(edges, action.type)) return *i;

    // The real pot and the tree's pot can disagree about whether there's a bet to face,
    // so check/call (and a raise the tree has no room for) are treated as interchangeable.
    if (auto i = find_type(edges, ActionType::Call)) return *i;
    if (auto i = find_type(edges, ActionType::Check)) return *i;
    throw std::runtime_error("bot cannot map '" + action.to_string() + "' onto its betting tree");
}

// Turns a tree action into one that's legal at the real table.
Action legalize(Action action, const Betting& betting) {
    if (betting.is_legal(action)) return action;

    if (action.type == ActionType::Raise) {
        auto [lo, hi] = betting.raise_bounds();
        if (lo <= hi) return {ActionType::Raise, std::clamp(action.amt, lo, hi)};
    }
    for (ActionType passive : {ActionType::Check, ActionType::Call})
        if (betting.is_legal({passive})) return {passive};
    return {ActionType::Fold};
}

} // namespace

void PolicyBot::new_hand(int seat) {
    this->seat = seat;
    cur_node = ActionTree::root;
}

Action PolicyBot::act(const Betting& betting, const std::vector<uint8_t>& cards) {
    const Node& node = policy.game.tree[cur_node];
    if (node.is_terminal() || node.street != betting.street)
        throw std::runtime_error("bot lost track of the hand on its betting tree");

    std::span<const float> probs = policy.probs(cur_node, index_hand(betting.street, cards.data()));

    std::discrete_distribution<size_t> pick(probs.begin(), probs.end());
    last_edge = pick(rng);
    Action played = legalize(node.actions[last_edge], betting);
    if (played != node.actions[last_edge]) last_edge = nearest_edge(node.actions, played); // follow what was actually played
    return played;
}

void PolicyBot::observe(const Betting& before, const Action& action) {
    if (action.type == ActionType::Fold) return; // hand is over

    const Node& node = policy.game.tree[cur_node];
    size_t edge = (before.active_player == seat) ? last_edge : nearest_edge(node.actions, action);
    cur_node = node.children.at(edge);
}
