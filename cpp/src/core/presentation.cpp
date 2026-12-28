#include "presentation.h"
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
        {"SoundOperators","音频处理"},{"FileSystem","磁盘读取"}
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
    int gap = (m.p1_fps > 0 && m.p01_fps_est) ? (int)std::llround(m.p1_fps - *m.p01_fps_est) : 0;
    double dlDrop = m.dl_drop_pct.value_or(0.0);
    double ulDrop = m.ul_drop_pct.value_or(0.0);
    double dlOoo = m.dl_ooo_pct.value_or(0.0);

    if (m.present_1s50_ms && *m.present_1s50_ms >= 1.2) tags.push_back("画面提交慢");
    if (gap >= 80) tags.push_back("低帧卡顿");
    if (ulDrop >= 0.5 && dlDrop >= 0.5) tags.push_back("双向丢包");
    else if (ulDrop >= 0.5) tags.push_back("上传丢包");
    else if (dlDrop >= 0.5) tags.push_back("下载丢包");
    if (dlOoo >= 2.0) tags.push_back("网络乱序");
    if (m.dl_jitter_lt1_pct && *m.dl_jitter_lt1_pct < 95.0) tags.push_back("网络抖动");

    if (tags.empty()) { info.text = "正常"; info.level = "ok"; return info; }
    bool isBad = (m.present_1s50_ms && *m.present_1s50_ms >= 1.5) || gap >= 100 || ulDrop >= 1.0 || dlDrop >= 1.0;
    info.text = tags.size() > 2 ? (tags[0] + " · " + tags[1] + " +" + std::to_string(tags.size() - 2)) : Join(tags, " · ");
    info.level = isBad ? "bad" : "warn";
    return info;
}

std::string MatchPresentation::GetPlainAlertLine(const MatchRecord& m) {
    std::vector<std::string> parts;
    int gap = (m.p1_fps > 0 && m.p01_fps_est) ? (int)std::llround(m.p1_fps - *m.p01_fps_est) : 0;
    if (m.present_1s50_ms && *m.present_1s50_ms >= 1.2) {
        parts.push_back("显卡提交画面偏慢 (" + FmtNum(*m.present_1s50_ms, 2) + " ms，常见原因为后台监控或悬浮窗干扰)");
    } else if (gap >= 80) {
        parts.push_back("0.1% Low 明显偏低（较 1% Low 落差 " + std::to_string(gap) + " 帧）");
    }
    if (m.ul_drop_pct && *m.ul_drop_pct >= 0.5) parts.push_back("上传丢包 " + FmtNum(*m.ul_drop_pct, 2) + "%");
    if (m.dl_drop_pct && *m.dl_drop_pct >= 0.5) parts.push_back("下载丢包 " + FmtNum(*m.dl_drop_pct, 2) + "%");
    if (m.dl_ooo_pct && *m.dl_ooo_pct >= 2.0) parts.push_back("网络乱序 " + FmtNum(*m.dl_ooo_pct, 2) + "%");
    if (m.dl_jitter_lt1_pct && *m.dl_jitter_lt1_pct < 95.0) parts.push_back("网络抖动偏大（1ms 内仅 " + FmtNum(*m.dl_jitter_lt1_pct, 1) + "%）");
    return Join(parts, "；");
}

std::string MatchPresentation::BuildShortTextSummary(const MatchRecord& m, const HardwareInfo* hw) {
    std::vector<std::string> head;
    head.push_back(MapZh(m.map_name));
    if (!m.ended_at.empty()) head.push_back(FmtShortTime(m.ended_at));
    head.push_back(FmtDur(m.valid_sec));
    std::string mt = FormatModeWithSource(m);
    if (!mt.empty()) head.push_back(mt);

    std::string fps = "帧数：平均 " + FmtNum(m.avg_fps, 0) + " / 1% Low " + FmtNum(m.p1_fps, 0) + " / 0.1% Low " + FmtNum(m.p01_fps_est, 0);
    if (m.p1_fps > 0 && m.p01_fps_est) {
        int gap = (int)std::llround(m.p1_fps - *m.p01_fps_est);
        fps += gap > 0 ? ("（落差 -" + std::to_string(gap) + "）") : ("（+" + std::to_string(std::abs(gap)) + "）");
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

std::string MatchPresentation::BuildAiPrompt(const MatchRecord& m, const HardwareInfo* hw) {
    std::optional<int> gap;
    if (m.p1_fps > 0 && m.p01_fps_est) gap = (int)std::llround(m.p1_fps - *m.p01_fps_est);
    double dlDrop = m.dl_drop_pct.value_or(0.0);
    double ulDrop = m.ul_drop_pct.value_or(0.0);
    double dlOoo = m.dl_ooo_pct.value_or(0.0);

    std::vector<std::string> issues, checks;
    if (m.present_1s50_ms && *m.present_1s50_ms >= 1.2) {
        issues.push_back("显卡画面提交耗时偏高（Present_RenderDevice 1s max P50 = " + FmtNum(*m.present_1s50_ms, 2) + " ms，正常应 < 1.0 ms）");
        checks.push_back("1. 优先排查是否存在每秒 1 次轮询硬件传感器的后台程序（如游戏加加 HwMonitor64.exe、MSI Afterburner/RTSS 传感器监控、AIDA64、主板 RGB 控制软件等）在抢占显卡驱动锁或 SMBus。");
        checks.push_back("2. 检查游戏内悬浮窗/录屏覆盖层（AMD DVR、GeForce Overlay、Steam/完美悬浮窗、Discord Overlay）以及显卡驱动版本和全屏优化/MPO 状态。");
        checks.push_back("3. 如你在我本机有命令权限，请做 100ms 间隔进程突发采样或短暂关闭疑似监控进程，再对比下一局日志的 Present_RenderDevice 1s max P50 验证是否降回 1.0 ms 以内。");
    }
    if (gap && *gap >= 80 && !(m.present_1s50_ms && *m.present_1s50_ms >= 1.2)) {
        issues.push_back("0.1% Low 明显低于 1% Low（1% Low " + FmtNum(m.p1_fps, 0) + " vs 0.1% Low " + FmtNum(m.p01_fps_est, 0) + "，落差 " + std::to_string(*gap) + " 帧）");
        checks.push_back("1. 对照下方 VProf 子系统拆解表，定位哪一项的 1s max P50 / P95 异常抬高（渲染、游戏逻辑、UI 还是磁盘读取）。");
        checks.push_back("2. 检查后台周期性进程抢占、CPU 电源计划/核心调度、显卡着色器缓存、虚拟内存或磁盘占用尖峰。");
    }
    if (ulDrop >= 0.5) {
        issues.push_back("上传方向（本机→服务器）丢包 " + FmtNum(ulDrop, 2) + "%");
        checks.push_back("1. 上传丢包通常来自本机宽带上行或本地网卡/路由器侧：检查是否有后台上传占用（云盘同步、P2P/BT、视频上传）、Wi-Fi 干扰或路由器上行拥塞（Bufferbloat）。");
        checks.push_back("2. 检查网卡节能（EEE）、流控（Flow Control）、中断节流及加速器/代理的上行链路。");
    }
    if (dlDrop >= 0.5 || dlOoo >= 2.0 || (m.dl_jitter_lt1_pct && *m.dl_jitter_lt1_pct < 95.0)) {
        std::vector<std::string> nd;
        if (dlDrop >= 0.5) nd.push_back("下载丢包 " + FmtNum(dlDrop, 2) + "%");
        if (dlOoo >= 2.0) nd.push_back("下载乱序 " + FmtNum(dlOoo, 2) + "%");
        if (m.dl_jitter_lt1_pct && *m.dl_jitter_lt1_pct < 95.0) nd.push_back("<1ms 抖动占比仅 " + FmtNum(*m.dl_jitter_lt1_pct, 1) + "%");
        issues.push_back("下载/线路网络异常（" + Join(nd, "，") + "）");
        checks.push_back("1. 检查本机到服务器 " + (m.server_ip.empty() ? std::string("(见下方)") : m.server_ip) + " 的路由跳数、延迟抖动和丢包（可用 ping / pathping / mtr 实测）。");
        checks.push_back("2. 排查是否使用 Wi-Fi、双网卡/虚拟网卡冲突、加速器节点拥堵或运营商跨网路由乱序。");
    }
    if (issues.empty()) {
        issues.push_back("本局帧数与网络指标整体正常，帮我复核是否还有进一步降低延迟或提升稳定性的空间。");
        checks.push_back("请先基于下方实测数据确认无瓶颈，再给少量有实测依据的检查项，不要推荐玄学优化或盲目修改游戏画质。");
    }

    auto vlist = m.vprof_details;
    std::sort(vlist.begin(), vlist.end(), [](const VProfDetail& a, const VProfDetail& b) {
        if (a.avg_ms != b.avg_ms) return a.avg_ms > b.avg_ms;
        return a.metric_name < b.metric_name;
    });
    std::vector<std::string> vrows;
    for (const auto& r : vlist) {
        vrows.push_back("| " + r.metric_name + " (" + VprofZh(r.metric_name) + ") | " + FmtNum(r.avg_ms, 2) + " | " +
                        FmtNum(r.p99_ms, 2) + " | " + FmtNum(r.max1s_p50_ms, 2) + " | " + FmtNum(r.max1s_p95_ms, 2) + " |");
    }

    std::string resStr = (m.res_w && m.res_h) ? (std::to_string(*m.res_w) + "x" + std::to_string(*m.res_h) + " " + m.msaa) : "-";
    std::string gapDesc = gap ? ("，较 1% Low 差 " + (*gap > 0 ? ("-" + std::to_string(*gap)) : ("+" + std::to_string(std::abs(*gap)))) + " 帧") : "";
    std::string src = ToLower(m.source_tag);
    std::string srcDesc = src == "pwa" ? "CS2（完美世界竞技平台）" : (src == "sdr" ? "CS2（官方匹配 / SDR）" : "CS2");

    std::vector<std::string> lines;
    lines.push_back("请帮我分析这局 " + srcDesc + " 的性能与网络日志数据，直接定位最可能的原因并给出可验证的排查步骤（不要给空泛建议，不要盲目建议重装系统或修改我游戏内分辨率/画质设置）。");
    lines.push_back("");
    lines.push_back("## 本局发现的问题");
    for (const auto& x : issues) lines.push_back("- " + x);
    lines.push_back("");
    lines.push_back("## 对局与环境信息");
    lines.push_back("- 时间：" + (m.ended_at.empty() ? "-" : m.ended_at) + " | 地图：" + MapZh(m.map_name) + " (" + (m.map_name.empty() ? "-" : m.map_name) + ") | 时长：" + FmtDur(m.valid_sec) + " (" + ModeLabel(m.mode_tag) + ")");
    lines.push_back("- 有效帧数：" + std::to_string(m.total_frames) + "（排除菜单/加载帧 " + std::to_string(m.excluded_frames) + "）");
    lines.push_back("- 显卡与驱动：" + (m.gpu_name.empty() ? "-" : m.gpu_name) + " / " + (m.driver_ver.empty() ? "-" : m.driver_ver));
    lines.push_back("- 分辨率与抗锯齿：" + resStr);
    lines.push_back("- DX11 显示交换链：" + (m.swapchain_mode.empty() ? "-" : m.swapchain_mode));
    lines.push_back("- 启动时可用虚拟内存：" + (m.pagefile_free_mb ? (std::to_string(*m.pagefile_free_mb) + " MB") : "-"));
    lines.push_back("- 启动项：" + (m.cmdline.empty() ? "-" : m.cmdline));
    if (hw) {
        lines.push_back("");
        lines.push_back("## 当前主机配置（供参考，非历史局快照）");
        if (!hw->cpu_full.empty() || !hw->cpu_short.empty()) lines.push_back("- 处理器：" + (!hw->cpu_full.empty() ? hw->cpu_full : hw->cpu_short));
        if (!hw->gpu_name.empty()) lines.push_back("- 显卡：" + hw->gpu_name);
        if (!hw->board_summary.empty() || !hw->bios_summary.empty())
            lines.push_back("- 主板与 BIOS：" + (hw->board_summary.empty() ? "-" : hw->board_summary) + " / BIOS " + (hw->bios_summary.empty() ? "-" : hw->bios_summary));
        if (!hw->ram_full.empty()) {
            std::string ml = "- 内存：" + hw->ram_full;
            if (!hw->ram_part.empty()) ml += "（模组 " + hw->ram_part + "）";
            lines.push_back(ml);
        }
        if (!hw->os_full.empty()) lines.push_back("- 操作系统：" + hw->os_full);
        if (!hw->monitor_full.empty()) lines.push_back("- 主显示器：" + hw->monitor_full);
    }
    lines.push_back("");
    lines.push_back("## 核心帧数指标");
    lines.push_back("- 平均帧 (Avg FPS)：" + FmtNum(m.avg_fps, 1) + "（平均帧时间 " + FmtNum(m.frame_avg_ms, 2) + " ms）");
    lines.push_back("- 1% Low (P1 FPS)：" + FmtNum(m.p1_fps, 1) + "（P99 帧时间 " + FmtNum(m.frame_p99_ms, 2) + " ms）");
    lines.push_back("- 0.1% Low（按日志 1s max P50 换算）：" + FmtNum(m.p01_fps_est, 1) + "（" + FmtNum(m.frame_1s50_ms, 2) + " ms" + gapDesc + "）");
    lines.push_back("- 偶发卡顿低帧（按日志 1s max P95 换算）：" + FmtNum(m.spike_p95_fps, 1) + "（" + FmtNum(m.frame_1s95_ms, 2) + " ms）");
    lines.push_back("");
    lines.push_back("## VProf 子系统耗时拆解 (ms)");
    lines.push_back("| 子系统 | Avg | P99 | 1s max P50 | 1s max P95 |");
    lines.push_back("| :--- | ---: | ---: | ---: | ---: |");
    if (vrows.empty()) lines.push_back("| 无数据 | - | - | - | - |");
    else for (const auto& r : vrows) lines.push_back(r);
    lines.push_back("");
    lines.push_back("## 双向网络统计");
    lines.push_back("- 对局服务器：" + (m.server_ip.empty() ? std::string("离线/无") : m.server_ip));
    lines.push_back("- 延迟分布：P50 " + FmtNumInt(m.ping_p50) + " ms / P95 " + FmtNumInt(m.ping_p95) + " ms / P98 " + FmtNumInt(m.ping_p98) + " ms");
    lines.push_back("- 下载（服务器→本机）：丢包 " + FmtNum(m.dl_drop_pct, 2) + "% | 乱序 " + FmtNum(m.dl_ooo_pct, 2) + "% | <1ms 抖动占比 " + FmtNum(m.dl_jitter_lt1_pct, 1) + "%");
    lines.push_back("- 上传（本机→服务器）：丢包 " + FmtNum(m.ul_drop_pct, 2) + "% | 乱序 " + FmtNum(m.ul_ooo_pct, 2) + "% | <1ms 抖动占比 " + FmtNum(m.ul_jitter_lt1_pct, 1) + "%");
    lines.push_back("- 连接质量 P50 / P5：" + FmtNumInt(m.quality_p50) + "% / " + FmtNumInt(m.quality_p5) + "%");
    lines.push_back("");
    lines.push_back("## 建议优先核查方向");
    for (const auto& c : checks) lines.push_back(c);
    return Join(lines, "\n");
}

} // namespace cs2log
