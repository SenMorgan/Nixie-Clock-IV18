#pragma once

// A message with options of its own: {"text": "DOOR OPEN", "blink": true, "duration": 60}.
//
// Only "text" is mandatory. "blink" is true, false or how many times, 0..100; "interval" the
// milliseconds of one blink, 100..5000; "duration" whole seconds, 1..3600. Fields with other names are skipped if they hold a string, a number, true, false or null. Anything else (no valid
// JSON, a wrong type, a value out of range, a character the tube cannot show) refuses the request
// as a whole; the caller then shows the payload as plain text.

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <Marquee.h>

#include "ClockSettings.h"

namespace iv18 {

struct MessageRequest {
    char text[Marquee::kMaxLength + 1] = {};
    uint16_t blinks = 0;
    uint16_t blinkMs = Marquee::Options().blinkMs;
    uint32_t durationS = 0;  // 0: the stored default
};

// The first character decides whether parsing is worth trying at all.
inline bool looksLikeMessageRequest(const char* payload, size_t length) {
    return length > 0 && payload[0] == '{';
}

namespace detail {

class MessageReader {
public:
    MessageReader(const char* at, size_t length) : _at(at), _end(at + length) {}

    // On failure `out` may be partly filled.
    bool read(MessageRequest& out) {
        bool hasText = false;
        if (!take('{')) return false;
        do {
            char key[16];
            bool known = false;  // false: a key longer than any of ours
            space();
            if (!string(key, sizeof key, known)) return false;
            space();
            if (!take(':')) return false;
            space();
            if (known && strcmp(key, "text") == 0) {
                bool whole = false;
                if (!string(out.text, sizeof out.text, whole) || !whole) return false;
                hasText = true;
            } else if (known && strcmp(key, "blink") == 0) {
                uint32_t times = 0;
                if (word("true")) times = Marquee::kDefaultBlinks;
                else if (!word("false") && !integer(0, Marquee::kMaxBlinks, times)) return false;
                out.blinks = static_cast<uint16_t>(times);
            } else if (known && strcmp(key, "interval") == 0) {
                uint32_t ms = 0;
                if (!integer(Marquee::kMinBlinkMs, Marquee::kMaxBlinkMs, ms)) return false;
                out.blinkMs = static_cast<uint16_t>(ms);
            } else if (known && strcmp(key, "duration") == 0) {
                if (!integer(kMinMessageDurationS, kMaxMessageDurationS, out.durationS)) return false;
            } else if (!skipValue()) {
                return false;
            }
            space();
        } while (take(','));
        if (!take('}')) return false;
        space();
        return hasText && _at == _end;
    }

private:
    bool take(char c) {
        if (_at == _end || *_at != c) return false;
        ++_at;
        return true;
    }
    bool word(const char* w) {
        const size_t n = strlen(w);
        if (static_cast<size_t>(_end - _at) < n || memcmp(_at, w, n) != 0) return false;
        _at += n;
        return true;
    }
    void space() {
        while (_at != _end && (*_at == ' ' || *_at == '\t' || *_at == '\n' || *_at == '\r')) ++_at;
    }
    size_t digits() {
        const char* const from = _at;
        while (_at != _end && *_at >= '0' && *_at <= '9') ++_at;
        return static_cast<size_t>(_at - from);
    }

    // Printable ASCII only. `whole` is false if the string did not fit into `out`; it is read to
    // its end all the same.
    bool string(char* out, size_t size, bool& whole) {
        if (!take('"')) return false;
        size_t n = 0;
        whole = true;
        for (;;) {
            if (_at == _end) return false;
            char c = *_at++;
            if (c == '"') break;
            if (c == '\\') {
                if (_at == _end) return false;
                c = *_at++;
                if (c == 'u') {
                    if (!hex(c)) return false;
                } else if (c != '"' && c != '\\' && c != '/') {
                    return false;  // \n, \t and the like: nothing the tube can show
                }
            }
            if (c < 0x20 || c > 0x7e) return false;
            if (n + 1 < size) out[n++] = c;
            else whole = false;
        }
        out[n] = '\0';
        return true;
    }
    bool hex(char& c) {
        if (_end - _at < 4) return false;
        unsigned value = 0;
        for (int i = 0; i < 4; ++i) {
            const char h = *_at++;
            value <<= 4;
            if (h >= '0' && h <= '9') value |= static_cast<unsigned>(h - '0');
            else if (h >= 'a' && h <= 'f') value |= static_cast<unsigned>(h - 'a' + 10);
            else if (h >= 'A' && h <= 'F') value |= static_cast<unsigned>(h - 'A' + 10);
            else return false;
        }
        if (value > 0x7e) return false;
        c = static_cast<char>(value);
        return true;
    }
    bool integer(uint32_t min, uint32_t max, uint32_t& out) {
        const char* const from = _at;
        const size_t n = digits();
        if (n == 0 || n > 4 || (n > 1 && *from == '0')) return false;
        uint32_t value = 0;
        for (size_t i = 0; i < n; ++i) value = value * 10 + static_cast<uint32_t>(from[i] - '0');
        if (value < min || value > max) return false;
        out = value;
        return true;  // a fraction or exponent behind it is no ',' or '}' and fails there
    }
    bool skipValue() {
        if (_at == _end) return false;
        if (*_at == '"') {
            char ignored[1];
            bool whole;
            return string(ignored, sizeof ignored, whole);
        }
        if (word("true") || word("false") || word("null")) return true;
        take('-');
        if (digits() == 0) return false;
        if (take('.') && digits() == 0) return false;
        if (take('e') || take('E')) {
            if (!take('+')) take('-');
            if (digits() == 0) return false;
        }
        return true;
    }

    const char* _at;
    const char* const _end;
};

}  // namespace detail

inline bool parseMessageRequest(const char* payload, size_t length, MessageRequest& out) {
    return looksLikeMessageRequest(payload, length) && detail::MessageReader(payload, length).read(out);
}

}  // namespace iv18
