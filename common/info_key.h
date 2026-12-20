#pragma once
#include <cstddef>

// Where one infoset's per-action values live in a flat array: [offset, offset + num_actions).
// Shared by every game CFR can solve, so it knows nothing about poker.
struct InfoKey {
    size_t offset;
    size_t num_actions;
};
