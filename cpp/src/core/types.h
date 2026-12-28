#pragma once
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace cs2log {

// UTF-8 <-> UTF-16 helpers
inline std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return std::wstring();
    int len = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    if (len <= 0) return std::wstring();
    std::wstring out((size_t)len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &out[0], len);
    return out;
}

inline std::string WideToUtf8(const std::wstring& s) {
    if (s.empty()) return std::string();
    int len = WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0, nullptr, nullptr);
    if (len <= 0) return std::string();
    std::string out((size_t)len, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), &out[0], len, nullptr, nullptr);
    return out;
}

struct VProfDetail {
    std::string metric_name;
    double avg_ms = 0.0;
    double p99_ms = 0.0;
    int active_n = 0;
    double max1s_p50_ms = 0.0;
    double max1s_p95_ms = 0.0;
};

struct MatchRecord {
    int id = 0;
    std::string match_uid;
    std::string filename;
    std::string steam_id;
    std::string ended_at;
    std::string map_name;
    std::string server_ip;
    std::string mode_tag;
    std::string source_tag;
    std::string sdr_dc;
    std::string auto_mode;
    std::string user_note;
    int total_frames = 0;
    int valid_sec = 0;
    int excluded_frames = 0;
    double avg_fps = 0.0;
    double p1_fps = 0.0;
    std::optional<double> p01_fps_est;
    std::optional<double> spike_p95_fps;
    std::optional<double> frame_avg_ms;
    std::optional<double> frame_p99_ms;
    std::optional<double> frame_1s50_ms;
    std::optional<double> frame_1s95_ms;
    std::optional<double> present_avg_ms;
    std::optional<double> present_1s50_ms;
    std::optional<double> present_1s95_ms;
    std::optional<double> dl_drop_pct;
    std::optional<double> dl_ooo_pct;
    std::optional<double> dl_dup_pct;
    std::optional<int> dl_pkts_recv;
    std::optional<double> ul_drop_pct;
    std::optional<double> ul_ooo_pct;
    std::optional<int> ul_pkts_recv;
    std::optional<int> ping_p5;
    std::optional<int> ping_p50;
    std::optional<int> ping_p75;
    std::optional<int> ping_p95;
    std::optional<int> ping_p98;
    std::optional<int> quality_p50;
    std::optional<int> quality_p25;
    std::optional<int> quality_p5;
    std::optional<double> dl_jitter_lt1_pct;
    std::optional<double> ul_jitter_lt1_pct;
    int is_noise = 0;
    std::string health_status = "ok";
    std::vector<std::string> anomalies;
    std::unordered_map<std::string, std::unordered_map<std::string, double>> net_hist;
    std::string gpu_name;
    std::string driver_ver;
    std::string swapchain_mode;
    std::optional<int> res_w;
    std::optional<int> res_h;
    std::string msaa;
    std::string cmdline;
    std::optional<int> pagefile_free_mb;
    std::vector<VProfDetail> vprof_details;
};

struct HardwareInfo {
    std::string cpu_full;
    std::string cpu_short;
    std::string gpu_name;
    std::string gpu_short;
    std::string board_vendor;
    std::string board_product;
    std::string board_summary;
    std::string board_short;
    std::string bios_version;
    std::string bios_date;
    std::string bios_summary;
    int os_build_num = 0;
    int os_ubr = 0;
    std::string os_display_ver;
    std::string os_build;
    std::string os_short;
    std::string os_full;
    int ram_total_gb = 0;
    int ram_sticks = 0;
    std::string ram_type;
    int ram_speed_mts = 0;
    std::string ram_part;
    std::string ram_full;
    std::string ram_short;
    std::string monitor_model;
    int monitor_w = 0;
    int monitor_h = 0;
    int monitor_hz = 0;
    std::string monitor_full;
    std::string monitor_short;
    double read_ms = 0.0;

    std::string BuildSignatureLine() const;
};

struct HardwareSnapshot {
    std::string cpu;
    std::string gpu;
    std::string ram;
    std::string board;
    std::string os;
    std::string monitor;
    std::string summary;

    static HardwareSnapshot FromHardware(const HardwareInfo& hw);
    std::string BuildToolTip() const;
};

struct HardwareFingerprint {
    std::string cpu;
    std::string gpu;
    std::string bios;
    std::string ram;
    std::string os;
};

struct HardwareChange {
    std::string summary;
    std::vector<std::string> diffs;
    std::string suggested_title;
    std::string suggested_category;
    std::string suggested_note;
    std::string new_fp_json;
};

struct Milestone {
    int id = 0;
    std::string event_date;
    std::string title;
    std::string category;
    std::string note;
    std::string created_at;
    std::optional<HardwareSnapshot> hw_snapshot;
};

struct ServerStatRow {
    std::string server_ip;
    std::string sdr_dc;
    std::string region_label;
    int matches = 0;
    std::optional<double> avg_ping_p50;
    std::optional<double> avg_ping_p95;
    std::optional<double> avg_dl_drop;
    std::optional<double> avg_ul_drop;
    std::optional<double> avg_dl_ooo;
    std::optional<double> avg_jitter_lt1;
    std::optional<double> avg_quality_p50;
    std::string last_played_at;
};

struct StatusInfo {
    std::string text;
    std::string level = "ok";
    std::vector<std::string> all;
};

struct CachedLogFile {
    std::string path;
    std::string filename;
    int64_t file_size = 0;
    int64_t mtime_utc_ticks = 0;
    std::string parsed_at;
    std::vector<MatchRecord> matches;
};

struct PersistedState {
    std::unordered_map<std::string, std::string> settings;
    std::unordered_map<std::string, std::string> match_notes;
    std::vector<Milestone> milestones;
    int next_milestone_id = 1;
    int next_match_id = 1;
    std::unordered_map<std::string, CachedLogFile> files;
};

struct DiscoverResult {
    std::string path;
    std::string source;
    std::vector<std::string> candidates;
    int log_count = 0;
};

struct ValidateResult {
    bool valid = false;
    std::string path;
    int log_count = 0;
    std::vector<std::string> steam_ids;
    std::string error;
};

struct StoreMeta {
    std::vector<std::string> steam_ids;
    std::vector<std::string> maps;
    int total_matches = 0;
    int valid_matches = 0;
    std::string date_min;
    std::string date_max;
    std::string log_dir;
    int log_files_count = 0;
};

struct FacetCount {
    std::string value;
    int count = 0;
};

struct FilterFacets {
    int total_count = 0;
    std::vector<FacetCount> maps;
    std::vector<FacetCount> modes;
    std::vector<FacetCount> durations;
    std::vector<FacetCount> days;
};

struct SyncSummary {
    int files_total = 0;
    int files_parsed = 0;
    int files_failed = 0;
    int matches_added = 0;
    int matches_total = 0;
    bool save_ok = true;
    int elapsed_ms = 0;
};

struct LogDiagnostics {
    int pwa_log_count = 0;
    bool has_console_log = false;
    std::string console_log_path;
    int64_t console_log_size_bytes = 0;
    double console_log_size_mb = 0.0;
    bool steam_config_found = false;
    std::string steam_config_path;
    std::string steam_launch_options;
    bool has_condebug = false;
    bool has_append = false;
};

struct AbStatPair {
    std::optional<double> avg;
    std::optional<double> med;
};

struct AbPeriod {
    int count = 0;
    AbStatPair avg_fps;
    AbStatPair p1_fps;
    AbStatPair p01_fps_est;
    AbStatPair present_1s50_ms;
    AbStatPair dl_drop_pct;
    AbStatPair ul_drop_pct;
    AbStatPair ping_p50;
};

struct AbCompareResult {
    AbPeriod before;
    AbPeriod after;
    AbPeriod delta;
};

} // namespace cs2log
