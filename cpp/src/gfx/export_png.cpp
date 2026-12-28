#include "export_png.h"
#include "d2d_engine.h"
#include "theme.h"
#include "../core/presentation.h"
#include <algorithm>
#include <cmath>
#include <malloc.h>

namespace cs2log {

bool ExportMatchShareCardPng(const MatchRecord& m, const std::string& outPath, bool isLight, const HardwareInfo* hw) {
    const int W = 2480;
    const int H = 1400;

    D2DEngine gfx;
    if (!gfx.Init(nullptr)) return false;
    if (!gfx.BeginFrame(W, H)) return false;

    Palette p = Palette::Get(isLight);
    gfx.Clear(p.bg);

    const float pad = 96.0f;
    const float cw = W - pad * 2.0f;

    // Header: logo + CS2Log + map title + meta
    gfx.FillRoundRect(D2D1::RectF(pad, 78, pad + 56, 134), 12, Rgba(0x131720));
    gfx.StrokeRoundRect(D2D1::RectF(pad, 78, pad + 56, 134), 12, p.border, 2.0f);
    gfx.FillRoundRect(D2D1::RectF(pad + 10, 104, pad + 20, 122), 2.5f, p.ok);
    gfx.FillRoundRect(D2D1::RectF(pad + 23, 95, pad + 33, 122), 2.5f, p.blue);
    gfx.FillRoundRect(D2D1::RectF(pad + 36, 86, pad + 46, 122), 2.5f, p.accent);
    gfx.DrawTextStr("CS2Log", D2D1::RectF(pad + 76, 76, pad + 320, 136), 34, 700, p.text);

    auto st = MatchPresentation::GetShortStatus(m);
    D2D1_COLOR_F stCol = st.level == "bad" ? p.bad : (st.level == "warn" ? p.warn : p.ok);
    gfx.DrawTextStr("状态 · " + st.text, D2D1::RectF(W - pad - 600, 76, W - pad, 136), 28, 700, stCol, TextAlign::Right);

    // Map + meta
    std::string mapZh = MatchPresentation::MapZh(m.map_name);
    gfx.DrawTextStr(mapZh, D2D1::RectF(pad, 174, pad + 900, 260), 62, 700, p.text);
    if (!m.map_name.empty() && m.map_name != mapZh) {
        float mw = gfx.MeasureTextWidth(mapZh, 62, 700);
        gfx.DrawTextStr(m.map_name, D2D1::RectF(pad + mw + 24, 204, pad + mw + 420, 256), 28, 400, p.text_muted);
    }

    std::string metaLine = (m.ended_at.size() >= 16 ? m.ended_at.substr(0, 16) : m.ended_at) +
                           "  ·  " + MatchPresentation::FmtDur(m.valid_sec) +
                           "  ·  " + MatchPresentation::FormatModeWithSource(m);
    std::string effNote = MatchPresentation::EffectiveNote(m);
    if (!effNote.empty()) metaLine += "  ·  " + effNote;
    gfx.DrawTextStr(metaLine, D2D1::RectF(pad, 268, W - pad, 316), 28, 400, p.text_sec);

    // 4-Column KPI card
    float ky = 356.0f, kh = 278.0f;
    gfx.FillRoundRect(D2D1::RectF(pad, ky, pad + cw, ky + kh), 18, p.surface);
    gfx.StrokeRoundRect(D2D1::RectF(pad, ky, pad + cw, ky + kh), 18, p.border, 2.0f);

    float kw = cw / 4.0f;
    int gap = (m.p1_fps > 0 && m.p01_fps_est) ? (int)std::llround(m.p1_fps - *m.p01_fps_est) : 0;
    D2D1_COLOR_F p01Col = (m.p1_fps > 0 && m.p01_fps_est && gap >= 100) ? p.bad
                        : ((m.p1_fps > 0 && m.p01_fps_est && gap >= 80) ? p.warn : p.ok);
    double maxDrop = std::max(m.dl_drop_pct.value_or(0.0), m.ul_drop_pct.value_or(0.0));
    D2D1_COLOR_F netCol = !m.ping_p50 ? p.text_muted
                        : (maxDrop >= 1.0 ? p.bad : (maxDrop >= 0.5 ? p.warn : p.text));

    std::string kLbl[4] = { "平均帧", "1% Low", "0.1% Low", "延迟 / 丢包" };
    std::string kVal[4] = {
        MatchPresentation::FmtNum(m.avg_fps, 0),
        MatchPresentation::FmtNum(m.p1_fps, 0),
        MatchPresentation::FmtNum(m.p01_fps_est, 0),
        m.ping_p50 ? (std::to_string(*m.ping_p50) + " ms") : (m.mode_tag == "offline" ? "离线" : "-")
    };
    std::string kSub[4] = {
        m.frame_avg_ms ? ("帧时间 " + MatchPresentation::FmtNum(*m.frame_avg_ms, 2) + " ms") : (std::to_string(m.total_frames) + " 帧"),
        m.frame_p99_ms ? ("慢帧线 " + MatchPresentation::FmtNum(*m.frame_p99_ms, 2) + " ms") : "-",
        (m.p1_fps > 0 && m.p01_fps_est) ? (gap > 0 ? ("较 1% Low 低 " + std::to_string(gap)) : ("较 1% Low 高 " + std::to_string(std::abs(gap)))) : "-",
        m.ping_p50 ? ("丢包 " + MatchPresentation::FmtNum(maxDrop, 2) + "%") : "本地对局"
    };
    D2D1_COLOR_F kCol[4] = { p.accent, p.blue, p01Col, netCol };

    for (int i = 0; i < 4; i++) {
        float x = pad + i * kw;
        if (i > 0) gfx.DrawLine(x, ky + 28, x, ky + kh - 28, p.border, 2.0f);
        gfx.DrawTextStr(kLbl[i], D2D1::RectF(x + 48, ky + 34, x + kw - 24, ky + 76), 28, 400, p.text_sec);
        float valPx = (i == 3 && !m.ping_p50) ? 62.0f : 96.0f;
        gfx.DrawTextStr(kVal[i], D2D1::RectF(x + 48, ky + 88, x + kw - 24, ky + 200), valPx, 700, kCol[i]);
        gfx.DrawTextStr(kSub[i], D2D1::RectF(x + 48, ky + 206, x + kw - 24, ky + 248), 26, 400, p.text_sec);
    }

    // Match details 2x3 card (y = 674)
    float my = 674.0f, mh = 270.0f;
    gfx.FillRoundRect(D2D1::RectF(pad, my, pad + cw, my + mh), 18, p.surface);
    gfx.StrokeRoundRect(D2D1::RectF(pad, my, pad + cw, my + mh), 18, p.border, 2.0f);

    std::string resStr = (m.res_w && m.res_h) ? (std::to_string(*m.res_w) + "×" + std::to_string(*m.res_h) + (m.msaa.empty() ? "" : (" " + m.msaa))) : "-";
    std::string dispStr = MatchPresentation::FmtDisplayModeSimple(m.swapchain_mode);
    std::string screenStr = (resStr != "-" && dispStr != "-") ? (resStr + " · " + dispStr) : (resStr != "-" ? resStr : dispStr);
    std::string spikeStr = m.spike_p95_fps ? (MatchPresentation::FmtNum(*m.spike_p95_fps, 0) + " FPS (" + MatchPresentation::FmtNum(m.frame_1s95_ms, 2) + " ms)") : "-";
    std::string presStr = m.present_1s50_ms ? (MatchPresentation::FmtNum(*m.present_1s50_ms, 2) + " ms") : "-";
    std::string netRange = m.ping_p50 ? ("通常 " + std::to_string(*m.ping_p50) + " / P95 " + MatchPresentation::FmtNumInt(m.ping_p95) + " / 峰值 " + MatchPresentation::FmtNumInt(m.ping_p98) + " ms") : "离线";
    std::string dropStr = m.ping_p50 ? ("下 " + MatchPresentation::FmtNum(m.dl_drop_pct, 2) + "% / 上 " + MatchPresentation::FmtNum(m.ul_drop_pct, 2) + "%") : "-";
    std::string framesStr = std::to_string(m.total_frames) + " 有效帧（排除 " + std::to_string(m.excluded_frames) + "）";

    std::string mK[6] = { "画面设置", "显卡提交 (每秒最慢)", "偶发卡顿低帧", "延迟范围", "双向丢包", "采样规模" };
    std::string mV[6] = { screenStr, presStr, spikeStr, netRange, dropStr, framesStr };
    float col3 = cw / 3.0f;
    for (int i = 0; i < 6; i++) {
        int r = i / 3, c = i % 3;
        float x = pad + c * col3 + 48.0f;
        float y = my + 34.0f + r * 112.0f;
        gfx.DrawTextStr(mK[i], D2D1::RectF(x, y, x + col3 - 72, y + 36), 24, 400, p.text_muted);
        gfx.DrawTextStr(mV[i], D2D1::RectF(x, y + 40, x + col3 - 72, y + 84), 28, 600, p.text);
    }

    // Current Host 3x2 card (for recent matches)
    if (hw && MatchPresentation::IsRecentMatch(m)) {
        float hy = 984.0f, hh = 290.0f;
        gfx.FillRoundRect(D2D1::RectF(pad, hy, pad + cw, hy + hh), 18, p.surface);
        gfx.StrokeRoundRect(D2D1::RectF(pad, hy, pad + cw, hy + hh), 18, p.border, 2.0f);
        gfx.DrawTextStr("当前主机配置", D2D1::RectF(pad + 48, hy + 26, pad + 500, hy + 64), 26, 700, p.text_sec);
        gfx.DrawTextStr("当前机器配置（非历史局快照）", D2D1::RectF(W - pad - 600, hy + 26, W - pad - 48, hy + 64), 24, 400, p.text_muted, TextAlign::Right);

        std::string boardLine = !hw->board_short.empty() ? hw->board_short : hw->board_summary;
        if (!hw->bios_version.empty()) boardLine = boardLine.empty() ? ("BIOS " + hw->bios_version) : (boardLine + " · BIOS " + hw->bios_version);
        std::string hK[6] = { "处理器", "显卡", "内存", "主板", "操作系统", "主显示器" };
        std::string hV[6] = {
            !hw->cpu_short.empty() ? hw->cpu_short : "-",
            !hw->gpu_name.empty() ? hw->gpu_name : (!m.gpu_name.empty() ? m.gpu_name : "-"),
            !hw->ram_full.empty() ? hw->ram_full : "-",
            !boardLine.empty() ? boardLine : "-",
            !hw->os_full.empty() ? hw->os_full : "-",
            !hw->monitor_full.empty() ? hw->monitor_full : "-"
        };
        for (int i = 0; i < 6; i++) {
            int r = i / 3, c = i % 3;
            float x = pad + c * col3 + 48.0f;
            float y = hy + 82.0f + r * 96.0f;
            gfx.DrawTextStr(hK[i], D2D1::RectF(x, y, x + col3 - 72, y + 32), 22, 400, p.text_muted);
            gfx.DrawTextStr(hV[i], D2D1::RectF(x, y + 36, x + col3 - 72, y + 76), 26, 600, p.text);
        }
    }

    gfx.DrawTextStr("CS2Log v2.0.3 · 本地日志离线生成", D2D1::RectF(pad, H - 76, W - pad, H - 34), 22, 400, p.text_muted, TextAlign::Right);
    gfx.EndFrameAndBlit(nullptr);
    bool ok = gfx.SaveLastBufferToPng(outPath);
    gfx.Shutdown();
    _heapmin();
    HeapCompact(GetProcessHeap(), 0);
    return ok;
}

} // namespace cs2log
