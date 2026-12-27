#include "Network.h"

#include <ESP8266WiFi.h>

#include "AppConfig.h"

namespace {
const hakit::WifiNetwork kNetworks[] = {{cfg::wifiSsid, cfg::wifiPassword},
                                        {cfg::wifiSsid2, cfg::wifiPassword2}};
}  // namespace

Network::Network() : _wifi(kNetworks, 2) {}

void Network::begin() {
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    WiFi.hostname(cfg::hostname);
    WiFi.setAutoReconnect(true);
}

void Network::loop(uint32_t now, bool safeToSwitch) {
    const bool isConnected = connected();
    if (isConnected != _wasConnected) {
        _wasConnected = isConnected;
        if (isConnected) {
            Serial.printf("WiFi: connected, IP %s\n", address().c_str());
        } else {
            Serial.println("WiFi: connection lost");
        }
    }
    bool start = _wifi.poll(now, isConnected);
    if (safeToSwitch && _wifi.shouldRetryPreferred(now)) {
        _wifi.retryPreferred(now);
        start = true;
    }
    if (start) {
        Serial.printf("WiFi: trying network %d\n", _wifi.currentIndex() + 1);
        WiFi.begin(_wifi.current().ssid, _wifi.current().password);
    }
}

bool Network::connected() const {
    return WiFi.status() == WL_CONNECTED;
}

String Network::address() const {
    return WiFi.localIP().toString();
}
