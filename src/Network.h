#pragma once

#include <Arduino.h>
#include <stdint.h>

#include <hakit/wifi_selector.h>

// Keeps the clock on WiFi without ever blocking the main loop: station mode only, the networks
// compiled in (one, or two with WIFI_SSID_2), nothing stored by the SDK.
class Network {
public:
    Network();

    void begin();

    // safeToSwitch: dropping the link now loses nothing (used to return to the first network).
    void loop(uint32_t now, bool safeToSwitch);

    bool connected() const;

    // Our IP address as dotted decimal; only meaningful while connected.
    String address() const;

private:
    hakit::WifiSelector _wifi;
    bool _wasConnected = false;
};
