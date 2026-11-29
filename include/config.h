#pragma once
#include <cstdint>
#include <cstddef>

namespace config {

inline constexpr uint8_t kOledSda    = 6;
inline constexpr uint8_t kOledScl    = 7;
inline constexpr uint8_t kOledAddr   = 0x3C;
inline constexpr int8_t  kOledReset  = -1;
inline constexpr uint8_t kButtonMain = 4;
inline constexpr uint8_t kButtonBoot = 9;
inline constexpr uint8_t kLedPin     = 8;

inline constexpr int kScreenWidth  = 128;
inline constexpr int kScreenHeight = 64;

inline constexpr const char* kJbdServiceUuid = "ff00";
inline constexpr const char* kJbdNotifyUuid  = "ff01";
inline constexpr const char* kJbdWriteUuid   = "ff02";
inline constexpr const char* kDefaultMac     = "aa:c2:37:08:76:5d";

inline constexpr uint8_t kCmdBasic[] = {
    0xDD, 0xA5, 0x03, 0x00, 0xFF, 0xFD, 0x77
};

inline constexpr uint32_t kScanTimeoutMs      = 20000;
inline constexpr uint32_t kScanSettleMs       = 1500;
inline constexpr uint32_t kRequestIntervalMs  = 3000;
inline constexpr uint32_t kDataTimeoutMs      = 15000;
inline constexpr uint32_t kButtonDebounceMs   = 40;
inline constexpr uint32_t kLongPressMs        = 2000;
inline constexpr uint32_t kBleConnectTimeout  = 5000;
inline constexpr uint32_t kRetryDelayMs       = 3000;
inline constexpr uint32_t kDashboardFpsMs     = 100;
inline constexpr uint8_t  kMaxRetryAttempts   = 10;

inline constexpr std::size_t kMaxCandidates = 12;

inline constexpr float kBatteryCapacityAh = 100.0f;

inline constexpr const char* kNvsNamespace  = "jbd";
inline constexpr const char* kNvsKeyLastMac = "lastMac";

}  // namespace config