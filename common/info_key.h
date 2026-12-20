#pragma once
#include <cstddef>

// Where one infoset's per-action values live in a flat array: [offset, offset + num_actions).
struct InfoKey {
    size_t offset;
    size_t num_actions;
};
