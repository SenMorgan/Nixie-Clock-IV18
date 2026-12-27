#pragma once

#include <stdint.h>

namespace iv18 {

// Decides whether somebody is (still) around: true while motion was seen
// within the last `timeoutMs`. Uses wrap-safe millis() arithmetic.
class PresenceTimer {
public:
    explicit PresenceTimer(uint32_t timeoutMs) : _timeoutMs(timeoutMs) {}

    // Treat `now` as the most recent motion (used at power-up).
    void reset(uint32_t now) {
        _lastMotion = now;
        _present = true;
    }

    bool update(bool motion, uint32_t now) {
        if (motion) {
            reset(now);
        } else if (_present && now - _lastMotion >= _timeoutMs) {
            // Latch, so presence does not reappear when millis() wraps.
            _present = false;
        }
        return _present;
    }

private:
    uint32_t _timeoutMs;
    uint32_t _lastMotion = 0;
    bool _present = true;
};

}  // namespace iv18
