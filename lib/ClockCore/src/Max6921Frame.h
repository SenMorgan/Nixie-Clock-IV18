#pragma once

#include <stdint.h>

#include "SegmentFont.h"

namespace iv18 {

// The MAX6921 is a 20-bit shift register. Bits 0-7 drive the segment anodes
// (see SegmentFont.h), bits 11-19 drive the nine grids of the IV-18.
constexpr uint8_t kDigitCount = kLineLength;
constexpr uint8_t kShiftBits = 20;
constexpr uint8_t kGridShift = 11;

// Grid select bit for each digit, left to right as seen from the front.
constexpr uint16_t kGridBits[kDigitCount] = {16, 8, 4, 32, 2, 64, 1, 128};

// Ninth grid: the small indicator left of the digits. Its dot is wired like
// a decimal point.
constexpr uint16_t kIndicatorGridBit = 256;

// Slots in one multiplexing cycle: the digits, then the indicator.
constexpr uint8_t kSlotCount = kDigitCount + 1;

// Word to shift out (MSB first) to light `segments` on the digit at `position`.
inline uint32_t frameWord(uint8_t position, uint8_t segments) {
    return (static_cast<uint32_t>(kGridBits[position]) << kGridShift) | segments;
}

// Word for the indicator slot, with its dot lit or dark.
inline uint32_t indicatorWord(bool dot) {
    return (static_cast<uint32_t>(kIndicatorGridBit) << kGridShift) | (dot ? seg::DP : 0);
}

}  // namespace iv18
