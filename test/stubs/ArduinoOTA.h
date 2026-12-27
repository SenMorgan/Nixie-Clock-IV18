#pragma once

#include <functional>

typedef int ota_error_t;

struct StubArduinoOta {
    std::function<void()> start, end;
    std::function<void(unsigned int, unsigned int)> progress;
    std::function<void(ota_error_t)> error;
    int handled = 0;

    void setHostname(const char*) {}
    void setPassword(const char*) {}
    void onStart(std::function<void()> fn) { start = fn; }
    void onEnd(std::function<void()> fn) { end = fn; }
    void onProgress(std::function<void(unsigned int, unsigned int)> fn) { progress = fn; }
    void onError(std::function<void(ota_error_t)> fn) { error = fn; }
    void begin() {}
    void handle() { ++handled; }
};
inline StubArduinoOta ArduinoOTA;
