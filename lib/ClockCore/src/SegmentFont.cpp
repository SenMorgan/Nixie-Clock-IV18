#include "SegmentFont.h"

namespace iv18 {
namespace {

using namespace seg;

const uint8_t kDigits[10] = {
    A | B | C | D | E | F,      // 0
    B | C,                      // 1
    A | B | D | E | G,          // 2
    A | B | C | D | G,          // 3
    B | C | F | G,              // 4
    A | C | D | F | G,          // 5
    A | C | D | E | F | G,      // 6
    A | B | C,                  // 7
    A | B | C | D | E | F | G,  // 8
    A | B | C | D | F | G,      // 9
};

// Shapes follow the common seven-segment conventions; B and D are drawn in
// lower case because their capitals would read as 8 and 0.
const uint8_t kUpper[26] = {
    A | B | C | E | F | G,  // A
    C | D | E | F | G,      // b
    A | D | E | F,          // C
    B | C | D | E | G,      // d
    A | D | E | F | G,      // E
    A | E | F | G,          // F
    A | C | D | E | F,      // G
    B | C | E | F | G,      // H
    E | F,                  // I
    B | C | D | E,          // J
    A | C | E | F | G,      // K (approximation)
    D | E | F,              // L
    A | C | E,              // M (approximation)
    A | B | C | E | F,      // N
    A | B | C | D | E | F,  // O
    A | B | E | F | G,      // P
    A | B | C | F | G,      // q
    A | E | F,              // R
    A | C | D | F | G,      // S
    D | E | F | G,          // t
    B | C | D | E | F,      // U
    B | C | D | E | F,      // V (reads as U)
    B | D | F,              // W (approximation)
    B | C | E | F | G,      // X (reads as H)
    B | C | D | F | G,      // y
    A | B | D | E | G,      // Z
};

// Lower-case letters that have their own shape; 0 falls back to kUpper.
const uint8_t kLower[26] = {
    0,              // a
    0,              // b
    D | E | G,      // c
    0,              // d
    0,              // e
    0,              // f
    0,              // g
    C | E | F | G,  // h
    C,              // i
    0,              // j
    0,              // k
    E | F,          // l
    0,              // m
    C | E | G,      // n
    C | D | E | G,  // o
    0,              // p
    0,              // q
    E | G,          // r
    0,              // s
    0,              // t
    C | D | E,      // u
    C | D | E,      // v
    0,              // w
    0,              // x
    0,              // y
    0,              // z
};

bool isPointMark(char c) { return c == '.' || c == ',' || c == ':'; }

}  // namespace

uint8_t glyph(char c) {
    if (c >= '0' && c <= '9') return kDigits[c - '0'];
    if (c >= 'A' && c <= 'Z') return kUpper[c - 'A'];
    if (c >= 'a' && c <= 'z') {
        const uint8_t lower = kLower[c - 'a'];
        return lower ? lower : kUpper[c - 'a'];
    }
    switch (c) {
        case '-':  return G;
        case '_':  return D;
        case '=':  return D | G;
        case '.':
        case ',':
        case ':':  return DP;
        case '!':  return B | DP;
        case '?':  return A | B | E | G;
        case '\'': return F;
        case '`':  return F;
        case '"':  return B | F;
        case '^':  return A | B | F | G;  // degree sign
        case '*':  return A | B | F | G;
        case '/':  return B | E | G;
        case '\\': return C | F | G;
        case '|':  return E | F;
        case '(':
        case '[':
        case '{':  return A | D | E | F;
        case ')':
        case ']':
        case '}':  return A | B | C | D;
        case '<':  return D | E | G;
        case '>':  return C | D | G;
        case '@':  return A | B | D | E | F | G;
        case '$':  return A | C | D | F | G;
        default:   return 0;
    }
}

size_t encodeText(const char* text, uint8_t* cells, size_t capacity) {
    size_t count = 0;
    for (; *text; ++text) {
        if (isPointMark(*text) && count > 0 && !(cells[count - 1] & DP)) {
            cells[count - 1] |= DP;
            continue;
        }
        if (count == capacity) break;
        cells[count++] = glyph(*text);
    }
    return count;
}

void encodeLine(const char* text, uint8_t cells[kLineLength]) {
    size_t count = encodeText(text, cells, kLineLength);
    while (count < kLineLength) cells[count++] = 0;
}

}  // namespace iv18
