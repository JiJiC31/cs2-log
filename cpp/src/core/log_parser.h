#pragma once
#include "types.h"
#include <string>
#include <vector>

namespace cs2log {

class LogParser {
public:
    static bool IsIndividualSteamId(const std::string& sid);
    static std::string ComputeMatchUid(const std::string& endedAt, int totalFrames, double avgFps);
    static std::vector<MatchRecord> ParseLogFile(const std::string& filepath);
};

} // namespace cs2log
