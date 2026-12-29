#include "presentation.h"
#include "log_parser.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <unordered_map>

namespace cs2log {

namespace {

std::string ToLower(std::string s) {
    for (char& c : s) if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    return s;
}

std::string Join(const std::vector<std::string>& v, const std::string& sep) {
    std::string out;
    for (size_t i = 0; i < v.size(); i++) {
        if (i > 0) out += sep;
        out += v[i];
    }
    return out;
}

std::string NormalizeMsTime(const std::string& s) {
    std::string t = s;
    while (!t.empty() && (unsigned char)t.front() <= ' ') t.erase(t.begin());
    while (!t.empty() && (unsigned char)t.back() <= ' ') t.pop_back();
    if (t.size() == 10) return t + " 00:00:00";
    if (t.size() == 16) return t + ":00";
    return t;
}

} // namespace

std::string MatchPresentation::MapZh(const std::string& code) {
    if (code.empty()) return "未知地图";
    static const std::unordered_map<std::string, std::string> kMaps = {
        {"de_dust2","炙热沙城 II"},{"de_mirage","荒漠迷城"},{"de_inferno","炼狱小镇"},
        {"de_ancient","远古遗迹"},{"de_ancient_night","远古遗迹（夜）"},{"de_anubis","阿努比斯"},
        {"de_nuke","核子危机"},{"de_overpass","死亡游乐园"},{"de_vertigo","殒命大厦"},
        {"de_train","列车停放站"},{"de_cache","死城之谜"},{"de_cbble","古堡激战"},
        {"de_canals","运河水城"},{"de_tuscan","托斯卡纳"},{"de_dust","炙热沙城"},
        {"de_shortdust","沙城激突"},{"de_shortnuke","核子危机"},{"de_shorttrain","短途列车"},
        {"de_lake","湖畔激战"},{"de_bank","金库危机"},{"de_safehouse","安全处所"},
        {"de_stmarc","圣马克镇"},{"de_sugarcane","蔗糖工厂"},
        {"cs_office","办公室"},{"cs_italy","意大利小镇"},{"cs_agency","办公大楼"},
        {"cs_assault","仓库突击"},{"cs_militia","佣兵训练营"},{"cs_alpine","阿尔卑斯"},{"cs_shelter","动物收容所"},
        {"ar_baggage","行李仓库"},{"ar_shoots","山林小寨"},{"ar_shoots_night","山林夜寨"},
        {"ar_pool_day","泳池派对"},{"ar_monastery","寒霜寺院"},{"ar_dizzy","眩晕大厦"},{"ar_lunacy","月之海"},
        {"de_thera","假日锡拉"},{"de_mills","风情磨坊"},{"de_assembly","装配车间"},
        {"de_memento","婚礼会馆"},{"de_basalt","冰火岛"},{"de_edin","爱丁堡"},
        {"de_palais","大皇宫"},{"de_whistle","火车博物馆"},{"de_jura","侏罗"},
        {"de_grail","圣杯"},{"de_brewery","酿酒厂"},{"de_dogtown","多格镇"},
        {"de_palacio","佩纳宫"},{"de_golden","黄金之岛"},{"de_rooftop","巅峰对决"},
        {"de_warden","恶魔岛"},{"de_stronghold","钢铁要塞"},{"de_poseidon","波塞冬"},
        {"de_sanctum","圣堂"},{"de_boulder","岩峰修道院"},{"de_fachwerk","木筋屋小镇"},
        {"de_debris","残翼小镇"},{"de_eldorado","黄金之城"},
        {"pwa_dust2_duels","沙二单挑"},{"aim_map","Aim 单挑"},{"aim_map2_go_pwa","Aim 单挑"},
        {"aim_redline_fp","红线单挑"},{"am_warehouse2_pwa","仓库单挑"},
        {"aim_botz","Aim Botz 练枪"},{"cs2_aim","CS2 练枪"}
    };
    auto it = kMaps.find(ToLower(code));
    return it == kMaps.end() ? code : it->second;
}

std::string MatchPresentation::ModeLabel(const std::string& mode) {
    std::string k = ToLower(mode);
    if (k == "match_online") return "联机长局";
    if (k == "short_online") return "联机短局";
    if (k == "offline") return "离线";
    return mode;
}

std::string MatchPresentation::FormatModeWithSource(const MatchRecord& m) {
    if (ToLower(m.mode_tag) == "offline") return "离线";
    bool isShort = ToLower(m.mode_tag) == "short_online";
    std::string src = ToLower(m.source_tag);
    if (src == "sdr") return isShort ? "官匹短局" : "官匹长局";
    if (src == "pwa") return isShort ? "完美短局" : "完美长局";
    if (src == "console") return isShort ? "通用短局" : "通用长局";
    return ModeLabel(m.mode_tag);
}

std::string MatchPresentation::EffectiveNote(const MatchRecord& m) {
    if (!m.user_note.empty()) return m.user_note;
    return m.auto_mode;
}

std::string MatchPresentation::SourceLabel(const std::string& source) {
    if (source.empty()) return "-";
    static const std::unordered_map<std::string, std::string> kSrc = {
        {"registry+vdf+acf","Steam 注册表自动定位"},{"registry+vdf","Steam 库配置自动定位"},
        {"pwa_appdata","完美平台配置定位"},{"pwa_config","完美平台配置定位"},
        {"fixed_drive_scan","磁盘常见路径自动定位"},{"drive_scan","磁盘常见路径自动定位"},
        {"manual","手动指定"},{"saved","已保存路径"}
    };
    auto it = kSrc.find(ToLower(source));
    return it == kSrc.end() ? source : it->second;
}

std::string MatchPresentation::SdrRegionLabel(const std::string& dc) {
    if (dc.empty()) return "";
    std::string k = ToLower(dc);
    if (k.rfind("sdr:", 0) == 0) k = k.substr(4);
    while (!k.empty() && k.front() == ' ') k.erase(k.begin());
    static const std::unordered_map<std::string, std::string> kReg = {
        {"tgd","广州"},{"can","广州"},{"pwg","广州"},{"sha","上海"},{"pws","上海"},
        {"tsn","天津"},{"pwj","天津"},{"pww","武汉"},{"pwz","浙江"},{"pwu","华北"},
        {"hkg","香港"},{"sgp","新加坡"},{"tyo","东京"},{"sel","首尔"},{"fra","法兰克福"},
        {"sto","斯德哥尔摩"},{"vie","维也纳"},{"iad","弗吉尼亚"},{"lax","洛杉矶"}
    };
    auto it = kReg.find(k);
    return it == kReg.end() ? "" : it->second;
}

std::string MatchPresentation::VprofZh(const std::string& name) {
    static const std::unordered_map<std::string, std::string> kVp = {
        {"FrameTotal","单帧总耗时"},{"Client Rendering","画面渲染"},{"Frame Boundary","帧同步等待"},
        {"Present_RenderDevice","显卡提交画面"},{"Client Simulation","游戏逻辑计算"},
        {"ClientSimulateFrame","单帧逻辑"},{"PanoramaUI","界面绘制"},{"HUD","战局信息栏"},
        {"Prediction","动作预测"},{"ClientSimulateTick","Tick 计算"},
        {"Sleeping","内置限帧休眠"},{"SoundOperators","音频处理"},{"FileSystem","磁盘读取"}
    };
    auto it = kVp.find(name);
    return it == kVp.end() ? name : it->second;
}

const std::vector<std::string>& MatchPresentation::VprofOrder() {
    static const std::vector<std::string> kOrd = {
        "FrameTotal","Client Rendering","Frame Boundary","Present_RenderDevice",
        "Client Simulation","ClientSimulateFrame","PanoramaUI","HUD",
        "Prediction","ClientSimulateTick","SoundOperators","FileSystem"
    };
    return kOrd;
}

std::string MatchPresentation::FmtDur(int sec) {
    int m = sec / 60, s = sec % 60;
    char buf[32];
    if (m <= 0) std::snprintf(buf, sizeof(buf), "%d秒", s);
    else std::snprintf(buf, sizeof(buf), "%d分%02d秒", m, s);
    return std::string(buf);
}

std::string MatchPresentation::FmtNum(double v, int digits) {
    if (!std::isfinite(v)) return "-";
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.*f", digits, v);
    return std::string(buf);
}

std::string MatchPresentation::FmtNum(const std::optional<double>& v, int digits) {
    if (!v || !std::isfinite(*v)) return "-";
    return FmtNum(*v, digits);
}

std::string MatchPresentation::FmtNumInt(const std::optional<int>& v) {
    return v ? std::to_string(*v) : "-";
}

std::string MatchPresentation::FmtShortTime(const std::string& iso) {
    if (iso.empty()) return "-";
    return iso.size() >= 16 ? iso.substr(5, 11) : iso;
}

std::string MatchPresentation::FmtMilestoneTime(const std::string& s) {
    std::string n = NormalizeMsTime(s);
    if (n.empty()) return "-";
    if (n.size() >= 19 && n.substr(17, 2) != "00") return n.substr(0, 19);
    if (n.size() >= 16) return n.substr(0, 16);
    return n;
}

std::string MatchPresentation::FmtDisplayModeSimple(const std::string& mode) {
    if (mode.empty()) return "-";
    if (mode.find("FlipDiscard") != std::string::npos) return "窗口翻转";
    if (mode.find("Discard") != std::string::npos) return "独占全屏";
    return mode;
}

std::string MatchPresentation::FmtDisplayModeRaw(const std::string& mode) {
    if (mode.empty()) return "-";
    if (mode.find("FlipDiscard") != std::string::npos) return "窗口翻转 (" + mode + ")";
    if (mode.find("Discard") != std::string::npos) return "独占全屏 (" + mode + ")";
    return mode;
}

std::string MatchPresentation::FormatP01GapText(const MatchRecord& m) {
    if (m.p1_fps <= 0.0 || !m.p01_fps_est) return "-";
    int gap = std::max(0, (int)std::llround(m.p1_fps - *m.p01_fps_est));
    if (gap == 0) return "与 1% Low 持平";
    return "较 1% Low 低 " + std::to_string(gap);
}

int MatchPresentation::P01DropSeverity(const MatchRecord& m) {
    return LogParser::ClassifyP01Severity(m.p1_fps, m.p01_fps_est);
}

const char* MatchPresentation::P01TooltipText() {
    return "基于 Unified Log-GPD 极值模型（Pickands 三点解 + 左截断/经验贝叶斯闭合）由 1% Low 与 1s max 折算至 0.1% 分位（严格 ≤ 1% Low）；原始 1s max 见专业明细";
}

bool MatchPresentation::IsRecentMatch(const MatchRecord& m) {
    if (m.ended_at.size() < 19) return false;
    std::tm tm{};
    if (std::sscanf(m.ended_at.c_str(), "%d-%d-%d %d:%d:%d",
                    &tm.tm_year, &tm.tm_mon, &tm.tm_mday, &tm.tm_hour, &tm.tm_min, &tm.tm_sec) != 6) {
        return false;
    }
    tm.tm_year -= 1900;
    tm.tm_mon -= 1;
    tm.tm_isdst = -1;
    std::time_t ended = std::mktime(&tm);
    if (ended == (std::time_t)-1) return false;
    std::time_t now = std::time(nullptr);
    double days = std::difftime(now, ended) / 86400.0;
    return days <= 7.0 && days >= -2.0;
}

StatusInfo MatchPresentation::GetShortStatus(const MatchRecord& m) {
    StatusInfo info;
    auto& tags = info.all;
    int p01Sev = P01DropSeverity(m);
    int presSev = LogParser::ClassifyPresentSeverity(m);
    double dlDrop = m.dl_drop_pct.value_or(0.0);
    double ulDrop = m.ul_drop_pct.value_or(0.0);
    double dlOoo = m.dl_ooo_pct.value_or(0.0);

    if (presSev >= 1) tags.push_back("画面提交慢");
    if (p01Sev >= 1) tags.push_back("低帧卡顿");
    if (ulDrop >= 0.5 && dlDrop >= 0.5) tags.push_back("双向丢包");
    else if (ulDrop >= 0.5) tags.push_back("上传丢包");
    else if (dlDrop >= 0.5) tags.push_back("下载丢包");
    if (dlOoo >= 2.0) tags.push_back("网络乱序");
    if (m.dl_jitter_lt1_pct && *m.dl_jitter_lt1_pct < 95.0) tags.push_back("网络抖动");

    if (tags.empty()) { info.text = "正常"; info.level = "ok"; return info; }
    bool isBad = presSev >= 2 || p01Sev >= 2 || ulDrop >= 1.0 || dlDrop >= 1.0;
    info.text = tags.size() > 2 ? (tags[0] + " · " + tags[1] + " +" + std::to_string(tags.size() - 2)) : Join(tags, " · ");
    info.level = isBad ? "bad" : "warn";
    return info;
}

std::string MatchPresentation::GetPlainAlertLine(const MatchRecord& m) {
    std::vector<std::string> parts;
    int gap = (m.p1_fps > 0 && m.p01_fps_est) ? std::max(0, (int)std::llround(m.p1_fps - *m.p01_fps_est)) : 0;
    int p01Sev = P01DropSeverity(m);
    int presSev = LogParser::ClassifyPresentSeverity(m);
    if (presSev >= 1 && m.present_1s50_ms) {
        parts.push_back("显卡提交画面偏慢 (" + FmtNum(*m.present_1s50_ms, 2) + " ms，常见原因为后台监控或悬浮窗干扰)");
    } else if (p01Sev >= 1) {
        parts.push_back("0.1% Low 明显偏低（较 1% Low 落差 " + std::to_string(gap) + " 帧）");
    }
    if (m.ul_drop_pct && *m.ul_drop_pct >= 0.5) parts.push_back("上传丢包 " + FmtNum(*m.ul_drop_pct, 2) + "%");
    if (m.dl_drop_pct && *m.dl_drop_pct >= 0.5) parts.push_back("下载丢包 " + FmtNum(*m.dl_drop_pct, 2) + "%");
    if (m.dl_ooo_pct && *m.dl_ooo_pct >= 2.0) parts.push_back("网络乱序 " + FmtNum(*m.dl_ooo_pct, 2) + "%");
    if (m.dl_jitter_lt1_pct && *m.dl_jitter_lt1_pct < 95.0) parts.push_back("网络抖动偏大（1ms 内仅 " + FmtNum(*m.dl_jitter_lt1_pct, 1) + "%）");
    return Join(parts, "；");
}

std::string MatchPresentation::BuildShareCardFileName(const MatchRecord& m) {
    // Timestamp from match ended_at ("YYYY-MM-DD HH:MM:SS" -> "YYYYMMDD_HHMM")
    std::string ts;
    int y = 0, mo = 0, d = 0, h = 0, mi = 0;
    if (m.ended_at.size() >= 16 &&
        std::sscanf(m.ended_at.c_str(), "%d-%d-%d %d:%d", &y, &mo, &d, &h, &mi) == 5 &&
        y >= 2000 && mo >= 1 && mo <= 12 && d >= 1 && d <= 31) {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%04d%02d%02d_%02d%02d", y, mo, d, h, mi);
        ts = buf;
    }

    // Human-readable map name, stripped of spaces and Windows-forbidden filename characters
    std::string mapPart = m.map_name.empty() ? "match" : MapZh(m.map_name);
    std::string safeMap;
    safeMap.reserve(mapPart.size());
    for (unsigned char c : mapPart) {
        if (c == ' ' || c == '\t') continue;
        if (c < 0x20 || c == '\\' || c == '/' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') {
            continue;
        }
        safeMap.push_back((char)c);
    }
    if (safeMap.empty()) safeMap = "match";

    std::string out = "CS2Log";
    if (!ts.empty()) out += "_" + ts;
    out += "_" + safeMap;
    if (std::isfinite(m.avg_fps) && m.avg_fps >= 1.0) {
        out += "_" + std::to_string((int)std::llround(m.avg_fps)) + "fps";
    }
    return out + ".png";
}

std::string MatchPresentation::BuildShortTextSummary(const MatchRecord& m, const HardwareInfo* hw) {
    std::vector<std::string> head;
    head.push_back(MapZh(m.map_name));
    if (!m.ended_at.empty()) head.push_back(FmtShortTime(m.ended_at));
    head.push_back(FmtDur(m.valid_sec));
    std::string mt = FormatModeWithSource(m);
    if (!mt.empty()) head.push_back(mt);
    std::string note = EffectiveNote(m);
    if (!note.empty()) head.push_back(note);

    std::string fps = "帧数：平均 " + FmtNum(m.avg_fps, 0) + " / 1% Low " + FmtNum(m.p1_fps, 0) + " / 0.1% Low ≈ " + FmtNum(m.p01_fps_est, 0);
    if (m.p1_fps > 0 && m.p01_fps_est) {
        int gap = std::max(0, (int)std::llround(m.p1_fps - *m.p01_fps_est));
        fps += gap > 0 ? ("（落差 -" + std::to_string(gap) + "）") : "（与 1% Low 持平）";
    }
    auto st = GetShortStatus(m);
    std::string net = m.ping_p50
        ? ("网络：延迟 " + std::to_string(*m.ping_p50) + " ms / 下载丢包 " + FmtNum(m.dl_drop_pct, 2) + "% / 上传丢包 " + FmtNum(m.ul_drop_pct, 2) + "% · 状态：" + st.text)
        : ((ToLower(m.mode_tag) == "offline" ? "网络：离线" : "网络：无记录") + std::string(" · 状态：") + st.text);

    std::vector<std::string> lines = { Join(head, " · "), fps, net };
    if (hw && IsRecentMatch(m)) {
        std::string sig = hw->BuildSignatureLine();
        if (!sig.empty()) lines.push_back("主机：" + sig);
    }
    return Join(lines, "\r\n");
}

std::string MatchPresentation::BuildAiPrompt(const MatchRecord& m, const HardwareInfo* hw, const AiPromptContext* ctx) {
    std::optional<int> gap;
    if (m.p1_fps > 0 && m.p01_fps_est) gap = (int)std::llround(m.p1_fps - *m.p01_fps_est);
    double dlDrop = m.dl_drop_pct.value_or(0.0);
    double ulDrop = m.ul_drop_pct.value_or(0.0);
    double dlOoo = m.dl_ooo_pct.value_or(0.0);
    bool isOffline = (ToLower(m.mode_tag) == "offline" || !m.ping_p50.has_value());
    std::string src = ToLower(m.source_tag);

    // Find top non-FrameTotal/non-ClientRendering VProf bottleneck by 1s max P50
    const VProfDetail* topSpikeSub = nullptr;
    for (const auto& d : m.vprof_details) {
        if (d.metric_name == "FrameTotal" || d.metric_name == "Client Rendering") continue;
        if (!topSpikeSub || d.max1s_p50_ms > topSpikeSub->max1s_p50_ms) topSpikeSub = &d;
    }

    const FrameCapMode capMode = LogParser::DetectFrameCapMode(m);
    const int presSev = LogParser::ClassifyPresentSeverity(m);
    std::vector<std::string> issues, hints;
    if (presSev >= 1 && m.present_1s50_ms) {
        issues.push_back("显卡画面提交偏慢：Present_RenderDevice 1s max P50 = " + FmtNum(*m.present_1s50_ms, 2) + " ms（健康基线 < 1.0 ms）");
        hints.push_back("- Present_RenderDevice 1s max P50 异常抬高通常指向 1 Hz 传感器轮询或覆盖层抢占 GPU/SMBus 锁（常见嫌疑：游戏加加 HwMonitor64、Afterburner/RTSS 传感器轮询、AIDA64/HWiNFO、主板 RGB/风扇控制套件、AMD/NVIDIA/Steam/Discord 悬浮窗，以及副屏硬件加速窗口或 MPO/全屏优化状态）。");
    }
    if (P01DropSeverity(m) >= 1 && gap) {
        std::string gLine = "0.1% Low 落差明显：1% Low " + FmtNum(m.p1_fps, 0) + " vs 0.1% Low " + FmtNum(m.p01_fps_est, 0) + "（落差 -" + std::to_string(*gap) + " FPS）";
        if (topSpikeSub && topSpikeSub->max1s_p50_ms >= 1.0) {
            gLine += "，子项中 " + topSpikeSub->metric_name + " 1s max P50 最高（" + FmtNum(topSpikeSub->max1s_p50_ms, 2) + " ms）";
        }
        issues.push_back(gLine);
        if (presSev == 0) {
            hints.push_back("- Present 正常但 0.1% Low 掉帧时，优先按 VProf 最高耗时子项追查：Client Simulation / Frame Boundary 偏高查 CPU 调度（X3D 核心停放/电源计划/温控降频/USB 中断抢占 CPU0）；FileSystem 偏高查磁盘 I/O 或着色器缓存；PanoramaUI/HUD 偏高查游戏内界面或后台覆盖层。");
        }
    }
    if (m.pagefile_free_mb && *m.pagefile_free_mb < 4096) {
        issues.push_back("启动时可用虚拟提交空间偏紧：pagefile_free = " + std::to_string(*m.pagefile_free_mb) + " MB（CS2 单进程提交常需 14–15 GB，易在多开时触发页面回收抖动）");
        hints.push_back("- 检查系统固定分页文件大小是否过小（如仅 4096 MB）或存在高提交后台进程。");
    }
    if (!isOffline && ulDrop >= 0.5) {
        issues.push_back("上传丢包（本机→服务器）：" + FmtNum(ulDrop, 2) + "%");
        hints.push_back("- 上行丢包优先查本机侧与路由器上行：后台云盘/P2P 上传、Wi-Fi 干扰、路由器上行拥塞（Bufferbloat）、网卡节能（EEE）/流控（Flow Control）/TUN 代理 MTU。");
    }
    if (!isOffline && (dlDrop >= 0.5 || dlOoo >= 2.0 || (m.dl_jitter_lt1_pct && *m.dl_jitter_lt1_pct < 95.0))) {
        std::vector<std::string> nd;
        if (dlDrop >= 0.5) nd.push_back("下载丢包 " + FmtNum(dlDrop, 2) + "%");
        if (dlOoo >= 2.0) nd.push_back("下载乱序 " + FmtNum(dlOoo, 2) + "%");
        if (m.dl_jitter_lt1_pct && *m.dl_jitter_lt1_pct < 95.0) nd.push_back("<1ms 抖动稳定率仅 " + FmtNum(*m.dl_jitter_lt1_pct, 1) + "%");
        issues.push_back("下载/线路网络异常：" + Join(nd, "，"));
        if (src == "sdr") {
            hints.push_back("- 本局经 Valve SDR 中继（" + (m.sdr_dc.empty() ? m.server_ip : m.sdr_dc) + "），乱序/抖动优先区分本地网卡与到中继节点的跨网路由。");
        } else {
            hints.push_back("- 对服务器 " + (m.server_ip.empty() ? std::string("目标 IP") : m.server_ip) + " 做路由与丢包核实（ping / pathping），排查 Wi-Fi、虚拟网卡冲突或跨网/加速器节点拥塞。");
        }
    }
    if (issues.empty()) {
        issues.push_back("本局帧数与网络指标均在健康范围内，请复核是否存在可观测的次要瓶颈或回归趋势（如无明显问题请直说“当前已很健康，无需折腾”）。");
    }

    auto vlist = m.vprof_details;
    std::sort(vlist.begin(), vlist.end(), [](const VProfDetail& a, const VProfDetail& b) {
        if (a.max1s_p50_ms != b.max1s_p50_ms) return a.max1s_p50_ms > b.max1s_p50_ms;
        return a.avg_ms > b.avg_ms;
    });
    std::vector<std::string> vrows;
    int vCap = std::min<int>(12, (int)vlist.size());
    for (int i = 0; i < vCap; i++) {
        const auto& r = vlist[(size_t)i];
        vrows.push_back("| " + r.metric_name + " (" + VprofZh(r.metric_name) + ") | " + FmtNum(r.avg_ms, 2) + " | " +
                        FmtNum(r.p99_ms, 2) + " | " + FmtNum(r.max1s_p50_ms, 2) + " | " + FmtNum(r.max1s_p95_ms, 2) + " |");
    }

    std::string resStr = (m.res_w && m.res_h) ? (std::to_string(*m.res_w) + "x" + std::to_string(*m.res_h) + (m.msaa.empty() ? "" : (" " + m.msaa))) : "-";
    std::string gapDesc;
    if (gap) {
        int g = std::max(0, *gap);
        gapDesc = g > 0 ? ("，较 1% Low 低 " + std::to_string(g) + " FPS") : "，与 1% Low 持平";
    }
    std::string srcDesc = src == "pwa" ? "CS2（完美世界竞技平台）" : (src == "sdr" ? "CS2（Steam 官匹 / SDR）" : "CS2");

    std::vector<std::string> lines;
    lines.push_back("请作为 Windows 游戏性能与网络排障工程师，基于以下实测日志诊断这局 " + srcDesc + " 的表现。");
    lines.push_back("");
    lines.push_back("## 执行与口径约束（必读）");
    lines.push_back("1. 执行模式：若你具备本机命令行权限，请先执行**只读采集命令**核实假设，未经我确认不得修改任何系统/驱动/注册表设置；若你仅能对话，请给出可直接复制执行的 PowerShell 只读命令与判读标准。");
    lines.push_back("2. 指标口径：VProf 各子项存在多线程并行，**严禁将子项耗时相加等于 FrameTotal**；`0.1% Low` 由 CS2 日志 `1% Low (P99)` 与 `1s max P50 / P95` 按 Unified Log-GPD 极值模型折算至 0.1% 分位（严格 ≤ 1% Low）；原始 `1s max P50` 专抓 1 Hz 周期微卡顿，`1s max P95` 反映偶发极端峰值。");
    lines.push_back("3. 禁止项：禁止推荐玄学优化、盲目改动我的游戏内分辨率/画质、关闭安全防护、安装第三方优化/监控软件或重装系统；每条结论必须绑定具体日志指标。");
    lines.push_back("");
    lines.push_back("## 自动初筛异常");
    for (const auto& x : issues) lines.push_back("- " + x);
    if (!hints.empty()) {
        for (const auto& h : hints) lines.push_back(h);
    }

    if (ctx && (ctx->baseline_count >= 2 || !ctx->recent_milestones.empty())) {
        lines.push_back("");
        lines.push_back("## 同图历史基线与近期变更");
        if (ctx->baseline_count >= 2) {
            std::string bl = "- " + ctx->baseline_label + "（" + std::to_string(ctx->baseline_count) + " 局均值）：平均帧 " +
                             FmtNum(ctx->base_avg_fps, 0) + " | 1% Low " + FmtNum(ctx->base_p1_fps, 0) +
                             " | 0.1% Low " + FmtNum(ctx->base_p01_fps, 0);
            if (ctx->base_present_1s50_ms) bl += " | Present 1s max P50 " + FmtNum(*ctx->base_present_1s50_ms, 2) + " ms";
            lines.push_back(bl);
        }
        if (!ctx->recent_milestones.empty()) {
            lines.push_back("- 近期变更节点：" + Join(ctx->recent_milestones, "；"));
        }
    }

    lines.push_back("");
    lines.push_back("## 本局概况与核心帧率");
    lines.push_back("- 时间：" + (m.ended_at.empty() ? "-" : m.ended_at) + " | 地图：" + MapZh(m.map_name) + " (" + (m.map_name.empty() ? "-" : m.map_name) + ") | 时长：" + FmtDur(m.valid_sec) + "（" + FormatModeWithSource(m) + "）");
    if (!m.user_note.empty()) {
        lines.push_back("- 用户备注：" + m.user_note + "（排障及对比同图基线时请务必考虑该场景/玩法差异，例如死斗、录屏或画质测试）");
    } else if (!m.auto_mode.empty()) {
        lines.push_back("- 日志识别模式：" + m.auto_mode);
    }
    lines.push_back("- 采样帧数：" + std::to_string(m.total_frames) + " 有效帧（排除菜单/加载 " + std::to_string(m.excluded_frames) + " 帧）");
    lines.push_back("- 平均帧：" + FmtNum(m.avg_fps, 1) + " FPS（帧时间 " + FmtNum(m.frame_avg_ms, 2) + " ms）");
    lines.push_back("- 1% Low：" + FmtNum(m.p1_fps, 1) + " FPS（P99 帧时间 " + FmtNum(m.frame_p99_ms, 2) + " ms）");
    std::string raw1s50 = (m.frame_1s50_ms && *m.frame_1s50_ms > 0.0)
        ? ("；原始 1s max P50 = " + FmtNum(*m.frame_1s50_ms, 2) + " ms / " + FmtNum(1000.0 / *m.frame_1s50_ms, 1) + " FPS")
        : "";
    lines.push_back("- 0.1% Low（极值尾部折算）：" + FmtNum(m.p01_fps_est, 1) + " FPS" +
                    (gapDesc.empty() && raw1s50.empty() ? "" : ("（" + (gapDesc.empty() ? raw1s50.substr(3) : (gapDesc.substr(3) + raw1s50)) + "）")));
    lines.push_back("- 偶发卡顿峰值（1s max P95）：" + FmtNum(m.spike_p95_fps, 1) + " FPS（" + FmtNum(m.frame_1s95_ms, 2) + " ms）");
    if (capMode == FrameCapMode::InGameFpsMax) {
        lines.push_back("- 限帧状态：检测到游戏内置 `fps_max` 限帧（Sleeping 占主导）；VProf 统计无法反映内置限帧器带来的 64Hz Present 锯齿，如需更稳真实 1% Low 建议改用 `fps_max 0` + RTSS / 驱动限帧");
    } else if (capMode == FrameCapMode::ExternalPresentCap) {
        lines.push_back("- 限帧状态：检测到外部 Present 边界限帧（如 RTSS / 驱动限帧），`Present_RenderDevice` 均值抬高属于稳态限帧等待而非显卡堵车");
    }

    lines.push_back("");
    lines.push_back("## VProf 子系统耗时拆解 (ms，按 1s max P50 降序)");
    lines.push_back("| 子系统 | Avg | P99 | 1s max P50 | 1s max P95 |");
    lines.push_back("| :--- | ---: | ---: | ---: | ---: |");
    if (vrows.empty()) lines.push_back("| 无数据 | - | - | - | - |");
    else for (const auto& r : vrows) lines.push_back(r);

    lines.push_back("");
    lines.push_back("## 运行环境与硬件");
    lines.push_back("- 日志显卡/驱动：" + (m.gpu_name.empty() ? "-" : m.gpu_name) + " / " + (m.driver_ver.empty() ? "-" : m.driver_ver));
    lines.push_back("- 画面与交换链：" + resStr + " | " + (m.swapchain_mode.empty() ? "-" : m.swapchain_mode));
    lines.push_back("- 启动时可用虚拟提交：" + (m.pagefile_free_mb ? (std::to_string(*m.pagefile_free_mb) + " MB") : "-"));
    if (!m.cmdline.empty()) lines.push_back("- 启动项：" + m.cmdline);
    if (hw && IsRecentMatch(m)) {
        std::vector<std::string> hwParts;
        if (!hw->cpu_short.empty()) hwParts.push_back("CPU " + hw->cpu_short);
        if (!hw->ram_full.empty()) hwParts.push_back("内存 " + hw->ram_full + (hw->ram_part.empty() ? "" : (" [" + hw->ram_part + "]")));
        if (!hw->board_short.empty()) hwParts.push_back("主板 " + hw->board_short + (hw->bios_version.empty() ? "" : (" BIOS " + hw->bios_version)));
        if (!hw->os_full.empty()) hwParts.push_back("系统 " + hw->os_full);
        if (!hw->monitor_full.empty()) hwParts.push_back("显示器 " + hw->monitor_full);
        if (!hwParts.empty()) lines.push_back("- 当前主机（非历史快照）：" + Join(hwParts, " | "));
    }

    if (!isOffline) {
        lines.push_back("");
        lines.push_back("## 双向网络统计");
        std::string srv = m.server_ip.empty() ? "-" : m.server_ip;
        std::string reg = SdrRegionLabel(m.sdr_dc);
        if (!reg.empty()) srv += " (" + reg + ")";
        lines.push_back("- 服务器：" + srv + " | 延迟 P50/P95/P98：" + FmtNumInt(m.ping_p50) + " / " + FmtNumInt(m.ping_p95) + " / " + FmtNumInt(m.ping_p98) + " ms");
        lines.push_back("- 下载（服→本）：丢包 " + FmtNum(m.dl_drop_pct, 2) + "% | 乱序 " + FmtNum(m.dl_ooo_pct, 2) + "% | <1ms 抖动 " + FmtNum(m.dl_jitter_lt1_pct, 1) + "%");
        lines.push_back("- 上传（本→服）：丢包 " + FmtNum(m.ul_drop_pct, 2) + "% | 乱序 " + FmtNum(m.ul_ooo_pct, 2) + "% | <1ms 抖动 " + FmtNum(m.ul_jitter_lt1_pct, 1) + "%");
        if (m.quality_p50 || m.quality_p5) {
            lines.push_back("- 连接质量 P50 / P5：" + FmtNumInt(m.quality_p50) + "% / " + FmtNumInt(m.quality_p5) + "%");
        }
    } else {
        lines.push_back("- 网络：离线本地对局（无联机网络统计）");
    }

    lines.push_back("");
    lines.push_back("## 请按以下结构输出");
    lines.push_back("1. **最可能根因（最多 3 条，按概率排序）**：每条引用具体数值，区分已证实与待核实；");
    lines.push_back("2. **最小只读验证步骤**：给具体 PowerShell 命令或单变量开关测试；");
    lines.push_back("3. **量化验收标准**：写明优化后下一局日志中对应指标达到什么阈值算有效。");
    return Join(lines, "\n");
}

} // namespace cs2log
