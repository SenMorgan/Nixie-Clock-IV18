// Two things the eye sees as flicker: light of a digit that differs from frame to frame, and
// segments of one digit glowing in the next one because the tube was lit while they were switched.

#define WIFI_SSID "***"
#define WIFI_PASSWORD "***"
#define MQTT_HOST "***"
#define MQTT_PORT 1883
#define MQTT_PASSWORD "***"
#define OTA_PASSWORD "***"

#include <unity.h>

#include <Arduino.h>
#include <core_esp8266_waveform.h>

#include <Display.cpp>

namespace {

constexpr int kGrids = iv18::kSlotCount;
// What 100 % stands for.
constexpr double kSlot = microsecondsToClockCycles(cfg::digitPeriodUs - cfg::digitGapUs);

Display display;
int slotGrid = -1;          // whose slot it is, and the light it has got so far
uint32_t slotLight = 0;
uint32_t lastChange = 0;
uint32_t slots = 0;         // finished ones, with the extremes of their light
uint32_t darkest, brightest;
uint32_t darkFor = 0;       // how long the tube has been dark
uint32_t shortestGap;       // the shortest dark time before a switch of the digit

int litGrid() {
    const uint32_t grids = g_tube.latched >> iv18::kGridShift;
    for (int i = 0; i < kGrids; ++i) {
        if (grids & (1u << i)) return i;
    }
    return -1;
}

// Called before every change of a pin: the levels have been the same since the last one.
void account() {
    const int grid = litGrid();
    if (grid != slotGrid) {
        if (slotLight < darkest) darkest = slotLight;
        if (slotLight > brightest) brightest = slotLight;
        if (darkFor < shortestGap) shortestGap = darkFor;
        ++slots;
        slotLight = 0;
        slotGrid = grid;
    }
    if (g_tube.pins & (1u << cfg::pinBlank)) {
        darkFor += g_cycles - lastChange;
    } else {
        slotLight += g_cycles - lastChange;
        darkFor = 0;
    }
    lastChange = g_cycles;
}

// The core's timer: it fires early or late by a few microseconds and never sooner than 4 us.
uint32_t seed = 1;
uint32_t jitter(uint32_t cycles) {
    seed = seed * 1103515245u + 12345u;
    return (seed >> 16) % cycles;
}
void fire() {
    uint32_t wait = g_timer1Callback();
    if (wait < microsecondsToClockCycles(4)) wait = microsecondsToClockCycles(4);
    g_cycles += wait - microsecondsToClockCycles(2) + jitter(microsecondsToClockCycles(4));
}

void runSlots(uint32_t count) {
    for (const uint32_t end = slots + count; slots < end;) fire();
}

// Light of the darkest and the brightest single slot over 200 frames, as a share of full light.
void measure(uint8_t percent, double& lowest, double& highest) {
    display.setBrightness(percent);
    runSlots(3 * kGrids);
    darkest = UINT32_MAX;
    brightest = 0;
    shortestGap = UINT32_MAX;
    runSlots(200 * kGrids);
    lowest = darkest / kSlot;
    highest = brightest / kSlot;
}

}  // namespace

void setUp() {
    g_cyclesPerRead = 8;
    g_tube.beforeChange = account;
    lastChange = g_cycles;
    display.begin();
}
void tearDown() { g_tube.beforeChange = nullptr; }

void test_every_digit_gets_the_same_light_in_every_frame() {
    for (int percent : {1, 5, 10, 20, 30, 50, 60, 69, 70, 90, 95, 99, 100}) {
        double lowest, highest;
        measure(percent, lowest, highest);
        char text[80];
        snprintf(text, sizeof text, "%d %%: %.4f .. %.4f", percent, lowest, highest);
        TEST_ASSERT_TRUE_MESSAGE(lowest > percent / 100.0 - 0.01, text);
        TEST_ASSERT_TRUE_MESSAGE(highest < percent / 100.0 + 0.01, text);
        TEST_ASSERT_TRUE_MESSAGE(highest - lowest < 0.006, text);
    }
}

void test_the_tube_is_dark_while_the_digit_is_switched() {
    for (int percent : {1, 30, 50, 70, 94, 95, 97, 100}) {
        double lowest, highest;
        measure(percent, lowest, highest);
        char text[80];
        snprintf(text, sizeof text, "%d %%: %u cycles", percent, static_cast<unsigned>(shortestGap));
        TEST_ASSERT_TRUE_MESSAGE(shortestGap >= microsecondsToClockCycles(15), text);
    }
}

// The callback blocks WiFi's interrupts while it runs.
void test_a_late_interrupt_does_not_keep_the_next_ones_busy() {
    for (int percent : {50, 95, 100}) {
        display.setBrightness(percent);
        runSlots(3 * kGrids);
        for (uint32_t lateUs : {30, 100, 300, 450}) {
            fire();
            g_cycles += microsecondsToClockCycles(lateUs);
            uint32_t longest = 0;
            for (int i = 0; i < 100; ++i) {
                const uint32_t start = g_cycles;
                uint32_t wait = g_timer1Callback();
                if (g_cycles - start > longest) longest = g_cycles - start;
                if (wait < microsecondsToClockCycles(4)) wait = microsecondsToClockCycles(4);
                g_cycles += wait;
            }
            char text[80];
            snprintf(text, sizeof text, "%d %%, %u us late: busy for %u us", percent,
                     static_cast<unsigned>(lateUs), static_cast<unsigned>(longest / 80));
            TEST_ASSERT_TRUE_MESSAGE(longest < microsecondsToClockCycles(90), text);
        }
    }
}

void test_zero_is_dark() {
    double lowest, highest;
    measure(0, lowest, highest);
    TEST_ASSERT_TRUE(highest == 0);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_every_digit_gets_the_same_light_in_every_frame);
    RUN_TEST(test_the_tube_is_dark_while_the_digit_is_switched);
    RUN_TEST(test_a_late_interrupt_does_not_keep_the_next_ones_busy);
    RUN_TEST(test_zero_is_dark);
    return UNITY_END();
}
