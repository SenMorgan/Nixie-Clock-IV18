#pragma once

#include <stdint.h>

namespace iv18 {

// Text for the views the clock cycles through. Feed the result to
// encodeLine(); the dots in the date merge into the digits before them, so
// a date with a four-digit year fills the eight digits exactly.

enum class DateStyle : uint8_t { Off = 0, DayMonthYear = 1, MonthDayYear = 2, YearMonthDay = 3 };

// The date replaces the time for a few seconds in the middle of each minute.
constexpr int kDateSlotStart = 30;
constexpr int kDateSlotSeconds = 5;

inline bool isDateSlot(int second) {
    return second >= kDateSlotStart && second < kDateSlotStart + kDateSlotSeconds;
}

inline void putTwoDigits(char* out, int value) {
    out[0] = static_cast<char>('0' + (value / 10) % 10);
    out[1] = static_cast<char>('0' + value % 10);
}

// "HH-MM-SS"
inline void formatTimeFace(int hour, int minute, int second, char out[9]) {
    putTwoDigits(out, hour);
    out[2] = '-';
    putTwoDigits(out + 3, minute);
    out[5] = '-';
    putTwoDigits(out + 6, second);
    out[8] = '\0';
}

constexpr int kDateFaceLength = 10;

// "DD.MM.YYYY", "MM.DD.YYYY" or "YYYY.MM.DD" depending on `style`. `year` is
// the full year, e.g. 2026.
inline void formatDateFace(DateStyle style, int day, int month, int year,
                           char out[kDateFaceLength + 1]) {
    char yearText[4];
    putTwoDigits(yearText, year / 100);
    putTwoDigits(yearText + 2, year);

    char* p = out;
    if (style == DateStyle::YearMonthDay) {
        for (char c : yearText) *p++ = c;
        *p++ = '.';
        putTwoDigits(p, month);
        p += 2;
        *p++ = '.';
        putTwoDigits(p, day);
        p += 2;
    } else {
        const bool monthFirst = style == DateStyle::MonthDayYear;
        putTwoDigits(p, monthFirst ? month : day);
        p += 2;
        *p++ = '.';
        putTwoDigits(p, monthFirst ? day : month);
        p += 2;
        *p++ = '.';
        for (char c : yearText) *p++ = c;
    }
    *p = '\0';
}

}  // namespace iv18
