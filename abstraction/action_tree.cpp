#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include <unordered_set>
#include "action_tree.h"

namespace {

// Raise-to amount for a raise of x * pot, clamped to what's legal.
int raise_to_x_pot(double x, const Betting& state) {

    int me = state.active_player;
    int opp = 1 - me;
    int my_pip = state.pips[me]; 
    int opp_pip = state.pips[opp];

    int to_call = opp_pip - my_pip;
    int pot_after = state.pot + to_call;

    int cur_bet = std::max(my_pip, opp_pip);
    int raise_to = cur_bet + static_cast<int>(std::llround(x * pot_after));

    auto [min_raise_to, max_raise_to] = state.raise_bounds();
    return std::clamp(raise_to, min_raise_to, std::max(min_raise_to, max_raise_to));
}

// The legal actions at `state`: fold/check/call, plus one raise per configured bet size
// (duplicates, e.g. several sizes clamped to all-in, are dropped).
std::vector<Action> legal_actions(const Betting& state, const std::vector<float>& bet_sizes) {
    std::vector<Action> candidates = {{ActionType::Fold}, {ActionType::Check}, {ActionType::Call}};
    std::unordered_set<int> seen;
    for (float x : bet_sizes) {
        int amt = raise_to_x_pot(x, state);
        if (seen.insert(amt).second) candidates.push_back({ActionType::Raise, amt});
    }

    std::vector<Action> legal;
    for (const Action& a : candidates)
        if (state.is_legal(a)) legal.push_back(a);
    return legal;
}

// Copies the facts CFR needs from `b` into `node` (leaves parent/children alone).
void fill_info(Node& node, const Betting& b) {
    node.street = b.street;
    node.active_player = b.active_player;
    node.fold_winner = b.fold_winner();
    node.payoffs = {b.payoff(0), b.payoff(1)};
}

} // namespace

size_t ActionTree::max_branching() const {
    size_t best = 0;
    for (const Node& node : nodes) best = std::max(best, node.children.size());
    return best;
}

// Nodes are created after their parents, so one pass in index order sees every parent first.
size_t ActionTree::depth() const {
    std::vector<size_t> node_depth(nodes.size(), 1);
    size_t best = 0;
    for (size_t i = 0; i < nodes.size(); ++i) {
        if (i != root) node_depth[i] = node_depth[nodes[i].parent] + 1;
        best = std::max(best, node_depth[i]);
    }
    return best;
}

ActionTree::ActionTree(const Betting& root_betting, const std::vector<std::vector<float>>& bet_sizes) {
    nodes.push_back(Node{});
    fill_info(nodes[root], root_betting);

    std::vector<std::pair<Betting, size_t>> stack;  // (betting, node index), depth-first
    stack.push_back({root_betting, root});

    while (!stack.empty()) {
        auto [betting, idx] = std::move(stack.back());
        stack.pop_back();
        if (betting.over) continue;

        for (const Action& action : legal_actions(betting, bet_sizes[betting.street])) {
            Betting child = betting.apply(action);
            size_t child_idx = nodes.size();

            nodes[idx].actions.push_back(action);
            nodes[idx].children.push_back(child_idx);

            Node node;
            node.parent = idx;
            fill_info(node, child);
            nodes.push_back(std::move(node));

            stack.push_back({std::move(child), child_idx});
        }
    }
}
