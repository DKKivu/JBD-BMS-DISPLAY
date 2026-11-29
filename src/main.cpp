#include <Arduino.h>

#include "config.h"
#include "button.h"
#include "ssd1306_display.h"
#include "nimble_bms_client.h"
#include "last_mac_store.h"
#include "app.h"

static bms::SSD1306Display         g_display;
static bms::NimbleBmsClient        g_client;
static bms::PreferencesLastMacStore g_store;
static bms::Button                 g_mainButton(config::kButtonMain,
                                                config::kButtonDebounceMs,
                                                config::kLongPressMs);
static bms::Button                 g_bootButton(config::kButtonBoot,
                                                config::kButtonDebounceMs,
                                                config::kLongPressMs);

static bms::Application g_app(g_client, g_display, g_store,
                              g_mainButton, g_bootButton, config::kLedPin);

void setup() {
    Serial.begin(115200);
    delay(500);
    g_app.begin();
}

void loop() {
    g_app.loop();
}