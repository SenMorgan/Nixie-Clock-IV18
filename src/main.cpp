// IV-18 VFD clock for the Wemos D1 Mini (ESP8266).
//
// Hardware: IV-18 tube on a MAX6921 driver, RCWL-0516 radar motion sensor,
// MOSFET switch for the tube supply. See docs/ for wiring and settings.
//
// Nothing in loop() blocks: every module is polled, and the tube itself is
// scanned from a timer interrupt (Display.cpp).

#include <Arduino.h>
#include <ESP8266WiFi.h>

#include <Animator.h>
#include <ClockApp.h>
#include <EspMqttPort.h>
#include <Faces.h>
#include <LoopWatch.h>
#include <Marquee.h>
#include <SegmentFont.h>
#include <StatusLine.h>
#include <ha_discovery.h>  // included by this translation unit only

#include <hakit/esp/platform.h>

#include "AppConfig.h"
#include "Display.h"
#include "DisplayPower.h"
#include "Esp8266MqttClient.h"
#include "Network.h"
#include "Ota.h"
#include "WallClock.h"

namespace {

using iv18::Animator;
using Port = iv18::EspMqttPort<Esp8266MqttClient>;
using Link = hakit::MqttLink<Port, iv18::ClockInbox>;

HAKIT_CHECK_IDS();
// A panic is reported as "exception". Writes RTC memory only; the display interrupt is not touched.
HAKIT_CRASH_MARK_CALLBACK();

const char* restartReason = "unknown";  // read once in setup()

DisplayPower power;
Display display;
Network network;
WallClock wallClock;
iv18::Marquee marquee;
Animator animator;
Ota ota;

hakit::esp::FlashStorage storage;
iv18::SettingsStore settings(storage,
                             iv18::makeSettings(cfg::defaultBrightness, cfg::defaultAnimations,
                                                300, 15));

Esp8266MqttClient mqttClient;
Port port(mqttClient);
hakit::DiscoverySource discovery;  // filled in setup(), when the serial number can be read
uint32_t randomBelow(uint32_t limit) { return limit ? ESP.random() % limit : 0; }
// The link keeps a reference to its configuration: it must be a named object that outlives it.
const hakit::LinkConfig linkConfig =
    iv18::makeLinkConfig(cfg::mqttPassword, &discovery, randomBelow);
Link mqttLink(port, linkConfig);
iv18::ClockApp<Link> app(mqttLink, settings, marquee);

// What the tube is showing; a change of view gets a slide transition.
enum class View : uint8_t { None, Connecting, Syncing, Time, Date, Message };
View currentView = View::None;

// A status text; with animations on, a spinner in the last digit shows that
// the clock is alive and working on it.
void statusLine(const char* text, uint32_t now, uint8_t line[iv18::kLineLength]) {
    if (settings.get().animations) {
        iv18::renderStatusLine(text, now, line);
    } else {
        iv18::encodeLine(text, line);
    }
}

bool wasConnected = false;
bool addressPending = false;

// Scrolls the IP address across the tube each time WiFi (re)connects, so the
// clock can be found without a serial cable. It waits its turn if another
// message, such as the greeting, is still showing.
void announceAddress(uint32_t now) {
    const bool isConnected = network.connected();
    if (isConnected != wasConnected) {
        wasConnected = isConnected;
        addressPending = isConnected;
    }
    if (!addressPending || marquee.active()) return;
    addressPending = false;

    // The shortest duration: the marquee stretches it to fit the scroll.
    iv18::Marquee::Options options;
    options.durationMs = iv18::Marquee::kMinDurationMs;
    marquee.start(network.address().c_str(), now, options);
}

// The brightness follows the settings, wherever they were changed.
void applySettings() {
    static uint32_t applied = 0;
    static uint32_t saved = 0;
    if (settings.saves() != saved) {
        saved = settings.saves();
        Serial.println("Settings: saved");
    }
    if (settings.revision() == applied) return;
    applied = settings.revision();
    display.setBrightness(settings.get().brightness);
}

// Decides what belongs on the tube right now.
View compose(uint32_t now, uint8_t line[iv18::kLineLength]) {
    if (marquee.render(now, line)) return View::Message;

    struct tm local;
    if (!wallClock.now(local)) {
        // No time yet: say what the clock is waiting for.
        if (!network.connected()) {
            statusLine("CONNECT", now, line);
            return View::Connecting;
        }
        statusLine("SYNC", now, line);
        return View::Syncing;
    }

    char text[iv18::kDateFaceLength + 1];
    const auto dateStyle = static_cast<iv18::DateStyle>(cfg::dateStyle);
    if (dateStyle != iv18::DateStyle::Off && iv18::isDateSlot(local.tm_sec)) {
        iv18::formatDateFace(dateStyle, local.tm_mday, local.tm_mon + 1,
                             local.tm_year + 1900, text);
        iv18::encodeLine(text, line);
        return View::Date;
    }
    iv18::formatTimeFace(local.tm_hour, local.tm_min, local.tm_sec, text);
    iv18::encodeLine(text, line);
    return View::Time;
}

void refreshDisplay(uint32_t now) {
    uint8_t line[iv18::kLineLength];
    const View view = compose(now, line);

    const bool slide =
        settings.get().animations && currentView != View::None && view != currentView;
    const Animator::Effect effect = slide ? Animator::Effect::Slide : Animator::Effect::Cut;
    currentView = view;

    animator.show(line, effect, now);
    animator.render(now, line);
    // The dot left of the digits marks the line as a date.
    display.show(line, view == View::Date);
}

// The only local sign of the broker connection.
void reportMqtt() {
    static bool was = false;
    if (mqttLink.connected() == was) return;
    was = !was;
    Serial.println(was ? F("MQTT: connected") : F("MQTT: disconnected"));
}

void otaLoop() {
    static const Ota::Callbacks callbacks = {
        // Save, say goodbye, and give the client a moment to get both messages out.
        []() {
            app.prepareForRestart();
            const uint32_t started = millis();
            while (port.state() != hakit::PortState::Disconnected && millis() - started < 300) {
                port.loop();
                delay(10);
            }
        },
        []() {
            uint8_t line[iv18::kLineLength];
            statusLine("UPDATE", millis(), line);
            display.show(line);
        },
        // The only deliberate restart follows: the boot loader copies the image for seconds.
        []() { display.off(); },
        []() { mqttLink.resume(); }};
    ota.loop(network.connected(), callbacks);
}

#if LOOP_WATCH
void reportLoopTime(uint32_t now) {
    static iv18::LoopWatch watch;
    static uint32_t reportedAt = 0;
    watch.tick(now);
    if (now - reportedAt < 10000) return;
    reportedAt = now;
    Serial.printf("loop max %u ms, heap %u\n", watch.takeMaxGapMs(), ESP.getFreeHeap());
}
#endif

}  // namespace

void setup() {
    power.begin();
    restartReason = hakit::esp::restartReason();  // also removes the crash mark

    Serial.begin(115200);
    Serial.printf("\n\nIV-18 clock %s\n", cfg::firmwareVersion);

    display.begin();
    if (!storage.begin()) Serial.println("Settings: flash region unusable, changes are not kept");
    settings.begin();
    display.setBrightness(settings.get().brightness);

    const uint32_t now = millis();
    power.wake(now);
    wallClock.begin(cfg::timezone);
    network.begin();

    char serial[13];
    hakit::esp::serialNumber(serial);
    discovery = hakit::makeDiscoverySource(HA_TOPIC_DISCOVERY, kDiscoveryPayload,
                                           sizeof(kDiscoveryPayload) - 1, serial);
    port.begin(cfg::mqttHost, cfg::mqttPort);
    port.setSink(
        [](void*, const char* topic, const uint8_t* payload, size_t length, size_t index,
           size_t total) { mqttLink.onMessageChunk(topic, payload, length, index, total); },
        nullptr);

    // Short enough to fit the tube without scrolling; the marquee keeps it
    // up for its minimum time.
    iv18::Marquee::Options greeting;
    greeting.durationMs = iv18::Marquee::kMinDurationMs;
    marquee.start("  IV-18", now, greeting);
}

void loop() {
    const uint32_t now = millis();
#if LOOP_WATCH
    reportLoopTime(now);
#endif
    network.loop(now, !settings.dirty());
    announceAddress(now);
    power.loop(now);
    settings.loop(now);
    app.loop(now, network.connected(),
             {WiFi.RSSI(), hakit::esp::uptimeSeconds(), restartReason});
    reportMqtt();
    otaLoop();
    applySettings();
    refreshDisplay(millis());
}
