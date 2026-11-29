#pragma once
#include <cstdint>
#include <functional>
#include "bms_data.h"
#include "frame_parser.h"

namespace bms {

struct Candidate {
    char mac[18]         = {0};
    int  rssi            = -999;
    bool isDefault       = false;
    bool isLastConnected = false;
};

class IBMSClient {
public:
    using DataCallback = FrameParser::DataCallback;

    virtual ~IBMSClient() = default;

    virtual void begin() = 0;

    virtual void startScan(const char* defaultMac, const char* lastMac) = 0;
    virtual void stopScan() = 0;
    virtual bool isScanning() const = 0;
    virtual void sortCandidates() = 0;

    virtual int              candidateCount() const = 0;
    virtual const Candidate& candidateAt(int idx) const = 0;

    virtual bool connectByMac(const char* mac) = 0;
    virtual void disconnect() = 0;
    virtual bool isConnected() const = 0;

    virtual void requestData() = 0;
    virtual void setDataCallback(DataCallback cb) = 0;
};

}  // namespace bms