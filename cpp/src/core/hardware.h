#pragma once
#include "types.h"
#include <string>

namespace cs2log {

class SystemHardwareReader {
public:
    static HardwareInfo ReadOnce();
    static HardwareFingerprint BuildFingerprint(const HardwareInfo& hw);
    static std::string MapMemoryType(uint8_t code);
    static uint32_t SanitizeSmbiosSpeed(uint32_t raw);
};

} // namespace cs2log
