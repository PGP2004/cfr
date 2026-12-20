#pragma once
#include <array>
#include <cstdint>
#include <stdexcept>
#include <string>

extern "C" {
#define _Bool bool
#include "hand_index.h"
#undef _Bool
}

struct Indexer {
    hand_indexer_t h;
    uint32_t rounds;
    Indexer(uint32_t rounds, const uint8_t* cpr) : rounds(rounds) { hand_indexer_init(rounds, cpr, &h); }
    ~Indexer() { hand_indexer_free(&h); }
    Indexer(const Indexer&) = delete;
    Indexer& operator=(const Indexer&) = delete;
};

// The one hand-indexing convention used everywhere (clustering, training, bot).
// Hole cards and board are separate rounds, so a street's index is:
//   0 preflop {2}   1 flop {2,3}   2 turn {2,4}   3 river {2,5}
// `cards` is hole cards followed by the board, as in Deal::cards.
inline const Indexer& street_indexer(int street) {
    static constexpr uint8_t preflop[] = {2};
    static constexpr uint8_t flop[] = {2, 3};
    static constexpr uint8_t turn[] = {2, 4};
    static constexpr uint8_t river[] = {2, 5};
    static const std::array<Indexer, 4> indexers{{
        {1, preflop}, {2, flop}, {2, turn}, {2, river},
    }};

    if (street < 0 || street > 3) throw std::out_of_range("no street " + std::to_string(street));
    return indexers[street];
}

inline hand_index_t index_hand(int street, const uint8_t* cards) {
    return hand_index_last(&street_indexer(street).h, cards);
}

inline hand_index_t num_hands(int street) {
    const Indexer& idx = street_indexer(street);
    return hand_indexer_size(&idx.h, idx.rounds - 1);
}

inline void unindex_hand(int street, hand_index_t index, uint8_t* cards) {
    const Indexer& idx = street_indexer(street);
    hand_unindex(&idx.h, idx.rounds - 1, index, cards);
}
