#pragma once
#include "display.h"
#include <lvgl.h>
#include <TFT_eSPI.h>

namespace bms {

class LVGLDisplay : public IDisplay {
public:
    LVGLDisplay();
    void begin() override;
    void showMessage(const char* l1,
                     const char* l2 = "",
                     const char* l3 = "") override;
    void showDashboard(const Data& data) override;
    void showCandidateList(const CandidateView* items,
                           int count,
                           int selectedIdx) override;

    void lvglTick();  // Call from loop()

private:
    TFT_eSPI     tft;
    lv_display_t* disp = nullptr;
    lv_indev_t*   touch_indev = nullptr;

    lv_obj_t* scr_main = nullptr;
    lv_obj_t* scr_candidates = nullptr;
    lv_obj_t* scr_message = nullptr;

    lv_obj_t* arc_soc = nullptr;
    lv_obj_t* lbl_soc_arc = nullptr;
    lv_obj_t* lbl_voltage = nullptr;
    lv_obj_t* lbl_current = nullptr;
    lv_obj_t* lbl_power = nullptr;
    lv_obj_t* lbl_temp = nullptr;
    lv_obj_t* lbl_cycles = nullptr;

    lv_obj_t* list_container = nullptr;

    lv_obj_t* lbl_msg_l1 = nullptr;
    lv_obj_t* lbl_msg_l2 = nullptr;
    lv_obj_t* lbl_msg_l3 = nullptr;

    static void disp_flush(lv_display_t* disp,
                           const lv_area_t* area,
                           uint8_t* px_map);
    static void touch_read(lv_indev_t* indev,
                           lv_indev_data_t* data);
    static uint32_t tick_get_cb();

    void createDashboardUI();
    void createCandidateUI();
    void createMessageUI();
};

} // namespace bms