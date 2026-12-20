#include "run.h"
#include "matrix_io.h"

#include <stdexcept>
#include <vector>

template <class Real>
CFR<AbstractGame, Real> build_cfr(const TrainConfig& cfg, const std::optional<RunDir>& resume_from) {
    AbstractGame game{cfg.game, AbstractionDir{cfg.abstraction}};
    InfoSets<Real> isets = resume_from ? load_checkpoint<Real>(*resume_from, game) : InfoSets<Real>{game.num_slots()};
    return CFR<AbstractGame, Real>{std::move(game), std::move(isets)};
}

template <class Real>
void save_checkpoint(const RunDir& run, const AbstractGame& game, const InfoSets<Real>& isets) {
    write_matrix(run.regret(), isets.regret_sum);
    write_matrix(run.strategy(), isets.strategy_sum);
    write_matrix(run.offsets(), game.offsets);
    write_matrix(run.iters(), std::vector<int64_t>{isets.last_discount_iter, isets.cur_iter});
}

template <class Real>
InfoSets<Real> load_checkpoint(const RunDir& run, const AbstractGame& game) {
    std::vector<size_t> offsets = load_matrix<size_t>(run.offsets());
    game.check_offsets(offsets, "checkpoint in " + run.root.string());

    std::vector<int64_t> iters = load_matrix<int64_t>(run.iters());
    if (iters.size() != 2) throw std::runtime_error("iters checkpoint should hold 2 values");

    InfoSets<Real> isets{0};
    isets.regret_sum = load_matrix<Real>(run.regret());
    isets.strategy_sum = load_matrix<Real>(run.strategy());
    isets.last_discount_iter = iters[0];
    isets.cur_iter = iters[1];
    return isets;
}

// The precisions build/train supports (Precision in config.h).
template CFR<AbstractGame, double> build_cfr<double>(const TrainConfig&, const std::optional<RunDir>&);
template CFR<AbstractGame, float> build_cfr<float>(const TrainConfig&, const std::optional<RunDir>&);
template void save_checkpoint<double>(const RunDir&, const AbstractGame&, const InfoSets<double>&);
template void save_checkpoint<float>(const RunDir&, const AbstractGame&, const InfoSets<float>&);
template InfoSets<double> load_checkpoint<double>(const RunDir&, const AbstractGame&);
template InfoSets<float> load_checkpoint<float>(const RunDir&, const AbstractGame&);
