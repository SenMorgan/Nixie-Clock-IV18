#pragma once

// Validation, deferred saving and the flash write budget (rule 9.5).
//
// A change is written kSettleMs after the last change, so a slider drag costs one write. Writes
// are limited by a bucket of kBudgetTokens, refilled by one per hour: 8 + 24 writes a day at
// most. Nothing is ever written at boot.

#include <stdint.h>
#include <string.h>

#include <hakit/persist.h>

#include "ClockSettings.h"

namespace iv18 {

class SettingsStore {
public:
    static constexpr uint32_t kSettleMs = 3000;
    static constexpr uint8_t kBudgetTokens = 8;
    static constexpr uint32_t kTokenRefillMs = 3600000;

    SettingsStore(hakit::Storage& storage, const ClockSettings& defaults)
        : _storage(storage), _defaults(defaults), _current(defaults), _saved(defaults) {}

    // Loads; never writes. A field out of range falls back to its default.
    hakit::LoadResult begin() {
        ClockSettings loaded;
        const hakit::LoadResult result =
            hakit::loadBlob(_storage, kSettingsMagic, kSettingsVersion, loaded);
        _current = result == hakit::LoadResult::Ok ? sanitized(loaded) : _defaults;
        _saved = _current;
        return result;
    }

    // The deferred save. Call on every pass of the main loop.
    void loop(uint32_t now) {
        while (_tokens < kBudgetTokens && now - _refillFrom >= kTokenRefillMs) {
            ++_tokens;
            _refillFrom += kTokenRefillMs;
        }
        if (_seenRevision != _revision) {
            _seenRevision = _revision;
            _changedAt = now;
        }
        if (!dirty() || now - _changedAt < kSettleMs || _tokens == 0) return;
        if (_tokens == kBudgetTokens) _refillFrom = now;
        --_tokens;
        if (!write()) _changedAt = now;  // try again after another settle time
    }

    // Saves now, ignoring settle time and budget (before an OTA update). False: not saved.
    bool flush() { return !dirty() || write(); }

    const ClockSettings& get() const { return _current; }
    uint32_t revision() const { return _revision; }  // +1 for every accepted change of value
    bool dirty() const { return memcmp(&_current, &_saved, sizeof _current) != 0; }
    uint32_t saves() const { return _saves; }

    // The setters return false and change nothing when the value is invalid (rule 4.8).
    bool setBrightness(long percent) {
        if (percent < kMinBrightness || percent > kMaxBrightness) return false;
        assign(_current.brightness, static_cast<uint8_t>(percent));
        return true;
    }
    bool setScrollIntervalMs(long ms) {
        if (ms < kMinScrollIntervalMs || ms > kMaxScrollIntervalMs) return false;
        assign(_current.scrollIntervalMs, static_cast<uint16_t>(ms));
        return true;
    }
    bool setMessageDurationS(long seconds) {
        if (seconds < kMinMessageDurationS || seconds > kMaxMessageDurationS) return false;
        assign(_current.messageDurationS, static_cast<uint16_t>(seconds));
        return true;
    }
    void setAnimations(bool on) { assign(_current.animations, static_cast<uint8_t>(on)); }

private:
    template <class T>
    void assign(T& field, T value) {
        if (field == value) return;
        field = value;
        ++_revision;
    }

    bool write() {
        if (!hakit::saveBlob(_storage, kSettingsMagic, kSettingsVersion, _current)) return false;
        _saved = _current;
        ++_saves;
        return true;
    }

    ClockSettings sanitized(const ClockSettings& in) const {
        ClockSettings out = _defaults;
        if (in.brightness <= kMaxBrightness) out.brightness = in.brightness;
        if (in.animations <= 1) out.animations = in.animations;
        if (in.scrollIntervalMs >= kMinScrollIntervalMs && in.scrollIntervalMs <= kMaxScrollIntervalMs) {
            out.scrollIntervalMs = in.scrollIntervalMs;
        }
        if (in.messageDurationS >= kMinMessageDurationS && in.messageDurationS <= kMaxMessageDurationS) {
            out.messageDurationS = in.messageDurationS;
        }
        // in.legacyBlink and in.legacyTimezone are not read: out keeps the zeros of the defaults.
        return out;
    }

    hakit::Storage& _storage;
    const ClockSettings _defaults;
    ClockSettings _current;
    ClockSettings _saved;
    uint32_t _revision = 0;
    uint32_t _seenRevision = 0;
    uint32_t _changedAt = 0;
    uint32_t _refillFrom = 0;
    uint32_t _saves = 0;
    uint8_t _tokens = kBudgetTokens;
};

}  // namespace iv18
