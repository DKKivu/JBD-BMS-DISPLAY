#include "bms_types.h"

namespace bms {

const char* stateName(SystemState s) {
    switch (s) {
        case SystemState::Start:        return "START";
        case SystemState::Idle:         return "IDLE";
        case SystemState::Scanning:     return "SCANNING";
        case SystemState::Selecting:    return "SELECTING";
        case SystemState::Connecting:   return "CONNECTING";
        case SystemState::Connected:    return "CONNECTED";
        case SystemState::Data:         return "DATA";
        case SystemState::Retrying:     return "RETRYING";
        case SystemState::Disconnected: return "DISCONNECTED";
    }
    return "UNKNOWN";
}

}  // namespace bms