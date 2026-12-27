#pragma once

// What the clock does for Home Assistant: commands to settings and the marquee, the five retained
// control states and the state document. Pure; src/main.cpp and the host scenario drive it.

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <def.h>

#include <Marquee.h>
#include <hakit/discovery_macros.h>
#include <hakit/inbox.h>
#include <hakit/json_state.h>
#include <hakit/mqtt_link.h>
#include <hakit/parse.h>
#include <hakit/state_filter.h>

#include "MessageRequest.h"
#include "SettingsStore.h"

namespace iv18 {

// 256: the longest text of a message, 128 characters, with the JSON around it.
using ClockInbox = hakit::Inbox<4, 96, 256>;

constexpr uint32_t kConnectTimeoutMs = 5000;  // TCP and CONNACK together

// What the link needs to know about this device. password and discovery must outlive the link.
inline hakit::LinkConfig makeLinkConfig(const char* password, const hakit::DiscoverySource* discovery,
                                        uint32_t (*random)(uint32_t)) {
    static const char* const kSubscriptions[] = {HA_SUB_COMMANDS};
    // No command is ever retained: whatever is left on the broker is dropped (rule 5.2).
    static const char* const kClear[] = {HA_TOPIC_SET(brightness),       HA_TOPIC_SET(animations),
                                         HA_TOPIC_SET(message),          HA_TOPIC_SET(scroll_interval),
                                         HA_TOPIC_SET(message_duration)};
    hakit::LinkConfig config;
    config.connect.clientId = HAKIT_SLUG;
    config.connect.user = HAKIT_SLUG;  // rule 10.8
    config.connect.password = password;
    config.connect.willTopic = HA_TOPIC_AVAILABILITY;
    config.connect.willPayload = HA_PAYLOAD_OFFLINE;
    config.subscriptions = kSubscriptions;
    config.subscriptionCount = 1;
    config.clearOnConnect = kClear;
    config.clearCount = sizeof kClear / sizeof kClear[0];
    config.discovery = discovery;
    config.random = random;
    config.connectTimeoutMs = kConnectTimeoutMs;
    return config;
}

struct Diagnostics {
    long rssi;
    uint32_t uptimeS;
    const char* restartReason;
};

template <class Link>
class ClockApp {
public:
    ClockApp(Link& link, SettingsStore& settings, Marquee& marquee)
        : _link(link), _settings(settings), _marquee(marquee), _filter(kMinChange) {}

    void loop(uint32_t now, bool networkUp, const Diagnostics& diagnostics) {
        switch (_link.poll(now, networkUp, true)) {
            case hakit::LinkEvent::Connected:
                _pending = kAllControls;
                _statesLive = false;
                break;
            case hakit::LinkEvent::Disconnected:
                _statesLive = false;
                break;
            case hakit::LinkEvent::Command:
                handle(_link.command().topic, _link.command().payload, _link.command().length, now);
                break;
            case hakit::LinkEvent::StatesDue:
                _statesLive = true;
                _filter.invalidate();
                break;
            case hakit::LinkEvent::None:
                break;
        }
        // Our message ended, or the clock put something else on the tube (greeting, address).
        if (_shown[0] != '\0' && (!_marquee.active() || _marquee.serial() != _shownSerial)) {
            _shown[0] = '\0';
            _pending |= kMessage;
        }
        noticeChanges();
        if (!_link.connected()) return;
        publishControls();
        publishStateDocument(now, diagnostics);
    }

    // Uses the stored interval, and the stored duration unless the message has its own.
    bool showMessage(const char* text, uint32_t now) {
        return showMessage(text, now, Marquee::Options(), 0);
    }
    // Of the options only the blinking is used.
    bool showMessage(const char* text, uint32_t now, Marquee::Options options, uint32_t durationS) {
        const ClockSettings& s = _settings.get();
        options.stepMs = s.scrollIntervalMs;
        options.durationMs = (durationS != 0 ? durationS : s.messageDurationS) * 1000UL;
        if (!_marquee.start(text, now, options)) return false;
        strncpy(_shown, text, sizeof _shown - 1);  // start() bounds the length
        _shownSerial = _marquee.serial();
        _pending |= kMessage;
        return true;
    }

    void clearMessage() {
        _marquee.stop();
        _shown[0] = '\0';
        _pending |= kMessage;
    }

    // Before an update: keep the settings, say goodbye.
    void prepareForRestart() {
        _settings.flush();
        _link.goOffline();
    }

private:
    enum : uint8_t {
        kBrightness = 1,
        kAnimations = 2,
        kMessage = 4,
        kScrollInterval = 8,
        kMessageDuration = 16,
        kAllControls = 31
    };
    static constexpr float kMinChange[2] = {hakit::StateFilter<2>::kHeartbeatOnly,
                                           hakit::StateFilter<2>::kHeartbeatOnly};

    static const char* onOff(uint8_t on) { return on ? "ON" : "OFF"; }

    void handle(const char* topic, const char* payload, size_t length, uint32_t now) {
        const uint8_t* bytes = reinterpret_cast<const uint8_t*>(payload);
        long number = 0;
        bool on = false;
        // Every command is answered with the state of its control, accepted or not.
        if (strcmp(topic, HA_TOPIC_SET(brightness)) == 0) {
            if (hakit::parseIntInRange(bytes, length, kMinBrightness, kMaxBrightness, number)) {
                _settings.setBrightness(number);
            }
            _pending |= kBrightness;
        } else if (strcmp(topic, HA_TOPIC_SET(animations)) == 0) {
            if (hakit::parseOnOff(bytes, length, on)) _settings.setAnimations(on);
            _pending |= kAnimations;
        } else if (strcmp(topic, HA_TOPIC_SET(message)) == 0) {
            handleMessage(payload, length, now);
            _pending |= kMessage;
        } else if (strcmp(topic, HA_TOPIC_SET(scroll_interval)) == 0) {
            if (hakit::parseIntInRange(bytes, length, kMinScrollIntervalMs, kMaxScrollIntervalMs, number)) {
                _settings.setScrollIntervalMs(number);
            }
            _pending |= kScrollInterval;
        } else if (strcmp(topic, HA_TOPIC_SET(message_duration)) == 0) {
            if (hakit::parseIntInRange(bytes, length, kMinMessageDurationS, kMaxMessageDurationS, number)) {
                _settings.setMessageDurationS(number);
            }
            _pending |= kMessageDuration;
        }
    }

    // Plain text, or JSON with options (MessageRequest.h). JSON that is not valid is text as well.
    void handleMessage(const char* payload, size_t length, uint32_t now) {
        if (length == 0) {
            clearMessage();
            return;
        }
        if (strlen(payload) != length) return;
        if (looksLikeMessageRequest(payload, length)) {
            MessageRequest request;
            if (parseMessageRequest(payload, length, request)) {
                if (request.text[0] == '\0') {
                    clearMessage();
                } else {
                    Marquee::Options options;
                    options.blinks = request.blinks;
                    options.blinkMs = request.blinkMs;
                    showMessage(request.text, now, options, request.durationS);
                }
                return;
            }
        }
        showMessage(payload, now);
    }

    // Settings changed from anywhere are published.
    void noticeChanges() {
        const ClockSettings& s = _settings.get();
        if (s.brightness != _published.brightness) _pending |= kBrightness;
        if (s.animations != _published.animations) _pending |= kAnimations;
        if (s.scrollIntervalMs != _published.scrollIntervalMs) _pending |= kScrollInterval;
        if (s.messageDurationS != _published.messageDurationS) _pending |= kMessageDuration;
    }

    bool publishNumber(const char* topic, unsigned value) {
        char text[8];
        snprintf(text, sizeof text, "%u", value);
        return _link.publish(topic, text, true);
    }

    // A state that was not accepted stays pending and is sent on a later pass.
    void publishControls() {
        const ClockSettings& s = _settings.get();
        if ((_pending & kBrightness) && publishNumber(HA_TOPIC_CONTROL_STATE(brightness), s.brightness)) {
            _published.brightness = s.brightness;
            _pending &= ~kBrightness;
        }
        if ((_pending & kAnimations) &&
            _link.publish(HA_TOPIC_CONTROL_STATE(animations), onOff(s.animations), true)) {
            _published.animations = s.animations;
            _pending &= ~kAnimations;
        }
        if ((_pending & kMessage) && _link.publish(HA_TOPIC_CONTROL_STATE(message), _shown, true)) {
            _pending &= ~kMessage;
        }
        if ((_pending & kScrollInterval) &&
            publishNumber(HA_TOPIC_CONTROL_STATE(scroll_interval), s.scrollIntervalMs)) {
            _published.scrollIntervalMs = s.scrollIntervalMs;
            _pending &= ~kScrollInterval;
        }
        if ((_pending & kMessageDuration) &&
            publishNumber(HA_TOPIC_CONTROL_STATE(message_duration), s.messageDurationS)) {
            _published.messageDurationS = s.messageDurationS;
            _pending &= ~kMessageDuration;
        }
    }

    // Only after StatesDue: before that Home Assistant may not listen yet (rule 6.10).
    void publishStateDocument(uint32_t now, const Diagnostics& d) {
        if (!_statesLive) return;
        const float values[2] = {static_cast<float>(d.rssi), static_cast<float>(d.uptimeS)};
        if (!_filter.isDue(values, now)) return;
        char buffer[96];
        hakit::JsonState state(buffer, sizeof buffer);
        state.integer("rssi", d.rssi).str("restart_reason", d.restartReason).uinteger("uptime", d.uptimeS);
        if (state.finish() && _link.publishState(state)) _filter.markPublished(values, now);
    }

    Link& _link;
    SettingsStore& _settings;
    Marquee& _marquee;
    hakit::StateFilter<2> _filter;
    ClockSettings _published = {};
    char _shown[Marquee::kMaxLength + 1] = {};
    uint32_t _shownSerial = 0;
    uint8_t _pending = 0;
    bool _statesLive = false;
};

template <class Link>
constexpr float ClockApp<Link>::kMinChange[2];

}  // namespace iv18
