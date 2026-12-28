#pragma once
#include "types.h"
#include <string>
#include <vector>

namespace cs2log {

struct AiPromptContext {
    int baseline_count = 0;
    std::string baseline_label;
    std::optional<double> base_avg_fps;
    std::optional<double> base_p1_fps;
    std::optional<double> base_p01_fps;
    std::optional<double> base_present_1s50_ms;
    std::vector<std::string> recent_milestones;
};

class MatchPresentation {
public:
    static std::string MapZh(const std::string& code);
    static std::string ModeLabel(const std::string& mode);
    static std::string FormatModeWithSource(const MatchRecord& m);
    static std::string EffectiveNote(const MatchRecord& m);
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
    static std::string FormatP01GapText(const MatchRecord& m);
    static int P01DropSeverity(const MatchRecord& m);
    static const char* P01TooltipText();

    static bool IsRecentMatch(const MatchRecord& m);
    static StatusInfo GetShortStatus(const MatchRecord& m);
    static std::string GetPlainAlertLine(const MatchRecord& m);
    static std::string BuildShareCardFileName(const MatchRecord& m);
    static std::string BuildShortTextSummary(const MatchRecord& m, const HardwareInfo* hw = nullptr);
    static std::string BuildAiPrompt(const MatchRecord& m, const HardwareInfo* hw = nullptr, const AiPromptContext* ctx = nullptr);
};

} // namespace cs2log
