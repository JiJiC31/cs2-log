#pragma once
#include "store.h"
#include "hardware.h"
#include "presentation.h"
#include <mutex>
#include <optional>
#include <string>

namespace cs2log {

class AppCore {
public:
    explicit AppCore(const std::string& statePath, bool deferInitialSync = false);

    StatsStore store;
    std::string log_dir;
    std::string log_source = "unconfigured";
    SyncSummary last_sync;
    HardwareInfo hardware;
    std::optional<HardwareChange> pending_hw_change;

    SyncSummary Sync(bool force = false);
    bool SetLogDir(const std::string& rawPath, bool autoDiscover, std::string& errOut);
    LogDiagnostics GetLogDiagnostics();
    bool ClearConsoleLog(std::string& errOut);
    std::optional<Milestone> AcceptHardwareChangeAsMilestone();
    void DismissHardwareChange();
    AiPromptContext BuildAiPromptContext(const MatchRecord& m);

private:
    void InitHardwareFingerprint();
    void InitLogDir(bool deferInitialSync);
    std::mutex mtx_;
};

} // namespace cs2log
