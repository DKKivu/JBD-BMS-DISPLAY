#include "lvgl_display.h"
#include "config.h"
#include <cstring>

namespace bms {

LVGLDisplay::LVGLDisplay() {}

/* ------------------------------------------------------------------ */
/*  Initialization                                                    */
/* ------------------------------------------------------------------ */
void LVGLDisplay::begin() {
    lv_init();
    lv_tick_set_cb(&LVGLDisplay::tick_get_cb);

    tft.init();
    tft.setRotation(1);                     // Landscape 320×240

    // --- Manual backlight drive (safety net) ---
    // Belt-and-braces: TFT_eSPI normally drives TFT_BL during init(), but
    // on some CYD batches the internal handling does not engage for the
    // ST7789 variant. Driving the pin explicitly guarantees the LED
    // string is powered regardless.
    pinMode(TFT_BL, OUTPUT);
    digitalWrite(TFT_BL, TFT_BACKLIGHT_ON);

    tft.fillScreen(TFT_BLACK);

    /* ---- display driver ---- */
    disp = lv_display_create(320, 240);
    lv_display_set_flush_cb(disp, &LVGLDisplay::disp_flush);
    static lv_color_t draw_buf1[320 * 10];
    lv_display_set_buffers(disp, draw_buf1, NULL,
                           sizeof(draw_buf1),
                           LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_user_data(disp, this);

    /* ---- touch driver ---- */
    touch_indev = lv_indev_create();
    lv_indev_set_type(touch_indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(touch_indev, &LVGLDisplay::touch_read);
    lv_indev_set_user_data(touch_indev, this);

    /* ---- screens ---- */
    createDashboardUI();
    createCandidateUI();
    createMessageUI();

    lv_screen_load(scr_main);
}

uint32_t LVGLDisplay::tick_get_cb() { return millis(); }

void LVGLDisplay::disp_flush(lv_display_t* d,
                             const lv_area_t* area,
                             uint8_t* px_map) {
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
    lv_timer_handler();
}

/* ------------------------------------------------------------------ */
/*  Dashboard screen                                                  */
/* ------------------------------------------------------------------ */
void LVGLDisplay::createDashboardUI() {
    scr_main = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr_main, lv_color_black(), 0);

    lv_obj_t* title = lv_label_create(scr_main);
    lv_label_set_text(title, "JBD BMS MONITOR");
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 10);

    /* SOC arc */
    arc_soc = lv_arc_create(scr_main);
    lv_obj_set_size(arc_soc, 100, 100);
    lv_obj_align(arc_soc, LV_ALIGN_TOP_LEFT, 20, 50);
    lv_arc_set_range(arc_soc, 0, 100);
    lv_arc_set_value(arc_soc, 0);
    lv_obj_set_style_arc_color(arc_soc, lv_color_hex(0x00FF00), LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(arc_soc, 10, LV_PART_INDICATOR);

    lbl_soc_arc = lv_label_create(scr_main);
    lv_label_set_text(lbl_soc_arc, "0%");
    lv_obj_set_style_text_color(lbl_soc_arc, lv_color_white(), 0);
    lv_obj_set_style_text_font(lbl_soc_arc, &lv_font_montserrat_20, 0);
    lv_obj_align_to(lbl_soc_arc, arc_soc, LV_ALIGN_CENTER, 0, 0);

    /* Value grid */
    const int col_x[] = {150, 240};
    const int row_y[] = {60, 120, 180};

    auto make_block = [&](int col, int row,
                          const char* caption,
                          lv_obj_t*& out) {
        lv_obj_t* t = lv_label_create(scr_main);
        lv_label_set_text(t, caption);
        lv_obj_set_style_text_color(t, lv_color_hex(0xAAAAAA), 0);
        lv_obj_set_style_text_font(t, &lv_font_montserrat_14, 0);
        lv_obj_set_pos(t, col_x[col], row_y[row]);

        out = lv_label_create(scr_main);
        lv_label_set_text(out, "--");
        lv_obj_set_style_text_color(out, lv_color_white(), 0);
        lv_obj_set_style_text_font(out, &lv_font_montserrat_20, 0);
        lv_obj_set_pos(out, col_x[col], row_y[row] + 20);
    };

    make_block(0, 0, "Voltage", lbl_voltage);
    make_block(1, 0, "Current", lbl_current);
    make_block(0, 1, "Power",   lbl_power);
    make_block(1, 1, "Temp",    lbl_temp);
    make_block(0, 2, "Cycles",  lbl_cycles);
}

/* ------------------------------------------------------------------ */
/*  Candidate list screen                                             */
/* ------------------------------------------------------------------ */
void LVGLDisplay::createCandidateUI() {
    scr_candidates = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr_candidates, lv_color_black(), 0);

    lv_obj_t* title = lv_label_create(scr_candidates);
    lv_label_set_text(title, "Select BMS");
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 10);

    list_container = lv_obj_create(scr_candidates);
    lv_obj_set_size(list_container, 300, 180);
    lv_obj_align(list_container, LV_ALIGN_BOTTOM_MID, 0, -10);
    lv_obj_set_flex_flow(list_container, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(list_container, 6, 0);
    lv_obj_set_style_pad_row(list_container, 4, 0);
    lv_obj_set_style_bg_color(list_container, lv_color_hex(0x111111), 0);
    lv_obj_set_style_border_width(list_container, 0, 0);
}

/* ------------------------------------------------------------------ */
/*  Message screen                                                    */
/* ------------------------------------------------------------------ */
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

/* ------------------------------------------------------------------ */
/*  IDisplay interface                                                */
/* ------------------------------------------------------------------ */
void LVGLDisplay::showMessage(const char* l1,
                              const char* l2,
                              const char* l3) {
    lv_label_set_text(lbl_msg_l1, l1 ? l1 : "");
    lv_label_set_text(lbl_msg_l2, l2 ? l2 : "");
    lv_label_set_text(lbl_msg_l3, l3 ? l3 : "");
    lv_screen_load(scr_message);
}

void LVGLDisplay::showDashboard(const Data& d) {
    if (!d.valid) return;

    lv_label_set_text_fmt(lbl_voltage, "%.2f V", d.voltage);
    lv_label_set_text_fmt(lbl_current, "%.2f A", d.current);
    lv_label_set_text_fmt(lbl_power,   "%.1f W", d.power);
    lv_label_set_text_fmt(lbl_temp,    "%.1f °C", d.temperature);
    lv_label_set_text_fmt(lbl_cycles,  "%d",    d.cycles);

    lv_arc_set_value(arc_soc, d.soc);
    lv_label_set_text_fmt(lbl_soc_arc, "%d%%", d.soc);

    lv_screen_load(scr_main);
}

void LVGLDisplay::showCandidateList(const CandidateView* items,
                                    int count,
                                    int selectedIdx) {
    lv_obj_clean(list_container);

    for (int i = 0; i < count; ++i) {
        lv_obj_t* btn = lv_button_create(list_container);
        lv_obj_set_width(btn, lv_pct(100));
        lv_obj_set_height(btn, 32);

        char buf[40];
        snprintf(buf, sizeof(buf), "%s  (%d dBm)",
                 items[i].mac, (int)items[i].rssi);

        lv_obj_t* lbl = lv_label_create(btn);
        lv_label_set_text(lbl, buf);
        lv_obj_center(lbl);

        if (i == selectedIdx) {
            lv_obj_set_style_bg_color(btn, lv_color_hex(0xFFAA00), 0);
            lv_obj_set_style_text_color(lbl, lv_color_black(), 0);
        }
    }

    lv_screen_load(scr_candidates);
}

} // namespace bms