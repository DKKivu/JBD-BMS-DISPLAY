#pragma once
#include <cstdint>
#include <array>
#include <string>
#include <Arduino.h>

#include "config.h"
#include "bms_types.h"
#include "bms_data.h"
#include "button.h"
#include "display.h"
#include "ble_client.h"
#include "last_mac_store.h"

namespace bms {

class Application {
public:
    Application(IBMSClient&    client,
                IDisplay&      display,
                ILastMacStore& store,
                Button&        mainBtn,
                Button&        bootBtn,
                uint8_t        ledPin);

    void begin();
    void loop();

    // -----------------------------------------------------------------
    //  Touch-action wrappers (called from LVGL event callbacks)
    // -----------------------------------------------------------------
    void requestStart() {
        Serial.println("[UI] START requested");
        demoMode_     = false;
        errorPending_ = false;
        startScan();
    }

    void requestDemo() {
        if (demoMode_) return;
        if (client_.isConnected()) {
            Serial.println("[DEMO] refused: BLE already connected");
            return;
        }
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

    void requestScan() {
        Serial.println("[UI] SCAN requested");
        demoMode_     = false;
        errorPending_ = false;
        startScan();
    }

    void requestRescan() {
        Serial.println("[UI] RESCAN requested");
        startScan();
        display_.showScanningUI();
        lastScanStatusUpdate_ = 0;
    }

    void requestCancel() {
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

    void requestSelect(int idx) {
        if (idx < 0 || idx >= client_.candidateCount()) return;
        Serial.printf("[UI] select candidate %d\n", idx);
        selectIndex_ = idx;
        drawCandidateList();
    }

    void requestConnect(int idx) {
        if (idx < 0 || idx >= client_.candidateCount()) return;
        selectIndex_ = idx;
        connectToSelected();
    }

    void requestPrimaryAction() {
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
                client_.disconnect();
                setState(SystemState::Idle);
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

private:
    IBMSClient&    client_;
    IDisplay&      display_;
    ILastMacStore& store_;
    Button&        mainBtn_;
    Button&        bootBtn_;
    uint8_t        ledPin_;

    portMUX_TYPE   mux_ = portMUX_INITIALIZER_UNLOCKED;

    SystemState    state_             = SystemState::Idle;
    Data           lastData_;
    uint32_t       lastDataAt_        = 0;
    uint32_t       connectDeadlineAt_ = 0;

    std::string    lastMac_;
    uint32_t       lastRequestAt_        = 0;
    uint32_t       scanStartedAt_        = 0;
    uint32_t       settleStartedAt_      = 0;
    uint32_t       retryScheduledAt_     = 0;
    uint32_t       lastDashboardAt_      = 0;
    uint32_t       errorPendingAt_       = 0;
    uint32_t       lastScanStatusUpdate_ = 0;
    uint8_t        retryCount_           = 0;
    int            selectIndex_          = 0;
    bool           autoConnect_          = false;
    bool           errorPending_         = false;
    bool           errorReturnToCandidates_ = false;

    bool           demoMode_      = false;
    uint32_t       demoStartedAt_ = 0;

    std::array<CandidateView, config::kMaxCandidates> views_;

    void setState(SystemState s);
    void handleButtons(bool shortPress, bool longPress);

    void startScan();
    void stopScan();
    bool tryEnterSelecting();
    void drawCandidateList();
    void connectToSelected();
    bool attemptConnect(const char* mac);

    void enterRetry(const char* why);
    void performRetry();

    void checkConnection();
    void checkConnectDeadline();
    void abortConnectSession(const char* why);
    void checkDataTimeout();
    void requestDataPeriodically();
    void updateLed();
    void drawDashboardIfDue();

    void checkBootMacResetHold();    // NEW: 10 s BOOT hold -> MAC reset
    void resetStoredMac();           // NEW: clear NVS + RAM

    void exitDemo();
    void updateDemoData();

    void onDataReceived(const Data& d);
};

}  // namespace bms