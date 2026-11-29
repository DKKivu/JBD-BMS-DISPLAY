#pragma once
#include <cstdint>

namespace bms {

class Button {
public:
    Button(uint8_t pin, uint32_t debounceMs, uint32_t longPressMs);

    void begin();
    void update();

    bool consumeShortPress();
    bool consumeLongPress();

private:
    uint8_t  pin_;
    uint32_t debounceMs_;
    uint32_t longPressMs_;
    bool     lastReading_ = true;
    bool     stableState_ = true;
    uint32_t lastChange_  = 0;
    uint32_t pressStart_  = 0;
    bool     longFired_   = false;
    bool     shortEvent_  = false;
    bool     longEvent_   = false;
};

}  // namespace bms