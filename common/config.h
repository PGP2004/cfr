#pragma once
// Plain settings structs + the functions that fill them from a .toml file.
// config.cpp is the only file in the project that knows about toml.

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

// Element type of CFR's big arrays (regret and strategy sums): the speed/precision knob.
enum class Precision { Fp64, Fp32 };

struct TrainConfig {
    std::filesystem::path abstraction; // directory written by build/abstraction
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
