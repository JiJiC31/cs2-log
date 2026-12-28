#include "app_core.h"
#include "json_min.h"
#include "log_discover.h"
#include <cmath>
#include <cstdio>

namespace cs2log {

namespace {

std::string ToLower(std::string s) {
    for (char& c : s) if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    return s;
}

bool IEquals(const std::string& a, const std::string& b) {
    return ToLower(a) == ToLower(b);
}

std::string NowStr() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d",
                  (int)st.wYear, (int)st.wMonth, (int)st.wDay, (int)st.wHour, (int)st.wMinute, (int)st.wSecond);
    return std::string(buf);
}

std::string SerializeFp(const HardwareFingerprint& fp) {
    JsonValue o = JsonValue::Obj();
    o.obj["cpu"] = JsonValue::Str(fp.cpu);
    o.obj["gpu"] = JsonValue::Str(fp.gpu);
    o.obj["bios"] = JsonValue::Str(fp.bios);
    o.obj["ram"] = JsonValue::Str(fp.ram);
    o.obj["os"] = JsonValue::Str(fp.os);
    return DumpJson(o);
}

bool ParseFp(const std::string& json, HardwareFingerprint& fp) {
    JsonValue v;
    if (!ParseJson(json, v) || !v.IsObj()) return false;
    auto gs = [&](const char* k) {
        const JsonValue* x = v.Get(k);
        return (x && x->IsStr()) ? x->sval : std::string();
    };
    fp.cpu = gs("cpu"); fp.gpu = gs("gpu"); fp.bios = gs("bios"); fp.ram = gs("ram"); fp.os = gs("os");
    return true;
}

} // namespace

AppCore::AppCore(const std::string& statePath, bool deferInitialSync) : store(statePath) {
    hardware = SystemHardwareReader::ReadOnce();
    InitHardwareFingerprint();
    InitLogDir(deferInitialSync);
}

void AppCore::InitHardwareFingerprint() {
    HardwareFingerprint cur = SystemHardwareReader::BuildFingerprint(hardware);
    std::string curJson = SerializeFp(cur);
    std::string prevJson = store.GetSetting("last_hw_fp", "");
    if (prevJson.empty()) {
        store.SetSetting("last_hw_fp", curJson);
        return;
    }
    HardwareFingerprint prev;
    if (!ParseFp(prevJson, prev)) {
        store.SetSetting("last_hw_fp", curJson);
        return;
    }

    std::vector<std::string> diffs;
    bool hwChanged = false, osChanged = false;
    std::string singleTitle;
    if (!IEquals(prev.cpu, cur.cpu) && !cur.cpu.empty()) {
        diffs.push_back("CPU: " + (prev.cpu.empty() ? "未知" : prev.cpu) + " → " + cur.cpu);
        hwChanged = true; singleTitle = "更换 CPU";
    }
    if (!prev.gpu.empty() && !IEquals(prev.gpu, cur.gpu) && !cur.gpu.empty()) {
        diffs.push_back("显卡: " + prev.gpu + " → " + cur.gpu);
        hwChanged = true; singleTitle = "更换显卡";
    }
    if (!IEquals(prev.ram, cur.ram) && !cur.ram.empty()) {
        diffs.push_back("内存: " + (prev.ram.empty() ? "未知" : prev.ram) + " → " + cur.ram);
        hwChanged = true; singleTitle = "调整内存配置";
    }
    if (!IEquals(prev.bios, cur.bios) && !cur.bios.empty()) {
        diffs.push_back("BIOS: " + (prev.bios.empty() ? "未知" : prev.bios) + " → " + cur.bios);
        hwChanged = true; singleTitle = "BIOS 更新至 " + cur.bios;
    }
    if (!IEquals(prev.os, cur.os) && !cur.os.empty()) {
        diffs.push_back("系统: " + (prev.os.empty() ? "未知" : prev.os) + " → " + cur.os);
        osChanged = true; singleTitle = "系统更新至 " + cur.os;
    }

    if (diffs.empty()) {
        if (prev.gpu.empty() && !cur.gpu.empty()) store.SetSetting("last_hw_fp", curJson);
        return;
    }

    HardwareChange ch;
    ch.diffs = diffs;
    for (size_t i = 0; i < diffs.size(); i++) {
        if (i > 0) ch.summary += "；";
        ch.summary += diffs[i];
    }
    ch.suggested_category = hwChanged ? "硬件" : (osChanged ? "系统" : "其他");
    ch.suggested_title = (diffs.size() == 1 && !singleTitle.empty()) ? singleTitle : "主机配置变更";
    ch.suggested_note = "自动检测：" + ch.summary;
    ch.new_fp_json = curJson;
    pending_hw_change = std::move(ch);
}

std::optional<Milestone> AppCore::AcceptHardwareChangeAsMilestone() {
    std::lock_guard<std::mutex> lk(mtx_);
    if (!pending_hw_change) return std::nullopt;
    auto ch = *pending_hw_change;
    Milestone ms = store.AddMilestone(NowStr(), ch.suggested_title, ch.suggested_category, ch.suggested_note, HardwareSnapshot::FromHardware(hardware));
    if (!ch.new_fp_json.empty()) store.SetSetting("last_hw_fp", ch.new_fp_json);
    pending_hw_change.reset();
    return ms;
}

void AppCore::DismissHardwareChange() {
    std::lock_guard<std::mutex> lk(mtx_);
    if (!pending_hw_change) return;
    if (!pending_hw_change->new_fp_json.empty()) store.SetSetting("last_hw_fp", pending_hw_change->new_fp_json);
    pending_hw_change.reset();
}

void AppCore::InitLogDir(bool deferInitialSync) {
    std::string saved = store.GetSetting("log_dir", "");
    std::string savedSrc = store.GetSetting("log_source", "saved");
    if (!saved.empty()) {
        auto v = LogDiscover::ValidateLogDir(saved);
        if (v.valid) {
            log_dir = v.path;
            log_source = savedSrc.empty() ? "saved" : savedSrc;
            if (!deferInitialSync) Sync(false);
            return;
        }
    }
    auto found = LogDiscover::DiscoverCsgoLogDir();
    if (!found.path.empty()) {
        log_dir = found.path;
        log_source = found.source.empty() ? "auto" : found.source;
        store.SetSetting("log_dir", log_dir);
        store.SetSetting("log_source", log_source);
        if (!deferInitialSync) Sync(false);
    }
}

SyncSummary AppCore::Sync(bool force) {
    std::lock_guard<std::mutex> lk(mtx_);
    if (log_dir.empty()) {
        last_sync = SyncSummary();
        return last_sync;
    }
    bool needMigrate = store.GetSetting("schema_version", "") != "3";
    last_sync = store.SyncLogDir(log_dir, force || needMigrate);
    if (needMigrate && last_sync.save_ok && last_sync.files_failed == 0) {
        store.SetSetting("schema_version", "3");
    }
    return last_sync;
}

bool AppCore::SetLogDir(const std::string& rawPath, bool autoDiscover, std::string& errOut) {
    std::lock_guard<std::mutex> lk(mtx_);
    errOut.clear();
    if (autoDiscover || rawPath.empty()) {
        auto found = LogDiscover::DiscoverCsgoLogDir();
        if (found.path.empty()) {
            errOut = "未自动检测到 CS2 日志目录，请手动输入或浏览选择目录路径。";
            return false;
        }
        log_dir = found.path;
        log_source = found.source.empty() ? "auto" : found.source;
    } else {
        auto v = LogDiscover::ValidateLogDir(rawPath);
        if (!v.valid) {
            errOut = v.error.empty() ? "目录无效或不存在。" : v.error;
            return false;
        }
        log_dir = v.path;
        log_source = "manual";
    }
    store.SetSetting("log_dir", log_dir);
    store.SetSetting("log_source", log_source);
    last_sync = store.SyncLogDir(log_dir, false);
    return true;
}

LogDiagnostics AppCore::GetLogDiagnostics() {
    auto diag = LogDiscover::InspectSteamLaunchOptions();
    std::string dir;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        dir = log_dir;
    }
    if (!dir.empty()) {
        diag.pwa_log_count = (int)LogDiscover::ListPwaLogs(dir).size();
        std::string cp = dir + "\\console.log";
        WIN32_FILE_ATTRIBUTE_DATA fad{};
        if (GetFileAttributesExW(Utf8ToWide(cp).c_str(), GetFileExInfoStandard, &fad) &&
            (fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
            ULARGE_INTEGER sz{};
            sz.LowPart = fad.nFileSizeLow;
            sz.HighPart = fad.nFileSizeHigh;
            diag.has_console_log = true;
            diag.console_log_path = cp;
            diag.console_log_size_bytes = (int64_t)sz.QuadPart;
            diag.console_log_size_mb = std::round((double)sz.QuadPart / (1024.0 * 1024.0) * 100.0) / 100.0;
        }
    }
    return diag;
}

bool AppCore::ClearConsoleLog(std::string& errOut) {
    std::lock_guard<std::mutex> lk(mtx_);
    errOut.clear();
    if (log_dir.empty()) { errOut = "当前未配置有效的 CS2 日志目录。"; return false; }
    std::string cp = log_dir + "\\console.log";
    if (GetFileAttributesW(Utf8ToWide(cp).c_str()) == INVALID_FILE_ATTRIBUTES) {
        errOut = "未找到 console.log 文件。";
        return false;
    }
    // Archive first
    bool needMigrate = store.GetSetting("schema_version", "") != "3";
    last_sync = store.SyncLogDir(log_dir, needMigrate);
    if (last_sync.files_failed > 0 || !last_sync.save_ok) {
        errOut = "归档同步未完成，已取消清空以防丢失记录";
        return false;
    }

    HANDLE h = CreateFileW(Utf8ToWide(cp).c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        DWORD e = GetLastError();
        if (e == ERROR_SHARING_VIOLATION || e == ERROR_LOCK_VIOLATION) {
            errOut = "CS2 正在运行并占用 console.log，请先关闭游戏再清空";
        } else {
            errOut = "没有权限清理 console.log（错误码 " + std::to_string(e) + "）";
        }
        return false;
    }
    LARGE_INTEGER zero{};
    bool ok = SetFilePointerEx(h, zero, nullptr, FILE_BEGIN) && SetEndOfFile(h) && FlushFileBuffers(h);
    CloseHandle(h);
    if (!ok) { errOut = "截断 console.log 失败"; return false; }
    store.UpdateFileStatPreserveMatches(cp);
    return true;
}

} // namespace cs2log
