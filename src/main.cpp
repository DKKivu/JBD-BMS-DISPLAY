#include "config.h"
#include "button.h"
#include "lvgl_display.h"
#include "nimble_bms_client.h"
#include "last_mac_store.h"
#include "app.h"
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>

static bms::LVGLDisplay             g_display;
static bms::NimbleBmsClient         g_client;
static bms::PreferencesLastMacStore g_store;
static bms::Button                  g_bootButton(config::kButtonBoot,
                                                 config::kButtonDebounceMs,
                                                 config::kLongPressMs);

static bms::Application g_app(g_client, g_display, g_store,
                              g_bootButton, g_bootButton,
                              config::kLedPin);

static void lvgl_task(void*) {
    SemaphoreHandle_t m = lvglGetMutex();
    Serial.println("[LVGL] task started");
    for (;;) {
        // *** Use RECURSIVE take/give to match Lock class ***
        if (m && xSemaphoreTakeRecursive(m, pdMS_TO_TICKS(50)) == pdTRUE) {
            lv_timer_handler();
            xSemaphoreGiveRecursive(m);
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}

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

    xTaskCreatePinnedToCore(lvgl_task, "lvgl", 8192, nullptr, 2, nullptr, 0);
}

void loop() {
    g_app.loop();
    delay(10);
}