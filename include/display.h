#pragma once
#include "bms_types.h"     // CandidateView
#include "bms_data.h"      // Data

namespace bms {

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

    // ---- Optional methods (default no-op) ----
    virtual void showStartScreen() {}                 // START / DEMO screen
    virtual void showScanningUI() {}                  // dedicated scanning screen
    virtual void updateScanStatus(int /*count*/) {}   // live "Found: N"
};

} // namespace bms