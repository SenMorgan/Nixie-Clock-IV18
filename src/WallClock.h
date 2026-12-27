#pragma once

#include <time.h>

// Local time from the SDK's SNTP client and the C library's time zone rules.
// Synchronisation runs in the background; daylight saving follows the POSIX
// TZ string, so nothing here ever blocks or needs an external lookup.
class WallClock {
public:
    // Starts SNTP and sets the POSIX TZ string (the build setting TIMEZONE), e.g.
    // "CET-1CEST,M3.5.0,M10.5.0/3". The zone is fixed until the next build. May be called before
    // WiFi is up.
    void begin(const char* timezone);

    // Fills `out` with the local time; false until the first synchronisation.
    bool now(struct tm& out) const;
};
