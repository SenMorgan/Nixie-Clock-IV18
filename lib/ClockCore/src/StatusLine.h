#pragma once

#include <stdint.h>

#include "SegmentFont.h"

namespace iv18 {

// Status lines ("CONNECT", "SYNC", ...) carry a spinner in the rightmost
// digit, so the clock visibly keeps working while it waits for something.

constexpr uint32_t kSpinnerStepMs = 90;
constexpr uint8_t kSpinnerFrames = 6;

// Two neighbouring segments chasing clockwise around the outline of a digit.
inline uint8_t spinnerCell(uint32_t now) {
    static const uint8_t kOutline[kSpinnerFrames] = {seg::A, seg::B, seg::C,
                                                     seg::D, seg::E, seg::F};
    const uint8_t frame = static_cast<uint8_t>((now / kSpinnerStepMs) % kSpinnerFrames);
    return kOutline[frame] | kOutline[(frame + 1) % kSpinnerFrames];
}

// `text` (up to seven cells) on the left, the spinner on the right.
inline void renderStatusLine(const char* text, uint32_t now, uint8_t out[kLineLength]) {
    encodeLine(text, out);
    out[kLineLength - 1] = spinnerCell(now);
}

}  // namespace iv18
