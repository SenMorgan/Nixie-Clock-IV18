#pragma once

#include <stdint.h>

#include "SegmentFont.h"

namespace iv18 {

// Turns "this is what should be on the tube now" into what is actually shown,
// inserting a short transition when asked to:
//
//   Cut    the new line appears at once.
//   Slide  the old line leaves to the left while the new one follows it in
//          from the right. Meant for switching between views.
//
// All times are millis() values; the arithmetic is wrap-safe.
class Animator {
public:
    enum class Effect : uint8_t { Cut, Slide };

    static constexpr uint32_t kSlideStepMs = 30;
    static constexpr uint32_t kSlideSteps = kLineLength + 1;  // one blank column between lines

    // Sets the line to show. Calling this again with the same line is free
    // and does not restart a running transition.
    void show(const uint8_t line[kLineLength], Effect effect, uint32_t now);

    // Writes the cells to display at `now`.
    void render(uint32_t now, uint8_t out[kLineLength]);

    bool animating() const { return _sliding; }

private:
    uint8_t _from[kLineLength] = {};
    uint8_t _to[kLineLength] = {};
    uint32_t _startedAt = 0;
    bool _sliding = false;
};

}  // namespace iv18
