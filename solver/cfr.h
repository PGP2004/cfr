#pragma once
// External-sampling MCCFR with periodic discounting, templated on the game
// (AbstractGame for hold'em, KuhnGame) and on the storage type of the regret/strategy sums.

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

// Members a game G must provide:
//   Deal                                   one iteration's hidden info (e.g. everyone's cards)
//   deal(Deal&, rng)                       sample a Deal
//   root(), max_depth()                    start node; longest root-to-end path in nodes
//   is_terminal(n), player(n)              is the hand over; whose turn (0 or 1)
//   num_actions(n), child(n, a)            the betting tree
//   infoset(n, Deal) -> InfoKey            where the acting player's strategy lives
//   utility(n, Deal, player)               at an end node: chips won by player
//   num_slots()                            total size of the strategy arrays
// Real: storage type of the regret/strategy sums (double or float); traversal math is in double.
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
    // Per-thread rng, deal, and per-depth scratch buffers (the recursion doesn't allocate).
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

        // Threads update the shared sums without locks (Hogwild-style, common for MCCFR);
        // concurrent updates to the same infoset can occasionally be lost.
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
        infosets.cur_iter += static_cast<int64_t>(batch);
        infosets.discount(infosets.cur_iter);
    }
}
