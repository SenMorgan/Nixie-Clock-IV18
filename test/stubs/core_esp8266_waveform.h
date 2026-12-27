#pragma once

#include <stdint.h>

inline uint32_t (*g_timer1Callback)() = nullptr;
inline void setTimer1Callback(uint32_t (*fn)()) { g_timer1Callback = fn; }
