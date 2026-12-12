#pragma once
#include <cstdint>
#include <array>
#include <string>
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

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

    // Touch-action wrappers
    void requestStart();
    void requestDemo();
    void requestScan();
    void requestRescan();
    void requestCancel();
    void requestSelect(int idx);
    void requestConnect(int idx);
    void requestPrimaryAction();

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

    // ───── FreeRTOS BLE worker ─────
    QueueHandle_t  bleConnectQueue_       = nullptr;
    QueueHandle_t  bleConnectResultQueue_ = nullptr;
    volatile bool  abortConnectRequested_ = false;

    static void bleWorkerTaskEntry(void* param);
    void        bleWorkerLoop();
    void        processConnectResult();

    std::array<CandidateView, config::kMaxCandidates> views_;

    void setState(SystemState s);
    void handleButtons(bool shortPress, bool longPress);

    void startScan();
    void stopScan();
    bool tryEnterSelecting();
    void drawCandidateList();
    void connectToSelected();

    void enterRetry(const char* why);
    void performRetry();

    void checkConnection();
    void checkConnectDeadline();
    void abortConnectSession(const char* why);
    void checkDataTimeout();
    void requestDataPeriodically();
    void updateLed();
    void drawDashboardIfDue();

    void checkBootMacResetHold();
    void resetStoredMac();

    void exitDemo();
    void updateDemoData();

    void onDataReceived(const Data& d);
};

}  // namespace bms