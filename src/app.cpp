#include "app.h"
#include "config.h"
#include <Arduino.h>
#include <cstring>

namespace bms {

Application::Application(IBMSClient&    client,
                         IDisplay&      display,
                         ILastMacStore& store,
                         Button&        mainBtn,
                         Button&        bootBtn,
                         uint8_t        ledPin)
    : client_(client), display_(display), store_(store),
      mainBtn_(mainBtn), bootBtn_(bootBtn), ledPin_(ledPin) {}

void Application::begin() {
    Serial.println();
    Serial.println("==============================");
    Serial.println(" JBD BMS MONITOR");
    Serial.println(" CYD ESP32 + ST7789 + LVGL");
    Serial.println("==============================");

    // CYD red LED on GPIO4 is ACTIVE-LOW: HIGH = off, LOW = on
    pinMode(ledPin_, OUTPUT);
    digitalWrite(ledPin_, HIGH);   // start with LED off

    mainBtn_.begin();
    bootBtn_.begin();
    display_.begin();
    client_.begin();
    client_.setDataCallback([this](const Data& d) { onDataReceived(d); });

    lastMac_ = store_.load();
    setState(SystemState::Idle);

    if (!lastMac_.empty()) {
        Serial.printf("[SYSTEM] Auto-connect to %s\n", lastMac_.c_str());
        display_.showMessage("JBD MONITOR", "RECONNECTING", lastMac_.c_str());
        autoConnect_ = true;
        startScan();
    } else {
        display_.showMessage("JBD MONITOR", "READY", "PRESS BTN/BOOT TO SCAN");
        Serial.println("[SYSTEM] No last device. Press BOOT (GPIO0) to scan");
    }
}

void Application::loop() {
    mainBtn_.update();
    bootBtn_.update();
    updateLed();

    const bool shortPress = mainBtn_.consumeShortPress() || bootBtn_.consumeShortPress();
    const bool longPress  = mainBtn_.consumeLongPress()  || bootBtn_.consumeLongPress();

    handleButtons(shortPress, longPress);

    checkConnection();
    checkDataTimeout();
    requestDataPeriodically();
    drawDashboardIfDue();

    delay(10);
}

void Application::setState(SystemState s) {
    SystemState prev;
    portENTER_CRITICAL(&mux_);
    prev = state_;
    if (prev == s) { portEXIT_CRITICAL(&mux_); return; }
    state_ = s;
    portEXIT_CRITICAL(&mux_);

    Serial.printf("[STATE] %s -> %s\n", stateName(prev), stateName(s));

    switch (s) {
        case SystemState::Idle:
            display_.showMessage("JBD MONITOR", "SCAN STOPPED", "PRESS TO SCAN");
            break;
        case SystemState::Scanning:
            display_.showMessage("JBD MONITOR", "SCANNING BLE", "PRESS TO CANCEL");
            break;
        case SystemState::Selecting:
            drawCandidateList();
            break;
        case SystemState::Disconnected:
            display_.showMessage("DISCONNECTED", "PRESS TO SCAN");
            break;
        default:
            break;
    }
}

void Application::handleButtons(bool shortPress, bool longPress) {
    SystemState s;
    portENTER_CRITICAL(&mux_);
    s = state_;
    portEXIT_CRITICAL(&mux_);

    switch (s) {
        case SystemState::Idle:
        case SystemState::Disconnected:
            if (shortPress) startScan();
            break;

        case SystemState::Scanning:
            if (shortPress) {
                autoConnect_ = false;
                stopScan();
            } else if (!tryEnterSelecting()) {
                if (millis() - scanStartedAt_ >= config::kScanTimeoutMs &&
                    client_.candidateCount() == 0) {
                    autoConnect_ = false;
                    stopScan();
                    display_.showMessage("NO JBD FOUND", "SCAN FINISHED", "PRESS TO RETRY");
                }
            }
            break;

        case SystemState::Selecting:
            if (shortPress) {
                int n = client_.candidateCount();
                if (n > 0) {
                    selectIndex_ = (selectIndex_ + 1) % n;
                    drawCandidateList();
                }
            }
            if (longPress) connectToSelected();
            break;

        case SystemState::Retrying:
            if (shortPress) {
                retryCount_ = 0;
                setState(SystemState::Disconnected);
            } else if (millis() - retryScheduledAt_ >= config::kRetryDelayMs) {
                performRetry();
            }
            break;

        case SystemState::Connected:
        case SystemState::Data:
            if (shortPress) startScan();
            break;

        default:
            break;
    }
}

void Application::startScan() {
    client_.disconnect();
    selectIndex_ = 0;
    client_.startScan(config::kDefaultMac, lastMac_.c_str());

    scanStartedAt_   = millis();
    settleStartedAt_ = millis();
    setState(SystemState::Scanning);
}

void Application::stopScan() {
    client_.stopScan();
    autoConnect_ = false;
    setState(SystemState::Idle);
}

bool Application::tryEnterSelecting() {
    if (millis() - settleStartedAt_ < config::kScanSettleMs) return false;

    const int n = client_.candidateCount();
    if (n == 0) {
        settleStartedAt_ = millis();
        return false;
    }

    client_.stopScan();
    client_.sortCandidates();
    selectIndex_ = 0;
    setState(SystemState::Selecting);

    const bool autoConnectToTop = autoConnect_ &&
                                  n > 0 &&
                                  client_.candidateAt(0).isLastConnected;
    autoConnect_ = false;

    if (autoConnectToTop) {
        Serial.println("[AUTO] Reconnecting to last device");
        connectToSelected();
    }
    return true;
}

void Application::drawCandidateList() {
    const int n = client_.candidateCount();
    for (int i = 0; i < n && i < (int)views_.size(); i++) {
        const auto& c = client_.candidateAt(i);
        strncpy(views_[i].mac, c.mac, sizeof(views_[i].mac) - 1);
        views_[i].mac[17]         = '\0';
        views_[i].rssi            = c.rssi;
        views_[i].isDefault       = c.isDefault;
        views_[i].isLastConnected = c.isLastConnected;
    }
    display_.showCandidateList(views_.data(), n, selectIndex_);
}

void Application::connectToSelected() {
    if (selectIndex_ >= client_.candidateCount()) return;
    const char* mac = client_.candidateAt(selectIndex_).mac;
    if (attemptConnect(mac)) return;

    display_.showMessage("CONNECT FAILED", mac, "TRY ANOTHER");
    delay(1000);
    setState(SystemState::Selecting);
}

bool Application::attemptConnect(const char* mac) {
    if (client_.isConnected()) client_.disconnect();

    setState(SystemState::Connecting);
    display_.showMessage("CONNECTING", mac, "CHECKING JBD");

    if (!client_.connectByMac(mac)) {
        Serial.printf("[BLE] Connect to %s failed\n", mac);
        return false;
    }

    if (lastMac_ != mac) {
        store_.save(mac);
        lastMac_ = mac;
    }

    lastRequestAt_ = millis();

    bool haveData;
    portENTER_CRITICAL(&mux_);
    haveData = lastData_.valid;
    portEXIT_CRITICAL(&mux_);

    setState(haveData ? SystemState::Data : SystemState::Connected);
    display_.showMessage("JBD FOUND", "CONNECTED", mac);
    return true;
}

void Application::enterRetry(const char* why) {
    Serial.printf("[RETRY] entered: %s\n", why);
    client_.disconnect();
    retryCount_       = 0;
    retryScheduledAt_ = millis();
    setState(SystemState::Retrying);

    char buf[24];
    snprintf(buf, sizeof(buf), "RETRY 0/%u", config::kMaxRetryAttempts);
    display_.showMessage("RECONNECTING", lastMac_.c_str(), buf);
}

void Application::performRetry() {
    if (retryCount_ >= config::kMaxRetryAttempts || lastMac_.empty()) {
        Serial.println("[RETRY] gave up");
        setState(SystemState::Disconnected);
        return;
    }
    retryCount_++;

    char buf[24];
    snprintf(buf, sizeof(buf), "RETRY %u/%u", retryCount_, config::kMaxRetryAttempts);
    Serial.printf("[RETRY] #%u/%u -> %s\n",
                  retryCount_, config::kMaxRetryAttempts, lastMac_.c_str());
    display_.showMessage("RECONNECTING", lastMac_.c_str(), buf);

    if (attemptConnect(lastMac_.c_str())) {
        Serial.println("[RETRY] success");
        retryCount_ = 0;
        return;
    }

    Serial.println("[RETRY] failed, will retry");
    setState(SystemState::Retrying);
    retryScheduledAt_ = millis();
}

void Application::checkConnection() {
    SystemState s;
    portENTER_CRITICAL(&mux_);
    s = state_;
    portEXIT_CRITICAL(&mux_);

    if (s != SystemState::Connected && s != SystemState::Data) return;
    if (client_.isConnected()) return;

    Serial.println("[BLE] Connection lost");
    if (!lastMac_.empty()) {
        enterRetry("link lost");
    } else {
        client_.disconnect();
        setState(SystemState::Disconnected);
    }
}

void Application::checkDataTimeout() {
    SystemState s;
    uint32_t last;
    portENTER_CRITICAL(&mux_);
    s    = state_;
    last = lastDataAt_;
    portEXIT_CRITICAL(&mux_);

    if (s != SystemState::Data && s != SystemState::Connected) return;
    if (millis() - last <= config::kDataTimeoutMs) return;

    Serial.println("[BMS] Data timeout");
    if (!lastMac_.empty()) {
        enterRetry("data timeout");
    } else {
        client_.disconnect();
        setState(SystemState::Disconnected);
    }
}

void Application::requestDataPeriodically() {
    SystemState s;
    portENTER_CRITICAL(&mux_);
    s = state_;
    portEXIT_CRITICAL(&mux_);

    if (s != SystemState::Connected && s != SystemState::Data) return;
    if (!client_.isConnected()) return;
    if (millis() - lastRequestAt_ < config::kRequestIntervalMs) return;

    lastRequestAt_ = millis();
    client_.requestData();
    Serial.println("[BLE] Request sent");
}

void Application::onDataReceived(const Data& d) {
    bool becameData = false;
    portENTER_CRITICAL(&mux_);
    lastData_   = d;
    lastDataAt_ = millis();
    if (state_ == SystemState::Connected) {
        state_     = SystemState::Data;
        becameData = true;
    }
    portEXIT_CRITICAL(&mux_);

    if (becameData) {
        Serial.printf("[STATE] %s -> %s\n",
                      stateName(SystemState::Connected),
                      stateName(SystemState::Data));
    }
}

void Application::drawDashboardIfDue() {
    if (millis() - lastDashboardAt_ < config::kDashboardFpsMs) return;

    SystemState s;
    Data snapshot;
    portENTER_CRITICAL(&mux_);
    s        = state_;
    snapshot = lastData_;
    portEXIT_CRITICAL(&mux_);

    if (s != SystemState::Data) return;

    lastDashboardAt_ = millis();
    display_.showDashboard(snapshot);
}

void Application::updateLed() {
    static uint32_t lastBlink = 0;
    static bool     ledState  = false;

    SystemState s;
    portENTER_CRITICAL(&mux_);
    s = state_;
    portEXIT_CRITICAL(&mux_);

    // CYD red LED on GPIO4 is ACTIVE-LOW: LOW = on, HIGH = off
    const bool blink = (s == SystemState::Scanning ||
                        s == SystemState::Connecting ||
                        s == SystemState::Retrying);
    if (blink) {
        if (millis() - lastBlink >= 500) {
            ledState = !ledState;
            digitalWrite(ledPin_, ledState);
            lastBlink = millis();
        }
    } else if (s == SystemState::Data) {
        digitalWrite(ledPin_, LOW);    // steady on
    } else {
        digitalWrite(ledPin_, HIGH);   // off
    }
}

}  // namespace bms