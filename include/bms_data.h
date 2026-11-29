#pragma once
#include <cstdint>

namespace bms {

struct Data {
    float    voltage     = 0.0f;
    float    current     = 0.0f;
    float    power       = 0.0f;
    float    temperature = 0.0f;
    uint8_t  soc         = 0;
    float    remainingAh = 0.0f;
    float    nominalAh   = 0.0f;
    uint16_t cycles      = 0;
    uint8_t  cellCount   = 0;
    uint8_t  ntcCount    = 0;
    bool     valid       = false;
};

}  // namespace bms