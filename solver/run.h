#pragma once
// Building a training run from its config, and saving/loading its checkpoint.
// Real is the run's storage precision (see Precision in config.h).

#include <optional>

#include "abstract_game.h"
#include "cfr.h"
#include "config.h"
#include "info_sets.h"
#include "layout.h"

// Builds the abstract game described by `cfg`. If `resume_from` is set, the run's
// checkpoint is loaded (and checked against that game) instead of starting at zero.
template <class Real>
CFR<AbstractGame, Real> build_cfr(const TrainConfig& cfg, const std::optional<RunDir>& resume_from = std::nullopt);

// Writes regrets, strategy sums (as Real), the game's offsets and iteration counters into the run dir.
template <class Real>
void save_checkpoint(const RunDir& run, const AbstractGame& game, const InfoSets<Real>& isets);

// Loads a run's checkpoint for `game`. Throws if it was trained on a different abstract game
// or stored with a different precision.
template <class Real>
InfoSets<Real> load_checkpoint(const RunDir& run, const AbstractGame& game);
