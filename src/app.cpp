#include "app.h"
#include "config.h"
#include <Arduino.h>
#include <cstring>
#include <cmath>

namespace {

struct BleConnectCmd    { char mac[18]; };
struct BleConnectResult { char mac[18]; bool success; };

} // namespace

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
    Serial.println(" CYD ESP32 + ST7789 + LVGL + FreeRTOS");
    Serial.println("==============================");
    Serial.printf("[SYS] CPU %lu MHz\n", (unsigned long)getCpuFrequencyMhz());

    pinMode(ledPin_, OUTPUT);
    digitalWrite(ledPin_, HIGH);

    mainBtn_.begin();
    bootBtn_.begin();
    display_.begin();
    client_.begin();
    client_.setDataCallback([this](const Data& d) { onDataReceived(d); });

    bleConnectQueue_       = xQueueCreate(2, sizeof(BleConnectCmd));
    bleConnectResultQueue_ = xQueueCreate(2, sizeof(BleConnectResult));

    // Unpinned: scheduler picks the less-loaded core
    xTaskCreate(
        &Application::bleWorkerTaskEntry,
        "ble_worker",
        8192,
        this,
        3,
        nullptr);

    lastMac_ = store_.load();
    setState(SystemState::Idle);
    display_.showStartScreen();

    if (!lastMac_.empty()) {
        Serial.printf("[SYSTEM] Last device remembered: %s\n", lastMac_.c_str());
    } else {
        Serial.println("[SYSTEM] No last device. Tap START or DEMO");
    }
    Serial.println("[SYSTEM] Hold BOOT for 10s to clear saved MAC");
}

void Application::loop() {
    mainBtn_.update();
    bootBtn_.update();

    checkBootMacResetHold();
    updateLed();

    const bool shortPress = mainBtn_.consumeShortPress() || bootBtn_.consumeShortPress();
    const bool longPress  = mainBtn_.consumeLongPress()  || bootBtn_.consumeLongPress();
    handleButtons(shortPress, longPress);

    processConnectResult();

    SystemState sCurr;
    portENTER_CRITICAL(&mux_);
    sCurr = state_;
    portEXIT_CRITICAL(&mux_);
    if (sCurr == SystemState::Scanning &&
        millis() - lastScanStatusUpdate_ > 300) {
        display_.updateScanStatus(client_.candidateCount());
        lastScanStatusUpdate_ = millis();
    }

    checkConnection();
    checkConnectDeadline();
    checkDataTimeout();
    requestDataPeriodically();
    drawDashboardIfDue();

    if (errorPending_ && millis() - errorPendingAt_ >= config::kErrorDisplayMs) {
        errorPending_ = false;
        if (errorReturnToCandidates_ && client_.candidateCount() > 0) {
            errorReturnToCandidates_ = false;
            setState(SystemState::Selecting);
        } else {
            errorReturnToCandidates_ = false;
            display_.showStartScreen();
        }
    }

    delay(10);
}

// ─────────────── Touch-action wrappers ───────────────

void Application::requestStart() {
    Serial.println("[UI] START requested");
    demoMode_     = false;
    errorPending_ = false;
    startScan();
}

void Application::requestDemo() {
    if (demoMode_) return;
    if (client_.isConnected()) return;

    Serial.println("[DEMO] entering demo mode");
    demoMode_      = true;
    demoStartedAt_ = millis();
    errorPending_  = false;
    portENTER_CRITICAL(&mux_);
    connectDeadlineAt_ = 0;
    portEXIT_CRITICAL(&mux_);
    setState(SystemState::Data);
    lastDashboardAt_ = 0;
    updateDemoData();
}

void Application::requestScan() {
    Serial.println("[UI] SCAN requested");
    demoMode_     = false;
    errorPending_ = false;
    startScan();
}

void Application::requestRescan() {
    Serial.println("[UI] RESCAN requested");
    startScan();
    display_.showScanningUI();
    lastScanStatusUpdate_ = 0;
}

void Application::requestCancel() {
    if (demoMode_) { exitDemo(); return; }
    SystemState s;
    portENTER_CRITICAL(&mux_);
    s = state_;
    portEXIT_CRITICAL(&mux_);
    if (s == SystemState::Scanning || s == SystemState::Selecting) {
        autoConnect_ = false;
        stopScan();
    }
}

void Application::requestSelect(int idx) {
    if (idx < 0 || idx >= client_.candidateCount()) return;
    selectIndex_ = idx;
    drawCandidateList();
}

void Application::requestConnect(int idx) {
    if (idx < 0 || idx >= client_.candidateCount()) return;
    selectIndex_ = idx;
    connectToSelected();
}

void Application::requestPrimaryAction() {
    if (demoMode_) { exitDemo(); return; }

    SystemState s;
    portENTER_CRITICAL(&mux_);
    s = state_;
    portEXIT_CRITICAL(&mux_);

    switch (s) {
        case SystemState::Scanning:
            autoConnect_ = false;
            stopScan();
            break;
        case SystemState::Selecting:
            connectToSelected();
            break;
        case SystemState::Connecting:
            abortConnectRequested_ = true;
            portENTER_CRITICAL(&mux_);
            connectDeadlineAt_ = 0;
            state_             = SystemState::Idle;
            portEXIT_CRITICAL(&mux_);
            display_.showStartScreen();
            break;
        case SystemState::Retrying:
            retryCount_ = 0;
            setState(SystemState::Idle);
            break;
        case SystemState::Connected:
        case SystemState::Data:
            startScan();
            break;
        default:
            break;
    }
}

// ─────────────── State machine ───────────────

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
            if (!errorPending_) display_.showStartScreen();
            break;
        case SystemState::Scanning:
            display_.showScanningUI();
            lastScanStatusUpdate_ = 0;
            break;
        case SystemState::Selecting:
            drawCandidateList();
            break;
        case SystemState::Disconnected:
            display_.showMessage("DISCONNECTED", "TAP START TO RETRY");
            break;
        default:
            break;
    }
}

void Application::handleButtons(bool shortPress, bool longPress) {
    if (demoMode_) return;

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
                    display_.showMessage("NO JBD FOUND", "SCAN FINISHED", "TAP START TO RETRY");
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
                setState(SystemState::Idle);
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
    errorPending_ = false;
    client_.disconnect();
    selectIndex_ = 0;
    client_.startScan(config::kDefaultMac, lastMac_.c_str());

    scanStartedAt_        = millis();
    settleStartedAt_      = millis();
    lastScanStatusUpdate_ = 0;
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

    const bool autoConnectToTop = autoConnect_ && n > 0 &&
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

// ─────────────── Async connect ───────────────

void Application::connectToSelected() {
    if (selectIndex_ < 0 || selectIndex_ >= client_.candidateCount()) return;
    const char* mac = client_.candidateAt(selectIndex_).mac;

    if (connectDeadlineAt_ == 0) {
        portENTER_CRITICAL(&mux_);
        connectDeadlineAt_ = millis() + config::kConnectDeadlineMs;
        portEXIT_CRITICAL(&mux_);
        Serial.printf("[DEADLINE] armed for %lums\n",
                      (unsigned long)config::kConnectDeadlineMs);
    }

    setState(SystemState::Connecting);
    display_.showConnectingScreen(mac);
    display_.forceRender();

    BleConnectCmd cmd;
    strncpy(cmd.mac, mac, sizeof(cmd.mac) - 1);
    cmd.mac[17] = '\0';
    abortConnectRequested_ = false;

    if (xQueueSend(bleConnectQueue_, &cmd, 0) != pdTRUE) {
        Serial.println("[BLE] queue full — aborting connect");
        display_.showMessage("CONNECT FAILED", "QUEUE FULL", "TRY ANOTHER");
        errorPending_            = true;
        errorPendingAt_          = millis();
        errorReturnToCandidates_ = true;
    }
}

void Application::processConnectResult() {
    if (!bleConnectResultQueue_) return;

    BleConnectResult res;
    if (xQueueReceive(bleConnectResultQueue_, &res, 0) != pdTRUE) return;

    SystemState s;
    portENTER_CRITICAL(&mux_);
    s = state_;
    portEXIT_CRITICAL(&mux_);

    if (s != SystemState::Connecting) {
        Serial.printf("[BLE] stale result ignored (state=%s)\n", stateName(s));
        if (res.success && client_.isConnected()) client_.disconnect();
        return;
    }

    if (res.success) {
        if (lastMac_ != res.mac) {
            store_.save(res.mac);
            lastMac_ = res.mac;
        }
        lastRequestAt_ = millis();

        bool haveData;
        portENTER_CRITICAL(&mux_);
        haveData = lastData_.valid;
        portEXIT_CRITICAL(&mux_);

        if (haveData) {
            setState(SystemState::Data);
        } else {
            setState(SystemState::Connected);
            display_.showWaitingForDataScreen(res.mac);
            display_.forceRender();
        }
    } else {
        Serial.printf("[BLE] connect failed: %s\n", res.mac);
        display_.showMessage("CONNECT FAILED", res.mac, "TRY ANOTHER");
        display_.forceRender();

        errorPending_            = true;
        errorPendingAt_          = millis();
        errorReturnToCandidates_ = (client_.candidateCount() > 0);

        portENTER_CRITICAL(&mux_);
        connectDeadlineAt_ = 0;
        state_             = SystemState::Idle;
        portEXIT_CRITICAL(&mux_);
    }
}

// ─────────────── BLE worker ───────────────

void Application::bleWorkerTaskEntry(void* param) {
    ((Application*)param)->bleWorkerLoop();
}

void Application::bleWorkerLoop() {
    BleConnectCmd cmd;
    for (;;) {
        if (xQueueReceive(bleConnectQueue_, &cmd, portMAX_DELAY) != pdTRUE) continue;

        Serial.printf("[BLE-WORKER] connect %s\n", cmd.mac);
        const bool ok = client_.connectByMac(cmd.mac);

        if (abortConnectRequested_) {
            Serial.println("[BLE-WORKER] abort requested — disconnecting");
            if (client_.isConnected()) client_.disconnect();
            abortConnectRequested_ = false;
            continue;
        }

        BleConnectResult res;
        strncpy(res.mac, cmd.mac, sizeof(res.mac) - 1);
        res.mac[17] = '\0';
        res.success = ok;
        xQueueSend(bleConnectResultQueue_, &res, portMAX_DELAY);
        Serial.printf("[BLE-WORKER] result %d for %s\n", ok, res.mac);
    }
}

// ─────────────── Connection supervision ───────────────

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
        setState(SystemState::Disconnected);
        return;
    }
    retryCount_++;
    display_.showMessage("RECONNECTING", lastMac_.c_str(), "RETRYING...");

    selectIndex_ = 0;
    connectToSelected();
}

void Application::checkConnection() {
    if (demoMode_) return;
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

void Application::checkConnectDeadline() {
    if (demoMode_) return;

    uint32_t    deadline;
    SystemState s;
    portENTER_CRITICAL(&mux_);
    deadline = connectDeadlineAt_;
    s        = state_;
    portEXIT_CRITICAL(&mux_);

    if (deadline == 0)       return;
    if (millis() < deadline) return;

    if (s == SystemState::Data) {
        portENTER_CRITICAL(&mux_);
        connectDeadlineAt_ = 0;
        portEXIT_CRITICAL(&mux_);
        return;
    }

    if (s != SystemState::Connecting &&
        s != SystemState::Connected  &&
        s != SystemState::Retrying) {
        portENTER_CRITICAL(&mux_);
        connectDeadlineAt_ = 0;
        portEXIT_CRITICAL(&mux_);
        return;
    }

    abortConnectSession("30s timeout");
}

void Application::abortConnectSession(const char* why) {
    Serial.printf("[ABORT] %s\n", why);
    abortConnectRequested_ = true;

    portENTER_CRITICAL(&mux_);
    connectDeadlineAt_ = 0;
    state_             = SystemState::Idle;
    portEXIT_CRITICAL(&mux_);

    retryCount_              = 0;
    autoConnect_             = false;
    errorPending_            = true;
    errorPendingAt_          = millis();
    errorReturnToCandidates_ = (client_.candidateCount() > 0);

    display_.showMessage("CONNECTION FAILED", why,
                         errorReturnToCandidates_ ? "RETURNING TO SELECT"
                                                  : "RETURNING TO TITLE");
}

void Application::checkDataTimeout() {
    if (demoMode_) return;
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
    if (demoMode_) return;
    SystemState s;
    portENTER_CRITICAL(&mux_);
    s = state_;
    portEXIT_CRITICAL(&mux_);

    if (s != SystemState::Connected && s != SystemState::Data) return;
    if (!client_.isConnected()) return;
    if (millis() - lastRequestAt_ < config::kRequestIntervalMs) return;

    lastRequestAt_ = millis();
    client_.requestData();
}

void Application::onDataReceived(const Data& d) {
    if (demoMode_) return;
    bool becameData = false;
    portENTER_CRITICAL(&mux_);
    lastData_   = d;
    lastDataAt_ = millis();
    if (state_ == SystemState::Connected) {
        state_             = SystemState::Data;
        connectDeadlineAt_ = 0;
        becameData         = true;
    }
    portEXIT_CRITICAL(&mux_);

    if (becameData) {
        Serial.println("[STATE] Connected -> Data (deadline disarmed)");
    }
}

void Application::drawDashboardIfDue() {
    if (millis() - lastDashboardAt_ < config::kDashboardFpsMs) return;
    lastDashboardAt_ = millis();

    if (demoMode_) { updateDemoData(); return; }

    SystemState s;
    Data snapshot;
    portENTER_CRITICAL(&mux_);
    s        = state_;
    snapshot = lastData_;
    portEXIT_CRITICAL(&mux_);

    if (s != SystemState::Data) return;
    display_.showDashboard(snapshot);
}

// ─────────────── Demo ───────────────

void Application::exitDemo() {
    if (!demoMode_) return;
    demoMode_     = false;
    errorPending_ = false;
    setState(SystemState::Idle);
    display_.showStartScreen();
}

void Application::updateDemoData() {
    if (!demoMode_) return;
    const float s = (millis() - demoStartedAt_) / 1000.0f;

    Data d{};
    d.valid = true;
    const float phase = s * 0.2f;
    d.current     = 8.0f * sinf(phase);
    d.voltage     = 13.2f + 0.4f * sinf(phase * 1.3f);
    d.power       = d.voltage * d.current;
    d.temperature = 25.0f + 4.0f * sinf(s * 0.1f);

    float socf = 50.0f + 45.0f * sinf(s * 0.05f);
    if (socf < 0)   socf = 0;
    if (socf > 100) socf = 100;
    d.soc = (int)socf;

    d.cycles    = 42;
    d.cellCount = 4;
    d.ntcCount  = 3;

    // Live capacity fields for demo
    d.nominalAh   = config::kBatteryCapacityAh;
    d.remainingAh = d.nominalAh * (d.soc / 100.0f);

    display_.showDashboard(d);
}

// ─────────────── LED ───────────────

void Application::updateLed() {
    if (demoMode_) {
        static uint32_t lastBlink = 0;
        static bool     st        = false;
        if (millis() - lastBlink >= 800) {
            st = !st;
            digitalWrite(ledPin_, st ? LOW : HIGH);
            lastBlink = millis();
        }
        return;
    }

    static uint32_t lastBlink = 0;
    static bool     ledState  = false;

    SystemState s;
    portENTER_CRITICAL(&mux_);
    s = state_;
    portEXIT_CRITICAL(&mux_);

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
        digitalWrite(ledPin_, LOW);
    } else {
        digitalWrite(ledPin_, HIGH);
    }
}

// ─────────────── 10 s BOOT hold = MAC reset ───────────────

void Application::checkBootMacResetHold() {
    static bool     bootWasDown         = false;
    static uint32_t bootDownAt          = 0;
    static bool     veryLongPressFired  = false;

    const bool     bootDown = (digitalRead(config::kButtonBoot) == LOW);
    const uint32_t now      = millis();

    if (bootDown && !bootWasDown) {
        bootDownAt         = now;
        veryLongPressFired = false;
        Serial.printf("[BOOT] hold started (reset in %lums)\n",
                      (unsigned long)config::kVeryLongPressMs);
    }

    if (bootDown && !veryLongPressFired &&
        (now - bootDownAt) >= config::kVeryLongPressMs) {
        veryLongPressFired = true;
        resetStoredMac();
    }

    bootWasDown = bootDown;
}

void Application::resetStoredMac() {
    Serial.println("[BOOT] 10s reached -> MAC reset");
    client_.stopScan();
    if (client_.isConnected()) client_.disconnect();

    store_.clear();
    lastMac_.clear();

    demoMode_     = false;
    errorPending_ = false;
    autoConnect_  = false;
    retryCount_   = 0;
    selectIndex_  = 0;

    portENTER_CRITICAL(&mux_);
    connectDeadlineAt_ = 0;
    state_             = SystemState::Idle;
    portEXIT_CRITICAL(&mux_);

    errorPending_            = true;
    errorPendingAt_          = millis();
    errorReturnToCandidates_ = false;

    display_.showMessage("MAC CLEARED", "READY TO PAIR", "TAP START TO SCAN");
    display_.forceRender();
}

}  // namespace bms