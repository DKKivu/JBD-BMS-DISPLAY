// src/main.cpp
#include "config.h"
#include "button.h"
#include "lvgl_display.h"   // <-- Changed from ssd1306_display.h
#include "nimble_bms_client.h"
#include "last_mac_store.h"
#include "app.h"

static bms::LVGLDisplay g_display;   // <-- Changed
static bms::NimbleBmsClient g_client;
static bms::PreferencesLastMacStore g_store;
static bms::Button g_bootButton(config::kButtonBoot,
                                config::kButtonDebounceMs,
                                config::kLongPressMs);

static bms::Application g_app(g_client, g_display, g_store,
                              g_bootButton, g_bootButton,
                              config::kLedPin);

void setup() {
    Serial.begin(115200);
    delay(500);
    g_app.begin();
}

void loop() {
    g_app.loop();
    g_display.lvglTick(); // <-- Add this line to let LVGL process UI events
}