#pragma once
#include <vector>
#include <string>
#include <Arduino.h>
#include <NimBLEDevice.h>
#include "ble_client.h"

namespace bms {

class NimbleBmsClient : public IBMSClient {
public:
    NimbleBmsClient();
    ~NimbleBmsClient() override;

    void begin() override;
    void startScan(const char* defaultMac, const char* lastMac) override;
    void stopScan() override;
    bool isScanning() const override;
    void sortCandidates() override;

    int              candidateCount() const override;
    const Candidate& candidateAt(int idx) const override;

    bool connectByMac(const char* mac) override;
    void disconnect() override;
    bool isConnected() const override;

    void requestData() override;
    void setDataCallback(DataCallback cb) override { userCb_ = std::move(cb); }

    void onNotifyData(uint8_t* data, size_t length);

private:
    FrameParser              parser_;
    IBMSClient::DataCallback userCb_;
    mutable portMUX_TYPE     mux_ = portMUX_INITIALIZER_UNLOCKED;

    std::vector<Candidate>   candidates_;

    NimBLEScan*              scan_    = nullptr;
    NimBLEClient*            client_  = nullptr;
    NimBLERemoteCharacteristic* notify_ = nullptr;
    NimBLERemoteCharacteristic* write_  = nullptr;

    std::string              defaultMac_;
    std::string              lastMac_;

    void clearCandidates();
    void appendCandidate(const Candidate& c);
    bool tryConnect(const NimBLEAddress& addr);
    void writeCommand(const uint8_t* buf, size_t len);

    class ScanCb;
    friend class ScanCb;
};

}  // namespace bms