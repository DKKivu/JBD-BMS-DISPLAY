#pragma once

namespace bms {

enum class SystemState {
    Start,
    Idle,
    Scanning,
    Selecting,
    Connecting,
    Connected,
    Data,
    Retrying,
    Disconnected
};

const char* stateName(SystemState s);

}  // namespace bms