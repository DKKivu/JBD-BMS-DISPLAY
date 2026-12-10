/* include/lv_conf.h — LVGL v9.x */
#ifndef LV_CONF_H
#define LV_CONF_H

/* ---- Color ---- */
#define LV_COLOR_FORMAT_DEFAULT LV_COLOR_FORMAT_RGB565

/* ---- Memory ---- */
#define LV_MEM_SIZE_KILOBYTES   40U

/* ---- OS / Refresh ---- */
#define LV_USE_OS               LV_OS_NONE
#define LV_DEF_REFR_PERIOD      33

/* ---- Logging ---- */
#define LV_USE_LOG              1
#define LV_LOG_LEVEL            LV_LOG_LEVEL_WARN

/* ---- Fonts ---- */
#define LV_FONT_MONTSERRAT_14   1
#define LV_FONT_MONTSERRAT_20   1
#define LV_FONT_MONTSERRAT_28   1
#define LV_FONT_DEFAULT         &lv_font_montserrat_14

/* ---- Widgets ---- */
#define LV_USE_ARC      1
#define LV_USE_BAR      1
#define LV_USE_BUTTON   1
#define LV_USE_LABEL    1
#define LV_USE_LINE     1
#define LV_USE_METER    1
#define LV_USE_CHART    1
/* (lv_list intentionally omitted — we use flex layout instead) */

/* ---- Layouts ---- */
#define LV_USE_FLEX     1
#define LV_USE_GRID     1

/* ---- Themes ---- */
#define LV_USE_THEME_DEFAULT    1
#define LV_THEME_DEFAULT_DARK   1

#endif /* LV_CONF_H */