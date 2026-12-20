#include "info_sets.h"

#include <algorithm>
#include <stdexcept>

template <class Real>
void InfoSets<Real>::update_regret(const InfoKey& ikey, const std::vector<double>& action_deltas) {

    size_t offset = ikey.offset;
    size_t n = ikey.num_actions;

    if (n != action_deltas.size()) {
        throw std::invalid_argument("Action_deltas and regret_sum must have the same size");
    }

    for (size_t i = 0; i < n; i++) {
        regret_sum[offset + i] = static_cast<Real>(regret_sum[offset + i] + action_deltas[i]);
    }
}

template <class Real>
void InfoSets<Real>::update_strategy(const InfoKey& ikey, const std::vector<double>& cur_strat) {

    size_t offset = ikey.offset;

    if (ikey.num_actions != cur_strat.size()) throw std::logic_error("size mismatch");

    for (size_t i = 0; i < ikey.num_actions; i++) {
        strategy_sum[offset + i] = static_cast<Real>(strategy_sum[offset + i] + cur_strat[i]);
    }
}

size_t sample_action(std::mt19937& rng, const std::vector<double>& probs) {

    std::uniform_real_distribution<double> unif(0.0, 1.0);
    double r = unif(rng);
    double cum = 0.0;
    size_t idx = probs.size() - 1;  
    
    for (size_t i = 0; i < probs.size(); ++i) {
        cum += probs[i];
        if (r < cum) { idx = i; break; }
    }
    return idx;
}


template <class Real>
void InfoSets<Real>::discount(int64_t t) {

    if (t <= last_discount_iter) throw std::runtime_error("discount: t must exceed last_discount_iter");

    double f = double(last_discount_iter + 1) / double(t + 1);
    for (Real& r : regret_sum)   r = static_cast<Real>(r * f);
    for (Real& s : strategy_sum) s = static_cast<Real>(s * f);
    last_discount_iter = t;
}

template struct InfoSets<double>;
template struct InfoSets<float>;
