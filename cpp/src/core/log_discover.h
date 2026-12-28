#pragma once
#include "types.h"
#include <string>
#include <vector>

namespace cs2log {

class LogDiscover {
public:
    static bool IsPwaLogFile(const std::string& filepath);
    static bool IsConsoleLogFile(const std::string& filepath);
    static bool IsSupportedLogFile(const std::string& filepath);
    static bool LooksLikeCsgoDir(const std::string& dir);

    static std::vector<std::string> ListPwaLogs(const std::string& dir);
    static std::vector<std::string> ListSupportedLogs(const std::string& dir);

    static DiscoverResult DiscoverCsgoLogDir();
    static ValidateResult ValidateLogDir(const std::string& rawPath);
    static LogDiagnostics InspectSteamLaunchOptions();
};

} // namespace cs2log
