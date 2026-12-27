#include "Display.h"

#include <Arduino.h>
#include <core_esp8266_waveform.h>

#include "AppConfig.h"

namespace {

using iv18::kDigitCount;
using iv18::kSlotCount;

constexpr uint32_t kDataMask = 1UL << cfg::pinData;
constexpr uint32_t kClockMask = 1UL << cfg::pinClock;
constexpr uint32_t kLatchMask = 1UL << cfg::pinLatch;
constexpr uint32_t kBlankMask = 1UL << cfg::pinBlank;
static_assert(cfg::pinData < 16 && cfg::pinClock < 16 && cfg::pinLatch < 16 && cfg::pinBlank < 16,
              "the scan interrupt writes GPIO0-15 directly");

constexpr uint32_t kDigitPeriodCycles = microsecondsToClockCycles(cfg::digitPeriodUs);
constexpr uint32_t kFullLightCycles = microsecondsToClockCycles(cfg::digitPeriodUs - cfg::digitGapUs);
// Clock/latch pulse width. The MAX6921 needs well under 1 us at 5 V.
constexpr uint32_t kPulseCycles = microsecondsToClockCycles(1);

// Two frames of ready-to-shift words. The main loop fills the inactive one
// and then flips `activeFrame`; the interrupt only ever reads, so it never
// sees a half-written frame.
volatile uint32_t frames[2][kSlotCount] = {};
volatile uint8_t activeFrame = 0;
uint8_t scanPosition = 0;
uint32_t nextScanCycle = 0;

inline __attribute__((always_inline)) void pulseHigh(uint32_t mask) {
    GPOS = mask;
    const uint32_t start = esp_get_cycle_count();
    while (esp_get_cycle_count() - start < kPulseCycles) {}
    GPOC = mask;
}

// How long a digit is lit in its slot, as the time from its latch to BLANK. The main loop writes,
// the interrupt takes the value over at a latch, so a digit never sees two of them.
volatile uint32_t litCycles = 0;
uint32_t slotLitCycles = 0;     // of the digit that is on now
uint32_t latchCycle = 0;
uint32_t darkCycle = 0;         // when it went dark
bool blankDue = false;          // the digit is lit and has to go dark within this slot

// The interrupt comes this much before the end of the light and waits for the exact cycle: its
// own delay of a few microseconds would otherwise be light that differs from digit to digit.
constexpr uint32_t kBlankLeadCycles = microsecondsToClockCycles(8);
// The outputs of the MAX6921 and the tube need a moment to go dark before the digit is switched.
constexpr uint32_t kMinDarkCycles = microsecondsToClockCycles(15);
constexpr uint32_t kMaxLateCycles = microsecondsToClockCycles(20);
static_assert(cfg::digitGapUs >= 15, "the gap between two digits is too short");

inline __attribute__((always_inline)) void blankIfDue() {
    if (blankDue && esp_get_cycle_count() - latchCycle >= slotLitCycles) {
        GPOS = kBlankMask;
        darkCycle = esp_get_cycle_count();
        blankDue = false;
    }
}

// Shifting does not change the outputs, so the previous digit stays lit meanwhile; at a high
// brightness its light ends in here.
inline __attribute__((always_inline)) void shiftWord(uint32_t word) {
    for (uint32_t bit = 1UL << (iv18::kShiftBits - 1); bit; bit >>= 1) {
        blankIfDue();
        if (word & bit) {
            GPOS = kDataMask;
        } else {
            GPOC = kDataMask;
        }
        pulseHigh(kClockMask);
    }
}

// Runs inside the core's timer1 (NMI) handler. It is called whenever that handler fires, so it
// has to check what is actually due. Returns the CPU cycles until it wants to run again.
//
// The dimming is done here and not with analogWrite(): that PWM runs on its own period, so the
// tube was sometimes lit and sometimes dark while the digit was switched. When it is lit, segments
// of the old digit glow in the new one for a moment: unlit segments flickered below full brightness.
// Now the tube always goes dark first.
IRAM_ATTR uint32_t scanNextDigit() {
    const uint32_t started = esp_get_cycle_count();
    if (static_cast<int32_t>(nextScanCycle - started) <= 0) {
        // After a late interrupt the cadence starts anew. On the old one the next digits would come
        // before the light of this one has ended, and the interrupt would wait for it.
        if (started - nextScanCycle > kMaxLateCycles) nextScanCycle = started;

        const uint32_t word = frames[activeFrame][scanPosition];
        if (++scanPosition == kSlotCount) scanPosition = 0;

        shiftWord(word);
        // Dark by now, except shortly after a late interrupt at full brightness.
        while (blankDue) blankIfDue();
        while (esp_get_cycle_count() - darkCycle < kMinDarkCycles) {}
        pulseHigh(kLatchMask);

        latchCycle = esp_get_cycle_count();
        slotLitCycles = litCycles;
        blankDue = slotLitCycles != 0;
        if (blankDue) GPOC = kBlankMask;

        nextScanCycle += kDigitPeriodCycles;
    }

    if (blankDue) {
        const uint32_t lit = esp_get_cycle_count() - latchCycle;
        const uint32_t untilBlank = lit < slotLitCycles ? slotLitCycles - lit : 0;
        if (untilBlank > kBlankLeadCycles) {
            const int32_t untilScan = static_cast<int32_t>(nextScanCycle - esp_get_cycle_count());
            const uint32_t wait = untilBlank - kBlankLeadCycles;
            // Near full brightness the next shift comes first; the light ends while it runs.
            if (untilScan <= 0) return 0;
            return wait < static_cast<uint32_t>(untilScan) ? wait : static_cast<uint32_t>(untilScan);
        }
        while (blankDue) blankIfDue();
    }

    const int32_t untilScan = static_cast<int32_t>(nextScanCycle - esp_get_cycle_count());
    return untilScan > 0 ? static_cast<uint32_t>(untilScan) : 0;
}

void writeFrame(const uint8_t cells[kDigitCount], bool indicatorDot) {
    const uint8_t next = activeFrame ^ 1;
    for (uint8_t i = 0; i < kDigitCount; ++i) {
        frames[next][i] = iv18::frameWord(i, cells[i]);
    }
    frames[next][kDigitCount] = iv18::indicatorWord(indicatorDot);
    activeFrame = next;
}

}  // namespace

void Display::begin() {
    // Keep the outputs blanked until the first frame has been latched.
    digitalWrite(cfg::pinBlank, HIGH);
    pinMode(cfg::pinBlank, OUTPUT);
    digitalWrite(cfg::pinLatch, LOW);
    pinMode(cfg::pinLatch, OUTPUT);
    digitalWrite(cfg::pinClock, LOW);
    pinMode(cfg::pinClock, OUTPUT);
    digitalWrite(cfg::pinData, LOW);
    pinMode(cfg::pinData, OUTPUT);

    writeFrame(_shown, _shownDot);
    scanPosition = 0;
    blankDue = false;
    setBrightness(cfg::defaultBrightness);
    nextScanCycle = esp_get_cycle_count();
    setTimer1Callback(scanNextDigit);
}

void Display::show(const uint8_t cells[kDigitCount], bool indicatorDot) {
    if (indicatorDot == _shownDot && memcmp(cells, _shown, kDigitCount) == 0) return;
    memcpy(_shown, cells, kDigitCount);
    _shownDot = indicatorDot;
    writeFrame(cells, indicatorDot);
}

void Display::off() {
    setTimer1Callback(nullptr);  // the scan first: it shifts through the same pins
    blankDue = false;
    digitalWrite(cfg::pinBlank, HIGH);
    shiftWord(0);
    pulseHigh(kLatchMask);
}

void Display::setBrightness(uint8_t percent) {
    if (percent > 100) percent = 100;
    litCycles = kFullLightCycles * percent / 100;
}
