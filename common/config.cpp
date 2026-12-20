#include "config.h"

#include <stdexcept>
#include <string>
#include <string_view>
#include <toml.hpp>

namespace {

// Reads a required value at a dotted path like "train.iters"; errors name the key.
template <class T>
T require(const toml::table& t, std::string_view key) {
    std::optional<T> v = t.at_path(key).value<T>();
    if (!v) throw std::runtime_error("config: missing or invalid '" + std::string(key) + "'");
    return *v;
}

std::vector<float> require_floats(const toml::table& t, std::string_view key) {
    const toml::array* arr = t.at_path(key).as_array();
    if (!arr) throw std::runtime_error("config: missing or invalid '" + std::string(key) + "'");

    std::vector<float> out;
    for (const toml::node& n : *arr) {
        std::optional<float> v = n.value<float>();
        if (!v) throw std::runtime_error("config: non-number in '" + std::string(key) + "'");
        out.push_back(*v);
    }
    return out;
}

toml::table parse(const std::filesystem::path& path) {
    try {
        return toml::parse_file(path.string());
    } catch (const toml::parse_error& e) {
        throw std::runtime_error("config: cannot parse " + path.string() + ": " + std::string(e.description()));
    }
}

Precision parse_precision(const std::string& name) {
    if (name == "fp64") return Precision::Fp64;
    if (name == "fp32") return Precision::Fp32;
    throw std::runtime_error("config: train.precision must be \"fp64\" or \"fp32\", got \"" + name + "\"");
}

} // namespace

TrainConfig load_train_config(const std::filesystem::path& path) {
    toml::table t = parse(path);
    return TrainConfig{
        .abstraction = require<std::string>(t, "abstraction"),
        .game = GameConfig{
            .starting_stack = require<int>(t, "game.starting_stack"),
            .big_blind      = require<int>(t, "game.big_blind"),
            .small_blind    = require<int>(t, "game.small_blind"),
            .bet_sizes = {
                require_floats(t, "bet_sizes.preflop"),
                require_floats(t, "bet_sizes.flop"),
                require_floats(t, "bet_sizes.turn"),
                require_floats(t, "bet_sizes.river"),
            },
        },
        .precision = parse_precision(require<std::string>(t, "train.precision")),
        .train = TrainParams{
            .iters              = require<size_t>(t, "train.iters"),
            .iters_per_discount = require<size_t>(t, "train.iters_per_discount"),
            .num_threads        = require<size_t>(t, "train.num_threads"),
            .omp_chunk_sz       = require<size_t>(t, "train.omp_chunk_sz"),
            .seed               = require<uint32_t>(t, "train.seed"),
        },
    };
}

ClusterConfig load_cluster_config(const std::filesystem::path& path) {
    toml::table t = parse(path);
    return ClusterConfig{
        .river_clusters      = require<size_t>(t, "river.clusters"),
        .river_max_iters     = require<size_t>(t, "river.max_iters"),
        .turn_buckets        = require<size_t>(t, "turn.buckets"),
        .turn_clusters       = require<size_t>(t, "turn.clusters"),
        .turn_max_iters      = require<size_t>(t, "turn.max_iters"),
        .flop_clusters       = require<size_t>(t, "flop.clusters"),
        .flop_max_iters      = require<size_t>(t, "flop.max_iters"),
        .flop_center_support = require<size_t>(t, "flop.center_support"),
        .seed                = require<uint32_t>(t, "seed"),
    };
}
