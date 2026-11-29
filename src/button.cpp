#include "button.h"
#include <Arduino.h>

namespace bms {

Button::Button(uint8_t pin, uint32_t debounceMs, uint32_t longPressMs)
    : pin_(pin), debounceMs_(debounceMs), longPressMs_(longPressMs) {}

void Button::begin() {
    pinMode(pin_, INPUT_PULLUP);
}

void Button::update() {
    const bool reading = digitalRead(pin_);
    if (reading != lastReading_) {
        lastChange_  = millis();
        lastReading_ = reading;
    }
    if (millis() - lastChange_ >= debounceMs_) {
        if (reading != stableState_) {
            stableState_ = reading;
            if (stableState_ == LOW) {
                pressStart_ = millis();
                longFired_  = false;
            } else if (!longFired_) {
                shortEvent_ = true;
            }
        }
    }
    if (stableState_ == LOW && !longFired_ &&
        millis() - pressStart_ >= longPressMs_) {
        longEvent_ = true;
        longFired_ = true;
    }
}

bool Button::consumeShortPress() {
    if (!shortEvent_) return false;
    shortEvent_ = false;
    return true;
}

bool Button::consumeLongPress() {
    if (!longEvent_) return false;
    longEvent_ = false;
    return true;
}

}  // namespace bms