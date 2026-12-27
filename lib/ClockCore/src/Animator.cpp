#include "Animator.h"

#include <string.h>

namespace iv18 {

void Animator::show(const uint8_t line[kLineLength], Effect effect, uint32_t now) {
    if (effect == Effect::Slide) {
        if (memcmp(_to, line, kLineLength) == 0) return;
        // Start from whatever is visible, even if that is mid-slide.
        uint8_t visible[kLineLength];
        render(now, visible);
        memcpy(_from, visible, kLineLength);
        _startedAt = now;
        _sliding = true;
    }
    // A cut during a slide is a content update (the clock ticking as it comes
    // into view): it rides along instead of interrupting the slide.
    memcpy(_to, line, kLineLength);
}

void Animator::render(uint32_t now, uint8_t out[kLineLength]) {
    if (_sliding) {
        const uint32_t step = (now - _startedAt) / kSlideStepMs + 1;
        if (step < kSlideSteps) {
            // Window `step` cells into: old line, blank column, new line.
            for (size_t i = 0; i < kLineLength; ++i) {
                const size_t column = i + step;
                out[i] = column < kLineLength    ? _from[column]
                         : column == kLineLength ? 0
                                                 : _to[column - kLineLength - 1];
            }
            return;
        }
        _sliding = false;
    }
    memcpy(out, _to, kLineLength);
}

}  // namespace iv18
