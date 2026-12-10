#pragma once
#include <cstdint>

namespace config {

// =====================================================================
//  Pins — CYD (ESP32-2432S028 / 2.4" ST7789)
// =====================================================================
inline constexpr uint8_t  kButtonBoot       = 0;      // CYD BOOT on GPIO0
inline constexpr uint8_t  kButtonMain       = 0;      // same button reused
inline constexpr uint32_t kButtonDebounceMs = 30;
inline constexpr uint32_t kLongPressMs      = 1200;

inline constexpr uint8_t  kLedPin           = 4;      // CYD red LED, active-LOW

// =====================================================================
//  BLE scan
// =====================================================================
inline constexpr uint32_t kScanTimeoutMs    = 6000;   // 6 s scan window
inline constexpr uint32_t kScanSettleMs     = 1500;   // settle before showing candidates
inline constexpr const char* kDefaultMac    = "";   
inline constexpr uint32_t kLongPressScanMs = 2000;   // "" = accept every JBD device

// =====================================================================
//  Connection / retry
// =====================================================================
inline constexpr uint32_t kBleConnectTimeout = 10000; // 10 s per-attempt timeout
inline constexpr uint32_t kRetryDelayMs      = 3000;  // 3 s between retries
inline constexpr uint8_t  kMaxRetryAttempts  = 3;
// =====================================================================
//  Connection deadline & error display
// =====================================================================
inline constexpr uint32_t kConnectDeadlineMs = 30000;   // hard limit: connect attempt → Data
inline constexpr uint32_t kErrorDisplayMs    = 3000;    // how long the error screen stays up

// =====================================================================
//  Polling
// =====================================================================
inline constexpr uint32_t kRequestIntervalMs = 2000;  // request data every 2 s
inline constexpr uint32_t kDataTimeoutMs     = 15000; // give up after 15 s silence
inline constexpr uint32_t kDashboardFpsMs    = 200;   // repaint at 5 FPS

// =====================================================================
//  JBD BLE UUIDs (standard SP04S / BD6A20S family)
// =====================================================================
inline constexpr const char* kJbdServiceUuid = "0000ff00-0000-1000-8000-00805f9b34fb";
inline constexpr const char* kJbdNotifyUuid  = "0000ff01-0000-1000-8000-00805f9b34fb";
inline constexpr const char* kJbdWriteUuid   = "0000ff02-0000-1000-8000-00805f9b34fb";

// =====================================================================
//  JBD command: "read basic info"  (DD A5 03 00 FF FD 77)
// =====================================================================
inline constexpr uint8_t kCmdBasic[] = { 0xDD, 0xA5, 0x03, 0x00, 0xFF, 0xFD, 0x77 };

// =====================================================================
//  NVS (Preferences) storage keys
// =====================================================================
inline constexpr char kNvsNamespace[]  = "jbd_bms";
inline constexpr char kNvsKeyLastMac[] = "last_mac";
inline constexpr uint8_t  kMaxCandidates    = 8;
// =====================================================================
//  Touch calibration
// =====================================================================
inline constexpr char     kNvsTouchNamespace[] = "touch";
inline constexpr char     kNvsTouchKey[]       = "cal";
inline constexpr uint8_t  kCalTouchSize        = 15;    // crosshair size (px)
inline constexpr uint32_t kCalTouchColorFg     = 0xFFFF; // white
inline constexpr uint32_t kCalTouchColorBg     = 0x0000; // black
inline constexpr bool     kTouchForceCalibrate = false;  // true = recalibrate next boot

} // namespace config