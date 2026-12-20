#pragma once
// Settings structs and their loaders. config.cpp is the only file that uses toml++.

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>

struct GameConfig {
    int starting_stack;
    int big_blind;
    int small_blind;
    std::vector<std::vector<float>> bet_sizes; // per street, as pot fractions (0.33 = 1/3 pot)
};

// How long and how CFR trains (passed straight to CFR::train).
struct TrainParams {
    size_t iters;              // per run of build/train
    size_t iters_per_discount;
    size_t num_threads;
    size_t omp_chunk_sz;
    uint32_t seed;
};

// Storage type of CFR's regret and strategy sums.
enum class Precision { Fp64, Fp32 };

struct TrainConfig {
    std::filesystem::path abstraction; // directory written by build/clustering
    GameConfig game;
    Precision precision;
    TrainParams train;
};

struct ClusterConfig {
    size_t river_clusters;
    size_t river_max_iters;

    size_t turn_buckets;
    size_t turn_clusters;
    size_t turn_max_iters;

    size_t flop_clusters;
    size_t flop_max_iters;
    size_t flop_center_support;

    uint32_t seed;
};

TrainConfig load_train_config(const std::filesystem::path& path);
ClusterConfig load_cluster_config(const std::filesystem::path& path);
