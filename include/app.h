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

private:
    IBMSClient&    client_;
    IDisplay&      display_;
    ILastMacStore& store_;
    Button&        mainBtn_;
    Button&        bootBtn_;
    uint8_t        ledPin_;

    portMUX_TYPE   mux_ = portMUX_INITIALIZER_UNLOCKED;

    // Guarded by mux_ (written from BLE thread, read from main)
    SystemState    state_             = SystemState::Start;
    Data           lastData_;
    uint32_t       lastDataAt_        = 0;

    // Main-thread only
    std::string    lastMac_;
    uint32_t       lastRequestAt_     = 0;
    uint32_t       scanStartedAt_     = 0;
    uint32_t       settleStartedAt_   = 0;
    uint32_t       retryScheduledAt_  = 0;
    uint32_t       lastDashboardAt_   = 0;
    uint8_t        retryCount_        = 0;
    int            selectIndex_       = 0;
    bool           autoConnect_       = false;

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
    void checkDataTimeout();
    void requestDataPeriodically();
    void updateLed();
    void drawDashboardIfDue();

    void onDataReceived(const Data& d);
};

}  // namespace bms