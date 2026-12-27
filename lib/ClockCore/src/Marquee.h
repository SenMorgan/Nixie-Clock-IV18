#pragma once

#include <stdint.h>

#include "SegmentFont.h"

namespace iv18 {

// A temporary text message for the eight-digit display.
//
// The first eight cells are held for kHoldMs, or for as long as they blink if
// that is longer. The text then scrolls left one cell per step, and the last eight cells stay until
// the duration expires, but at least for kTailMs. All times are millis()
// values, so the arithmetic is wrap-safe.
class Marquee {
public:
    static constexpr size_t kMaxLength = 128;  // characters
    static constexpr uint32_t kHoldMs = 1500;
    static constexpr uint32_t kTailMs = 3000;
    static constexpr uint16_t kMaxBlinks = 100;
    static constexpr uint16_t kDefaultBlinks = 3;  // with the default speed: the whole hold
    static constexpr uint16_t kMinBlinkMs = 100;
    static constexpr uint16_t kMaxBlinkMs = 5000;
    static constexpr uint32_t kMinStepMs = 50;
    static constexpr uint32_t kMaxStepMs = 5000;
    static constexpr uint32_t kMinDurationMs = 1000;
    static constexpr uint32_t kMaxDurationMs = 3600000;

    struct Options {
        uint32_t stepMs = 300;
        uint32_t durationMs = 15000;
        uint16_t blinks = 0;     // how often it goes dark; 0: no blinking
        uint16_t blinkMs = 500;  // one blink: half of it lit, half dark
    };

    // Returns false (leaving any current message untouched) unless `text` is
    // 1..kMaxLength printable ASCII characters and the options are in range.
    // The duration is extended if needed so the whole text is shown and
    // its end then held for kTailMs.
    bool start(const char* text, uint32_t now, const Options& options);

    void stop() { _active = false; }

    // True from start() until render() has seen the message expire.
    bool active() const { return _active; }

    // Counts the messages started, so an owner can tell that its own was replaced.
    uint32_t serial() const { return _serial; }

    // Writes the visible cells to `out` and returns true while a message is
    // active; returns false without touching `out` otherwise.
    bool render(uint32_t now, uint8_t out[kLineLength]);

private:
    uint8_t _cells[kMaxLength] = {};
    size_t _length = 0;  // cells, which can be fewer than characters
    uint32_t _startedAt = 0;
    uint32_t _stepMs = 0;
    uint32_t _durationMs = 0;
    uint32_t _serial = 0;
    uint32_t _holdMs = 0;
    uint32_t _blinkEndMs = 0;
    uint32_t _blinkMs = 0;
    bool _active = false;
};

}  // namespace iv18
