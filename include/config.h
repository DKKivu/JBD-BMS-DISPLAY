#pragma once
#include <cstdint>
#include <cstddef>

namespace config {

// ---- Legacy OLED pins (unused on CYD, kept for compatibility) ----
inline constexpr uint8_t  kOledSda    = 6;
inline constexpr uint8_t  kOledScl    = 7;
inline constexpr uint8_t  kOledAddr   = 0x3C;
inline constexpr int8_t   kOledReset  = -1;

// ---- CYD pins (CHANGED from ESP32-C3) ----
inline constexpr uint8_t  kButtonMain = 0;   // was 4  -> CYD BOOT/GPIO0 (single button reused)
inline constexpr uint8_t  kButtonBoot = 0;   // was 9  -> CYD BOOT/GPIO0
inline constexpr uint8_t  kLedPin     = 4;   // was 8  -> CYD red LED (active-LOW)

// ---- Screen ----
inline constexpr int      kScreenWidth  = 320;
inline constexpr int      kScreenHeight = 240;

// ---- JBD BLE UUIDs / command ----
inline constexpr const char* kJbdServiceUuid = "ff00";
inline constexpr const char* kJbdNotifyUuid  = "ff01";
inline constexpr const char* kJbdWriteUuid   = "ff02";
inline constexpr const char* kDefaultMac     = "aa:c2:37:08:76:5d";

inline constexpr uint8_t kCmdBasic[] = { 0xDD, 0xA5, 0x03, 0x00, 0xFF, 0xFD, 0x77 };

// ---- Scan / poll / retry (unchanged values from your repo) ----
inline constexpr uint32_t kScanTimeoutMs     = 20000;
inline constexpr uint32_t kScanSettleMs      = 1500;
inline constexpr uint32_t kRequestIntervalMs = 3000;
inline constexpr uint32_t kDataTimeoutMs     = 15000;
inline constexpr uint32_t kButtonDebounceMs  = 40;
inline constexpr uint32_t kLongPressMs       = 2000;
inline constexpr uint32_t kBleConnectTimeout = 5000;
inline constexpr uint32_t kRetryDelayMs      = 3000;
inline constexpr uint32_t kDashboardFpsMs    = 100;
inline constexpr uint8_t  kMaxRetryAttempts  = 10;
inline constexpr std::size_t kMaxCandidates  = 12;

inline constexpr float    kBatteryCapacityAh = 100.0f;

// ---- NVS (last MAC) ----
inline constexpr const char* kNvsNamespace  = "jbd";
inline constexpr const char* kNvsKeyLastMac = "lastMac";

// =====================================================================
//  NEW — required by lvgl_display.cpp / app.cpp on CYD
// =====================================================================

// Touch calibration (NVS-persisted)
inline constexpr char     kNvsTouchNamespace[] = "touch";
inline constexpr char     kNvsTouchKey[]       = "cal";
inline constexpr uint8_t  kCalTouchSize        = 15;
inline constexpr uint32_t kCalTouchColorFg     = 0xFFFF;
inline constexpr uint32_t kCalTouchColorBg     = 0x0000;
inline constexpr bool     kTouchForceCalibrate = false;

// 2-second touch long-press
inline constexpr uint32_t kLongPressScanMs = 2000;

// Security deadline + error banner
inline constexpr uint32_t kConnectDeadlineMs = 30000;
inline constexpr uint32_t kErrorDisplayMs    = 3000;

} // namespace config