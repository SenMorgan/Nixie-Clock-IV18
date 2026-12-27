#pragma once

// The longest pause between two passes of loop(), for the hardware proof that nothing blocks.

#include <stdint.h>

namespace iv18 {

class LoopWatch {
public:
    void tick(uint32_t now) {
        if (_started && now - _last > _max) _max = now - _last;
        _last = now;
        _started = true;
    }

    // The longest gap since the last call.
    uint32_t takeMaxGapMs() {
        const uint32_t max = _max;
        _max = 0;
        return max;
    }

private:
    uint32_t _last = 0;
    uint32_t _max = 0;
    bool _started = false;
};

}  // namespace iv18
