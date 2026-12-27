#include "WallClock.h"

#include <Arduino.h>

#include "AppConfig.h"

namespace {
// The system clock starts at the epoch; anything after this is a real time.
constexpr time_t kEarliestValidTime = 1704067200;  // 2024-01-01T00:00:00Z
}  // namespace

void WallClock::begin(const char* timezone) {
    configTime(timezone, cfg::ntpServer);
}

bool WallClock::now(struct tm& out) const {
    const time_t utc = time(nullptr);
    if (utc < kEarliestValidTime) return false;
    localtime_r(&utc, &out);
    return true;
}
