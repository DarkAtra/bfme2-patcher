#pragma once

#include <cstdint>

// A lobby seat's Random pool: the seat's PlayerTemplate (GameSlot + 0x18) is RANDOM_POOL_TAG | mask, bit n of the 24-bit mask
// naming PlayerTemplate index n (pySAGE's faction-variants "Random pools" encoding). Every copy of a GameSlot carries it, and
// GameLogic::startNewGame's Random pass takes any negative template for Random.
namespace random_faction_pool {

    constexpr uint32_t TAG = 0x80000000;
    constexpr uint32_t TAG_BITS = 0xFF000000;
    constexpr uint32_t MASK_BITS = 0x00FFFFFF;
    constexpr int MASK_INDICES = 24;

    inline uint32_t maskOf(const int32_t playerTemplate) {
        const auto value = static_cast<uint32_t>(playerTemplate);
        return (value & TAG_BITS) == TAG ? value & MASK_BITS : 0;
    }

    inline int32_t templateOf(const uint32_t mask) {
        return mask == 0 ? -1 : static_cast<int32_t>(TAG | (mask & MASK_BITS));
    }
}

bool applyRandomFactionPool();
