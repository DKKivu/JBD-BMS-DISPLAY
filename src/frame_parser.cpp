#include "frame_parser.h"
#include <Arduino.h>
#include <cstring>

namespace bms {

namespace {
constexpr size_t kMaxFramesPerFeed = 4;

struct Captured {
    uint8_t buf[256];
    size_t  len = 0;
};
}  // namespace

FrameParser::FrameParser(DataCallback cb) : cb_(std::move(cb)) {}

void FrameParser::reset() {
    portENTER_CRITICAL(&mux_);
    phase_      = Phase::Idle;
    len_        = 0;
    total_      = 0;
    frameReady_ = false;
    portEXIT_CRITICAL(&mux_);
}

void FrameParser::feed(const uint8_t* data, size_t length) {
    if (!data || length == 0) return;

    // 1) Accumulate under lock. NO Serial / I2C / delay here.
    Captured captured[kMaxFramesPerFeed];
    int      nCap = 0;

    portENTER_CRITICAL(&mux_);
    for (size_t i = 0; i < length; i++) {
        handleByte(data[i]);
        if (frameReady_) {
            frameReady_ = false;
            if (nCap < kMaxFramesPerFeed) {
                captured[nCap].len = len_;
                memcpy(captured[nCap].buf, buf_, len_);
                nCap++;
            }
            phase_ = Phase::Idle;
            len_   = 0;
            total_ = 0;
        }
    }
    portEXIT_CRITICAL(&mux_);

    // 2) Parse + deliver outside lock (Serial.printf lives here).
    for (int i = 0; i < nCap; i++) {
        Data r;
        if (parseBasicFrame(captured[i].buf, captured[i].len, r)) {
            if (cb_) cb_(r);
        }
    }
}

void FrameParser::handleByte(uint8_t b) {
    switch (phase_) {
        case Phase::Idle:
            if (b == 0xDD) {
                buf_[0] = 0xDD;
                len_    = 1;
                phase_  = Phase::Header;
            }
            break;

        case Phase::Header:
            if (len_ >= kBufferSize) { phase_ = Phase::Idle; len_ = 0; return; }
            buf_[len_++] = b;
            if (len_ == 4) {
                const uint8_t payloadLen = buf_[3];
                if (payloadLen == 0 || payloadLen == 0xFF || payloadLen > 200) {
                    phase_ = Phase::Idle; len_ = 0; return;
                }
                total_ = 4 + payloadLen + 3;
                phase_ = Phase::Body;
            }
            break;

        case Phase::Body:
            if (len_ >= kBufferSize) { phase_ = Phase::Idle; len_ = 0; return; }
            buf_[len_++] = b;
            if (len_ == total_) {
                frameReady_ = true;
            }
            break;
    }
}

bool FrameParser::parseBasicFrame(const uint8_t* frame, size_t length, Data& out) {
    if (length < 7) return false;
    if (frame[0] != 0xDD || frame[1] != 0x03 || frame[length - 1] != 0x77) return false;
    if (frame[2] != 0x00) {
        Serial.printf("[BMS] Status error 0x%02X\n", frame[2]);
        return false;
    }
    const uint8_t payloadLen = frame[3];
    if (payloadLen < 25 || length < (size_t)payloadLen + 7) {
        Serial.printf("[BMS] Bad length: pkt=%u len=%u\n",
                      (unsigned)length, (unsigned)payloadLen);
        return false;
    }

    uint16_t sum = 0;
    for (size_t i = 2; i < 4 + payloadLen; i++) sum += frame[i];
    const uint16_t expected = (uint16_t)(0x10000u - sum);
    const uint16_t actual   = ((uint16_t)frame[4 + payloadLen] << 8)
                            |  frame[5 + payloadLen];
    if (expected != actual) {
        Serial.printf("[BMS] Checksum mismatch: exp=%04X got=%04X\n", expected, actual);
        return false;
    }

    const uint8_t* p = frame + 4;

#ifdef DEBUG_BMS_BYTES
    Serial.printf("[DBG] payloadLen=%u p[19]=%u p[20]=%u p[21]=%u p[22]=%u\n",
                  payloadLen, p[19], p[20], p[21], p[22]);
#endif

    Data d;
    d.voltage     = ((uint16_t)p[0] << 8 | p[1]) / 100.0f;
    d.current     = (int16_t)((uint16_t)p[2] << 8 | p[3]) / 100.0f;
    d.remainingAh = ((uint16_t)p[4] << 8 | p[5]) / 100.0f;
    d.nominalAh   = ((uint16_t)p[6] << 8 | p[7]) / 100.0f;
    d.cycles      = (uint16_t)((uint16_t)p[8] << 8 | p[9]);
    d.soc         = p[19];
    d.cellCount   = p[21];
    d.ntcCount    = p[22];
    d.temperature = ((int16_t)((uint16_t)p[23] << 8 | p[24]) - 2731) / 10.0f;
    d.power       = d.voltage * fabsf(d.current);

    if (d.voltage <= 0 || d.voltage > 100 || d.soc > 100) {
        Serial.printf("[BMS] Implausible V=%.2f soc=%u\n", d.voltage, d.soc);
        return false;
    }

    d.valid = true;
    out = d;
    return true;
}

}  // namespace bms