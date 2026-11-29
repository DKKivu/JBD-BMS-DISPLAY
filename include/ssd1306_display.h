#pragma once
#include "display.h"

namespace bms {

class SSD1306Display : public IDisplay {
public:
    SSD1306Display() = default;

    void begin() override;
    void showMessage(const char* l1,
                     const char* l2 = "",     // ← добавить
                     const char* l3 = "") override;   // ← добавить
    void showDashboard(const Data& data) override;
    void showCandidateList(const CandidateView* items,
                           int count, int selectedIdx) override;

private:
    float dvdX_  = 97.0f;
    float dvdY_  = 52.0f;
    float dvdVX_ = 2.0f;
    float dvdVY_ = 0.8f;
};

}  // namespace bms