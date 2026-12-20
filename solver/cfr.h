#pragma once
// External-sampling MCCFR, for any game with the members listed below.
// It knows nothing about poker: hold'em (AbstractGame) and Kuhn poker (KuhnGame)
// both plug in. It's a template so each game gets its own fully inlined copy;
// the inner loop runs billions of times, so virtual calls would cost real speed.

#include <omp.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

#include "config.h"
#include "info_key.h"
#include "info_sets.h"

// A game G just needs these members (AbstractGame and KuhnGame both have them):
//   Deal                                   one iteration's hidden info (e.g. everyone's cards)
//   deal(Deal&, rng)                       sample a Deal
//   root(), max_depth()                    start node; longest root-to-end path in nodes
//   is_terminal(n), player(n)              is the hand over; whose turn (0 or 1)
//   num_actions(n), child(n, a)            the betting tree
//   infoset(n, Deal) -> InfoKey            where the acting player's strategy lives
//   utility(n, Deal, player)               at an end node: chips won by player
//   num_slots()                            total size of the strategy arrays
// Real: storage type of the regret/strategy sums (double or float). The traversal math is always double.
template <class G, class Real = double>
class CFR {
public:
    CFR(G game, InfoSets<Real> isets) : game(std::move(game)), infosets(std::move(isets)) {
        if (infosets.regret_sum.size() != this->game.num_slots())
            throw std::logic_error("InfoSets size does not match the game");
    }

    // Runs p.iters iterations (one deal, both players traverse), discounting
    // every p.iters_per_discount iterations.
    void train(const TrainParams& p);

    G game;
    InfoSets<Real> infosets;

private:
    // Per-thread state: rng, the current deal, and per-depth scratch so the recursion never allocates.
    struct ThreadBuff {
        std::mt19937 rng;
        typename G::Deal deal;
        std::vector<std::vector<double>> probs;  // [depth]
        std::vector<std::vector<double>> deltas; // [depth]
    };

    double traverse(int player, size_t node, size_t depth, ThreadBuff& buff);
};

// Expected value of `node` for `player`. The traverser explores every action;
// the opponent's action is sampled from its current strategy.
template <class G, class Real>
double CFR<G, Real>::traverse(int player, size_t node, size_t depth, ThreadBuff& buff) {
    if (game.is_terminal(node)) return game.utility(node, buff.deal, player);

    InfoKey ikey = game.infoset(node, buff.deal);
    std::vector<double>& probs = buff.probs[depth];
    infosets.get_regret_strategy(ikey, probs);

    if (game.player(node) != player) {
        infosets.update_strategy(ikey, probs);
        size_t a = sample_action(buff.rng, probs);
        return traverse(player, game.child(node, a), depth + 1, buff);
    }

    std::vector<double>& deltas = buff.deltas[depth];
    deltas.assign(ikey.num_actions, 0.0);
    double node_util = 0.0;
    for (size_t a = 0; a < ikey.num_actions; ++a) {
        deltas[a] = traverse(player, game.child(node, a), depth + 1, buff);
        node_util += probs[a] * deltas[a];
    }
    for (double& d : deltas) d -= node_util; // regret = action value - node value

    infosets.update_regret(ikey, deltas);
    return node_util;
}

template <class G, class Real>
void CFR<G, Real>::train(const TrainParams& p) {
    std::mt19937 seeder(p.seed);
    std::vector<ThreadBuff> buffs(p.num_threads);
    for (ThreadBuff& b : buffs) {
        b.rng.seed(seeder());
        b.probs.resize(game.max_depth() + 1);
        b.deltas.resize(game.max_depth() + 1);
    }

    for (size_t done = 0; done < p.iters;) {
        const size_t batch = std::min(p.iters_per_discount, p.iters - done);

        #pragma omp parallel num_threads(p.num_threads)
        {
            ThreadBuff& buff = buffs[omp_get_thread_num()];

            #pragma omp for schedule(dynamic, p.omp_chunk_sz)
            for (size_t i = 0; i < batch; ++i) {
                game.deal(buff.deal, buff.rng);
                traverse(0, game.root(), 0, buff);
                traverse(1, game.root(), 0, buff);
            }
        }

        done += batch;
        infosets.cur_iter += static_cast<int>(batch);
        infosets.discount(infosets.cur_iter);
    }
}
