#pragma once
#include "bms_types.h"
#include "bms_data.h"
#include "ble_client.h"          // for Candidate

namespace bms {

using CandidateView = Candidate;

class IDisplay {
public:
    virtual ~IDisplay() = default;

    virtual void begin() = 0;

    virtual void showMessage(const char* l1,
                             const char* l2 = "",
                             const char* l3 = "") = 0;

    virtual void showDashboard(const Data& data) = 0;

    virtual void showCandidateList(const CandidateView* items,
                                   int count,
                                   int selectedIdx) = 0;

    // Optional methods (default no-op)
    virtual void showStartScreen() {}
    virtual void showScanningUI() {}
    virtual void updateScanStatus(int /*count*/) {}
    virtual void showConnectingScreen(const char* /*mac*/) {}
    virtual void showWaitingForDataScreen(const char* /*mac*/) {}

    // Force an immediate flush to the panel.
    // Needed before any blocking call, otherwise the "CONNECTING"
    // screen won't be visible until connectByMac() returns.
    virtual void forceRender() {}
};

} // namespace bms