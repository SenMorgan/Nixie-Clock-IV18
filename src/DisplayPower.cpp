#include "DisplayPower.h"

#include <Arduino.h>

void DisplayPower::begin() {
    digitalWrite(cfg::pinPower, LOW);
    pinMode(cfg::pinPower, OUTPUT);
    pinMode(cfg::pinMotion, INPUT);
    _on = false;
}

void DisplayPower::wake(uint32_t now) {
    _presence.reset(now);
    set(true);
}

void DisplayPower::loop(uint32_t now) {
    set(_presence.update(digitalRead(cfg::pinMotion) == HIGH, now));
}

void DisplayPower::set(bool on) {
    if (on == _on) return;
    _on = on;
    digitalWrite(cfg::pinPower, on ? HIGH : LOW);
    Serial.println(on ? F("Display: on") : F("Display: off, no motion"));
}
