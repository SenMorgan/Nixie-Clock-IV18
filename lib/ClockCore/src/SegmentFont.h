#pragma once

#include <stddef.h>
#include <stdint.h>

namespace iv18 {

// Segment bits, numbered by the MAX6921 output each anode is wired to.
//
//    AAA
//   F   B
//    GGG
//   E   C
//    DDD  DP
namespace seg {
constexpr uint8_t A = 1 << 0;   // OUT0
constexpr uint8_t F = 1 << 1;   // OUT1
constexpr uint8_t B = 1 << 2;   // OUT2
constexpr uint8_t G = 1 << 3;   // OUT3
constexpr uint8_t E = 1 << 4;   // OUT4
constexpr uint8_t C = 1 << 5;   // OUT5
constexpr uint8_t D = 1 << 6;   // OUT6
constexpr uint8_t DP = 1 << 7;  // OUT7
}  // namespace seg

constexpr size_t kLineLength = 8;  // digits on the tube

// Seven-segment shape of a printable ASCII character. Upper and lower case
// differ where both have a natural shape (C/c, H/h, O/o, U/u, ...). Characters
// with no sensible shape, and everything outside ASCII, render blank.
uint8_t glyph(char c);

// Converts text to display cells. '.', ',' and ':' light the decimal point of
// the preceding cell instead of taking a cell of their own, so "12.30" needs
// four digits. Writes at most `capacity` cells and returns the number written.
size_t encodeText(const char* text, uint8_t* cells, size_t capacity);

// One full line: encodeText() truncated or blank-padded to kLineLength.
void encodeLine(const char* text, uint8_t cells[kLineLength]);

}  // namespace iv18
