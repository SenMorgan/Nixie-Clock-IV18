// Unit tests of lib/ClockCore: pio test -e native

#include <string.h>

#include <unity.h>

#include "Animator.h"
#include "Faces.h"
#include "Marquee.h"
#include "Max6921Frame.h"
#include "PresenceTimer.h"
#include "SegmentFont.h"
#include "StatusLine.h"

using namespace iv18;

// Compares display cells with the encoding of `text`.
static bool shows(const uint8_t cells[kLineLength], const char* text) {
    uint8_t expected[kLineLength];
    encodeLine(text, expected);
    return memcmp(cells, expected, kLineLength) == 0;
}

void test_font() {
    using namespace seg;
    TEST_ASSERT_TRUE(glyph('0') == (A | B | C | D | E | F));
    TEST_ASSERT_TRUE(glyph('1') == (B | C));
    TEST_ASSERT_TRUE(glyph('8') == 0x7f);
    TEST_ASSERT_TRUE(glyph('-') == G);
    TEST_ASSERT_TRUE(glyph('.') == DP);
    TEST_ASSERT_TRUE(glyph(' ') == 0);
    TEST_ASSERT_TRUE(glyph('\0') == 0);
    TEST_ASSERT_TRUE(glyph('~') == 0);
    TEST_ASSERT_TRUE(glyph(static_cast<char>(0xe9)) == 0);
    for (char c = '0'; c <= '9'; ++c) TEST_ASSERT_TRUE(glyph(c) != 0 && !(glyph(c) & DP));
    for (char c = 'A'; c <= 'Z'; ++c) TEST_ASSERT_TRUE(glyph(c) != 0 && !(glyph(c) & DP));
    for (char c = 'a'; c <= 'z'; ++c) TEST_ASSERT_TRUE(glyph(c) != 0 && !(glyph(c) & DP));
    // Digits must stay distinguishable from each other.
    for (char a = '0'; a <= '9'; ++a) {
        for (char b = static_cast<char>(a + 1); b <= '9'; ++b) TEST_ASSERT_TRUE(glyph(a) != glyph(b));
    }
    // Case matters only where both shapes exist.
    TEST_ASSERT_TRUE(glyph('c') != glyph('C'));
    TEST_ASSERT_TRUE(glyph('h') != glyph('H'));
    TEST_ASSERT_TRUE(glyph('o') != glyph('O'));
    TEST_ASSERT_TRUE(glyph('u') != glyph('U'));
    TEST_ASSERT_TRUE(glyph('e') == glyph('E'));
    TEST_ASSERT_TRUE(glyph('s') == glyph('S'));
}

void test_encode_text() {
    using namespace seg;
    uint8_t cells[kLineLength];

    // Points merge into the cell before them.
    TEST_ASSERT_TRUE(encodeText("12.30", cells, kLineLength) == 4);
    TEST_ASSERT_TRUE(cells[0] == glyph('1') && cells[1] == (glyph('2') | DP));
    TEST_ASSERT_TRUE(cells[2] == glyph('3') && cells[3] == glyph('0'));
    TEST_ASSERT_TRUE(encodeText("12:30", cells, kLineLength) == 4);
    TEST_ASSERT_TRUE(cells[1] == (glyph('2') | DP));

    // ...unless there is nothing to merge into, or it already has a point.
    TEST_ASSERT_TRUE(encodeText(".5", cells, kLineLength) == 2);
    TEST_ASSERT_TRUE(cells[0] == DP && cells[1] == glyph('5'));
    TEST_ASSERT_TRUE(encodeText("A..", cells, kLineLength) == 2);
    TEST_ASSERT_TRUE(cells[0] == (glyph('A') | DP) && cells[1] == DP);
    TEST_ASSERT_TRUE(encodeText("A!.", cells, kLineLength) == 3);

    // Capacity: a trailing point still fits, a ninth glyph does not.
    TEST_ASSERT_TRUE(encodeText("12345678.", cells, kLineLength) == 8);
    TEST_ASSERT_TRUE(cells[7] == (glyph('8') | DP));
    TEST_ASSERT_TRUE(encodeText("123456789.", cells, kLineLength) == 8);
    TEST_ASSERT_TRUE(cells[7] == glyph('8'));
    TEST_ASSERT_TRUE(encodeText("", cells, kLineLength) == 0);
    TEST_ASSERT_TRUE(encodeText("ABC", cells, 0) == 0);

    encodeLine("AB", cells);
    TEST_ASSERT_TRUE(cells[0] == glyph('A') && cells[1] == glyph('B'));
    for (size_t i = 2; i < kLineLength; ++i) TEST_ASSERT_TRUE(cells[i] == 0);
    encodeLine("1.2.3.4.5.6.7.8.9.", cells);
    TEST_ASSERT_TRUE(cells[7] == (glyph('8') | DP));
}

void test_faces() {
    char face[kDateFaceLength + 1];
    formatTimeFace(0, 0, 0, face);
    TEST_ASSERT_TRUE(!strcmp(face, "00-00-00"));
    formatTimeFace(23, 59, 60, face);
    TEST_ASSERT_TRUE(!strcmp(face, "23-59-60"));
    formatTimeFace(7, 8, 9, face);
    TEST_ASSERT_TRUE(!strcmp(face, "07-08-09"));

    formatDateFace(DateStyle::DayMonthYear, 5, 11, 2026, face);
    TEST_ASSERT_TRUE(!strcmp(face, "05.11.2026"));
    formatDateFace(DateStyle::MonthDayYear, 5, 11, 2026, face);
    TEST_ASSERT_TRUE(!strcmp(face, "11.05.2026"));
    formatDateFace(DateStyle::YearMonthDay, 5, 11, 2026, face);
    TEST_ASSERT_TRUE(!strcmp(face, "2026.11.05"));
    formatDateFace(DateStyle::DayMonthYear, 31, 12, 1999, face);
    TEST_ASSERT_TRUE(!strcmp(face, "31.12.1999"));

    // The date fills the eight digits exactly once its dots have merged.
    uint8_t cells[kLineLength + 1];
    TEST_ASSERT_TRUE(encodeText(face, cells, kLineLength + 1) == kLineLength);
    TEST_ASSERT_TRUE(cells[1] == (glyph('1') | seg::DP) && cells[3] == (glyph('2') | seg::DP));
    TEST_ASSERT_TRUE(cells[7] == glyph('9'));

    TEST_ASSERT_TRUE(!isDateSlot(29));
    TEST_ASSERT_TRUE(isDateSlot(30));
    TEST_ASSERT_TRUE(isDateSlot(34));
    TEST_ASSERT_TRUE(!isDateSlot(35));
    TEST_ASSERT_TRUE(!isDateSlot(0));
}

void test_animator() {
    using Effect = Animator::Effect;
    Animator animator;
    uint8_t out[kLineLength];
    uint8_t line[kLineLength];

    // Starts blank; a cut is immediate.
    animator.render(0, out);
    TEST_ASSERT_TRUE(shows(out, ""));
    encodeLine("12-00-00", line);
    animator.show(line, Effect::Cut, 0);
    TEST_ASSERT_TRUE(!animator.animating());
    animator.render(0, out);
    TEST_ASSERT_TRUE(shows(out, "12-00-00"));
    encodeLine("12-00-01", line);
    animator.show(line, Effect::Cut, 1000);
    animator.render(1000, out);
    TEST_ASSERT_TRUE(shows(out, "12-00-01") && !animator.animating());

    // Sliding to the line already shown does nothing.
    animator.show(line, Effect::Slide, 2000);
    TEST_ASSERT_TRUE(!animator.animating());

    // Slide: old line leaves to the left, a blank column, then the new line.
    uint8_t next[kLineLength];
    encodeLine("ABCDEFGH", next);
    animator.show(next, Effect::Slide, 3000);
    TEST_ASSERT_TRUE(animator.animating());
    animator.render(3000, out);
    TEST_ASSERT_TRUE(memcmp(out, line + 1, 7) == 0 && out[7] == 0);
    animator.render(3000 + Animator::kSlideStepMs, out);
    TEST_ASSERT_TRUE(memcmp(out, line + 2, 6) == 0 && out[6] == 0 && out[7] == next[0]);
    animator.render(3000 + 7 * Animator::kSlideStepMs, out);
    TEST_ASSERT_TRUE(out[0] == 0 && memcmp(out + 1, next, 7) == 0);

    // A cut during a slide updates the incoming line without restarting it.
    encodeLine("ABCDEFG1", line);
    animator.show(line, Effect::Cut, 3000 + 7 * Animator::kSlideStepMs);
    TEST_ASSERT_TRUE(animator.animating());
    animator.render(3000 + 7 * Animator::kSlideStepMs, out);
    TEST_ASSERT_TRUE(out[0] == 0 && memcmp(out + 1, line, 7) == 0);
    animator.render(3000 + 8 * Animator::kSlideStepMs, out);
    TEST_ASSERT_TRUE(shows(out, "ABCDEFG1"));
    TEST_ASSERT_TRUE(!animator.animating());

    // A new slide during a slide continues from what is on screen.
    encodeLine("--------", next);
    animator.show(next, Effect::Slide, 5000);
    animator.render(5000 + 3 * Animator::kSlideStepMs, out);
    uint8_t midway[kLineLength];
    memcpy(midway, out, kLineLength);
    encodeLine("XYZ", line);
    animator.show(line, Effect::Slide, 5000 + 3 * Animator::kSlideStepMs);
    animator.render(5000 + 3 * Animator::kSlideStepMs, out);
    TEST_ASSERT_TRUE(memcmp(out, midway + 1, 7) == 0 && out[7] == 0);
    animator.render(6000, out);
    TEST_ASSERT_TRUE(shows(out, "XYZ") && !animator.animating());

    // millis() wrap-around.
    encodeLine("WRAP", line);
    animator.show(line, Effect::Slide, 0xfffffff0u);
    animator.render(0x00000005u, out);
    TEST_ASSERT_TRUE(animator.animating());
    animator.render(0xfffffff0u + Animator::kSlideSteps * Animator::kSlideStepMs, out);
    TEST_ASSERT_TRUE(shows(out, "WRAP"));
}

void test_status_line() {
    using namespace seg;
    uint8_t line[kLineLength];
    uint8_t text[kLineLength];

    // Text on the left, spinner in the last digit.
    encodeLine("CONNECT", text);
    renderStatusLine("CONNECT", 0, line);
    TEST_ASSERT_TRUE(memcmp(line, text, kLineLength - 1) == 0);
    TEST_ASSERT_TRUE(line[7] == (A | B));

    // The spinner walks once around the outline, two segments at a time,
    // never touching the middle bar or the decimal point.
    const uint8_t expected[kSpinnerFrames] = {A | B, B | C, C | D, D | E, E | F, F | A};
    for (uint8_t frame = 0; frame < kSpinnerFrames; ++frame) {
        TEST_ASSERT_TRUE(spinnerCell(frame * kSpinnerStepMs) == expected[frame]);
        TEST_ASSERT_TRUE(spinnerCell(frame * kSpinnerStepMs + kSpinnerStepMs - 1) == expected[frame]);
    }
    TEST_ASSERT_TRUE(spinnerCell(kSpinnerFrames * kSpinnerStepMs) == expected[0]);

    // Short text leaves the cells in between blank.
    renderStatusLine("SYNC", 0, line);
    TEST_ASSERT_TRUE(line[3] == glyph('C') && line[4] == 0 && line[6] == 0 && line[7] != 0);
}

void test_frame_word() {
    // Every digit has its own grid, above the segment byte, within 20 bits.
    uint32_t seen = 0;
    for (uint8_t i = 0; i < kDigitCount; ++i) {
        const uint32_t grid = frameWord(i, 0);
        TEST_ASSERT_TRUE(grid != 0 && (grid & (grid - 1)) == 0);
        TEST_ASSERT_TRUE((grid & seen) == 0);
        TEST_ASSERT_TRUE(grid >= (1UL << kGridShift) && grid < (1UL << kShiftBits));
        seen |= grid;
    }
    // The indicator has a grid of its own and uses the decimal-point anode.
    TEST_ASSERT_TRUE((seen & indicatorWord(false)) == 0);
    TEST_ASSERT_TRUE(indicatorWord(false) == (256UL << 11));
    TEST_ASSERT_TRUE(indicatorWord(true) == ((256UL << 11) | seg::DP));
    static_assert(kSlotCount == kDigitCount + 1, "one slot per digit plus the indicator");
    // Wiring of the original hardware: rightmost digit is OUT18, leftmost OUT15.
    TEST_ASSERT_TRUE(frameWord(7, glyph('6')) == ((128UL << 11) | glyph('6')));
    TEST_ASSERT_TRUE(frameWord(0, 0xff) == ((16UL << 11) | 0xff));
}

void test_marquee() {
    Marquee marquee;
    uint8_t out[kLineLength];
    Marquee::Options options;
    options.stepMs = 300;
    options.durationMs = 1000;

    TEST_ASSERT_TRUE(!marquee.render(0, out));
    TEST_ASSERT_TRUE(!marquee.start(nullptr, 0, options));
    TEST_ASSERT_TRUE(!marquee.start("", 0, options));
    TEST_ASSERT_TRUE(!marquee.start("bad\n", 0, options));
    TEST_ASSERT_TRUE(!marquee.start("caf\xc3\xa9", 0, options));

    Marquee::Options bad = options;
    bad.stepMs = 49;
    TEST_ASSERT_TRUE(!marquee.start("OK", 0, bad));
    bad.stepMs = 5001;
    TEST_ASSERT_TRUE(!marquee.start("OK", 0, bad));
    bad = options;
    bad.durationMs = 999;
    TEST_ASSERT_TRUE(!marquee.start("OK", 0, bad));
    bad.durationMs = 3600001;
    TEST_ASSERT_TRUE(!marquee.start("OK", 0, bad));
    TEST_ASSERT_TRUE(!marquee.render(0, out));

    // Hold with blink, scroll, hold the tail, expire. The duration stretches
    // to 1500 hold + 3 steps * 300 + 3000 tail = 5400 ms.
    options.blinks = 3;
    TEST_ASSERT_TRUE(marquee.start("HELLO WORLD", 100, options));
    TEST_ASSERT_TRUE(marquee.render(100, out) && shows(out, "HELLO WO"));
    TEST_ASSERT_TRUE(marquee.render(350, out) && shows(out, "        "));
    TEST_ASSERT_TRUE(marquee.render(600, out) && shows(out, "HELLO WO"));
    TEST_ASSERT_TRUE(marquee.render(1600, out) && shows(out, "HELLO WO"));
    TEST_ASSERT_TRUE(marquee.render(1900, out) && shows(out, "ELLO WOR"));
    TEST_ASSERT_TRUE(marquee.render(2500, out) && shows(out, "LO WORLD"));
    TEST_ASSERT_TRUE(marquee.render(5499, out) && shows(out, "LO WORLD"));
    TEST_ASSERT_TRUE(!marquee.render(5500, out));
    TEST_ASSERT_TRUE(!marquee.render(5501, out));

    // Short text is padded and stays for hold + tail = 4500 ms at least...
    // More or slower blinks lengthen the hold: 4 x 1000 ms, then the scroll and the tail.
    options.blinks = 4;
    options.blinkMs = 1000;
    TEST_ASSERT_TRUE(marquee.start("HELLO WORLD", 0, options));
    TEST_ASSERT_TRUE(marquee.render(499, out) && shows(out, "HELLO WO"));
    TEST_ASSERT_TRUE(marquee.render(500, out) && shows(out, "        "));
    TEST_ASSERT_TRUE(marquee.render(3999, out) && shows(out, "        "));
    TEST_ASSERT_TRUE(marquee.render(4000, out) && shows(out, "HELLO WO"));
    TEST_ASSERT_TRUE(marquee.render(4300, out) && shows(out, "ELLO WOR"));
    TEST_ASSERT_TRUE(marquee.render(7899, out) && shows(out, "LO WORLD"));
    TEST_ASSERT_TRUE(!marquee.render(7900, out));
    // Fewer or faster ones do not shorten it.
    options.blinks = 1;
    options.blinkMs = 200;
    TEST_ASSERT_TRUE(marquee.start("HELLO WORLD", 0, options));
    TEST_ASSERT_TRUE(marquee.render(150, out) && shows(out, "        "));
    TEST_ASSERT_TRUE(marquee.render(350, out) && shows(out, "HELLO WO"));
    TEST_ASSERT_TRUE(marquee.render(1500, out) && shows(out, "HELLO WO"));
    TEST_ASSERT_TRUE(marquee.render(1800, out) && shows(out, "ELLO WOR"));
    // Out of range.
    bad = options;
    bad.blinks = Marquee::kMaxBlinks + 1;
    TEST_ASSERT_TRUE(!marquee.start("OK", 0, bad));
    bad = options;
    bad.blinkMs = Marquee::kMinBlinkMs - 1;
    TEST_ASSERT_TRUE(!marquee.start("OK", 0, bad));
    bad.blinkMs = Marquee::kMaxBlinkMs + 1;
    TEST_ASSERT_TRUE(!marquee.start("OK", 0, bad));

    options.blinks = 0;
    TEST_ASSERT_TRUE(marquee.start("AB", 0, options));
    TEST_ASSERT_TRUE(marquee.render(4499, out) && shows(out, "AB      "));
    TEST_ASSERT_TRUE(!marquee.render(4500, out));
    // ...and a requested duration longer than the minimum wins.
    options.durationMs = 6000;
    TEST_ASSERT_TRUE(marquee.start("AB", 0, options));
    TEST_ASSERT_TRUE(marquee.render(5999, out) && shows(out, "AB      "));
    TEST_ASSERT_TRUE(!marquee.render(6000, out));

    // A rejected start leaves the running message alone; stop() ends it.
    TEST_ASSERT_TRUE(marquee.start("FIRST", 0, options));
    TEST_ASSERT_TRUE(!marquee.start("", 10, options));
    TEST_ASSERT_TRUE(marquee.render(20, out) && shows(out, "FIRST   "));
    marquee.stop();
    TEST_ASSERT_TRUE(!marquee.render(30, out));

    // Points merge, so "1.2.3.4.5.6.7.8.9" is nine cells: one scroll step.
    options.durationMs = 1000;
    TEST_ASSERT_TRUE(marquee.start("1.2.3.4.5.6.7.8.9", 0, options));
    TEST_ASSERT_TRUE(marquee.render(0, out) && shows(out, "1.2.3.4.5.6.7.8."));
    TEST_ASSERT_TRUE(marquee.render(1500 + 300, out) && shows(out, "2.3.4.5.6.7.8.9"));
    TEST_ASSERT_TRUE(marquee.render(1500 + 300 + Marquee::kTailMs - 1, out));
    TEST_ASSERT_TRUE(!marquee.render(1500 + 300 + Marquee::kTailMs, out));

    // millis() wrap-around.
    options.durationMs = 1000;
    TEST_ASSERT_TRUE(marquee.start("AB", 0xfffffff0u, options));
    TEST_ASSERT_TRUE(marquee.render(0x10u, out) && shows(out, "AB      "));
    TEST_ASSERT_TRUE(!marquee.render(5000, out));

    // Longest allowed text, and one more.
    char text[Marquee::kMaxLength + 2];
    memset(text, 'x', sizeof(text));
    text[Marquee::kMaxLength] = '\0';
    TEST_ASSERT_TRUE(marquee.start(text, 0, options));
    text[Marquee::kMaxLength] = 'x';
    text[Marquee::kMaxLength + 1] = '\0';
    TEST_ASSERT_TRUE(!marquee.start(text, 0, options));
}

void test_presence_timer() {
    PresenceTimer presence(1000);
    presence.reset(100);
    TEST_ASSERT_TRUE(presence.update(false, 100));
    TEST_ASSERT_TRUE(presence.update(false, 1099));
    TEST_ASSERT_TRUE(!presence.update(false, 1100));
    TEST_ASSERT_TRUE(!presence.update(false, 50));  // stays absent whatever the clock does
    TEST_ASSERT_TRUE(presence.update(true, 5000));
    TEST_ASSERT_TRUE(presence.update(false, 5999));
    TEST_ASSERT_TRUE(presence.update(true, 5999));
    TEST_ASSERT_TRUE(presence.update(false, 6998));
    TEST_ASSERT_TRUE(!presence.update(false, 6999));

    // millis() wrap-around.
    presence.reset(0xffffff00u);
    TEST_ASSERT_TRUE(presence.update(false, 0x00000010u));
    TEST_ASSERT_TRUE(!presence.update(false, 0xffffff00u + 1000u));
}

void setUp() {}
void tearDown() {}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_font);
    RUN_TEST(test_encode_text);
    RUN_TEST(test_faces);
    RUN_TEST(test_animator);
    RUN_TEST(test_status_line);
    RUN_TEST(test_frame_word);
    RUN_TEST(test_marquee);
    RUN_TEST(test_presence_timer);
    return UNITY_END();
}
