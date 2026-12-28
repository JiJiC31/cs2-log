#include "store.h"
#include "json_min.h"
#include "log_discover.h"
#include "log_parser.h"
#include "presentation.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <malloc.h>
#include <set>

namespace cs2log {

namespace {

constexpr int64_t kDotNetEpochOffsetTicks = 504911232000000000LL; // 1601-01-01 in .NET ticks

std::string ToLower(std::string s) {
    for (char& c : s) if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    return s;
}

std::string DirName(const std::string& p) {
    size_t pos = p.find_last_of("\\/");
    return pos == std::string::npos ? std::string() : p.substr(0, pos);
}

std::string BaseName(const std::string& p) {
    size_t pos = p.find_last_of("\\/");
    return pos == std::string::npos ? p : p.substr(pos + 1);
}

bool FileExists(const std::string& p) {
    DWORD a = GetFileAttributesW(Utf8ToWide(p).c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

bool EnsureDirs(const std::string& dir) {
    if (dir.empty()) return true;
    std::wstring w = Utf8ToWide(dir);
    DWORD a = GetFileAttributesW(w.c_str());
    if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) != 0) return true;
    size_t pos = dir.find_last_of("\\/");
    if (pos != std::string::npos && pos > 2) EnsureDirs(dir.substr(0, pos));
    return CreateDirectoryW(w.c_str(), nullptr) != FALSE || GetLastError() == ERROR_ALREADY_EXISTS;
}

bool GetFileSizeAndTicks(const std::string& path, int64_t& sizeOut, int64_t& ticksOut) {
    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (!GetFileAttributesExW(Utf8ToWide(path).c_str(), GetFileExInfoStandard, &fad)) return false;
    ULARGE_INTEGER sz{};
    sz.LowPart = fad.nFileSizeLow;
    sz.HighPart = fad.nFileSizeHigh;
    sizeOut = (int64_t)sz.QuadPart;
    ULARGE_INTEGER ft{};
    ft.LowPart = fad.ftLastWriteTime.dwLowDateTime;
    ft.HighPart = fad.ftLastWriteTime.dwHighDateTime;
    ticksOut = (int64_t)ft.QuadPart + kDotNetEpochOffsetTicks;
    return true;
}

std::string NowStr() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d",
                  (int)st.wYear, (int)st.wMonth, (int)st.wDay, (int)st.wHour, (int)st.wMinute, (int)st.wSecond);
    return std::string(buf);
}

std::string ComputeCutoff(const std::optional<int>& days) {
    if (!days || *days <= 0) return "";
    std::time_t now = std::time(nullptr);
    std::time_t cut = now - (std::time_t)(*days) * 86400;
    std::tm tm{};
    localtime_s(&tm, &cut);
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d",
                  tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
    return std::string(buf);
}

bool ReadAllTextUtf8(const std::string& path, std::string& out, bool& isIoLock) {
    isIoLock = false;
    HANDLE h = CreateFileW(Utf8ToWide(path).c_str(), GENERIC_READ,
                           FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        DWORD e = GetLastError();
        if (e == ERROR_SHARING_VIOLATION || e == ERROR_LOCK_VIOLATION || e == ERROR_ACCESS_DENIED) isIoLock = true;
        return false;
    }
    LARGE_INTEGER li{};
    if (!GetFileSizeEx(h, &li) || li.QuadPart < 0 || li.QuadPart > 128LL * 1024 * 1024) {
        CloseHandle(h);
        return false;
    }
    out.resize((size_t)li.QuadPart);
    DWORD total = 0;
    while (total < (DWORD)out.size()) {
        DWORD rd = 0;
        if (!ReadFile(h, &out[total], (DWORD)out.size() - total, &rd, nullptr) || rd == 0) break;
        total += rd;
    }
    out.resize(total);
    CloseHandle(h);
    return true;
}

void QuarantineCorruptFile(const std::string& path) {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    char stamp[32];
    std::snprintf(stamp, sizeof(stamp), "%04d%02d%02d%02d%02d%02d",
                  (int)st.wYear, (int)st.wMonth, (int)st.wDay, (int)st.wHour, (int)st.wMinute, (int)st.wSecond);
    std::string dst = path + ".corrupt." + stamp;
    MoveFileExW(Utf8ToWide(path).c_str(), Utf8ToWide(dst).c_str(), MOVEFILE_REPLACE_EXISTING);
}

// JSON <-> DTO conversions (100% compatible with v1.3.2 state.json & settings.json)
std::optional<double> GetOptD(const JsonValue& o, const char* k) {
    const JsonValue* v = o.Get(k);
    if (!v || v->IsNull() || !v->IsNum()) return std::nullopt;
    return v->AsDouble();
}
std::optional<int> GetOptI(const JsonValue& o, const char* k) {
    const JsonValue* v = o.Get(k);
    if (!v || v->IsNull() || !v->IsNum()) return std::nullopt;
    return v->AsInt();
}
std::string GetStr(const JsonValue& o, const char* k) {
    const JsonValue* v = o.Get(k);
    return (v && v->IsStr()) ? v->sval : std::string();
}
int GetInt(const JsonValue& o, const char* k, int def = 0) {
    const JsonValue* v = o.Get(k);
    return (v && v->IsNum()) ? v->AsInt(def) : def;
}
double GetDouble(const JsonValue& o, const char* k, double def = 0.0) {
    const JsonValue* v = o.Get(k);
    return (v && v->IsNum()) ? v->AsDouble(def) : def;
}

void PutOptD(JsonValue& o, const char* k, const std::optional<double>& v) {
    o.obj[k] = v ? JsonValue::Num(*v) : JsonValue::Null();
}
void PutOptI(JsonValue& o, const char* k, const std::optional<int>& v) {
    o.obj[k] = v ? JsonValue::Int(*v) : JsonValue::Null();
}
void PutStrOrNull(JsonValue& o, const char* k, const std::string& s) {
    o.obj[k] = s.empty() ? JsonValue::Null() : JsonValue::Str(s);
}

JsonValue MatchToJson(const MatchRecord& m) {
    JsonValue o = JsonValue::Obj();
    o.obj["id"] = JsonValue::Int(m.id);
    o.obj["match_uid"] = JsonValue::Str(m.match_uid);
    o.obj["filename"] = JsonValue::Str(m.filename);
    o.obj["steam_id"] = JsonValue::Str(m.steam_id);
    o.obj["ended_at"] = JsonValue::Str(m.ended_at);
    PutStrOrNull(o, "map_name", m.map_name);
    PutStrOrNull(o, "server_ip", m.server_ip);
    o.obj["mode_tag"] = JsonValue::Str(m.mode_tag);
    o.obj["source_tag"] = JsonValue::Str(m.source_tag);
    PutStrOrNull(o, "sdr_dc", m.sdr_dc);
    PutStrOrNull(o, "auto_mode", m.auto_mode);
    o.obj["total_frames"] = JsonValue::Int(m.total_frames);
    o.obj["valid_sec"] = JsonValue::Int(m.valid_sec);
    o.obj["excluded_frames"] = JsonValue::Int(m.excluded_frames);
    o.obj["avg_fps"] = JsonValue::Num(m.avg_fps);
    o.obj["p1_fps"] = JsonValue::Num(m.p1_fps);
    PutOptD(o, "p01_fps_est", m.p01_fps_est);
    PutOptD(o, "spike_p95_fps", m.spike_p95_fps);
    PutOptD(o, "frame_avg_ms", m.frame_avg_ms);
    PutOptD(o, "frame_p99_ms", m.frame_p99_ms);
    PutOptD(o, "frame_1s50_ms", m.frame_1s50_ms);
    PutOptD(o, "frame_1s95_ms", m.frame_1s95_ms);
    PutOptD(o, "present_avg_ms", m.present_avg_ms);
    PutOptD(o, "present_1s50_ms", m.present_1s50_ms);
    PutOptD(o, "present_1s95_ms", m.present_1s95_ms);
    PutOptD(o, "dl_drop_pct", m.dl_drop_pct);
    PutOptD(o, "dl_ooo_pct", m.dl_ooo_pct);
    PutOptD(o, "dl_dup_pct", m.dl_dup_pct);
    PutOptI(o, "dl_pkts_recv", m.dl_pkts_recv);
    PutOptD(o, "ul_drop_pct", m.ul_drop_pct);
    PutOptD(o, "ul_ooo_pct", m.ul_ooo_pct);
    PutOptI(o, "ul_pkts_recv", m.ul_pkts_recv);
    PutOptI(o, "ping_p5", m.ping_p5);
    PutOptI(o, "ping_p50", m.ping_p50);
    PutOptI(o, "ping_p75", m.ping_p75);
    PutOptI(o, "ping_p95", m.ping_p95);
    PutOptI(o, "ping_p98", m.ping_p98);
    PutOptI(o, "quality_p50", m.quality_p50);
    PutOptI(o, "quality_p25", m.quality_p25);
    PutOptI(o, "quality_p5", m.quality_p5);
    PutOptD(o, "dl_jitter_lt1_pct", m.dl_jitter_lt1_pct);
    PutOptD(o, "ul_jitter_lt1_pct", m.ul_jitter_lt1_pct);
    o.obj["is_noise"] = JsonValue::Int(m.is_noise);
    o.obj["health_status"] = JsonValue::Str(m.health_status);

    JsonValue an = JsonValue::Arr();
    for (const auto& s : m.anomalies) an.arr.push_back(JsonValue::Str(s));
    o.obj["anomalies"] = std::move(an);

    JsonValue nh = JsonValue::Obj();
    for (const auto& kv : m.net_hist) {
        JsonValue ho = JsonValue::Obj();
        for (const auto& bk : kv.second) ho.obj[bk.first] = JsonValue::Num(bk.second);
        nh.obj[kv.first] = std::move(ho);
    }
    o.obj["net_hist"] = std::move(nh);

    PutStrOrNull(o, "gpu_name", m.gpu_name);
    PutStrOrNull(o, "driver_ver", m.driver_ver);
    PutStrOrNull(o, "swapchain_mode", m.swapchain_mode);
    PutOptI(o, "res_w", m.res_w);
    PutOptI(o, "res_h", m.res_h);
    PutStrOrNull(o, "msaa", m.msaa);
    PutStrOrNull(o, "cmdline", m.cmdline);
    PutOptI(o, "pagefile_free_mb", m.pagefile_free_mb);

    JsonValue vp = JsonValue::Arr();
    for (const auto& d : m.vprof_details) {
        JsonValue dv = JsonValue::Obj();
        dv.obj["metric_name"] = JsonValue::Str(d.metric_name);
        dv.obj["avg_ms"] = JsonValue::Num(d.avg_ms);
        dv.obj["p99_ms"] = JsonValue::Num(d.p99_ms);
        dv.obj["active_n"] = JsonValue::Int(d.active_n);
        dv.obj["max1s_p50_ms"] = JsonValue::Num(d.max1s_p50_ms);
        dv.obj["max1s_p95_ms"] = JsonValue::Num(d.max1s_p95_ms);
        vp.arr.push_back(std::move(dv));
    }
    o.obj["vprof_details"] = std::move(vp);
    return o;
}

MatchRecord JsonToMatch(const JsonValue& o) {
    MatchRecord m;
    m.id = GetInt(o, "id");
    m.match_uid = GetStr(o, "match_uid");
    m.filename = GetStr(o, "filename");
    m.steam_id = GetStr(o, "steam_id");
    m.ended_at = GetStr(o, "ended_at");
    m.map_name = GetStr(o, "map_name");
    m.server_ip = GetStr(o, "server_ip");
    m.mode_tag = GetStr(o, "mode_tag");
    m.source_tag = GetStr(o, "source_tag");
    m.sdr_dc = GetStr(o, "sdr_dc");
    m.auto_mode = GetStr(o, "auto_mode");
    m.total_frames = GetInt(o, "total_frames");
    m.valid_sec = GetInt(o, "valid_sec");
    m.excluded_frames = GetInt(o, "excluded_frames");
    m.avg_fps = GetDouble(o, "avg_fps");
    m.p1_fps = GetDouble(o, "p1_fps");
    m.p01_fps_est = GetOptD(o, "p01_fps_est");
    m.spike_p95_fps = GetOptD(o, "spike_p95_fps");
    m.frame_avg_ms = GetOptD(o, "frame_avg_ms");
    m.frame_p99_ms = GetOptD(o, "frame_p99_ms");
    m.frame_1s50_ms = GetOptD(o, "frame_1s50_ms");
    m.frame_1s95_ms = GetOptD(o, "frame_1s95_ms");
    m.present_avg_ms = GetOptD(o, "present_avg_ms");
    m.present_1s50_ms = GetOptD(o, "present_1s50_ms");
    m.present_1s95_ms = GetOptD(o, "present_1s95_ms");
    m.dl_drop_pct = GetOptD(o, "dl_drop_pct");
    m.dl_ooo_pct = GetOptD(o, "dl_ooo_pct");
    m.dl_dup_pct = GetOptD(o, "dl_dup_pct");
    m.dl_pkts_recv = GetOptI(o, "dl_pkts_recv");
    m.ul_drop_pct = GetOptD(o, "ul_drop_pct");
    m.ul_ooo_pct = GetOptD(o, "ul_ooo_pct");
    m.ul_pkts_recv = GetOptI(o, "ul_pkts_recv");
    m.ping_p5 = GetOptI(o, "ping_p5");
    m.ping_p50 = GetOptI(o, "ping_p50");
    m.ping_p75 = GetOptI(o, "ping_p75");
    m.ping_p95 = GetOptI(o, "ping_p95");
    m.ping_p98 = GetOptI(o, "ping_p98");
    m.quality_p50 = GetOptI(o, "quality_p50");
    m.quality_p25 = GetOptI(o, "quality_p25");
    m.quality_p5 = GetOptI(o, "quality_p5");
    m.dl_jitter_lt1_pct = GetOptD(o, "dl_jitter_lt1_pct");
    m.ul_jitter_lt1_pct = GetOptD(o, "ul_jitter_lt1_pct");
    m.is_noise = GetInt(o, "is_noise");
    m.health_status = GetStr(o, "health_status");
    if (m.health_status.empty()) m.health_status = "ok";

    if (const JsonValue* an = o.Get("anomalies"); an && an->IsArr()) {
        for (const auto& x : an->arr) if (x.IsStr()) m.anomalies.push_back(x.sval);
    }
    // net_hist is unused by UI/analysis; skip deserializing thousands of nested hash maps into RAM
    m.gpu_name = GetStr(o, "gpu_name");
    m.driver_ver = GetStr(o, "driver_ver");
    m.swapchain_mode = GetStr(o, "swapchain_mode");
    m.res_w = GetOptI(o, "res_w");
    m.res_h = GetOptI(o, "res_h");
    m.msaa = GetStr(o, "msaa");
    m.cmdline = GetStr(o, "cmdline");
    m.pagefile_free_mb = GetOptI(o, "pagefile_free_mb");
    if (const JsonValue* vp = o.Get("vprof_details"); vp && vp->IsArr()) {
        for (const auto& dv : vp->arr) {
            if (!dv.IsObj()) continue;
            VProfDetail d;
            d.metric_name = GetStr(dv, "metric_name");
            d.avg_ms = GetDouble(dv, "avg_ms");
            d.p99_ms = GetDouble(dv, "p99_ms");
            d.active_n = GetInt(dv, "active_n");
            d.max1s_p50_ms = GetDouble(dv, "max1s_p50_ms");
            d.max1s_p95_ms = GetDouble(dv, "max1s_p95_ms");
            m.vprof_details.push_back(std::move(d));
        }
    }
    LogParser::RefreshDerivedMetrics(m);
    return m;
}

JsonValue StateToJson(const PersistedState& st) {
    JsonValue o = JsonValue::Obj();
    o.obj["settings"] = JsonValue::Obj();
    JsonValue notesObj = JsonValue::Obj();
    for (const auto& kv : st.match_notes) {
        if (!kv.first.empty() && !kv.second.empty()) {
            notesObj.obj[kv.first] = JsonValue::Str(kv.second);
        }
    }
    o.obj["match_notes"] = std::move(notesObj);
    JsonValue msArr = JsonValue::Arr();
    for (const auto& ms : st.milestones) {
        JsonValue mo = JsonValue::Obj();
        mo.obj["id"] = JsonValue::Int(ms.id);
        mo.obj["event_date"] = JsonValue::Str(ms.event_date);
        mo.obj["title"] = JsonValue::Str(ms.title);
        mo.obj["category"] = JsonValue::Str(ms.category);
        mo.obj["note"] = JsonValue::Str(ms.note);
        mo.obj["created_at"] = JsonValue::Str(ms.created_at);
        if (ms.hw_snapshot) {
            JsonValue so = JsonValue::Obj();
            so.obj["cpu"] = JsonValue::Str(ms.hw_snapshot->cpu);
            so.obj["gpu"] = JsonValue::Str(ms.hw_snapshot->gpu);
            so.obj["ram"] = JsonValue::Str(ms.hw_snapshot->ram);
            so.obj["board"] = JsonValue::Str(ms.hw_snapshot->board);
            so.obj["os"] = JsonValue::Str(ms.hw_snapshot->os);
            so.obj["monitor"] = JsonValue::Str(ms.hw_snapshot->monitor);
            so.obj["summary"] = JsonValue::Str(ms.hw_snapshot->summary);
            mo.obj["hw_snapshot"] = std::move(so);
        } else {
            mo.obj["hw_snapshot"] = JsonValue::Null();
        }
        msArr.arr.push_back(std::move(mo));
    }
    o.obj["milestones"] = std::move(msArr);
    o.obj["next_milestone_id"] = JsonValue::Int(st.next_milestone_id);
    o.obj["next_match_id"] = JsonValue::Int(st.next_match_id);

    JsonValue filesObj = JsonValue::Obj();
    for (const auto& kv : st.files) {
        const auto& cf = kv.second;
        JsonValue fo = JsonValue::Obj();
        fo.obj["path"] = JsonValue::Str(cf.path);
        fo.obj["filename"] = JsonValue::Str(cf.filename);
        fo.obj["file_size"] = JsonValue::Int(cf.file_size);
        fo.obj["mtime_utc_ticks"] = JsonValue::Int(cf.mtime_utc_ticks);
        fo.obj["parsed_at"] = JsonValue::Str(cf.parsed_at);
        JsonValue mArr = JsonValue::Arr();
        for (const auto& m : cf.matches) mArr.arr.push_back(MatchToJson(m));
        fo.obj["matches"] = std::move(mArr);
        filesObj.obj[kv.first] = std::move(fo);
    }
    o.obj["files"] = std::move(filesObj);
    return o;
}

bool JsonToState(const JsonValue& o, PersistedState& st) {
    if (!o.IsObj()) return false;
    st = PersistedState();
    if (const JsonValue* s = o.Get("settings"); s && s->IsObj()) {
        for (const auto& kv : s->obj) if (kv.second.IsStr()) st.settings[ToLower(kv.first)] = kv.second.sval;
    }
    if (const JsonValue* mn = o.Get("match_notes"); mn && mn->IsObj()) {
        for (const auto& kv : mn->obj) {
            if (kv.second.IsStr() && !kv.first.empty() && !kv.second.sval.empty()) {
                st.match_notes[kv.first] = kv.second.sval;
            }
        }
    }
    if (const JsonValue* ms = o.Get("milestones"); ms && ms->IsArr()) {
        for (const auto& mo : ms->arr) {
            if (!mo.IsObj()) continue;
            Milestone m;
            m.id = GetInt(mo, "id");
            m.event_date = GetStr(mo, "event_date");
            m.title = GetStr(mo, "title");
            m.category = GetStr(mo, "category");
            m.note = GetStr(mo, "note");
            m.created_at = GetStr(mo, "created_at");
            if (const JsonValue* sn = mo.Get("hw_snapshot"); sn && sn->IsObj()) {
                HardwareSnapshot hs;
                hs.cpu = GetStr(*sn, "cpu"); hs.gpu = GetStr(*sn, "gpu"); hs.ram = GetStr(*sn, "ram");
                hs.board = GetStr(*sn, "board"); hs.os = GetStr(*sn, "os");
                hs.monitor = GetStr(*sn, "monitor"); hs.summary = GetStr(*sn, "summary");
                m.hw_snapshot = std::move(hs);
            }
            st.milestones.push_back(std::move(m));
        }
    }
    st.next_milestone_id = std::max(1, GetInt(o, "next_milestone_id", 1));
    st.next_match_id = std::max(1, GetInt(o, "next_match_id", 1));
    if (const JsonValue* files = o.Get("files"); files && files->IsObj()) {
        for (const auto& kv : files->obj) {
            if (!kv.second.IsObj()) continue;
            CachedLogFile cf;
            cf.path = GetStr(kv.second, "path");
            if (cf.path.empty()) cf.path = kv.first;
            cf.filename = GetStr(kv.second, "filename");
            if (cf.filename.empty()) cf.filename = BaseName(cf.path);
            if (const JsonValue* sz = kv.second.Get("file_size"); sz && sz->IsNum()) cf.file_size = sz->AsInt64();
            if (const JsonValue* mt = kv.second.Get("mtime_utc_ticks"); mt && mt->IsNum()) cf.mtime_utc_ticks = mt->AsInt64();
            cf.parsed_at = GetStr(kv.second, "parsed_at");
            if (const JsonValue* ma = kv.second.Get("matches"); ma && ma->IsArr()) {
                for (const auto& mj : ma->arr) if (mj.IsObj()) cf.matches.push_back(JsonToMatch(mj));
            }
            st.files[ToLower(kv.first)] = std::move(cf);
        }
    }
    return true;
}

MatchRecord MakeLightSummaryCopy(const MatchRecord& src) {
    MatchRecord m;
    m.id = src.id;
    m.match_uid = src.match_uid;
    m.filename = src.filename;
    m.steam_id = src.steam_id;
    m.ended_at = src.ended_at;
    m.map_name = src.map_name;
    m.server_ip = src.server_ip;
    m.mode_tag = src.mode_tag;
    m.source_tag = src.source_tag;
    m.sdr_dc = src.sdr_dc;
    m.auto_mode = src.auto_mode;
    m.user_note = src.user_note;
    m.total_frames = src.total_frames;
    m.valid_sec = src.valid_sec;
    m.excluded_frames = src.excluded_frames;
    m.avg_fps = src.avg_fps;
    m.p1_fps = src.p1_fps;
    m.p01_fps_est = src.p01_fps_est;
    m.spike_p95_fps = src.spike_p95_fps;
    m.frame_avg_ms = src.frame_avg_ms;
    m.frame_p99_ms = src.frame_p99_ms;
    m.frame_1s50_ms = src.frame_1s50_ms;
    m.frame_1s95_ms = src.frame_1s95_ms;
    m.present_avg_ms = src.present_avg_ms;
    m.present_1s50_ms = src.present_1s50_ms;
    m.present_1s95_ms = src.present_1s95_ms;
    m.dl_drop_pct = src.dl_drop_pct;
    m.dl_ooo_pct = src.dl_ooo_pct;
    m.dl_dup_pct = src.dl_dup_pct;
    m.ul_drop_pct = src.ul_drop_pct;
    m.ul_ooo_pct = src.ul_ooo_pct;
    m.ping_p5 = src.ping_p5;
    m.ping_p50 = src.ping_p50;
    m.ping_p75 = src.ping_p75;
    m.ping_p95 = src.ping_p95;
    m.ping_p98 = src.ping_p98;
    m.dl_jitter_lt1_pct = src.dl_jitter_lt1_pct;
    m.ul_jitter_lt1_pct = src.ul_jitter_lt1_pct;
    m.is_noise = src.is_noise;
    m.health_status = src.health_status;
    return m;
}

bool ModeMatches(const MatchRecord& m, const std::string& mode) {
    if (mode.empty()) return true;
    bool isOnline = (m.mode_tag == "match_online" || m.mode_tag == "short_online");
    if (mode == "online") return isOnline;
    if (mode == "pwa") return isOnline && ToLower(m.source_tag) == "pwa";
    if (mode == "sdr") return isOnline && ToLower(m.source_tag) == "sdr";
    if (mode == "console") return isOnline && ToLower(m.source_tag) == "console";
    return m.mode_tag == mode;
}

bool DurationMatches(const MatchRecord& m, const std::string& dur, bool legacyHideNoise) {
    if (dur.empty()) {
        return !legacyHideNoise || m.is_noise == 0;
    }
    if (dur == "all") return true;
    if (dur == "ge1m") return m.is_noise == 0 && m.valid_sec >= 60;
    if (dur == "1to5m") return m.is_noise == 0 && m.valid_sec >= 60 && m.valid_sec < 300;
    if (dur == "ge5m") return m.is_noise == 0 && m.valid_sec >= 300;
    if (dur == "ge15m") return m.is_noise == 0 && m.valid_sec >= 900;
    return !legacyHideNoise || m.is_noise == 0;
}

bool MatchesFilter(const MatchRecord& m, const std::string& steamId, const std::string& mapName,
                   const std::string& mode, bool hideNoise, const std::string& cutoff, bool anomalyOnly,
                   const std::string& durationFilter = "") {
    if (!steamId.empty() && m.steam_id != steamId) return false;
    if (!mapName.empty() && m.map_name != mapName) return false;
    if (!ModeMatches(m, mode)) return false;
    if (!DurationMatches(m, durationFilter, hideNoise)) return false;
    if (!cutoff.empty() && m.ended_at < cutoff) return false;
    if (anomalyOnly && m.health_status != "warn" && m.health_status != "bad") return false;
    return true;
}

std::optional<double> AvgDouble(const std::vector<double>& vals, int digits) {
    if (vals.empty()) return std::nullopt;
    double s = 0.0;
    for (double v : vals) s += v;
    double scale = std::pow(10.0, digits);
    return std::round((s / (double)vals.size()) * scale) / scale;
}

AbStatPair CalcStats(std::vector<double> nums) {
    AbStatPair p;
    if (nums.empty()) return p;
    std::sort(nums.begin(), nums.end());
    double sum = 0.0;
    for (double v : nums) sum += v;
    p.avg = std::round((sum / (double)nums.size()) * 100.0) / 100.0;
    size_t n = nums.size();
    double med = (n % 2 == 1) ? nums[n / 2] : (nums[n / 2 - 1] + nums[n / 2]) / 2.0;
    p.med = std::round(med * 100.0) / 100.0;
    return p;
}

AbStatPair CalcDelta(const AbStatPair& b, const AbStatPair& a) {
    AbStatPair d;
    if (b.avg && a.avg) d.avg = std::round((*a.avg - *b.avg) * 100.0) / 100.0;
    if (b.med && a.med) d.med = std::round((*a.med - *b.med) * 100.0) / 100.0;
    return d;
}

std::string NormalizeBound(const std::string& val, bool isEnd) {
    std::string t = val;
    while (!t.empty() && (unsigned char)t.front() <= ' ') t.erase(t.begin());
    while (!t.empty() && (unsigned char)t.back() <= ' ') t.pop_back();
    if (t.size() == 10) return t + (isEnd ? " 23:59:59" : " 00:00:00");
    if (t.size() == 16) return t + (isEnd ? ":59" : ":00");
    return t;
}

} // namespace

StatsStore::StatsStore(const std::string& statePath) : statePath_(statePath) {
    std::string dir = DirName(statePath);
    settingsPath_ = dir.empty() ? "settings.json" : (dir + "\\settings.json");
    Load();
}

std::string StatsStore::GetLastSaveError() const {
    std::lock_guard<std::mutex> lk(mtx_);
    return lastSaveError_;
}

std::string StatsStore::NormalizeMilestoneTime(const std::string& s) {
    std::string t = s;
    while (!t.empty() && (unsigned char)t.front() <= ' ') t.erase(t.begin());
    while (!t.empty() && (unsigned char)t.back() <= ' ') t.pop_back();
    if (t.size() == 10) return t + " 00:00:00";
    if (t.size() == 16) return t + ":00";
    return t;
}

bool StatsStore::AtomicWriteUtf8(const std::string& targetPath, const std::string& content, std::string& errOut) {
    errOut.clear();
    std::string dir = DirName(targetPath);
    if (!dir.empty()) EnsureDirs(dir);

    LARGE_INTEGER qpc{};
    QueryPerformanceCounter(&qpc);
    char suffix[64];
    std::snprintf(suffix, sizeof(suffix), ".%lu.%llx.tmp", (unsigned long)GetCurrentProcessId(), (unsigned long long)qpc.QuadPart);
    std::string tmpPath = targetPath + suffix;
    std::wstring tmpW = Utf8ToWide(tmpPath);
    std::wstring dstW = Utf8ToWide(targetPath);

    HANDLE h = CreateFileW(tmpW.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        errOut = "CreateFileW failed (" + std::to_string(GetLastError()) + ")";
        return false;
    }
    DWORD total = 0;
    bool writeOk = true;
    while (total < (DWORD)content.size()) {
        DWORD wr = 0;
        if (!WriteFile(h, content.data() + total, (DWORD)content.size() - total, &wr, nullptr) || wr == 0) {
            writeOk = false; break;
        }
        total += wr;
    }
    if (writeOk) FlushFileBuffers(h);
    CloseHandle(h);
    if (!writeOk) {
        DeleteFileW(tmpW.c_str());
        errOut = "WriteFile failed";
        return false;
    }

    if (FileExists(targetPath)) {
        std::wstring bakW = Utf8ToWide(targetPath + ".bak");
        if (!ReplaceFileW(dstW.c_str(), tmpW.c_str(), bakW.c_str(), REPLACEFILE_IGNORE_MERGE_ERRORS, nullptr, nullptr)) {
            Sleep(40);
            if (!ReplaceFileW(dstW.c_str(), tmpW.c_str(), bakW.c_str(), REPLACEFILE_IGNORE_MERGE_ERRORS, nullptr, nullptr)) {
                CopyFileW(dstW.c_str(), bakW.c_str(), FALSE);
                if (!MoveFileExW(tmpW.c_str(), dstW.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
                    DeleteFileW(tmpW.c_str());
                    errOut = "ReplaceFileW/MoveFileExW failed (" + std::to_string(GetLastError()) + ")";
                    return false;
                }
            }
        }
    } else {
        if (!MoveFileExW(tmpW.c_str(), dstW.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            DeleteFileW(tmpW.c_str());
            errOut = "MoveFileExW failed (" + std::to_string(GetLastError()) + ")";
            return false;
        }
    }
    return true;
}

void StatsStore::LoadSettingsLocked() {
    settings_.clear();
    if (!FileExists(settingsPath_)) return;
    auto tryRead = [&](const std::string& p, bool& ioLock) -> bool {
        std::string txt;
        if (!ReadAllTextUtf8(p, txt, ioLock)) return false;
        JsonValue v;
        if (!ParseJson(txt, v) || !v.IsObj()) return false;
        for (const auto& kv : v.obj) if (kv.second.IsStr()) settings_[ToLower(kv.first)] = kv.second.sval;
        return true;
    };
    bool ioLock = false;
    if (tryRead(settingsPath_, ioLock)) return;
    if (ioLock) return;
    QuarantineCorruptFile(settingsPath_);
    std::string bak = settingsPath_ + ".bak";
    if (FileExists(bak)) tryRead(bak, ioLock);
}

void StatsStore::Load() {
    std::lock_guard<std::mutex> lk(mtx_);
    state_ = PersistedState();
    stateReadLocked_ = false;
    LoadSettingsLocked();

    if (FileExists(statePath_)) {
        bool ioLock = false;
        bool ok = false;
        {
            std::string txt;
            if (ReadAllTextUtf8(statePath_, txt, ioLock)) {
                JsonValue v;
                bool parsed = ParseJson(txt, v);
                txt.clear(); txt.shrink_to_fit();
                if (parsed && JsonToState(v, state_)) ok = true;
                else QuarantineCorruptFile(statePath_);
            } else if (ioLock) {
                stateReadLocked_ = true;
                lastSaveError_ = "state.json 读取时被占用";
            }
        }
        if (!ok && !ioLock) {
            std::string bak = statePath_ + ".bak";
            if (FileExists(bak)) {
                bool bakLock = false;
                std::string bakTxt;
                JsonValue bv;
                if (ReadAllTextUtf8(bak, bakTxt, bakLock)) {
                    bool bp = ParseJson(bakTxt, bv);
                    bakTxt.clear(); bakTxt.shrink_to_fit();
                    if (bp && JsonToState(bv, state_)) ok = true;
                }
            }
            if (!ok) state_ = PersistedState();
        }
    }

    if (!state_.settings.empty()) {
        bool any = false;
        for (const auto& kv : state_.settings) {
            if (settings_.find(kv.first) == settings_.end()) {
                settings_[kv.first] = kv.second;
                any = true;
            }
        }
        if (any) SaveSettingsLocked();
        state_.settings.clear();
        migratedOnLoad_ = true;
    }

    RebuildIndexLocked();
    _heapmin();
    HeapCompact(GetProcessHeap(), 0);
}

bool StatsStore::SaveSettingsLocked() {
    JsonValue o = JsonValue::Obj();
    for (const auto& kv : settings_) o.obj[kv.first] = JsonValue::Str(kv.second);
    std::string err;
    bool ok = AtomicWriteUtf8(settingsPath_, DumpJson(o), err);
    if (!ok) lastSaveError_ = err;
    return ok;
}

bool StatsStore::SaveLocked() {
    if (stateReadLocked_) {
        lastSaveError_ = "state.json 读取时被占用，已阻止覆盖写入";
        return false;
    }
    std::string err;
    bool ok = AtomicWriteUtf8(statePath_, DumpJson(StateToJson(state_)), err);
    lastSaveError_ = ok ? "" : err;
    return ok;
}

void StatsStore::RebuildIndexLocked() {
    matchesByUid_.clear();
    matchById_.clear();
    int maxId = 0;

    std::vector<CachedLogFile*> ordered;
    ordered.reserve(state_.files.size());
    for (auto& kv : state_.files) ordered.push_back(&kv.second);
    std::sort(ordered.begin(), ordered.end(), [](const CachedLogFile* a, const CachedLogFile* b) {
        int pa = LogDiscover::IsPwaLogFile(a->filename) ? 0 : 1;
        int pb = LogDiscover::IsPwaLogFile(b->filename) ? 0 : 1;
        if (pa != pb) return pa < pb;
        return ToLower(a->filename) < ToLower(b->filename);
    });

    for (CachedLogFile* cf : ordered) {
        for (auto& m : cf->matches) {
            if (!m.ended_at.empty()) {
                std::string canon = LogParser::ComputeMatchUid(m.ended_at, m.total_frames, m.avg_fps);
                if (m.match_uid != canon) { m.match_uid = canon; migratedOnLoad_ = true; }
            }
            if (m.match_uid.empty()) continue;
            if (!m.steam_id.empty() && !LogParser::IsIndividualSteamId(m.steam_id)) {
                m.steam_id.clear();
                migratedOnLoad_ = true;
            }
            if (m.sdr_dc.empty() && ToLower(m.server_ip).rfind("sdr:", 0) == 0) {
                m.sdr_dc = ToLower(m.server_ip.substr(4));
            }
            if (m.source_tag.empty()) {
                if (ToLower(m.server_ip).rfind("sdr:", 0) == 0) m.source_tag = "sdr";
                else if (LogDiscover::IsPwaLogFile(m.filename)) m.source_tag = "pwa";
                else m.source_tag = "console";
            }
            auto itNote = state_.match_notes.find(m.match_uid);
            m.user_note = (itNote != state_.match_notes.end()) ? itNote->second : std::string();

            auto it = matchesByUid_.find(m.match_uid);
            if (it != matchesByUid_.end()) {
                m.id = it->second->id;
                if (m.id > maxId) maxId = m.id;
                if (it->second->steam_id.empty() && !m.steam_id.empty()) {
                    it->second = &m;
                    matchById_[m.id] = &m;
                }
            } else {
                if (m.id <= 0 || matchById_.count(m.id)) m.id = state_.next_match_id++;
                if (m.id > maxId) maxId = m.id;
                matchesByUid_[m.match_uid] = &m;
                matchById_[m.id] = &m;
            }
        }
    }
    if (state_.next_match_id <= maxId) state_.next_match_id = maxId + 1;
    int maxMs = 0;
    for (const auto& ms : state_.milestones) if (ms.id > maxMs) maxMs = ms.id;
    if (state_.next_milestone_id <= maxMs) state_.next_milestone_id = maxMs + 1;
}

std::string StatsStore::GetSetting(const std::string& key, const std::string& defaultVal) {
    std::lock_guard<std::mutex> lk(mtx_);
    auto it = settings_.find(ToLower(key));
    return it == settings_.end() ? defaultVal : it->second;
}

void StatsStore::SetSetting(const std::string& key, const std::string& value) {
    std::lock_guard<std::mutex> lk(mtx_);
    settings_[ToLower(key)] = value;
    SaveSettingsLocked();
}

bool StatsStore::TrySetSetting(const std::string& key, const std::string& value, std::string& errOut) {
    std::lock_guard<std::mutex> lk(mtx_);
    settings_[ToLower(key)] = value;
    bool ok = SaveSettingsLocked();
    errOut = ok ? "" : lastSaveError_;
    return ok;
}

bool StatsStore::UpdateFileStatPreserveMatches(const std::string& path) {
    int64_t fsz = 0, ticks = 0;
    if (!GetFileSizeAndTicks(path, fsz, ticks)) return false;
    std::lock_guard<std::mutex> lk(mtx_);
    auto it = state_.files.find(ToLower(path));
    if (it != state_.files.end()) {
        it->second.file_size = fsz;
        it->second.mtime_utc_ticks = ticks;
        it->second.parsed_at = NowStr();
        return SaveLocked();
    }
    return true;
}

SyncSummary StatsStore::SyncLogDir(const std::string& logDir, bool force) {
    LARGE_INTEGER freq{}, t0{}, t1{};
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&t0);

    auto paths = LogDiscover::ListSupportedLogs(logDir);
    std::sort(paths.begin(), paths.end(), [](const std::string& a, const std::string& b) {
        int pa = LogDiscover::IsPwaLogFile(a) ? 0 : 1;
        int pb = LogDiscover::IsPwaLogFile(b) ? 0 : 1;
        if (pa != pb) return pa < pb;
        return ToLower(BaseName(a)) < ToLower(BaseName(b));
    });

    SyncSummary sum;
    sum.files_total = (int)paths.size();
    bool changed = false;

    std::lock_guard<std::mutex> lk(mtx_);
    changed = migratedOnLoad_;
    migratedOnLoad_ = false;
    std::string nowStr = NowStr();

    std::unordered_map<std::string, int> existingIds;
    for (const auto& kv : matchesByUid_) existingIds[kv.first] = kv.second->id;

    for (const auto& path : paths) {
        int64_t fsz = 0, ticks = 0;
        if (!GetFileSizeAndTicks(path, fsz, ticks)) { sum.files_failed++; continue; }
        std::string key = ToLower(path);
        auto itPrev = state_.files.find(key);
        bool hasPrev = (itPrev != state_.files.end());
        if (!force && hasPrev && itPrev->second.file_size == fsz && itPrev->second.mtime_utc_ticks == ticks) {
            continue;
        }

        std::vector<MatchRecord> parsed = LogParser::ParseLogFile(path);
        sum.files_parsed++;
        changed = true;

        std::vector<MatchRecord> merged;
        std::unordered_map<std::string, size_t> mergedIdx;
        if (hasPrev) {
            for (auto pm : itPrev->second.matches) {
                if (pm.match_uid.empty()) continue;
                if (!pm.steam_id.empty() && !LogParser::IsIndividualSteamId(pm.steam_id)) pm.steam_id.clear();
                if (!mergedIdx.count(pm.match_uid)) {
                    mergedIdx[pm.match_uid] = merged.size();
                    merged.push_back(std::move(pm));
                }
            }
        }
        for (auto& m : parsed) {
            auto itG = existingIds.find(m.match_uid);
            if (itG != existingIds.end()) {
                m.id = itG->second;
            } else {
                m.id = state_.next_match_id++;
                existingIds[m.match_uid] = m.id;
                sum.matches_added++;
            }
            auto itM = mergedIdx.find(m.match_uid);
            if (itM != mergedIdx.end()) merged[itM->second] = std::move(m);
            else {
                mergedIdx[m.match_uid] = merged.size();
                merged.push_back(std::move(m));
            }
        }

        CachedLogFile cf;
        cf.path = path;
        cf.filename = BaseName(path);
        cf.file_size = fsz;
        cf.mtime_utc_ticks = ticks;
        cf.parsed_at = nowStr;
        cf.matches = std::move(merged);
        state_.files[key] = std::move(cf);
    }

    if (changed) {
        RebuildIndexLocked();
        sum.save_ok = SaveLocked();
        _heapmin();
        HeapCompact(GetProcessHeap(), 0);
    }
    sum.matches_total = (int)matchesByUid_.size();
    QueryPerformanceCounter(&t1);
    sum.elapsed_ms = (int)((t1.QuadPart - t0.QuadPart) * 1000 / freq.QuadPart);
    return sum;
}

StoreMeta StatsStore::GetMeta() {
    std::lock_guard<std::mutex> lk(mtx_);
    StoreMeta meta;
    std::set<std::string> sids, maps;
    for (const auto& kv : matchesByUid_) {
        const auto& m = *kv.second;
        meta.total_matches++;
        if (m.is_noise == 0) meta.valid_matches++;
        if (!m.steam_id.empty()) sids.insert(m.steam_id);
        if (!m.map_name.empty()) maps.insert(m.map_name);
        if (!m.ended_at.empty()) {
            if (meta.date_min.empty() || m.ended_at < meta.date_min) meta.date_min = m.ended_at;
            if (meta.date_max.empty() || m.ended_at > meta.date_max) meta.date_max = m.ended_at;
        }
    }
    meta.steam_ids.assign(sids.begin(), sids.end());
    meta.maps.assign(maps.begin(), maps.end());
    auto it = settings_.find("log_dir");
    if (it != settings_.end()) meta.log_dir = it->second;
    meta.log_files_count = (int)state_.files.size();
    return meta;
}

std::vector<MatchRecord> StatsStore::ListMatches(
    const std::string& steamId, const std::string& mapName, const std::string& mode,
    bool hideNoise, const std::optional<int>& days, bool anomalyOnly, int limit, int offset,
    const std::string& durationFilter) {
    std::string cut = ComputeCutoff(days);
    std::lock_guard<std::mutex> lk(mtx_);
    std::vector<const MatchRecord*> ptrs;
    ptrs.reserve(matchesByUid_.size());
    for (const auto& kv : matchesByUid_) {
        if (MatchesFilter(*kv.second, steamId, mapName, mode, hideNoise, cut, anomalyOnly, durationFilter)) ptrs.push_back(kv.second);
    }
    std::sort(ptrs.begin(), ptrs.end(), [](const MatchRecord* a, const MatchRecord* b) {
        if (a->ended_at != b->ended_at) return a->ended_at > b->ended_at;
        return a->id > b->id;
    });
    if (offset < 0) offset = 0;
    if (limit < 0) limit = 0;
    if ((size_t)offset >= ptrs.size()) return {};
    size_t count = std::min<size_t>((size_t)limit, ptrs.size() - (size_t)offset);
    std::vector<MatchRecord> out;
    out.reserve(count);
    for (size_t i = 0; i < count; i++) out.push_back(MakeLightSummaryCopy(*ptrs[(size_t)offset + i]));
    return out;
}

std::optional<MatchRecord> StatsStore::GetMatchDetail(int matchId) {
    std::lock_guard<std::mutex> lk(mtx_);
    auto it = matchById_.find(matchId);
    if (it == matchById_.end() || !it->second) return std::nullopt;
    return *it->second;
}

std::vector<MatchRecord> StatsStore::GetTrends(
    const std::string& steamId, const std::string& mapName, const std::string& mode,
    bool hideNoise, const std::optional<int>& days,
    const std::string& durationFilter) {
    std::string cut = ComputeCutoff(days);
    std::lock_guard<std::mutex> lk(mtx_);
    std::vector<const MatchRecord*> ptrs;
    for (const auto& kv : matchesByUid_) {
        if (MatchesFilter(*kv.second, steamId, mapName, mode, hideNoise, cut, false, durationFilter)) ptrs.push_back(kv.second);
    }
    std::sort(ptrs.begin(), ptrs.end(), [](const MatchRecord* a, const MatchRecord* b) {
        if (a->ended_at != b->ended_at) return a->ended_at < b->ended_at;
        return a->id < b->id;
    });
    std::vector<MatchRecord> out;
    out.reserve(ptrs.size());
    for (const MatchRecord* p : ptrs) out.push_back(MakeLightSummaryCopy(*p));
    return out;
}

FilterFacets StatsStore::GetFilterFacets(
    const std::string& steamId, const std::string& mapName, const std::string& mode,
    bool hideNoise, const std::optional<int>& days, bool anomalyOnly,
    const std::string& durationFilter) {
    std::string curCut = ComputeCutoff(days);
    std::string cut7 = ComputeCutoff(7);
    std::string cut30 = ComputeCutoff(30);
    std::string cut90 = ComputeCutoff(90);

    std::lock_guard<std::mutex> lk(mtx_);
    FilterFacets res;
    std::unordered_map<std::string, int> mapCounts;
    int mAll = 0, mOnline = 0, mPwa = 0, mSdr = 0, mConsole = 0, mMatch = 0, mShort = 0, mOff = 0;
    int durAll = 0, durGe1 = 0, dur1to5 = 0, durGe5 = 0, durGe15 = 0;
    int d7 = 0, d30 = 0, d90 = 0, dAll = 0;

    for (const auto& kv : matchesByUid_) {
        const auto& m = *kv.second;
        if (!steamId.empty() && m.steam_id != steamId) continue;
        if (anomalyOnly && m.health_status != "warn" && m.health_status != "bad") continue;

        bool okMap = mapName.empty() || m.map_name == mapName;
        bool okMode = ModeMatches(m, mode);
        bool okDur = DurationMatches(m, durationFilter, hideNoise);
        bool okDays = curCut.empty() || m.ended_at >= curCut;

        if (okMap && okMode && okDur && okDays) res.total_count++;
        if (okMode && okDur && okDays && !m.map_name.empty() && m.map_name != "<empty>") {
            mapCounts[m.map_name]++;
        }
        if (okMap && okDur && okDays) {
            mAll++;
            bool isOnline = (m.mode_tag == "match_online" || m.mode_tag == "short_online");
            if (isOnline) {
                mOnline++;
                std::string src = ToLower(m.source_tag);
                if (src == "pwa") mPwa++;
                else if (src == "sdr") mSdr++;
                else if (src == "console") mConsole++;
            }
            if (m.mode_tag == "match_online") mMatch++;
            else if (m.mode_tag == "short_online") mShort++;
            else if (m.mode_tag == "offline") mOff++;
        }
        if (okMap && okMode && okDays) {
            durAll++;
            if (m.is_noise == 0 && m.valid_sec >= 60) {
                durGe1++;
                if (m.valid_sec < 300) dur1to5++;
                if (m.valid_sec >= 300) durGe5++;
                if (m.valid_sec >= 900) durGe15++;
            }
        }
        if (okMap && okMode && okDur) {
            dAll++;
            if (m.ended_at >= cut90) d90++;
            if (m.ended_at >= cut30) d30++;
            if (m.ended_at >= cut7) d7++;
        }
    }

    for (const auto& kv : mapCounts) res.maps.push_back({ kv.first, kv.second });
    std::sort(res.maps.begin(), res.maps.end(), [](const FacetCount& a, const FacetCount& b) {
        if (a.count != b.count) return a.count > b.count;
        return a.value < b.value;
    });

    res.modes = {
        {"", mAll}, {"online", mOnline}, {"pwa", mPwa}, {"sdr", mSdr},
        {"console", mConsole}, {"match_online", mMatch}, {"short_online", mShort}, {"offline", mOff}
    };
    res.durations = {
        {"ge1m", durGe1}, {"all", durAll}, {"1to5m", dur1to5}, {"ge5m", durGe5}, {"ge15m", durGe15}
    };
    res.days = { {"7", d7}, {"30", d30}, {"90", d90}, {"", dAll} };
    return res;
}

std::vector<ServerStatRow> StatsStore::GetServerStats(const std::string& steamId, const std::optional<int>& days) {
    std::string cut = ComputeCutoff(days);
    std::lock_guard<std::mutex> lk(mtx_);
    std::unordered_map<std::string, std::vector<const MatchRecord*>> groups;
    for (const auto& kv : matchesByUid_) {
        const auto& m = *kv.second;
        if (m.server_ip.empty() || m.is_noise != 0) continue;
        if (!steamId.empty() && m.steam_id != steamId) continue;
        if (!cut.empty() && m.ended_at < cut) continue;
        std::string host;
        if (ToLower(m.server_ip).rfind("sdr:", 0) == 0) host = m.server_ip;
        else {
            size_t c = m.server_ip.find(':');
            host = c == std::string::npos ? m.server_ip : m.server_ip.substr(0, c);
        }
        groups[host].push_back(&m);
    }

    std::vector<ServerStatRow> rows;
    for (const auto& kv : groups) {
        std::vector<double> p50, p95, dlD, ulD, dlO, jit, qual;
        std::string lastPlayed, sdrDc;
        for (const MatchRecord* m : kv.second) {
            if (sdrDc.empty() && !m->sdr_dc.empty()) sdrDc = ToLower(m->sdr_dc);
            if (m->ping_p50) p50.push_back(*m->ping_p50);
            if (m->ping_p95) p95.push_back(*m->ping_p95);
            if (m->dl_drop_pct) dlD.push_back(*m->dl_drop_pct);
            if (m->ul_drop_pct) ulD.push_back(*m->ul_drop_pct);
            if (m->dl_ooo_pct) dlO.push_back(*m->dl_ooo_pct);
            if (m->dl_jitter_lt1_pct) jit.push_back(*m->dl_jitter_lt1_pct);
            if (m->quality_p50) qual.push_back(*m->quality_p50);
            if (!m->ended_at.empty() && (lastPlayed.empty() || m->ended_at > lastPlayed)) lastPlayed = m->ended_at;
        }
        if (sdrDc.empty() && ToLower(kv.first).rfind("sdr:", 0) == 0) sdrDc = ToLower(kv.first.substr(4));
        ServerStatRow r;
        r.server_ip = kv.first;
        r.sdr_dc = sdrDc;
        r.region_label = MatchPresentation::SdrRegionLabel(sdrDc);
        r.matches = (int)kv.second.size();
        r.avg_ping_p50 = AvgDouble(p50, 1);
        r.avg_ping_p95 = AvgDouble(p95, 1);
        r.avg_dl_drop = AvgDouble(dlD, 2);
        r.avg_ul_drop = AvgDouble(ulD, 2);
        r.avg_dl_ooo = AvgDouble(dlO, 2);
        r.avg_jitter_lt1 = AvgDouble(jit, 1);
        r.avg_quality_p50 = AvgDouble(qual, 1);
        r.last_played_at = lastPlayed;
        rows.push_back(std::move(r));
    }
    std::sort(rows.begin(), rows.end(), [](const ServerStatRow& a, const ServerStatRow& b) {
        if (a.matches != b.matches) return a.matches > b.matches;
        return a.last_played_at > b.last_played_at;
    });
    return rows;
}

AbCompareResult StatsStore::GetAbCompare(
    const std::string& beforeStart, const std::string& beforeEnd,
    const std::string& afterStart, const std::string& afterEnd,
    const std::string& mapName, const std::string& steamId,
    const std::string& mode, bool beforeEndExclusive,
    const std::string& durationFilter) {
    auto queryPeriod = [&](const std::string& st, const std::string& ed, bool endExcl) -> AbPeriod {
        std::string s = NormalizeBound(st, false);
        std::string e = NormalizeBound(ed, !endExcl);
        std::vector<double> avgF, p1F, p01F, pres, dlD, ulD, ping;
        int cnt = 0;
        for (const auto& kv : matchesByUid_) {
            const auto& m = *kv.second;
            if (!DurationMatches(m, durationFilter, true)) continue;
            if (!steamId.empty() && m.steam_id != steamId) continue;
            if (!mapName.empty() && m.map_name != mapName) continue;
            if (!ModeMatches(m, mode)) continue;
            if (m.ended_at < s) continue;
            if (endExcl ? (m.ended_at >= e) : (m.ended_at > e)) continue;
            cnt++;
            if (m.avg_fps > 0) avgF.push_back(m.avg_fps);
            if (m.p1_fps > 0) p1F.push_back(m.p1_fps);
            if (m.p01_fps_est) p01F.push_back(*m.p01_fps_est);
            if (m.present_1s50_ms) pres.push_back(*m.present_1s50_ms);
            if (m.dl_drop_pct) dlD.push_back(*m.dl_drop_pct);
            if (m.ul_drop_pct) ulD.push_back(*m.ul_drop_pct);
            if (m.ping_p50) ping.push_back(*m.ping_p50);
        }
        AbPeriod p;
        p.count = cnt;
        p.avg_fps = CalcStats(std::move(avgF));
        p.p1_fps = CalcStats(std::move(p1F));
        p.p01_fps_est = CalcStats(std::move(p01F));
        p.present_1s50_ms = CalcStats(std::move(pres));
        p.dl_drop_pct = CalcStats(std::move(dlD));
        p.ul_drop_pct = CalcStats(std::move(ulD));
        p.ping_p50 = CalcStats(std::move(ping));
        return p;
    };

    std::lock_guard<std::mutex> lk(mtx_);
    AbCompareResult r;
    r.before = queryPeriod(beforeStart, beforeEnd, beforeEndExclusive);
    r.after = queryPeriod(afterStart, afterEnd, false);
    r.delta.avg_fps = CalcDelta(r.before.avg_fps, r.after.avg_fps);
    r.delta.p1_fps = CalcDelta(r.before.p1_fps, r.after.p1_fps);
    r.delta.p01_fps_est = CalcDelta(r.before.p01_fps_est, r.after.p01_fps_est);
    r.delta.present_1s50_ms = CalcDelta(r.before.present_1s50_ms, r.after.present_1s50_ms);
    r.delta.dl_drop_pct = CalcDelta(r.before.dl_drop_pct, r.after.dl_drop_pct);
    r.delta.ul_drop_pct = CalcDelta(r.before.ul_drop_pct, r.after.ul_drop_pct);
    r.delta.ping_p50 = CalcDelta(r.before.ping_p50, r.after.ping_p50);
    return r;
}

std::vector<Milestone> StatsStore::ListMilestones() {
    std::lock_guard<std::mutex> lk(mtx_);
    auto list = state_.milestones;
    std::sort(list.begin(), list.end(), [](const Milestone& a, const Milestone& b) {
        std::string na = NormalizeMilestoneTime(a.event_date);
        std::string nb = NormalizeMilestoneTime(b.event_date);
        if (na != nb) return na > nb;
        return a.id > b.id;
    });
    return list;
}

Milestone StatsStore::AddMilestone(const std::string& eventDate, const std::string& title,
                                   const std::string& category, const std::string& note,
                                   const std::optional<HardwareSnapshot>& snap) {
    std::lock_guard<std::mutex> lk(mtx_);
    Milestone ms;
    ms.id = state_.next_milestone_id++;
    ms.event_date = eventDate;
    ms.title = title;
    ms.category = category.empty() ? "硬件" : category;
    ms.note = note;
    ms.created_at = NowStr();
    ms.hw_snapshot = snap;
    state_.milestones.push_back(ms);
    SaveLocked();
    return ms;
}

bool StatsStore::UpdateMilestone(int id, const std::string& eventDate, const std::string& title,
                                 const std::string& category, const std::string& note) {
    std::lock_guard<std::mutex> lk(mtx_);
    for (auto& ms : state_.milestones) {
        if (ms.id == id) {
            ms.event_date = eventDate;
            ms.title = title;
            ms.category = category.empty() ? "硬件" : category;
            ms.note = note;
            SaveLocked();
            return true;
        }
    }
    return false;
}

bool StatsStore::DeleteMilestone(int id) {
    std::lock_guard<std::mutex> lk(mtx_);
    for (size_t i = 0; i < state_.milestones.size(); i++) {
        if (state_.milestones[i].id == id) {
            state_.milestones.erase(state_.milestones.begin() + (ptrdiff_t)i);
            SaveLocked();
            return true;
        }
    }
    return false;
}

bool StatsStore::SetMatchNote(const std::string& matchUid, const std::string& note) {
    if (matchUid.empty()) return false;
    std::string clean;
    clean.reserve(std::min<size_t>(note.size(), 96));
    bool prevSpace = true;
    for (unsigned char ch : note) {
        if (ch == '\r' || ch == '\n' || ch == '\t') ch = ' ';
        if (ch == ' ') {
            if (!prevSpace) { clean.push_back(' '); prevSpace = true; }
        } else {
            clean.push_back((char)ch);
            prevSpace = false;
        }
    }
    while (!clean.empty() && clean.back() == ' ') clean.pop_back();
    // Trim safely to <= 64 UTF-8 bytes without splitting multi-byte characters
    if (clean.size() > 64) {
        size_t cut = 64;
        while (cut > 0 && ((unsigned char)clean[cut] & 0xC0) == 0x80) cut--;
        clean.resize(cut);
        while (!clean.empty() && clean.back() == ' ') clean.pop_back();
    }

    std::lock_guard<std::mutex> lk(mtx_);
    if (clean.empty()) {
        state_.match_notes.erase(matchUid);
    } else {
        state_.match_notes[matchUid] = clean;
    }
    for (auto& kv : state_.files) {
        for (auto& m : kv.second.matches) {
            if (m.match_uid == matchUid) m.user_note = clean;
        }
    }
    return SaveLocked();
}

} // namespace cs2log
