#include "config.h"
#include "button.h"
#include "lvgl_display.h"
#include "nimble_bms_client.h"
#include "last_mac_store.h"
#include "app.h"

static bms::LVGLDisplay             g_display;
static bms::NimbleBmsClient         g_client;
static bms::PreferencesLastMacStore g_store;
static bms::Button                  g_bootButton(config::kButtonBoot,
                                                 config::kButtonDebounceMs,
                                                 config::kLongPressMs);

static bms::Application g_app(g_client, g_display, g_store,
                              g_bootButton, g_bootButton,
                              config::kLedPin);

void setup() {
    Serial.begin(115200);
    delay(500);
    g_app.begin();

    g_display.setStartCallback    ([]()      { g_app.requestStart();         });
    g_display.setDemoCallback     ([]()      { g_app.requestDemo();          });
    g_display.setScanCallback     ([]()      { g_app.requestScan();          });
    g_display.setRescanCallback   ([]()      { g_app.requestRescan();        });
    g_display.setCancelCallback   ([]()      { g_app.requestCancel();        });
    g_display.setSelectCallback   ([](int i) { g_app.requestSelect(i);       });
    g_display.setConnectCallback  ([](int i) { g_app.requestConnect(i);      });
    g_display.setLongPressCallback([]()      { g_app.requestPrimaryAction(); });
}

void loop() {
    g_app.loop();
    g_display.lvglTick();
}