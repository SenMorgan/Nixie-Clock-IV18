// The MAX6921 keeps its last word through a reset, and BLANK is inactive while the chip boots:
// before a deliberate restart (the end of an update) the tube must hold an all-zero word.

#define WIFI_SSID "***"
#define WIFI_PASSWORD "***"
#define MQTT_HOST "***"
#define MQTT_PORT 1883
#define MQTT_PASSWORD "***"
#define OTA_PASSWORD "***"

#include <unity.h>

#include <Arduino.h>
#include <ArduinoOTA.h>
#include <core_esp8266_waveform.h>

#include <Display.cpp>
#include <Ota.cpp>

namespace {

Display display;

void scan(int digits) {
    for (int i = 0; i < digits && g_timer1Callback; ++i) {
        g_cycles += microsecondsToClockCycles(cfg::digitPeriodUs);
        g_timer1Callback();
    }
}

}  // namespace

void setUp() {}
void tearDown() {}

void test_off_latches_nothing_and_stops_the_scan() {
    display.begin();
    const uint8_t cells[iv18::kDigitCount] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    display.show(cells);
    scan(3);
    TEST_ASSERT_NOT_EQUAL(0, g_tube.latched);

    display.off();
    TEST_ASSERT_EQUAL_HEX32(0, g_tube.latched);
    TEST_ASSERT_NULL(reinterpret_cast<void*>(g_timer1Callback));
    TEST_ASSERT_TRUE(g_tube.pins & (1u << cfg::pinBlank));
}

void test_the_end_of_an_update_reaches_the_callback() {
    int ends = 0;
    Ota ota;
    Ota::Callbacks callbacks;
    callbacks.start = []() {};
    callbacks.progress = []() {};
    callbacks.failed = []() {};
    callbacks.end = [&ends]() { ++ends; };
    ota.loop(true, callbacks);
    TEST_ASSERT_TRUE(static_cast<bool>(ArduinoOTA.end));
    ArduinoOTA.end();
    TEST_ASSERT_EQUAL(1, ends);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_off_latches_nothing_and_stops_the_scan);
    RUN_TEST(test_the_end_of_an_update_reaches_the_callback);
    return UNITY_END();
}
