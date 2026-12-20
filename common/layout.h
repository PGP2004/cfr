#pragma once
// The fixed file layout inside each output directory. This is the only place
// that knows file names; everything else just passes a directory around.

#include <filesystem>

// Written by build/abstraction, read by the solver (only the *_assignments files).
struct AbstractionDir {
    std::filesystem::path root;

    std::filesystem::path config() const               { return root / "config.toml"; }

    std::filesystem::path river_strengths() const      { return root / "river_strengths"; }
    std::filesystem::path river_centers() const        { return root / "river_centers"; }
    std::filesystem::path river_assignments() const    { return root / "river_assignments"; }

    std::filesystem::path turn_cdfs() const            { return root / "turn_cdfs"; }
    std::filesystem::path turn_cdf_centers() const     { return root / "turn_cdf_centers"; }
    std::filesystem::path turn_assignments() const     { return root / "turn_assignments"; }
    std::filesystem::path turn_distance_matrix() const { return root / "turn_distance_matrix"; }

    std::filesystem::path flop_multisets() const       { return root / "flop_multisets"; }
    std::filesystem::path flop_ctrs_wts() const        { return root / "flop_ctrs_wts"; }
    std::filesystem::path flop_ctrs_verts() const      { return root / "flop_ctrs_verts"; }
    std::filesystem::path flop_assignments() const     { return root / "flop_assignments"; }
    std::filesystem::path flop_ev_sdev() const         { return root / "flop_ev_sdev"; }
};

// One training run: its config, its checkpoint, and its reports.
struct RunDir {
    std::filesystem::path root;

    std::filesystem::path config() const      { return root / "config.toml"; }

    std::filesystem::path regret() const      { return root / "regret.bin"; }
    std::filesystem::path strategy() const    { return root / "strat.bin"; }
    std::filesystem::path offsets() const     { return root / "offsets.bin"; }
    std::filesystem::path iters() const       { return root / "iters.bin"; }

    std::filesystem::path preflop_csv() const { return root / "preflop.csv"; }
};
