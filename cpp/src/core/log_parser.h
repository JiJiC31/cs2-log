#pragma once
#include "types.h"
#include <string>
#include <vector>

namespace cs2log {

class LogParser {
public:
    static bool IsIndividualSteamId(const std::string& sid);
    static std::string ComputeMatchUid(const std::string& endedAt, int totalFrames, double avgFps);
    // Physics-bounded Adaptive Monotone EVT Log-Tail estimator calibrated and
    // blind-tested on 5 real CapFrameX CS2 captures (~810k frames, end-to-end
    // MAPE 5.9%, active-window MAPE ~3.6%). Maps VProf anchors onto a unified
    // 0.1% tail scale while strictly guaranteeing 0 < p01_est <= p1_fps.
    static std::optional<double> CalcEstimatedP01Fps(double avgFps, double p1Fps,
                                                     std::optional<double> frameP99Ms,
                                                     std::optional<double> frame1s50Ms,
                                                     std::optional<double> frame1s95Ms);
    // Unified cross-FPS severity classification for 0.1% Low drop:
    //   0 = ok, 1 = warn (ratio <= 0.65 && gap >= 40), 2 = bad (ratio <= 0.55 && gap >= 60).
    static int ClassifyP01Severity(double p1Fps, std::optional<double> p01Fps);
    // Recomputes p01_fps_est, anomalies and health_status from raw parsed metrics
    // (used both during fresh log parsing and when loading legacy state.json caches).
    static void RefreshDerivedMetrics(MatchRecord& m);
    static std::vector<MatchRecord> ParseLogFile(const std::string& filepath);
};

} // namespace cs2log
