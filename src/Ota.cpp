#include "Ota.h"

#include <Arduino.h>
#include <ArduinoOTA.h>

#include "AppConfig.h"

void Ota::loop(bool networkUp, const Callbacks& callbacks) {
    if (!_started) {
        if (!networkUp) return;
        _started = true;
        _callbacks = callbacks;
        ArduinoOTA.setHostname(cfg::hostname);
        ArduinoOTA.setPassword(cfg::otaPassword);
        ArduinoOTA.onStart([this]() { _callbacks.start(); });
        // handle() does not return until the upload ends, so the progress callback is what
        // keeps the status line moving.
        ArduinoOTA.onProgress([this](unsigned int, unsigned int) { _callbacks.progress(); });
        ArduinoOTA.onEnd([this]() { _callbacks.end(); });
        ArduinoOTA.onError([this](ota_error_t) { _callbacks.failed(); });
        ArduinoOTA.begin();
        Serial.println("OTA: ready");
    }
    ArduinoOTA.handle();
}
