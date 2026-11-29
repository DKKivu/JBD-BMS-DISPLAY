#pragma once
#include "bms_data.h"

namespace bms {

struct CandidateView {
    char mac[18]         = {0};
    int  rssi            = -999;
    bool isDefault       = false;
    bool isLastConnected = false;
};

class IDisplay {
public:
    virtual ~IDisplay() = default;

    virtual void begin() = 0;
    virtual void showMessage(const char* line1,
                             const char* line2 = "",
                             const char* line3 = "") = 0;
    virtual void showDashboard(const Data& data) = 0;
    virtual void showCandidateList(const CandidateView* items,
                                   int count, int selectedIdx) = 0;
};

}  // namespace bms