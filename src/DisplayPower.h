#pragma once

#include <stdint.h>

#include <PresenceTimer.h>

#include "AppConfig.h"

// Switches the tube's supply (filament and high voltage) through a MOSFET:
// on while the radar sensor has seen motion recently, off in an empty room.
class DisplayPower {
public:
    // Supply off, pins configured. Call first thing in setup(): GPIO2 floats
    // high during boot, so the sooner it is driven the better.
    void begin();

    // Supply on, as if motion had just been seen.
    void wake(uint32_t now);

    void loop(uint32_t now);

    bool isOn() const { return _on; }

private:
    void set(bool on);

    iv18::PresenceTimer _presence{cfg::motionTimeoutMs};
    bool _on = false;
};
