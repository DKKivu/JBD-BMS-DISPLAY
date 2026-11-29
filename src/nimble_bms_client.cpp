#include "nimble_bms_client.h"
#include "config.h"
#include <Arduino.h>
#include <algorithm>
#include <cstring>
#include <strings.h>

namespace bms {

class NimbleBmsClient::ScanCb : public NimBLEScanCallbacks {
public:
    explicit ScanCb(NimbleBmsClient& o) : owner_(o) {}

    void onResult(const NimBLEAdvertisedDevice* device) override {
        if (!device) return;
        char mac[18] = {0};
        strncpy(mac, device->getAddress().toString().c_str(), sizeof(mac) - 1);

        const int rssi = device->getRSSI();

        bool dup = false;
        portENTER_CRITICAL(&owner_.mux_);
        for (auto& c : owner_.candidates_) {
            if (strcmp(c.mac, mac) == 0) {
                if (rssi > c.rssi) c.rssi = rssi;
                dup = true;
                break;
            }
        }
        portEXIT_CRITICAL(&owner_.mux_);
        if (dup) return;

        Candidate c;
        strncpy(c.mac, mac, sizeof(c.mac) - 1);
        c.rssi            = rssi;
        c.isDefault       = !owner_.defaultMac_.empty() &&
                            strcasecmp(mac, owner_.defaultMac_.c_str()) == 0;
        c.isLastConnected = !owner_.lastMac_.empty() &&
                            strcasecmp(mac, owner_.lastMac_.c_str()) == 0;
        owner_.appendCandidate(c);

        Serial.printf("[SCAN] + %s rssi=%d%s%s\n", mac, rssi,
                      c.isLastConnected ? " (last)" : "",
                      c.isDefault       ? " (default)" : "");
    }
private:
    NimbleBmsClient& owner_;
};

namespace {
NimbleBmsClient* s_notifyTarget = nullptr;

void notifyTrampoline(NimBLERemoteCharacteristic*, uint8_t* data, size_t len, bool) {
    if (s_notifyTarget) s_notifyTarget->onNotifyData(data, len);
}
}  // namespace

NimbleBmsClient::NimbleBmsClient()
    : parser_([this](const Data& d) { if (userCb_) userCb_(d); }) {
    s_notifyTarget = this;
}

NimbleBmsClient::~NimbleBmsClient() {
    if (s_notifyTarget == this) s_notifyTarget = nullptr;
    disconnect();
}

void NimbleBmsClient::begin() {
    NimBLEDevice::init("");
    NimBLEDevice::setPower(ESP_PWR_LVL_P6);
    NimBLEDevice::setMTU(247);

    scan_ = NimBLEDevice::getScan();
    static ScanCb cb(*this);
    scan_->setScanCallbacks(&cb, false);
    scan_->setActiveScan(true);
    scan_->setInterval(100);
    scan_->setWindow(99);

    Serial.println("[BLE] Initialized");
}

void NimbleBmsClient::clearCandidates() {
    portENTER_CRITICAL(&mux_);
    candidates_.clear();
    portEXIT_CRITICAL(&mux_);
}

void NimbleBmsClient::appendCandidate(const Candidate& c) {
    portENTER_CRITICAL(&mux_);
    if (candidates_.size() < config::kMaxCandidates) {
        candidates_.push_back(c);
    }
    portEXIT_CRITICAL(&mux_);
}

int NimbleBmsClient::candidateCount() const {
    portENTER_CRITICAL(&mux_);
    int n = (int)candidates_.size();
    portEXIT_CRITICAL(&mux_);
    return n;
}

const Candidate& NimbleBmsClient::candidateAt(int idx) const {
    return candidates_.at(idx);
}

void NimbleBmsClient::startScan(const char* defaultMac, const char* lastMac) {
    Serial.println("[BLE] Starting discovery");
    disconnect();
    if (!scan_) return;
    if (scan_->isScanning()) scan_->stop();

    clearCandidates();
    defaultMac_ = defaultMac ? defaultMac : "";
    lastMac_    = lastMac    ? lastMac    : "";
    parser_.reset();

    scan_->start(0, false);
}

void NimbleBmsClient::stopScan() {
    // Кандидаты сохраняются: tryEnterSelecting() читает их после stop.
    if (scan_ && scan_->isScanning()) scan_->stop();
}

bool NimbleBmsClient::isScanning() const {
    return scan_ && scan_->isScanning();
}

void NimbleBmsClient::sortCandidates() {
    portENTER_CRITICAL(&mux_);
    auto rank = [](const Candidate& c) -> int {
        if (c.isLastConnected) return 2;
        if (c.isDefault)       return 1;
        return 0;
    };
    std::sort(candidates_.begin(), candidates_.end(),
        [&](const Candidate& a, const Candidate& b) {
            int ra = rank(a), rb = rank(b);
            if (ra != rb) return ra > rb;
            return a.rssi > b.rssi;
        });
    portEXIT_CRITICAL(&mux_);
}

bool NimbleBmsClient::connectByMac(const char* mac) {
    if (!mac || strlen(mac) != 17) return false;

    NimBLEAddress pub{std::string(mac), 0};
    if (tryConnect(pub)) return true;
    delay(300);

    NimBLEAddress rnd{std::string(mac), 1};
    if (tryConnect(rnd)) return true;
    return false;
}

bool NimbleBmsClient::tryConnect(const NimBLEAddress& addr) {
    const std::string s = addr.toString().c_str();
    Serial.printf("[BLE] Testing %s\n", s.c_str());

    client_ = NimBLEDevice::createClient();
    if (!client_) return false;

    if (!client_->connect(addr, config::kBleConnectTimeout)) {
        Serial.println("[BLE] Connect failed / timeout");
        disconnect();
        return false;
    }

    auto* svc = client_->getService(config::kJbdServiceUuid);
    if (!svc) { Serial.println("[BLE] No FF00"); disconnect(); return false; }

    notify_ = svc->getCharacteristic(config::kJbdNotifyUuid);
    write_  = svc->getCharacteristic(config::kJbdWriteUuid);
    if (!notify_ || !write_) { disconnect(); return false; }

    if (!notify_->canNotify()) { disconnect(); return false; }
    if (!write_->canWrite() && !write_->canWriteNoResponse()) { disconnect(); return false; }

    if (!notify_->subscribe(true, notifyTrampoline)) { disconnect(); return false; }

    Serial.println("[BLE] JBD identified");
    delay(50);
    writeCommand(config::kCmdBasic, sizeof(config::kCmdBasic));
    return true;
}

void NimbleBmsClient::disconnect() {
    Serial.println("[BLE] Disconnecting");
    notify_ = nullptr;
    write_  = nullptr;
    if (client_) {
        if (client_->isConnected()) client_->disconnect();
        NimBLEDevice::deleteClient(client_);
        client_ = nullptr;
    }
    parser_.reset();
}

bool NimbleBmsClient::isConnected() const {
    return client_ && client_->isConnected();
}

void NimbleBmsClient::writeCommand(const uint8_t* buf, size_t len) {
    if (!write_) return;
    if (write_->canWriteNoResponse() && write_->writeValue(buf, len, false)) return;
    if (write_->canWrite()            && write_->writeValue(buf, len, true))  return;
    Serial.println("[BLE] Write failed");
}

void NimbleBmsClient::requestData() {
    if (!isConnected()) return;
    writeCommand(config::kCmdBasic, sizeof(config::kCmdBasic));
}

void NimbleBmsClient::onNotifyData(uint8_t* data, size_t length) {
    parser_.feed(data, length);
}

}  // namespace bms