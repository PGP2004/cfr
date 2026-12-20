#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include "layout.h"
#include "matrix_io.h"

using Bucket = uint16_t;

// Which bucket each hand falls into, per street. Indexed by index_hand(street, cards).
// Preflop isn't clustered: each of the 169 starting hands is its own bucket.
struct CardBuckets {
    std::array<std::vector<Bucket>, 4> bucket_of; // [street][hand_index] -> bucket
    std::array<size_t, 4> num_buckets;         // [street]

    explicit CardBuckets(const AbstractionDir& dir) {
        bucket_of[0].resize(169);
        for (size_t i = 0; i < 169; ++i) bucket_of[0][i] = static_cast<Bucket>(i);
        bucket_of[1] = load_matrix<Bucket>(dir.flop_assignments());
        bucket_of[2] = load_matrix<Bucket>(dir.turn_assignments());
        bucket_of[3] = load_matrix<Bucket>(dir.river_assignments());

        for (int st = 0; st < 4; ++st) {
            if (bucket_of[st].empty()) throw std::runtime_error("empty bucket assignments in " + dir.root.string());
            num_buckets[st] = size_t{std::ranges::max(bucket_of[st])} + 1;
        }
    }

    size_t bucket(int street, size_t hand_index) const {
        return bucket_of.at(street)[hand_index];
    }
};
