#include "../src/core/app_core.h"
#include "../src/core/updater.h"
#include "../src/core/json_min.h"
#include "../src/core/log_discover.h"
#include "../src/core/log_parser.h"
#include "../src/core/presentation.h"
#include "../src/core/sha1.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <unordered_map>

using namespace cs2log;
namespace fs = std::filesystem;

static int g_fails = 0;

static void Check(bool cond, const char* name, const std::string& detail = "") {
    if (cond) {
        std::printf("[PASS] %s%s%s\n", name, detail.empty() ? "" : " :: ", detail.c_str());
    } else {
        g_fails++;
        std::printf("[FAIL] %s%s%s\n", name, detail.empty() ? "" : " :: ", detail.c_str());
    }
}

static bool WriteFileStr(const std::string& p, const std::string& data) {
    HANDLE h = CreateFileW(Utf8ToWide(p).c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD wr = 0;
    BOOL ok = WriteFile(h, data.data(), (DWORD)data.size(), &wr, nullptr);
    CloseHandle(h);
    return ok && wr == data.size();
}

static void SetFileLocalTime(const std::string& p, int y, int m, int d, int hh, int mi, int ss) {
    HANDLE h = CreateFileW(Utf8ToWide(p).c_str(), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    SYSTEMTIME st{};
    st.wYear = (WORD)y; st.wMonth = (WORD)m; st.wDay = (WORD)d;
    st.wHour = (WORD)hh; st.wMinute = (WORD)mi; st.wSecond = (WORD)ss;
    FILETIME localFt{}, utcFt{};
    SystemTimeToFileTime(&st, &localFt);
    LocalFileTimeToFileTime(&localFt, &utcFt);
    SetFileTime(h, nullptr, nullptr, &utcFt);
    CloseHandle(h);
}

int main() {
    SetConsoleOutputCP(CP_UTF8);

    // T1.1 SHA-1 RFC vector
    Check(ComputeSha1Hex("abc") == "a9993e364706816aba3e25717850c26c9cd0d89d", "T1.1_SHA1_RFC");

    // T1.2 SteamID64 individual check
    Check(LogParser::IsIndividualSteamId("76561198000000001") &&
          !LogParser::IsIndividualSteamId("90300670606256149") &&
          !LogParser::IsIndividualSteamId("85568392933435722") &&
          !LogParser::IsIndividualSteamId("76561190000000001"),
          "T1.2_SteamID64_Filter");

    // T1.3 JSON roundtrip & corrupt quarantine / .bak recovery
    wchar_t tmpRootW[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, tmpRootW);
    std::string testDir = WideToUtf8(tmpRootW) + "cs2log_cpp_test_" + std::to_string(GetCurrentProcessId());
    fs::remove_all(fs::path(Utf8ToWide(testDir)));
    fs::create_directories(fs::path(Utf8ToWide(testDir)));

    {
        std::string stPath = testDir + "\\bak_state.json";
        {
            StatsStore s(stPath);
            s.AddMilestone("2026-12-27 20:00:00", "换9800X3D", "硬件", "实测");
            s.AddMilestone("2026-12-28 09:00:00", "第二条", "系统", "备份触发");
        }
        // Corrupt main state.json, verify .bak recovery
        WriteFileStr(stPath, "{corrupt json!!!");
        StatsStore s2(stPath);
        auto ms = s2.ListMilestones();
        Check(!ms.empty(), "T1.3_Corrupt_Bak_Recovery", "recovered=" + std::to_string(ms.size()));
    }

    // T1.4 Synthetic cross-year rollover + AnonGameServer filtering + console.log truncation archive preserve
    {
        std::string synthDir = testDir + "\\synth";
        fs::create_directories(fs::path(Utf8ToWide(synthDir)));
        std::string cpath = synthDir + "\\console.log";
        std::string spath = synthDir + "\\state.json";

        std::string m1 =
            "12/30 23:00:00 [SteamNetSockets] AuthStatus (steamid:76561198000000001): OK (OK)\r\n"
            "12/30 23:00:30 [SteamNetSockets] AuthStatus (steamid:90300670606256149): OK (OK)\r\n"
            "12/30 23:01:00 [Client] Map: \"de_mirage\"\r\n"
            "12/30 23:10:00 [VProf] Summary of 100000 frames and 300 1-second intervals.  (100 frames excluded from analysis.)\r\n"
            "12/30 23:10:00 [VProf] FPS: Avg=450.0, P1=220.0\r\n";
        WriteFileStr(cpath, m1);
        SetFileLocalTime(cpath, 2027, 1, 2, 10, 0, 0);

        StatsStore st(spath);
        st.SyncLogDir(synthDir, false);
        auto a1 = st.ListMatches("", "", "", false, std::nullopt, false, 100, 0);
        bool crossOk = a1.size() == 1 && a1[0].ended_at == "2026-12-30 23:10:00" && a1[0].steam_id == "76561198000000001";
        Check(crossOk, "T1.4_CrossYear_And_AnonFilter", a1.empty() ? "empty" : (a1[0].ended_at + " sid=" + a1[0].steam_id));

        std::string m2 =
            "01/02 15:00:00 [SteamNetSockets] AuthStatus (steamid:76561198000000002): OK (OK)\r\n"
            "01/02 15:01:00 [Client] Map: \"de_dust2\"\r\n"
            "01/02 15:12:00 [VProf] Summary of 120000 frames and 320 1-second intervals.  (120 frames excluded from analysis.)\r\n"
            "01/02 15:12:00 [VProf] FPS: Avg=500.0, P1=250.0\r\n";
        WriteFileStr(cpath, m2);
        SetFileLocalTime(cpath, 2027, 1, 2, 15, 13, 0);
        st.SyncLogDir(synthDir, false);

        StatsStore stReload(spath);
        auto a2 = stReload.ListMatches("", "", "", false, std::nullopt, false, 100, 0);
        bool hasOld = false, hasNew = false;
        for (const auto& r : a2) {
            if (r.ended_at == "2026-12-30 23:10:00" && r.steam_id == "76561198000000001") hasOld = true;
            if (r.ended_at == "2027-01-02 15:12:00" && r.steam_id == "76561198000000002") hasNew = true;
        }
        Check(a2.size() == 2 && hasOld && hasNew, "T1.4_ArchivePreserve", "count=" + std::to_string(a2.size()));
    }

    // T1.5 Hardware Reader & Change Detection
    {
        auto hw = SystemHardwareReader::ReadOnce();
        bool hwOk = !hw.cpu_short.empty() && hw.ram_total_gb > 0 && !hw.os_full.empty();
        Check(hwOk, "T1.5_HardwareReader", hw.cpu_short + " | " + hw.gpu_name + " | " + hw.ram_full + " | " + std::to_string(hw.read_ms) + "ms");

        std::string hwState = testDir + "\\hw_state.json";
        {
            StatsStore s(hwState);
            s.SetSetting("last_hw_fp", "{\"cpu\":\"Old CPU\",\"gpu\":\"Old GPU\",\"bios\":\"1.0\",\"ram\":\"16GB DDR4 3200\",\"os\":\"19045.1\"}");
        }
        AppCore core(hwState, true);
        bool det = core.pending_hw_change.has_value();
        auto added = core.AcceptHardwareChangeAsMilestone();
        bool cleared = !core.pending_hw_change.has_value() && added.has_value() && added->hw_snapshot.has_value();
        AppCore core2(hwState, true);
        Check(det && cleared && !core2.pending_hw_change.has_value(), "T1.5_HwChange_And_Snapshot");
    }

    // T2: 1:1 Golden Parity Check against v1.3.2 C# state.json on all real local CS2 logs (skipped cleanly on CI without CS2)
    {
        auto disc = LogDiscover::DiscoverCsgoLogDir();
        if (disc.path.empty() || disc.log_count <= 0) {
            std::printf("[SKIP] T2_RealLogs :: no local CS2 logs found (clean CI runner)\n");
        } else {
            Check(true, "T2_DiscoverRealLogs", disc.source + " logs=" + std::to_string(disc.log_count));

            std::string cppState = testDir + "\\real_cpp_state.json";
            AppCore cppCore(cppState, false);
            auto sync = cppCore.last_sync;
            auto meta = cppCore.store.GetMeta();
            std::printf("  C++ parsed %d files -> %d matches in %d ms (steam_ids=%zu)\n",
                        sync.files_parsed, meta.total_matches, sync.elapsed_ms, meta.steam_ids.size());

            Check(meta.steam_ids.size() <= 1, "T2_NoGhostSteamIds", "steam_ids=" + std::to_string(meta.steam_ids.size()));

            // Cross-check against v1.3.2 real %LOCALAPPDATA%\CS2Log\state.json (read-only!)
            wchar_t ladW[MAX_PATH] = {};
            GetEnvironmentVariableW(L"LOCALAPPDATA", ladW, MAX_PATH);
            std::string v1StatePath = WideToUtf8(ladW) + "\\CS2Log\\state.json";
            if (GetFileAttributesW(Utf8ToWide(v1StatePath).c_str()) != INVALID_FILE_ATTRIBUTES) {
                // Load v1.3.2 state via StatsStore into memory (read-only copy to temp first so we NEVER touch user's state!)
                std::string v1Copy = testDir + "\\v1_copy_state.json";
                CopyFileW(Utf8ToWide(v1StatePath).c_str(), Utf8ToWide(v1Copy).c_str(), FALSE);
                StatsStore v1Store(v1Copy);

                auto v1Matches = v1Store.ListMatches("", "", "", false, std::nullopt, false, 10000, 0);
                auto v2Matches = cppCore.store.ListMatches("", "", "", false, std::nullopt, false, 10000, 0);

                std::unordered_map<std::string, MatchRecord> v2Map;
                for (const auto& m : v2Matches) v2Map[m.match_uid] = m;

                int missing = 0, fieldDiff = 0;
                for (const auto& m1 : v1Matches) {
                    auto it = v2Map.find(m1.match_uid);
                    if (it == v2Map.end()) {
                        missing++;
                        if (missing <= 5) std::printf("  MISSING uid=%s ended=%s map=%s file=%s\n", m1.match_uid.c_str(), m1.ended_at.c_str(), m1.map_name.c_str(), m1.filename.c_str());
                        continue;
                    }
                    const auto& m2 = it->second;
                    bool diff = false;
                    if (m1.map_name != m2.map_name) diff = true;
                    if (m1.mode_tag != m2.mode_tag) diff = true;
                    if (m1.valid_sec != m2.valid_sec) diff = true;
                    if (m1.health_status != m2.health_status) diff = true;
                    if (std::fabs(m1.avg_fps - m2.avg_fps) > 0.05) diff = true;
                    if (std::fabs(m1.p1_fps - m2.p1_fps) > 0.05) diff = true;
                    if (m1.p01_fps_est.has_value() != m2.p01_fps_est.has_value() ||
                        (m1.p01_fps_est && std::fabs(*m1.p01_fps_est - *m2.p01_fps_est) > 0.15)) diff = true;
                    if (m1.present_1s50_ms.has_value() != m2.present_1s50_ms.has_value() ||
                        (m1.present_1s50_ms && std::fabs(*m1.present_1s50_ms - *m2.present_1s50_ms) > 0.02)) diff = true;
                    if (m1.ping_p50 != m2.ping_p50) diff = true;
                    if (diff) {
                        fieldDiff++;
                        if (fieldDiff <= 5) {
                            std::printf("  DIFF uid=%s map(%s/%s) mode(%s/%s) health(%s/%s) p01(%.1f/%.1f) pres(%.2f/%.2f)\n",
                                        m1.match_uid.c_str(), m1.map_name.c_str(), m2.map_name.c_str(),
                                        m1.mode_tag.c_str(), m2.mode_tag.c_str(),
                                        m1.health_status.c_str(), m2.health_status.c_str(),
                                        m1.p01_fps_est.value_or(-1), m2.p01_fps_est.value_or(-1),
                                        m1.present_1s50_ms.value_or(-1), m2.present_1s50_ms.value_or(-1));
                        }
                    }
                }
                Check(missing == 0 && fieldDiff == 0 && v1Matches.size() == v2Matches.size(),
                      "T2_GoldenParity_v132_vs_v2Cpp",
                      "v1=" + std::to_string(v1Matches.size()) + " v2=" + std::to_string(v2Matches.size()) +
                      " missing=" + std::to_string(missing) + " diff=" + std::to_string(fieldDiff));

                // T1.6 FilterFacets parity
                auto f = cppCore.store.GetFilterFacets("", "", "match_online", true, 30, false);
                bool hasAllDays = false, noZeroMap = true;
                for (const auto& d : f.days) if (d.value.empty()) hasAllDays = true;
                for (const auto& mp : f.maps) if (mp.count <= 0) noZeroMap = false;
                Check(hasAllDays && noZeroMap && f.maps.size() == 2 && f.total_count == 9,
                      "T1.6_FilterFacets_Parity",
                      "long30_maps=" + std::to_string(f.maps.size()) + " total=" + std::to_string(f.total_count));
            }
        }
    }

    // T1.7 Share card default filename formatting & sanitization
    {
        MatchRecord m1;
        m1.ended_at = "2026-12-27 19:53:42";
        m1.map_name = "de_dust2";
        m1.avg_fps = 693.4;
        std::string fn1 = MatchPresentation::BuildShareCardFileName(m1);

        MatchRecord m2;
        m2.ended_at = "";
        m2.map_name = "custom:map/bad*?name";
        m2.avg_fps = 0;
        std::string fn2 = MatchPresentation::BuildShareCardFileName(m2);
        bool noBad = fn2.find(':') == std::string::npos && fn2.find('/') == std::string::npos &&
                     fn2.find('*') == std::string::npos && fn2.find('?') == std::string::npos;
        Check(fn1 == "CS2Log_20261227_1953_炙热沙城II_693fps.png" && noBad && fn2 == "CS2Log_custommapbadname.png",
              "T1.7_ShareCardFileName", fn1 + " | " + fn2);
    }

    // T1.8 AI diagnostic prompt structure, guardrails, baseline, low pagefile & offline handling
    {
        MatchRecord m;
        m.ended_at = "2026-12-27 11:36:00";
        m.map_name = "de_dust2";
        m.mode_tag = "short_online";
        m.source_tag = "pwa";
        m.valid_sec = 221;
        m.avg_fps = 675.0;
        m.p1_fps = 417.0;
        m.p01_fps_est = 244.0;
        m.present_1s50_ms = 2.85;
        m.pagefile_free_mb = 2800;
        m.ping_p50 = 16;
        m.ul_drop_pct = 1.59;
        AiPromptContext ctx;
        ctx.baseline_count = 12;
        ctx.baseline_label = "炙热沙城 II 近 30 天同类型基线";
        ctx.base_avg_fps = 660.0;
        ctx.base_p1_fps = 410.0;
        ctx.base_p01_fps = 365.0;
        ctx.base_present_1s50_ms = 0.72;
        ctx.recent_milestones.push_back("2026-12-27 20:47 换9800x3d（硬件）");
        std::string pr = MatchPresentation::BuildAiPrompt(m, nullptr, &ctx);
        bool okPr = pr.find("只读采集命令") != std::string::npos &&
                    pr.find("严禁将子项耗时相加") != std::string::npos &&
                    pr.find("Present_RenderDevice 1s max P50 = 2.85 ms") != std::string::npos &&
                    pr.find("pagefile_free = 2800 MB") != std::string::npos &&
                    pr.find("同图历史基线与近期变更") != std::string::npos &&
                    pr.find("量化验收标准") != std::string::npos;

        MatchRecord mOff;
        mOff.mode_tag = "offline";
        mOff.map_name = "de_dust2";
        mOff.avg_fps = 780.0;
        mOff.p1_fps = 350.0;
        std::string prOff = MatchPresentation::BuildAiPrompt(mOff, nullptr, nullptr);
        bool okOff = prOff.find("## 双向网络统计") == std::string::npos && prOff.find("离线本地对局") != std::string::npos;
        Check(okPr && okOff, "T1.8_AiPrompt_Quality", "online_ok=" + std::to_string(okPr) + " offline_ok=" + std::to_string(okOff));
    }

    // T1.9 Match note persistence across force resync, UTF-8 safe truncation, AI prompt & auto_mode detection
    {
        std::string noteDir = testDir + "\\note_test";
        fs::create_directories(fs::path(Utf8ToWide(noteDir)));
        std::string logFile = noteDir + "\\console.log";
        {
            std::ofstream lf{fs::path(Utf8ToWide(logFile))};
            lf << "12/28 09:04:13 [EngineServiceManager] Mounting addon '3240880604'\n"
               << "12/28 09:04:14 [Client] Map: \"de_dust2\"\n"
               << "12/28 09:04:14 [Server] Created physics for benchmark_mainmap\n"
               << "12/28 09:06:25 [VProf] Summary of 96043 frames and 123 1-second intervals.  (10902 frames excluded from analysis.)\n"
               << "12/28 09:06:25 [VProf] FPS: Avg=783.8, P1=350.5\n"
               << "12/28 09:06:25 [VProf]           FrameTotal   1.28   2.85    96043   1.28   2.85     3.05   5.95      123   3.05   5.95\n"
               << "12/28 09:06:25 [VProf] VProfLite stopped.\n";
        }
        std::string statePath = noteDir + "\\state.json";
        {
            StatsStore st(statePath);
            st.SyncLogDir(noteDir, true);
            auto list = st.ListMatches("", "", "", false, std::nullopt, false, 10, 0);
            bool autoOk = (list.size() == 1 && list[0].auto_mode == "Benchmark" &&
                           MatchPresentation::EffectiveNote(list[0]) == "Benchmark");
            bool setOk = list.size() == 1 && st.SetMatchNote(list[0].match_uid, "  死斗 · 开OBS  ");
            // Force resync must preserve user_note
            st.SyncLogDir(noteDir, true);
            auto list2 = st.ListMatches("", "", "", false, std::nullopt, false, 10, 0);
            bool keepAfterResync = (list2.size() == 1 && list2[0].user_note == "死斗 · 开OBS" &&
                                    MatchPresentation::EffectiveNote(list2[0]) == "死斗 · 开OBS");
            std::string pr = list2.size() == 1 ? MatchPresentation::BuildAiPrompt(list2[0], nullptr, nullptr) : "";
            std::string txt = list2.size() == 1 ? MatchPresentation::BuildShortTextSummary(list2[0], nullptr) : "";
            bool linkOk = pr.find("用户备注：死斗 · 开OBS") != std::string::npos &&
                          txt.find("死斗 · 开OBS") != std::string::npos;
            Check(autoOk && setOk && keepAfterResync && linkOk, "T1.9_MatchNote_Persist_And_AutoMode",
                  "auto=" + std::to_string(autoOk) + " keep=" + std::to_string(keepAfterResync) + " link=" + std::to_string(linkOk));
        }
        // Reopen from disk and clear note
        {
            StatsStore st2(statePath);
            auto list3 = st2.ListMatches("", "", "", false, std::nullopt, false, 10, 0);
            bool reloadOk = (list3.size() == 1 && list3[0].user_note == "死斗 · 开OBS");
            bool clrOk = list3.size() == 1 && st2.SetMatchNote(list3[0].match_uid, "   ");
            auto list4 = st2.ListMatches("", "", "", false, std::nullopt, false, 10, 0);
            bool fallbackOk = (list4.size() == 1 && list4[0].user_note.empty() &&
                               MatchPresentation::EffectiveNote(list4[0]) == "Benchmark");
            Check(reloadOk && clrOk && fallbackOk, "T1.10_MatchNote_Reload_And_Clear",
                  "reload=" + std::to_string(reloadOk) + " fallback=" + std::to_string(fallbackOk));
        }
    }

    // T1.11 Orthogonal duration & platform filters
    {
        std::string fDir = testDir + "\\dur_filter";
        fs::create_directories(fs::path(Utf8ToWide(fDir)));
        std::string fLog = fDir + "\\pwa_76561198000000001_20261228.log";
        {
            std::ofstream lf{fs::path(Utf8ToWide(fLog))};
            lf << "12/28 10:00:00 [Client] Map: \"de_dust2\"\n"
               << "12/28 10:00:30 Remote Connect (1.2.3.4:27015)\n"
               << "12/28 10:00:45 [VProf] Summary of 10000 frames and 35 1-second intervals.  (0 frames excluded from analysis.)\n"
               << "12/28 10:00:45 [VProf] FPS: Avg=500.0, P1=300.0\n"
               << "12/28 10:00:45 [VProf]           FrameTotal   2.00   3.33    10000   2.00   3.33     3.50   4.00       35   3.50   4.00\n"
               << "12/28 10:00:45 [Networking] Summary of connection [1.2.3.4:27015]\n"
               << "12/28 10:00:45 [Networking] Ping histogram: (100 total samples)\n"
               << "12/28 10:00:45 [Networking]      p50=15\n"
               << "12/28 10:05:00 [Client] Map: \"de_dust2\"\n"
               << "12/28 10:05:01 Remote Connect (1.2.3.4:27015)\n"
               << "12/28 10:08:00 [VProf] Summary of 80000 frames and 180 1-second intervals.  (0 frames excluded from analysis.)\n"
               << "12/28 10:08:00 [VProf] FPS: Avg=600.0, P1=380.0\n"
               << "12/28 10:08:00 [VProf]           FrameTotal   1.67   2.63    80000   1.67   2.63     2.80   3.20      180   2.80   3.20\n"
               << "12/28 10:08:00 [Networking] Summary of connection [1.2.3.4:27015]\n"
               << "12/28 10:08:00 [Networking] Ping histogram: (100 total samples)\n"
               << "12/28 10:08:00 [Networking]      p50=16\n"
               << "12/28 10:10:00 [Client] Map: \"de_mirage\"\n"
               << "12/28 10:10:01 Remote Connect (1.2.3.4:27015)\n"
               << "12/28 10:35:00 [VProf] Summary of 500000 frames and 1200 1-second intervals.  (0 frames excluded from analysis.)\n"
               << "12/28 10:35:00 [VProf] FPS: Avg=650.0, P1=400.0\n"
               << "12/28 10:35:00 [VProf]           FrameTotal   1.54   2.50   500000   1.54   2.50     2.70   3.10     1200   2.70   3.10\n"
               << "12/28 10:35:00 [Networking] Summary of connection [1.2.3.4:27015]\n"
               << "12/28 10:35:00 [Networking] Ping histogram: (100 total samples)\n"
               << "12/28 10:35:00 [Networking]      p50=17\n";
        }
        StatsStore st(fDir + "\\state.json");
        st.SyncLogDir(fDir, true);
        auto cAll = st.ListMatches("", "", "pwa", true, std::nullopt, false, 10, 0, "all").size();
        auto cGe1 = st.ListMatches("", "", "pwa", true, std::nullopt, false, 10, 0, "ge1m").size();
        auto c1to5 = st.ListMatches("", "", "pwa", true, std::nullopt, false, 10, 0, "1to5m").size();
        auto cGe5 = st.ListMatches("", "", "pwa", true, std::nullopt, false, 10, 0, "ge5m").size();
        auto cGe15 = st.ListMatches("", "", "pwa", true, std::nullopt, false, 10, 0, "ge15m").size();
        auto cSdr = st.ListMatches("", "", "sdr", true, std::nullopt, false, 10, 0, "all").size();
        Check(cAll == 3 && cGe1 == 2 && c1to5 == 1 && cGe5 == 1 && cGe15 == 1 && cSdr == 0,
              "T1.11_DurationAndPlatformFilters",
              "all=" + std::to_string(cAll) + " ge1=" + std::to_string(cGe1) +
              " 1to5=" + std::to_string(c1to5) + " ge5=" + std::to_string(cGe5) + " ge15=" + std::to_string(cGe15));
    }

    // T1.12 SemVer parsing, comparison & redirect tag extraction (pure offline)
    {
        bool okVer = AppUpdater::IsNewerVersion("v2.10.0", "2.2.0") &&
                     AppUpdater::IsNewerVersion("v2.0.3", "2.0.2") &&
                     !AppUpdater::IsNewerVersion("v2.0.2", "2.0.2") &&
                     !AppUpdater::IsNewerVersion("v2.0.1", "2.0.2") &&
                     !AppUpdater::IsNewerVersion("invalid", "2.0.2");
        std::string t1 = AppUpdater::ExtractTagFromLocation("https://gitee.com/JiJiC31/cs2-log/releases/tag/v2.0.1");
        std::string t2 = AppUpdater::ExtractTagFromLocation("https://github.com/JiJiC31/cs2-log/releases/tag/v2.1.0?foo=1");
        Check(okVer && t1 == "v2.0.1" && t2 == "v2.1.0", "T1.12_UpdaterSemVerAndLocation", t1 + " | " + t2);
    }

    fs::remove_all(fs::path(Utf8ToWide(testDir)));
    std::printf("\nSUMMARY: %s (fails=%d)\n", g_fails == 0 ? "ALL PASS" : "FAILED", g_fails);
    return g_fails == 0 ? 0 : 1;
}
