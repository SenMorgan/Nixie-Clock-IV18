#include "Marquee.h"

namespace iv18 {

bool Marquee::start(const char* text, uint32_t now, const Options& options) {
    if (!text || options.stepMs < kMinStepMs || options.stepMs > kMaxStepMs ||
        options.durationMs < kMinDurationMs || options.durationMs > kMaxDurationMs ||
        options.blinks > kMaxBlinks || options.blinkMs < kMinBlinkMs || options.blinkMs > kMaxBlinkMs) {
        return false;
    }

    size_t characters = 0;
    for (; text[characters]; ++characters) {
        const unsigned char c = static_cast<unsigned char>(text[characters]);
        if (characters >= kMaxLength || c < 0x20 || c > 0x7e) return false;
    }
    if (characters == 0) return false;

    _length = encodeText(text, _cells, kMaxLength);
    _startedAt = now;
    _stepMs = options.stepMs;
    _blinkMs = options.blinkMs;
    _blinkEndMs = static_cast<uint32_t>(options.blinks) * options.blinkMs;
    _holdMs = _blinkEndMs > kHoldMs ? _blinkEndMs : kHoldMs;

    const uint32_t scrollSteps =
        _length > kLineLength ? static_cast<uint32_t>(_length - kLineLength) : 0;
    const uint32_t minimumMs = _holdMs + scrollSteps * options.stepMs + kTailMs;
    _durationMs = options.durationMs > minimumMs ? options.durationMs : minimumMs;
    _active = true;
    ++_serial;
    return true;
}

bool Marquee::render(uint32_t now, uint8_t out[kLineLength]) {
    if (!_active) return false;

    const uint32_t elapsed = now - _startedAt;
    if (elapsed >= _durationMs) {
        _active = false;
        return false;
    }

    size_t offset = 0;
    if (elapsed > _holdMs && _length > kLineLength) {
        const uint32_t steps = (elapsed - _holdMs) / _stepMs;
        const size_t lastOffset = _length - kLineLength;
        offset = steps < lastOffset ? static_cast<size_t>(steps) : lastOffset;
    }

    const bool blanked = elapsed < _blinkEndMs && elapsed % _blinkMs >= _blinkMs / 2;
    for (size_t i = 0; i < kLineLength; ++i) {
        out[i] = (!blanked && offset + i < _length) ? _cells[offset + i] : 0;
    }
    return true;
}

}  // namespace iv18
