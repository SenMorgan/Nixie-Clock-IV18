#pragma once

#include <stdint.h>

#include <Max6921Frame.h>

// IV-18 tube on a MAX6921, multiplexed from a timer interrupt so the digits
// keep scanning while the main loop is busy with WiFi or flash.
//
// There is one tube and one timer, so this class is a thin facade over
// file-local interrupt state: create exactly one instance.
class Display {
public:
    // Configures the pins and starts scanning a blank frame.
    void begin();

    // Shows one line of segment cells (see SegmentFont.h), leftmost first,
    // and lights or clears the indicator dot left of the digits. Cheap to
    // call every loop: nothing happens unless something changed.
    void show(const uint8_t cells[iv18::kDigitCount], bool indicatorDot = false);

    // Stops the scan and latches an empty word. Call before a deliberate restart: the MAX6921
    // keeps its last word while the firmware is not running. begin() would be needed again.
    void off();

    // 0 (dark) .. 100 (full); larger values are clamped.
    void setBrightness(uint8_t percent);

private:
    uint8_t _shown[iv18::kDigitCount] = {};
    bool _shownDot = false;
};
