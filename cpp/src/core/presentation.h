#pragma once
#include "types.h"
#include <string>
#include <vector>

namespace cs2log {

class MatchPresentation {
public:
    static std::string MapZh(const std::string& code);
    static std::string ModeLabel(const std::string& mode);
    static std::string FormatModeWithSource(const MatchRecord& m);
    static std::string SourceLabel(const std::string& source);
    static std::string SdrRegionLabel(const std::string& dc);
    static std::string VprofZh(const std::string& name);
    static const std::vector<std::string>& VprofOrder();

    static std::string FmtDur(int sec);
    static std::string FmtNum(const std::optional<double>& v, int digits);
    static std::string FmtNum(double v, int digits);
    static std::string FmtNumInt(const std::optional<int>& v);
    static std::string FmtShortTime(const std::string& iso);
    static std::string FmtMilestoneTime(const std::string& s);
    static std::string FmtDisplayModeSimple(const std::string& mode);
    static std::string FmtDisplayModeRaw(const std::string& mode);

    static bool IsRecentMatch(const MatchRecord& m);
    static StatusInfo GetShortStatus(const MatchRecord& m);
    static std::string GetPlainAlertLine(const MatchRecord& m);
    static std::string BuildShortTextSummary(const MatchRecord& m, const HardwareInfo* hw = nullptr);
    static std::string BuildAiPrompt(const MatchRecord& m, const HardwareInfo* hw = nullptr);
};

} // namespace cs2log
