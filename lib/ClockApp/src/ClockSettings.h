#pragma once

// The settings the clock keeps itself. The layout is the stored format: change it only together
// with kSettingsVersion.

#include <stdint.h>
#include <string.h>

namespace iv18 {

struct ClockSettings {
    uint8_t  brightness;        // 0..100 percent
    uint8_t  animations;        // 0 or 1
    uint8_t  legacyBlink;       // once a setting for all messages; ignored when loaded, written as 0
    uint8_t  reserved;          // always 0
    uint16_t scrollIntervalMs;  // 50..5000
    uint16_t messageDurationS;  // 1..3600
    // Kept only so that the stored layout stays valid. The time zone was once changeable at run
    // time and stored here; it is a build setting (TIMEZONE) now. Blobs written by older
    // firmware carry one: it is ignored when loaded and written as zeros.
    char     legacyTimezone[48];
};
static_assert(sizeof(ClockSettings) == 56, "the layout is part of the stored format");

constexpr uint32_t kSettingsMagic = 0x49563138;  // "IV18"
constexpr uint16_t kSettingsVersion = 1;

constexpr long kMinBrightness = 0;
constexpr long kMaxBrightness = 100;
constexpr long kMinScrollIntervalMs = 50;
constexpr long kMaxScrollIntervalMs = 5000;
constexpr long kMinMessageDurationS = 1;
constexpr long kMaxMessageDurationS = 3600;

inline ClockSettings makeSettings(uint8_t brightness, bool animations,
                                  uint16_t scrollIntervalMs, uint16_t messageDurationS) {
    ClockSettings s;
    memset(&s, 0, sizeof s);
    s.brightness = brightness;
    s.animations = animations ? 1 : 0;
    s.scrollIntervalMs = scrollIntervalMs;
    s.messageDurationS = messageDurationS;
    return s;
}

}  // namespace iv18
