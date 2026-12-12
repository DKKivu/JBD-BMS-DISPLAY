#include "lvgl_display.h"
#include "config.h"
#include <Preferences.h>
#include <cstdio>
#include <cstring>

namespace {

// Recursive mutex: LVGL event handlers run INSIDE lv_timer_handler, while the
// mutex is already held. A non-recursive mutex deadlocks every UI update
// triggered from a touch callback. Recursive mutex fixes that.
SemaphoreHandle_t s_lvgl_mutex = nullptr;

class Lock {
    bool ok_ = false;
public:
    explicit Lock(uint32_t ms = 500) {
        ok_ = (s_lvgl_mutex != nullptr) &&
              (xSemaphoreTakeRecursive(s_lvgl_mutex, pdMS_TO_TICKS(ms)) == pdTRUE);
    }
    ~Lock() { if (ok_) xSemaphoreGiveRecursive(s_lvgl_mutex); }
    operator bool() const { return ok_; }
};

} // namespace

SemaphoreHandle_t lvglGetMutex() { return s_lvgl_mutex; }

namespace bms {

LVGLDisplay::LVGLDisplay() {}

void LVGLDisplay::loadOrCalibrateTouch() {
    Preferences prefs;
    prefs.begin(config::kNvsTouchNamespace, false);

    const size_t want = sizeof(calData);
    const size_t have = prefs.getBytesLength(config::kNvsTouchKey);
    bool ok = false;

    if (!config::kTouchForceCalibrate && have == want) {
        if (prefs.getBytes(config::kNvsTouchKey, calData, want) == want) {
            ok = true;
            Serial.printf("[TOUCH] Loaded calibration: %u %u %u %u %u\n",
                          calData[0], calData[1], calData[2], calData[3], calData[4]);
        }
    }

    if (!ok) {
        Serial.println("[TOUCH] No saved calibration - starting calibration");
        tft.fillScreen(TFT_BLACK);
        tft.setTextDatum(MC_DATUM);
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.setTextSize(2);
        tft.drawString("TOUCH CALIBRATION", tft.width()/2, 40);
        tft.setTextSize(1);
        tft.drawString("Touch each crosshair", tft.width()/2, 80);
        delay(800);

        tft.calibrateTouch(calData,
                           config::kCalTouchColorFg,
                           config::kCalTouchColorBg,
                           config::kCalTouchSize);

        prefs.putBytes(config::kNvsTouchKey, calData, want);
        Serial.printf("[TOUCH] Calibration saved: %u %u %u %u %u\n",
                      calData[0], calData[1], calData[2], calData[3], calData[4]);
    }

    prefs.end();
    tft.setTouch(calData);
}

void LVGLDisplay::begin() {
    // *** Recursive mutex - see comment at top ***
    if (!s_lvgl_mutex) s_lvgl_mutex = xSemaphoreCreateRecursiveMutex();

    lv_init();
    lv_tick_set_cb(&LVGLDisplay::tick_get_cb);

    tft.init();
    tft.setRotation(1);
    pinMode(TFT_BL, OUTPUT);
    digitalWrite(TFT_BL, TFT_BACKLIGHT_ON);
    tft.fillScreen(TFT_BLACK);

    loadOrCalibrateTouch();

    disp = lv_display_create(320, 240);
    lv_display_set_flush_cb(disp, &LVGLDisplay::disp_flush);
    static lv_color_t draw_buf1[320 * 10];
    lv_display_set_buffers(disp, draw_buf1, NULL,
                           sizeof(draw_buf1),
                           LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_user_data(disp, this);

    touch_indev = lv_indev_create();
    lv_indev_set_type(touch_indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(touch_indev, &LVGLDisplay::touch_read);
    lv_indev_set_user_data(touch_indev, this);
    lv_indev_set_long_press_time(touch_indev, config::kLongPressScanMs);
    lv_indev_set_scroll_limit(touch_indev, 30);

    createStartUI();
    createScanningUI();
    createConnectingUI();
    createDashboardUI();
    createCandidateUI();
    createMessageUI();

    // *** Candidate screen: NO long-press handler here ***
    // Long-press on scr_candidates / list_container bubbles up from the
    // button and aborts the connect we just started. Only per-row
    // LONG_PRESSED handlers connect. Holding empty area does nothing.
    lv_obj_add_event_cb(scr_start,       &LVGLDisplay::event_long_press_cb,
                        LV_EVENT_LONG_PRESSED, this);
    lv_obj_add_event_cb(scr_scanning,    &LVGLDisplay::event_long_press_cb,
                        LV_EVENT_LONG_PRESSED, this);
    lv_obj_add_event_cb(scr_connecting,  &LVGLDisplay::event_long_press_cb,
                        LV_EVENT_LONG_PRESSED, this);
    lv_obj_add_event_cb(scr_main,        &LVGLDisplay::event_long_press_cb,
                        LV_EVENT_LONG_PRESSED, this);
    lv_obj_add_event_cb(scr_message,     &LVGLDisplay::event_long_press_cb,
                        LV_EVENT_LONG_PRESSED, this);
    // scr_candidates and list_container: intentionally NOT registered.

    lv_screen_load(scr_start);
}

uint32_t LVGLDisplay::tick_get_cb() { return millis(); }

void LVGLDisplay::disp_flush(lv_display_t* d, const lv_area_t* area, uint8_t* px_map) {
    LVGLDisplay* self = (LVGLDisplay*)lv_display_get_user_data(d);
    const uint32_t w = area->x2 - area->x1 + 1;
    const uint32_t h = area->y2 - area->y1 + 1;
    self->tft.startWrite();
    self->tft.setAddrWindow(area->x1, area->y1, w, h);
    self->tft.pushColors((uint16_t*)px_map, w * h, true);
    self->tft.endWrite();
    lv_display_flush_ready(d);
}

void LVGLDisplay::touch_read(lv_indev_t* indev, lv_indev_data_t* data) {
    LVGLDisplay* self = (LVGLDisplay*)lv_indev_get_user_data(indev);
    uint16_t x, y;
    if (self->tft.getTouch(&x, &y)) {
        data->point.x = x;
        data->point.y = y;
        data->state   = LV_INDEV_STATE_PRESSED;
    } else {
        data->state   = LV_INDEV_STATE_RELEASED;
    }
}

void LVGLDisplay::lvglTick() {
    Lock lk(200);
    if (!lk) return;
    lv_timer_handler();
}

void LVGLDisplay::forceRender() {
    Lock lk(500);
    if (!lk) return;
    if (disp) lv_refr_now(disp);
}

/* ================================================================== */
/*  START screen                                                      */
/* ================================================================== */
void LVGLDisplay::createStartUI() {
    scr_start = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr_start, lv_color_black(), 0);

    lv_obj_t* title = lv_label_create(scr_start);
    lv_label_set_text(title, "JBD BMS MONITOR");
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_28, 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 24);

    lv_obj_t* btn_start = lv_button_create(scr_start);
    lv_obj_set_size(btn_start, 120, 70);
    lv_obj_align(btn_start, LV_ALIGN_CENTER, -72, 22);
    lv_obj_set_style_bg_color(btn_start, lv_color_hex(0x2266CC), 0);
    lv_obj_set_style_radius(btn_start, 8, 0);
    lv_obj_add_event_cb(btn_start, &LVGLDisplay::event_start_cb, LV_EVENT_CLICKED, this);
    lv_obj_t* lbl_start = lv_label_create(btn_start);
    lv_label_set_text(lbl_start, "START");
    lv_obj_set_style_text_font(lbl_start, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(lbl_start, lv_color_white(), 0);
    lv_obj_center(lbl_start);

    lv_obj_t* btn_demo = lv_button_create(scr_start);
    lv_obj_set_size(btn_demo, 120, 70);
    lv_obj_align(btn_demo, LV_ALIGN_CENTER, 72, 22);
    lv_obj_set_style_bg_color(btn_demo, lv_color_hex(0xCC8822), 0);
    lv_obj_set_style_radius(btn_demo, 8, 0);
    lv_obj_add_event_cb(btn_demo, &LVGLDisplay::event_demo_cb, LV_EVENT_CLICKED, this);
    lv_obj_t* lbl_demo = lv_label_create(btn_demo);
    lv_label_set_text(lbl_demo, "DEMO");
    lv_obj_set_style_text_font(lbl_demo, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(lbl_demo, lv_color_white(), 0);
    lv_obj_center(lbl_demo);

    lv_obj_t* hint = lv_label_create(scr_start);
    lv_label_set_text(hint, "START = scan BLE   |   DEMO = preview");
    lv_obj_set_style_text_color(hint, lv_color_hex(0x888888), 0);
    lv_obj_set_style_text_font(hint, &lv_font_montserrat_14, 0);
    lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -12);
}

void LVGLDisplay::showStartScreen() {
    Lock lk;
    if (!lk) return;
    lv_screen_load(scr_start);
}

/* ================================================================== */
/*  SCANNING screen                                                   */
/* ================================================================== */
void LVGLDisplay::createScanningUI() {
    scr_scanning = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr_scanning, lv_color_black(), 0);

    lv_obj_t* title = lv_label_create(scr_scanning);
    lv_label_set_text(title, "SCANNING BLE...");
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_28, 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 20);

    lbl_scan_count = lv_label_create(scr_scanning);
    lv_label_set_text(lbl_scan_count, "Found: 0 device(s)");
    lv_obj_set_style_text_color(lbl_scan_count, lv_color_hex(0x00CCFF), 0);
    lv_obj_set_style_text_font(lbl_scan_count, &lv_font_montserrat_20, 0);
    lv_obj_align(lbl_scan_count, LV_ALIGN_CENTER, 0, -20);

    lv_obj_t* btn_rescan = lv_button_create(scr_scanning);
    lv_obj_set_size(btn_rescan, 130, 54);
    lv_obj_align(btn_rescan, LV_ALIGN_BOTTOM_LEFT, 12, -16);
    lv_obj_set_style_bg_color(btn_rescan, lv_color_hex(0x22AA22), 0);
    lv_obj_set_style_radius(btn_rescan, 6, 0);
    lv_obj_add_event_cb(btn_rescan, &LVGLDisplay::event_rescan_cb, LV_EVENT_CLICKED, this);
    lv_obj_t* lbl_r = lv_label_create(btn_rescan);
    lv_label_set_text(lbl_r, "RESCAN");
    lv_obj_set_style_text_font(lbl_r, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(lbl_r, lv_color_white(), 0);
    lv_obj_center(lbl_r);

    lv_obj_t* btn_cancel = lv_button_create(scr_scanning);
    lv_obj_set_size(btn_cancel, 130, 54);
    lv_obj_align(btn_cancel, LV_ALIGN_BOTTOM_RIGHT, -12, -16);
    lv_obj_set_style_bg_color(btn_cancel, lv_color_hex(0xCC2222), 0);
    lv_obj_set_style_radius(btn_cancel, 6, 0);
    lv_obj_add_event_cb(btn_cancel, &LVGLDisplay::event_cancel_cb, LV_EVENT_CLICKED, this);
    lv_obj_t* lbl_c = lv_label_create(btn_cancel);
    lv_label_set_text(lbl_c, "CANCEL");
    lv_obj_set_style_text_font(lbl_c, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(lbl_c, lv_color_white(), 0);
    lv_obj_center(lbl_c);
}

void LVGLDisplay::showScanningUI() {
    Lock lk;
    if (!lk) return;
    if (lbl_scan_count) lv_label_set_text(lbl_scan_count, "Found: 0 device(s)");
    lv_screen_load(scr_scanning);
}

void LVGLDisplay::updateScanStatus(int candidateCount) {
    Lock lk;
    if (!lk) return;
    if (!lbl_scan_count) return;
    lv_label_set_text_fmt(lbl_scan_count, "Found: %d device(s)", candidateCount);
}

/* ================================================================== */
/*  CONNECTING screen                                                 */
/* ================================================================== */
void LVGLDisplay::createConnectingUI() {
    scr_connecting = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr_connecting, lv_color_hex(0x0A1A2A), 0);

    lbl_connect_title = lv_label_create(scr_connecting);
    lv_label_set_text(lbl_connect_title, "CONNECTING...");
    lv_obj_set_style_text_color(lbl_connect_title, lv_color_white(), 0);
    lv_obj_set_style_text_font(lbl_connect_title, &lv_font_montserrat_28, 0);
    lv_obj_align(lbl_connect_title, LV_ALIGN_TOP_MID, 0, 30);

    spinner_connect = lv_spinner_create(scr_connecting);
    lv_obj_set_size(spinner_connect, 90, 90);
    lv_obj_align(spinner_connect, LV_ALIGN_CENTER, 0, -10);
    lv_spinner_set_anim_params(spinner_connect, 1000, 60);

    lbl_connect_mac = lv_label_create(scr_connecting);
    lv_label_set_text(lbl_connect_mac, "");
    lv_obj_set_style_text_color(lbl_connect_mac, lv_color_hex(0x88AACC), 0);
    lv_obj_set_style_text_font(lbl_connect_mac, &lv_font_montserrat_14, 0);
    lv_obj_align(lbl_connect_mac, LV_ALIGN_BOTTOM_MID, 0, -30);
}

void LVGLDisplay::showConnectingScreen(const char* mac) {
    Lock lk;
    if (!lk) return;
    if (lbl_connect_title) lv_label_set_text(lbl_connect_title, "CONNECTING...");
    if (lbl_connect_mac)   lv_label_set_text(lbl_connect_mac, mac ? mac : "");
    lv_screen_load(scr_connecting);
}

void LVGLDisplay::showWaitingForDataScreen(const char* mac) {
    Lock lk;
    if (!lk) return;
    if (lbl_connect_title) lv_label_set_text(lbl_connect_title, "WAITING FOR DATA...");
    if (lbl_connect_mac)   lv_label_set_text(lbl_connect_mac, mac ? mac : "");
    lv_screen_load(scr_connecting);
}

/* ================================================================== */
/*  Dashboard                                                         */
/* ================================================================== */
void LVGLDisplay::createDashboardUI() {
    scr_main = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr_main, lv_color_black(), 0);

    lv_obj_t* title = lv_label_create(scr_main);
    lv_label_set_text(title, "JBD BMS");
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 8, 6);

    lv_obj_t* btn_scan = lv_button_create(scr_main);
    lv_obj_set_size(btn_scan, 80, 30);
    lv_obj_align(btn_scan, LV_ALIGN_TOP_RIGHT, -8, 4);
    lv_obj_set_style_bg_color(btn_scan, lv_color_hex(0x2266CC), 0);
    lv_obj_add_event_cb(btn_scan, &LVGLDisplay::event_scan_cb, LV_EVENT_CLICKED, this);
    lv_obj_t* lbl_scan = lv_label_create(btn_scan);
    lv_label_set_text(lbl_scan, "SCAN");
    lv_obj_center(lbl_scan);

    arc_soc = lv_arc_create(scr_main);
    lv_obj_set_size(arc_soc, 80, 80);
    lv_obj_align(arc_soc, LV_ALIGN_TOP_LEFT, 8, 55);
    lv_arc_set_range(arc_soc, 0, 100);
    lv_arc_set_value(arc_soc, 0);
    lv_obj_set_style_arc_color(arc_soc, lv_color_hex(0x00FF00), LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(arc_soc, 8, LV_PART_INDICATOR);
    lv_obj_set_clickable(arc_soc, false);

    lbl_soc_arc = lv_label_create(scr_main);
    lv_label_set_text(lbl_soc_arc, "0%");
    lv_obj_set_style_text_color(lbl_soc_arc, lv_color_white(), 0);
    lv_obj_set_style_text_font(lbl_soc_arc, &lv_font_montserrat_20, 0);
    lv_obj_align_to(lbl_soc_arc, arc_soc, LV_ALIGN_CENTER, 0, 0);

    const int col_x[] = {100, 172, 244};
    const int row_y[] = {40, 108, 176};
    auto make_block = [&](int col, int row, const char* caption, lv_obj_t*& out) {
        lv_obj_t* t = lv_label_create(scr_main);
        lv_label_set_text(t, caption);
        lv_obj_set_style_text_color(t, lv_color_hex(0xAAAAAA), 0);
        lv_obj_set_style_text_font(t, &lv_font_montserrat_14, 0);
        lv_obj_set_pos(t, col_x[col], row_y[row]);
        lv_obj_set_clickable(t, false);

        out = lv_label_create(scr_main);
        lv_label_set_text(out, "--");
        lv_obj_set_style_text_color(out, lv_color_white(), 0);
        lv_obj_set_style_text_font(out, &lv_font_montserrat_20, 0);
        lv_obj_set_pos(out, col_x[col], row_y[row] + 18);
        lv_obj_set_clickable(out, false);
    };
    make_block(0, 0, "Volt",   lbl_voltage);
    make_block(1, 0, "Amps",   lbl_current);
    make_block(2, 0, "Watts",  lbl_power);
    make_block(0, 1, "Temp",   lbl_temp);
    make_block(1, 1, "Cycles", lbl_cycles);
    make_block(2, 1, "Cells",  lbl_cells);
    make_block(0, 2, "Rem",    lbl_rem_ah);
    make_block(1, 2, "Nom",    lbl_nom_ah);
    make_block(2, 2, "NTC",    lbl_ntc);

    lv_obj_t* hint = lv_label_create(scr_main);
    lv_label_set_text(hint, "hold 2s = back/scan");
    lv_obj_set_style_text_color(hint, lv_color_hex(0x666666), 0);
    lv_obj_set_style_text_font(hint, &lv_font_montserrat_14, 0);
    lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -2);
    lv_obj_set_clickable(hint, false);
}

/* ================================================================== */
/*  Candidate list — fixed layout + no parent LONG_PRESSED            */
/* ================================================================== */
void LVGLDisplay::createCandidateUI() {
    scr_candidates = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr_candidates, lv_color_black(), 0);
    lv_obj_set_scrollbar_mode(scr_candidates, LV_SCROLLBAR_MODE_OFF);

    // Title y=6, ~22px tall (ends ~28)
    lv_obj_t* title = lv_label_create(scr_candidates);
    lv_label_set_text(title, "Select BMS");
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 6);

    // Sub-hint y=30, ~14px tall (ends ~44)
    lv_obj_t* sub = lv_label_create(scr_candidates);
    lv_label_set_text(sub, "tap row = select   |   hold row = connect");
    lv_obj_set_style_text_color(sub, lv_color_hex(0x888888), 0);
    lv_obj_set_style_text_font(sub, &lv_font_montserrat_14, 0);
    lv_obj_align(sub, LV_ALIGN_TOP_MID, 0, 30);
    lv_obj_set_clickable(sub, false);

    // *** Create list_container FIRST so buttons draw on top of it ***
    list_container = lv_obj_create(scr_candidates);
    lv_obj_set_size(list_container, 304, 152);   // y=46 .. y=198
    lv_obj_align(list_container, LV_ALIGN_TOP_MID, 0, 46);
    lv_obj_set_flex_flow(list_container, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(list_container, 4, 0);
    lv_obj_set_style_pad_row(list_container, 4, 0);
    lv_obj_set_style_bg_color(list_container, lv_color_hex(0x101010), 0);
    lv_obj_set_style_border_width(list_container, 0, 0);
    lv_obj_set_scroll_dir(list_container, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(list_container, LV_SCROLLBAR_MODE_ACTIVE);
    lv_obj_set_scrollable(list_container, true);
    lv_obj_set_scroll_snap_y(list_container, LV_SCROLL_SNAP_NONE);

    // Now create buttons (drawn after list_container → on top)
    lv_obj_t* btn_rescan = lv_button_create(scr_candidates);
    lv_obj_set_size(btn_rescan, 90, 34);
    lv_obj_align(btn_rescan, LV_ALIGN_BOTTOM_LEFT, 8, -8);   // y=198..232
    lv_obj_set_style_bg_color(btn_rescan, lv_color_hex(0x22AA22), 0);
    lv_obj_add_event_cb(btn_rescan, &LVGLDisplay::event_rescan_cb, LV_EVENT_CLICKED, this);
    lv_obj_t* lbl_r = lv_label_create(btn_rescan);
    lv_label_set_text(lbl_r, "RESCAN");
    lv_obj_center(lbl_r);

    lv_obj_t* btn_cancel = lv_button_create(scr_candidates);
    lv_obj_set_size(btn_cancel, 90, 34);
    lv_obj_align(btn_cancel, LV_ALIGN_BOTTOM_RIGHT, -8, -8); // y=198..232
    lv_obj_set_style_bg_color(btn_cancel, lv_color_hex(0xCC2222), 0);
    lv_obj_add_event_cb(btn_cancel, &LVGLDisplay::event_cancel_cb, LV_EVENT_CLICKED, this);
    lv_obj_t* lbl_c = lv_label_create(btn_cancel);
    lv_label_set_text(lbl_c, "CANCEL");
    lv_obj_center(lbl_c);
}

/* ================================================================== */
/*  Message screen                                                    */
/* ================================================================== */
void LVGLDisplay::createMessageUI() {
    scr_message = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr_message, lv_color_black(), 0);

    lbl_msg_l1 = lv_label_create(scr_message);
    lv_obj_set_style_text_color(lbl_msg_l1, lv_color_white(), 0);
    lv_obj_set_style_text_font(lbl_msg_l1, &lv_font_montserrat_28, 0);
    lv_obj_align(lbl_msg_l1, LV_ALIGN_CENTER, 0, -50);

    lbl_msg_l2 = lv_label_create(scr_message);
    lv_obj_set_style_text_color(lbl_msg_l2, lv_color_white(), 0);
    lv_obj_set_style_text_font(lbl_msg_l2, &lv_font_montserrat_20, 0);
    lv_obj_align(lbl_msg_l2, LV_ALIGN_CENTER, 0, 10);

    lbl_msg_l3 = lv_label_create(scr_message);
    lv_obj_set_style_text_color(lbl_msg_l3, lv_color_hex(0xAAAAAA), 0);
    lv_obj_set_style_text_font(lbl_msg_l3, &lv_font_montserrat_14, 0);
    lv_obj_align(lbl_msg_l3, LV_ALIGN_CENTER, 0, 60);
}

/* ================================================================== */
/*  IDisplay methods                                                  */
/* ================================================================== */
void LVGLDisplay::showMessage(const char* l1, const char* l2, const char* l3) {
    Lock lk;
    if (!lk) return;
    lv_label_set_text(lbl_msg_l1, l1 ? l1 : "");
    lv_label_set_text(lbl_msg_l2, l2 ? l2 : "");
    lv_label_set_text(lbl_msg_l3, l3 ? l3 : "");
    lv_screen_load(scr_message);
}

void LVGLDisplay::showDashboard(const Data& d) {
    Lock lk;
    if (!lk) return;
    if (!d.valid) return;

    char buf[24];
    snprintf(buf, sizeof(buf), "%.2fV", d.voltage);     lv_label_set_text(lbl_voltage, buf);
    snprintf(buf, sizeof(buf), "%.2fA", d.current);     lv_label_set_text(lbl_current, buf);
    snprintf(buf, sizeof(buf), "%.0fW", d.power);       lv_label_set_text(lbl_power, buf);
    snprintf(buf, sizeof(buf), "%.0f°C", d.temperature);lv_label_set_text(lbl_temp, buf);
    snprintf(buf, sizeof(buf), "%d", (int)d.cycles);    lv_label_set_text(lbl_cycles, buf);
    snprintf(buf, sizeof(buf), "%d", (int)d.cellCount); lv_label_set_text(lbl_cells, buf);
    // TODO: real fields for capacity
    lv_label_set_text(lbl_rem_ah, "--");
    lv_label_set_text(lbl_nom_ah, "--");
    snprintf(buf, sizeof(buf), "%d", (int)d.ntcCount);  lv_label_set_text(lbl_ntc, buf);

    lv_arc_set_value(arc_soc, d.soc);
    snprintf(buf, sizeof(buf), "%d%%", (int)d.soc);     lv_label_set_text(lbl_soc_arc, buf);

    lv_screen_load(scr_main);
}

void LVGLDisplay::showCandidateList(const CandidateView* items, int count, int selectedIdx) {
    Lock lk;
    if (!lk) return;

    lv_obj_t* active = lv_screen_active();
    const bool alreadyHere = (active == scr_candidates);

    lv_obj_clean(list_container);

    for (int i = 0; i < count; ++i) {
        lv_obj_t* btn = lv_button_create(list_container);
        lv_obj_set_width(btn, lv_pct(100));
        lv_obj_set_height(btn, 40);
        lv_obj_set_scrollable(btn, false);
        lv_obj_set_user_data(btn, (void*)(intptr_t)(i + 1));

        lv_obj_add_event_cb(btn, &LVGLDisplay::event_candidate_cb,
                            LV_EVENT_SHORT_CLICKED, this);
        lv_obj_add_event_cb(btn, &LVGLDisplay::event_candidate_long_cb,
                            LV_EVENT_LONG_PRESSED, this);

        char buf[48];
        snprintf(buf, sizeof(buf), "%s  (%d dBm)", items[i].mac, (int)items[i].rssi);
        lv_obj_t* lbl = lv_label_create(btn);
        lv_label_set_text(lbl, buf);
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, 0);
        lv_obj_center(lbl);
        lv_obj_set_clickable(lbl, false);

        if (i == selectedIdx) {
            lv_obj_set_style_bg_color(btn, lv_color_hex(0xFFAA00), 0);
            lv_obj_set_style_text_color(lbl, lv_color_black(), 0);
        } else {
            lv_obj_set_style_bg_color(btn, lv_color_hex(0x333333), 0);
            lv_obj_set_style_text_color(lbl, lv_color_white(), 0);
        }
    }

    if (!alreadyHere) lv_screen_load(scr_candidates);
}

/* ================================================================== */
/*  Event trampolines                                                 */
/* ================================================================== */
void LVGLDisplay::event_scan_cb(lv_event_t* e) {
    auto* s = (LVGLDisplay*)lv_event_get_user_data(e);
    if (s && s->onScan_) s->onScan_();
}

void LVGLDisplay::event_cancel_cb(lv_event_t* e) {
    auto* s = (LVGLDisplay*)lv_event_get_user_data(e);
    Serial.println("[TOUCH] CANCEL tapped");
    if (s && s->onCancel_) s->onCancel_();
}

void LVGLDisplay::event_rescan_cb(lv_event_t* e) {
    auto* s = (LVGLDisplay*)lv_event_get_user_data(e);
    Serial.println("[TOUCH] RESCAN tapped");
    if (s && s->onRescan_) s->onRescan_();
}

void LVGLDisplay::event_candidate_cb(lv_event_t* e) {
    auto* s = (LVGLDisplay*)lv_event_get_user_data(e);
    lv_obj_t* target = lv_event_get_current_target_obj(e);
    if (!target) return;
    int idx = (int)(intptr_t)lv_obj_get_user_data(target) - 1;
    Serial.printf("[TOUCH] candidate TAP idx=%d (select)\n", idx);
    if (s && s->onSelect_ && idx >= 0) s->onSelect_(idx);
}

void LVGLDisplay::event_candidate_long_cb(lv_event_t* e) {
    auto* s = (LVGLDisplay*)lv_event_get_user_data(e);
    lv_obj_t* target = lv_event_get_current_target_obj(e);
    if (!target) return;
    int idx = (int)(intptr_t)lv_obj_get_user_data(target) - 1;
    Serial.printf("[TOUCH] candidate LONG idx=%d (connect)\n", idx);
    if (s && s->onConnect_ && idx >= 0) s->onConnect_(idx);
    // Stop bubbling so parents don't also react
    lv_event_stop_bubbling(e);
}

void LVGLDisplay::event_long_press_cb(lv_event_t* e) {
    auto* s = (LVGLDisplay*)lv_event_get_user_data(e);
    Serial.println("[TOUCH] screen long-press -> primary action");
    if (s && s->onLongPress_) s->onLongPress_();
}

void LVGLDisplay::event_start_cb(lv_event_t* e) {
    auto* s = (LVGLDisplay*)lv_event_get_user_data(e);
    if (s && s->onStart_) s->onStart_();
}

void LVGLDisplay::event_demo_cb(lv_event_t* e) {
    auto* s = (LVGLDisplay*)lv_event_get_user_data(e);
    if (s && s->onDemo_) s->onDemo_();
}

} // namespace bms