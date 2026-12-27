#pragma once

// The little of the ESP8266 Arduino core that the host tests of the real MQTT client and of the
// firmware glue need. The clock is the test's: g_millis. The pins drive a model of the MAX6921.

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>

inline uint32_t g_millis = 0;
inline uint32_t millis() { return g_millis; }

struct EspStub {
    size_t getMaxFreeBlockSize() { return 30000; }
    uint32_t getChipId() { return 1; }
};
inline EspStub ESP;

// ---- Pins, with a MAX6921 on data, clock and latch (the pin numbers of AppConfig.h) ----------

struct StubMax6921 {
    uint32_t pins = 0;      // output levels, one bit per GPIO
    uint32_t shift = 0;     // 20-bit shift register
    uint32_t latched = 0;   // what drives the tube; a reset of the ESP8266 does not clear it
    void (*beforeChange)() = nullptr;  // a test that measures light looks at the old levels here

    void set(uint32_t mask) {
        if (beforeChange) beforeChange();
        const uint32_t rising = mask & ~pins;
        pins |= mask;
        if (rising & (1u << 13)) shift = ((shift << 1) | ((pins >> 14) & 1)) & 0xFFFFF;
        if (rising & (1u << 12)) latched = shift;
    }
    void clear(uint32_t mask) {
        if (beforeChange) beforeChange();
        pins &= ~mask;
    }
};
inline StubMax6921 g_tube;

struct StubGpioSet {
    void operator=(uint32_t mask) { g_tube.set(mask); }
};
struct StubGpioClear {
    void operator=(uint32_t mask) { g_tube.clear(mask); }
};
inline StubGpioSet GPOS;
inline StubGpioClear GPOC;

constexpr uint8_t LOW = 0, HIGH = 1, INPUT = 0, OUTPUT = 1;
#define IRAM_ATTR
inline void pinMode(uint8_t, uint8_t) {}
inline void digitalWrite(uint8_t pin, uint8_t level) {
    if (level) g_tube.set(1u << pin);
    else g_tube.clear(1u << pin);
}

inline uint32_t g_cycles = 0;
inline uint32_t g_cyclesPerRead = 80;
inline uint32_t esp_get_cycle_count() { return g_cycles += g_cyclesPerRead; }
inline constexpr uint32_t microsecondsToClockCycles(uint32_t us) { return us * 80; }

struct StubSerial {
    void println(const char*) {}
};
inline StubSerial Serial;
