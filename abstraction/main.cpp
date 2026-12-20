// Usage:
//   abstraction <out_dir> <config.toml>   start a new abstraction (the config is copied into out_dir)
//   abstraction <out_dir>                 resume: finished stages are skipped
//
// Paths are relative to the current directory; run from the repo root.

#include <algorithm>
#include <chrono>
#include <exception>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>
#include "stages.h"

namespace fs = std::filesystem;
using steady = std::chrono::steady_clock;

// Defined in river_stages.cpp / turn_stages.cpp / flop_stages.cpp.

void run_river_strengths(const ClusterJob&);
void run_river_clusters(const ClusterJob&);
void run_turn_cdfs(const ClusterJob&);
void run_turn_clusters(const ClusterJob&);
void run_turn_distance_matrix(const ClusterJob&);
void run_flop_multisets(const ClusterJob&);
void run_flop_ev_sdev(const ClusterJob&);
void run_flop_clusters(const ClusterJob&);

// The pipeline, in order. A stage is skipped if all its outputs already exist.
static std::vector<Stage> pipeline(const AbstractionDir& d) {
    return {
        {"River strengths",      {d.river_strengths()},                                   run_river_strengths},
        {"River clusters",       {d.river_centers(), d.river_assignments()},              run_river_clusters},
        {"Turn CDFs",            {d.turn_cdfs()},                                         run_turn_cdfs},
        {"Turn clusters",        {d.turn_cdf_centers(), d.turn_assignments()},            run_turn_clusters},
        {"Turn distance matrix", {d.turn_distance_matrix()},                              run_turn_distance_matrix},
        {"Flop multisets",       {d.flop_multisets()},                                    run_flop_multisets},
        {"Flop EV / std dev",    {d.flop_ev_sdev()},                                      run_flop_ev_sdev},
        {"Flop clusters",        {d.flop_ctrs_wts(), d.flop_ctrs_verts(), d.flop_assignments()}, run_flop_clusters},
    };
}

static constexpr const char* USAGE = "usage: abstraction <out_dir> [config.toml]\n";

static void init_dir(const AbstractionDir& dir, const fs::path& config) {
    load_cluster_config(config); // validate before touching out_dir
    if (fs::exists(dir.config()))
        throw std::runtime_error(dir.root.string() + " already holds an abstraction (leave out the config to resume it)");
    fs::create_directories(dir.root);
    fs::copy_file(config, dir.config());
}

int main(int argc, char** argv) {
    try {
        if (argc != 2 && argc != 3) throw std::runtime_error(USAGE);
        bool fresh = (argc == 3);

        AbstractionDir dir{argv[1]};
        if (fresh) init_dir(dir, argv[2]);
        else if (!fs::exists(dir.config()))
            throw std::runtime_error("no abstraction in " + dir.root.string() + " to resume\n" + USAGE);

        ClusterJob job{load_cluster_config(dir.config()), dir};

        for (const Stage& stage : pipeline(dir)) {
            bool done = std::ranges::all_of(stage.outputs, [](const fs::path& p) { return fs::exists(p); });
            if (done) {
                std::cout << stage.name << ": already done, skipping" << std::endl;
                continue;
            }
            steady::time_point start = steady::now();
            stage.run(job);
            std::cout << stage.name << " took "
                      << std::chrono::duration<double>(steady::now() - start).count() << " seconds" << std::endl;
        }
    }
    catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
    return 0;
}
