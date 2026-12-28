#pragma once
#include "types.h"
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace cs2log {

class StatsStore {
public:
    explicit StatsStore(const std::string& statePath);

    static bool AtomicWriteUtf8(const std::string& targetPath, const std::string& content, std::string& errOut);
    static std::string NormalizeMilestoneTime(const std::string& s);

    std::string GetLastSaveError() const;
    const std::string& SettingsPath() const { return settingsPath_; }

    std::string GetSetting(const std::string& key, const std::string& defaultVal);
    void SetSetting(const std::string& key, const std::string& value);
    bool TrySetSetting(const std::string& key, const std::string& value, std::string& errOut);
    bool UpdateFileStatPreserveMatches(const std::string& path);

    SyncSummary SyncLogDir(const std::string& logDir, bool force);
    StoreMeta GetMeta();

    std::vector<MatchRecord> ListMatches(
        const std::string& steamId, const std::string& mapName, const std::string& mode,
        bool hideNoise, const std::optional<int>& days, bool anomalyOnly, int limit, int offset,
        const std::string& durationFilter = "");
    std::optional<MatchRecord> GetMatchDetail(int matchId);
    std::vector<MatchRecord> GetTrends(
        const std::string& steamId, const std::string& mapName, const std::string& mode,
        bool hideNoise, const std::optional<int>& days,
        const std::string& durationFilter = "");
    FilterFacets GetFilterFacets(
        const std::string& steamId, const std::string& mapName, const std::string& mode,
        bool hideNoise, const std::optional<int>& days, bool anomalyOnly,
        const std::string& durationFilter = "");
    std::vector<ServerStatRow> GetServerStats(const std::string& steamId, const std::optional<int>& days);

    AbCompareResult GetAbCompare(
        const std::string& beforeStart, const std::string& beforeEnd,
        const std::string& afterStart, const std::string& afterEnd,
        const std::string& mapName, const std::string& steamId,
        const std::string& mode, bool beforeEndExclusive = true,
        const std::string& durationFilter = "");

    std::vector<Milestone> ListMilestones();
    Milestone AddMilestone(const std::string& eventDate, const std::string& title,
                           const std::string& category, const std::string& note,
                           const std::optional<HardwareSnapshot>& snap = std::nullopt);
    bool UpdateMilestone(int id, const std::string& eventDate, const std::string& title,
                         const std::string& category, const std::string& note);
    bool DeleteMilestone(int id);
    bool SetMatchNote(const std::string& matchUid, const std::string& note);

private:
    void Load();
    void LoadSettingsLocked();
    bool SaveSettingsLocked();
    bool SaveLocked();
    void RebuildIndexLocked();

    std::string statePath_;
    std::string settingsPath_;
    mutable std::mutex mtx_;
    PersistedState state_;
    std::unordered_map<std::string, std::string> settings_;
    bool migratedOnLoad_ = false;
    bool stateReadLocked_ = false;
    std::string lastSaveError_;
    std::unordered_map<std::string, MatchRecord*> matchesByUid_;
    std::unordered_map<int, MatchRecord*> matchById_;
};

} // namespace cs2log
