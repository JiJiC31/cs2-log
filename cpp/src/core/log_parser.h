#pragma once
#include "types.h"
#include <string>
#include <vector>

namespace cs2log {

enum class FrameCapMode {
    None = 0,
    InGameFpsMax = 1,       // Source 2 built-in fps_max (Sleeping dominates frame loop)
    ExternalPresentCap = 2  // External Present-boundary limiter (e.g. RTSS / driver cap)
};

class LogParser {
public:
    static bool IsIndividualSteamId(const std::string& sid);
    static std::string ComputeMatchUid(const std::string& endedAt, int totalFrames, double avgFps);
    // Unified Log-GPD 0.1% Low estimator (Pickands 1975 3-point GPD on ln(T) when
    // 1s max P50 > P99; Coles & Powell 1996 Empirical-Bayes PWM prior xi_0 = 0.36
    // combined with Left-Censored Mean-LogGPD analytical identity when P50 <= P99;
    // Leadbetter 1983 exact-continuity extremal index & Boole union bound theta95 = 1).
    // Strictly guarantees 0 < p01_est <= p1_fps across all FPS tiers and cap regimes.
    static std::optional<double> CalcEstimatedP01Fps(double avgFps, double p1Fps,
                                                     std::optional<double> frameP99Ms,
                                                     std::optional<double> frame1s50Ms,
                                                     std::optional<double> frame1s95Ms,
                                                     std::optional<double> frameAvgMs = std::nullopt);
    // Unified cross-FPS severity classification for 0.1% Low drop:
    //   0 = ok, 1 = warn (ratio <= 0.65 && gap >= 40), 2 = bad (ratio <= 0.55 && gap >= 60).
    static int ClassifyP01Severity(double p1Fps, std::optional<double> p01Fps);
    // Deterministic frame-limiter regime classifier from VProf Sleeping / Present_RenderDevice.
    static FrameCapMode DetectFrameCapMode(const MatchRecord& m);
    // Single source of truth for Present_RenderDevice stall severity:
    //   0 = ok (or steady ExternalPresentCap sleep), 1 = warn (>= 1.2ms), 2 = bad (>= 1.5ms).
    static int ClassifyPresentSeverity(const MatchRecord& m);
    // Recomputes p01_fps_est, anomalies and health_status from raw parsed metrics
    // (used both during fresh log parsing and when loading legacy state.json caches).
    static void RefreshDerivedMetrics(MatchRecord& m);
    static std::vector<MatchRecord> ParseLogFile(const std::string& filepath);
};

} // namespace cs2log
