// Usage:
//   train <run_dir> <config.toml>   start a new run (the config is copied into run_dir)
//   train <run_dir>                 resume a run using its own config.toml
//
// Paths are relative to the current directory; run from the repo root.

#include <chrono>
#include <filesystem>
#include <iostream>
#include <optional>

#include "config.h"
#include "layout.h"
#include "policy.h"
#include "run.h"

namespace fs = std::filesystem;
using steady = std::chrono::steady_clock;

static constexpr const char* USAGE = "usage: train <run_dir> [config.toml]\n";

// For a new run: create the dir and copy the config in, so the run dir
// always carries the exact settings its checkpoint belongs to.
static void init_run_dir(const RunDir& run, const fs::path& config) {
    load_train_config(config); // validate before touching the run dir
    if (fs::exists(run.config()))
        throw std::runtime_error(run.root.string() + " already holds a run (leave out the config to resume it)");
    fs::create_directories(run.root);
    fs::copy_file(config, run.config());
}

// Trains a run whose sums are stored as Real (double or float, from the run's config).
template <class Real>
static void train(const RunDir& run, const TrainConfig& cfg, bool resume) {
    CFR<AbstractGame, Real> cfr = build_cfr<Real>(cfg, resume ? std::optional{run} : std::nullopt);
    std::cout << (resume ? "Resuming " : "Starting ") << run.root
              << " at iter " << cfr.infosets.cur_iter << "\n";

    // Mix in the iteration count so a resumed run doesn't replay the same deals.
    TrainParams params = cfg.train;
    params.seed ^= static_cast<uint32_t>(cfr.infosets.cur_iter);

    steady::time_point start = steady::now();
    cfr.train(params);
    std::cout << "Trained " << params.iters << " iters in "
              << std::chrono::duration<double>(steady::now() - start).count() << " seconds\n";

    save_checkpoint(run, cfr.game, cfr.infosets);
    write_preflop_csv(run.preflop_csv(), Policy{cfr.game, cfr.infosets.strategy_sum});
    std::cout << "Wrote checkpoint to " << run.root << "\n";
}

int main(int argc, char** argv) {
    try {
        if (argc != 2 && argc != 3) throw std::runtime_error(USAGE);
        RunDir run{argv[1]};
        bool resume = (argc == 2);

        if (!resume) init_run_dir(run, argv[2]);
        TrainConfig cfg = load_train_config(run.config());

        switch (cfg.precision) {
            case Precision::Fp64: train<double>(run, cfg, resume); break;
            case Precision::Fp32: train<float>(run, cfg, resume); break;
        }
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
