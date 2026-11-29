#pragma once
#include <cstdint>
#include <cstddef>
#include <functional>
#include <Arduino.h>
#include "bms_data.h"

namespace bms {

class FrameParser {
public:
    using DataCallback = std::function<void(const Data&)>;

    explicit FrameParser(DataCallback cb);

    void feed(const uint8_t* data, size_t length);
    void reset();

    static bool parseBasicFrame(const uint8_t* frame, size_t length, Data& out);

private:
    enum class Phase { Idle, Header, Body };

    static constexpr size_t kBufferSize = 256;

    DataCallback     cb_;
    portMUX_TYPE     mux_ = portMUX_INITIALIZER_UNLOCKED;

    Phase            phase_ = Phase::Idle;
    uint8_t          buf_[kBufferSize] = {};
    size_t           len_   = 0;
    size_t           total_ = 0;

    bool             frameReady_ = false;

    void handleByte(uint8_t b);
};

}  // namespace bms