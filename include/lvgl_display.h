#pragma once
#include "display.h"
#include <lvgl.h>
#include <TFT_eSPI.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <functional>

SemaphoreHandle_t lvglGetMutex();

namespace bms {

class LVGLDisplay : public IDisplay {
public:
    LVGLDisplay();
    void begin() override;
    void showMessage(const char* l1, const char* l2 = "", const char* l3 = "") override;
    void showDashboard(const Data& data) override;
    void showCandidateList(const CandidateView* items, int count, int selectedIdx) override;
    void showStartScreen() override;
    void showScanningUI() override;
    void updateScanStatus(int candidateCount) override;
    void showConnectingScreen(const char* mac) override;
    void showWaitingForDataScreen(const char* mac) override;
    void forceRender() override;

    void lvglTick();

    void setScanCallback(std::function<void()> cb)       { onScan_ = std::move(cb); }
    void setCancelCallback(std::function<void()> cb)     { onCancel_ = std::move(cb); }
    void setConnectCallback(std::function<void(int)> cb) { onConnect_ = std::move(cb); }
    void setSelectCallback(std::function<void(int)> cb)  { onSelect_ = std::move(cb); }
    void setLongPressCallback(std::function<void()> cb)  { onLongPress_ = std::move(cb); }
    void setStartCallback(std::function<void()> cb)      { onStart_ = std::move(cb); }
    void setDemoCallback(std::function<void()> cb)       { onDemo_ = std::move(cb); }
    void setRescanCallback(std::function<void()> cb)     { onRescan_ = std::move(cb); }

private:
    TFT_eSPI      tft;
    lv_display_t* disp        = nullptr;
    lv_indev_t*   touch_indev = nullptr;

    uint16_t calData[5] = {0};
    void     loadOrCalibrateTouch();

    lv_obj_t* scr_start       = nullptr;
    lv_obj_t* scr_scanning    = nullptr;
    lv_obj_t* scr_connecting  = nullptr;
    lv_obj_t* scr_main        = nullptr;
    lv_obj_t* scr_candidates  = nullptr;
    lv_obj_t* scr_message     = nullptr;

    lv_obj_t* lbl_scan_count    = nullptr;
    lv_obj_t* spinner_connect   = nullptr;
    lv_obj_t* lbl_connect_title = nullptr;
    lv_obj_t* lbl_connect_mac   = nullptr;

    lv_obj_t* arc_soc       = nullptr;
    lv_obj_t* lbl_soc_arc   = nullptr;
    lv_obj_t* lbl_voltage   = nullptr;
    lv_obj_t* lbl_current   = nullptr;
    lv_obj_t* lbl_power     = nullptr;
    lv_obj_t* lbl_temp      = nullptr;
    lv_obj_t* lbl_cycles    = nullptr;
    lv_obj_t* lbl_cells     = nullptr;
    lv_obj_t* lbl_ntc       = nullptr;
    lv_obj_t* lbl_rem_ah    = nullptr;
    lv_obj_t* lbl_nom_ah    = nullptr;

    // Power-over-time chart (adaptive Y range in WATTS)
    lv_obj_t*          chart_pow_            = nullptr;
    lv_chart_series_t* chart_ser_            = nullptr;
    uint32_t           last_chart_sample_at_ = 0;
    uint32_t           last_chart_decay_at_  = 0;
    float              chart_peak_w_         = 50.0f;
    int32_t            chart_range_w_        = 100;

    lv_obj_t* list_container = nullptr;
    lv_obj_t* lbl_msg_l1     = nullptr;
    lv_obj_t* lbl_msg_l2     = nullptr;
    lv_obj_t* lbl_msg_l3     = nullptr;

    std::function<void()>    onScan_;
    std::function<void()>    onCancel_;
    std::function<void(int)> onConnect_;
    std::function<void(int)> onSelect_;
    std::function<void()>    onLongPress_;
    std::function<void()>    onStart_;
    std::function<void()>    onDemo_;
    std::function<void()>    onRescan_;

    static void disp_flush(lv_display_t* disp, const lv_area_t* area, uint8_t* px_map);
    static void touch_read(lv_indev_t* indev, lv_indev_data_t* data);
    static uint32_t tick_get_cb();

    void createStartUI();
    void createScanningUI();
    void createConnectingUI();
    void createDashboardUI();
    void createCandidateUI();
    void createMessageUI();

    static void event_scan_cb(lv_event_t* e);
    static void event_cancel_cb(lv_event_t* e);
    static void event_rescan_cb(lv_event_t* e);
    static void event_candidate_cb(lv_event_t* e);
    static void event_candidate_long_cb(lv_event_t* e);
    static void event_long_press_cb(lv_event_t* e);
    static void event_start_cb(lv_event_t* e);
    static void event_demo_cb(lv_event_t* e);
};

} // namespace bms