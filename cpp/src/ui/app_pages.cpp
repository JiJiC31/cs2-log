#include "app_window.h"
#include "../core/presentation.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace cs2log {

// ---------------- Tab 1: Report Page ----------------
void AppWindow::RenderReportPage(D2DEngine& gfx, const Palette& p, float x0, float cw, float& y) {
    if (!currentMatch_) {
        D2D1_RECT_F card = D2D1::RectF(x0, y + 16.0f, x0 + cw, y + 216.0f);
        gfx.FillRoundRect(card, 8.0f, p.surface);
        gfx.StrokeRoundRect(card, 8.0f, p.border);
        gfx.DrawTextStr("尚未检测到 CS2 对局日志", D2D1::RectF(x0 + 28, y + 44, x0 + cw - 28, y + 78), 18.0f, 700, p.text);
        gfx.DrawTextStr("完美世界竞技平台开打后会自动生成 pwa_*.log；Steam 官匹 / FACEIT / 5E / 社区服请点击下方按钮查看 30 秒启动项配置引导。",
                        D2D1::RectF(x0 + 28, y + 86, x0 + cw - 28, y + 136), 13.0f, 400, p.text_sec, TextAlign::Left, VAlign::Top, true);
        DrawButton(gfx, p, D2D1::RectF(x0 + 28, y + 150, x0 + 206, y + 184), "empty_guide", "打开目录与配置引导", true, [this]() { OpenDirModal(); });
        y += 240.0f;
        return;
    }

    const MatchRecord& m = *currentMatch_;

    // Hardware change banner
    if (core_.pending_hw_change) {
        D2D1_RECT_F bar = D2D1::RectF(x0, y, x0 + cw, y + 46.0f);
        gfx.FillRoundRect(bar, 6.0f, p.alert_warn_bg);
        gfx.StrokeRoundRect(bar, 6.0f, p.alert_warn_border);
        gfx.DrawTextStr("检测到主机配置变更：" + core_.pending_hw_change->summary,
                        D2D1::RectF(x0 + 14.0f, y, x0 + cw - 210.0f, y + 46.0f), 13.0f, 400, p.alert_warn_text);
        DrawButton(gfx, p, D2D1::RectF(x0 + cw - 196.0f, y + 7.0f, x0 + cw - 82.0f, y + 39.0f), "hw_accept", "记为变更节点", true, [this]() {
            if (core_.AcceptHardwareChangeAsMilestone()) {
                LoadTrendsData();
                ShowToast("已自动记录配置变更节点");
                Invalidate();
            }
        });
        DrawButton(gfx, p, D2D1::RectF(x0 + cw - 74.0f, y + 7.0f, x0 + cw - 10.0f, y + 39.0f), "hw_dismiss", "忽略", false, [this]() {
            core_.DismissHardwareChange();
            Invalidate();
        });
        y += 58.0f;
    }

    // Match header row (strict baseline & button-height alignment)
    std::string mapZh = MatchPresentation::MapZh(m.map_name);
    float mapW = gfx.MeasureTextWidth(mapZh, 22.0f, 700);
    gfx.DrawTextStr(mapZh, D2D1::RectF(x0, y, x0 + mapW + 8.0f, y + 32.0f), 22.0f, 700, p.text);
    float curX = x0 + mapW + 10.0f;
    if (!m.map_name.empty() && m.map_name != mapZh) {
        float cw2 = gfx.MeasureTextWidth(m.map_name, 13.0f, 400);
        gfx.DrawTextStr(m.map_name, D2D1::RectF(curX, y + 10.0f, curX + cw2 + 8.0f, y + 31.0f), 13.0f, 400, p.text_muted);
    }

    DrawButton(gfx, p, D2D1::RectF(x0 + cw - 106.0f, y, x0 + cw, y + 32.0f), "btn_save_card", "保存战报图", true, [this]() {
        SaveShareCardDialog();
    });

    std::string meta = (m.ended_at.size() >= 16 ? m.ended_at.substr(0, 16) : m.ended_at) +
                       " · " + MatchPresentation::FmtDur(m.valid_sec) +
                       " · " + MatchPresentation::FormatModeWithSource(m);
    float metaW = gfx.MeasureTextWidth(meta, 13.0f, 400);
    // Use identical 13.0f font size and vertical box [y+34, y+56] for both meta and note chip -> 0px baseline drift
    gfx.DrawTextStr(meta, D2D1::RectF(x0, y + 34.0f, x0 + metaW + 4.0f, y + 56.0f), 13.0f, 400, p.text_sec);

    {
        std::string effNote = MatchPresentation::EffectiveNote(m);
        bool hasUser = !m.user_note.empty();
        std::string noteLbl = hasUser ? m.user_note : (!effNote.empty() ? (effNote + " · 改备注") : "+ 备注");
        float padH = 8.0f;
        float nw = std::min(220.0f, std::ceil(gfx.MeasureTextWidth(noteLbl, 13.0f, 400)) + padH * 2.0f + 6.0f);
        float nx = x0 + metaW + 10.0f;
        float maxRight = x0 + cw - 118.0f;
        if (nx + 52.0f < maxRight) {
            if (nx + nw > maxRight) nw = maxRight - nx;
            D2D1_RECT_F nr = D2D1::RectF(nx, y + 34.0f, nx + nw, y + 56.0f);
            float nh = ButtonHoverProgress("btn_match_note");
            float np = btnFb_.PressProgress("btn_match_note");
            D2D1_RECT_F drawNr = nr;
            if (np > 0.005f) {
                drawNr.top += 0.5f * np;
                drawNr.bottom += 0.5f * np;
            }
            if (hasUser || !effNote.empty() || nh > 0.01f) {
                float vis = (hasUser || !effNote.empty()) ? 1.0f : nh;
                gfx.FillRoundRect(drawNr, 4.0f, WithAlpha(LerpColor(p.surface, p.surface_hover, nh), vis));
                gfx.StrokeRoundRect(drawNr, 4.0f, WithAlpha(LerpColor(p.border, p.border_strong, nh), vis));
            }
            D2D1_COLOR_F nc = hasUser ? p.text : LerpColor(p.text_muted, p.text, nh);
            gfx.DrawTextStr(noteLbl, D2D1::RectF(drawNr.left + 4.0f, drawNr.top, drawNr.right - 4.0f, drawNr.bottom), 13.0f, 400, nc, TextAlign::Center);
            int mid = m.id;
            std::string tip = hasUser ? ("备注：" + m.user_note + "（点击编辑或清空）")
                            : (!effNote.empty() ? ("日志自动识别：" + effNote + "（点击自定义备注）")
                                                : "给这局加备注（如死斗、回防、开录屏等）");
            RegisterHit(nr, "btn_match_note", [this, mid]() { OpenMatchNoteModalById(mid); }, tip);
        }
    }
    y += 66.0f;

    // Alert bar if abnormal
    std::string alertLine = MatchPresentation::GetPlainAlertLine(m);
    if (!alertLine.empty()) {
        bool isWarn = m.health_status == "warn";
        D2D1_RECT_F ar = D2D1::RectF(x0, y, x0 + cw, y + 40.0f);
        gfx.FillRoundRect(ar, 6.0f, isWarn ? p.alert_warn_bg : p.alert_bad_bg);
        gfx.StrokeRoundRect(ar, 6.0f, isWarn ? p.alert_warn_border : p.alert_bad_border);
        gfx.DrawTextStr(alertLine, D2D1::RectF(x0 + 14.0f, y, x0 + cw - 14.0f, y + 40.0f), 13.0f, 400, isWarn ? p.alert_warn_text : p.alert_bad_text);
        y += 52.0f;
    }

    // 4-Column KPI strip
    float kh = 108.0f;
    gfx.FillRoundRect(D2D1::RectF(x0, y, x0 + cw, y + kh), 6.0f, p.surface);
    gfx.StrokeRoundRect(D2D1::RectF(x0, y, x0 + cw, y + kh), 6.0f, p.border);

    int p01Sev = MatchPresentation::P01DropSeverity(m);
    D2D1_COLOR_F p01Col = (p01Sev >= 2) ? p.bad : ((p01Sev == 1) ? p.warn : p.ok);
    double maxDrop = std::max(m.dl_drop_pct.value_or(0.0), m.ul_drop_pct.value_or(0.0));
    D2D1_COLOR_F netCol = !m.ping_p50 ? p.text_muted
                        : (maxDrop >= 1.0 ? p.bad : (maxDrop >= 0.5 ? p.warn : p.text));

    std::string kLbl[4] = { "平均帧", "1% Low", "0.1% Low ≈", "延迟 / 丢包" };
    std::string kVal[4] = {
        MatchPresentation::FmtNum(m.avg_fps, 0),
        MatchPresentation::FmtNum(m.p1_fps, 0),
        MatchPresentation::FmtNum(m.p01_fps_est, 0),
        m.ping_p50 ? (std::to_string(*m.ping_p50) + " ms") : (m.mode_tag == "offline" ? "离线" : "-")
    };
    std::string kSub[4] = {
        m.frame_avg_ms ? ("帧时间 " + MatchPresentation::FmtNum(*m.frame_avg_ms, 2) + " ms") : (std::to_string(m.total_frames) + " 帧"),
        m.frame_p99_ms ? ("慢帧线 " + MatchPresentation::FmtNum(*m.frame_p99_ms, 2) + " ms") : "-",
        MatchPresentation::FormatP01GapText(m),
        m.ping_p50 ? ("丢包 " + MatchPresentation::FmtNum(maxDrop, 2) + "%" + (m.dl_jitter_lt1_pct ? (" · 稳定率 " + MatchPresentation::FmtNum(*m.dl_jitter_lt1_pct, 1) + "%") : ""))
                   : (m.mode_tag == "offline" ? "本地对局" : "无网络记录")
    };
    D2D1_COLOR_F kCol[4] = { p.accent, p.blue, p01Col, netCol };

    float kw = cw / 4.0f;
    for (int i = 0; i < 4; i++) {
        float kx = x0 + i * kw;
        if (i > 0) gfx.DrawLine(std::round(kx) + 0.5f, y, std::round(kx) + 0.5f, y + kh, p.border, 1.0f);
        D2D1_RECT_F lr = D2D1::RectF(kx + 24.0f, y + 12.0f, kx + kw - 12.0f, y + 32.0f);
        gfx.DrawTextStr(kLbl[i], lr, 13.0f, 400, p.text_sec);
        if (i == 2) RegisterHit(lr, "kpi_p01_tip", nullptr, MatchPresentation::P01TooltipText());
        bool isOff = (i == 3 && !m.ping_p50);
        gfx.DrawTextStr(kVal[i], D2D1::RectF(kx + 24.0f, isOff ? y + 40.0f : y + 32.0f, kx + kw - 12.0f, y + 76.0f),
                        isOff ? 24.0f : 34.0f, 700, kCol[i]);
        gfx.DrawTextStr(kSub[i], D2D1::RectF(kx + 24.0f, y + 78.0f, kx + kw - 12.0f, y + 98.0f), 12.5f, 400, p.text_sec);
    }
    y += kh + 14.0f;

    // 3-Column Match Quick Summary (aligned to KPI 24px left padding)
    std::string resStr = (m.res_w && m.res_h) ? (std::to_string(*m.res_w) + "×" + std::to_string(*m.res_h) + (m.msaa.empty() ? "" : (" " + m.msaa))) : "-";
    std::string dispSimple = MatchPresentation::FmtDisplayModeSimple(m.swapchain_mode);
    std::string screenStr = (resStr != "-" && dispSimple != "-") ? (resStr + " · " + dispSimple) : (resStr != "-" ? resStr : dispSimple);
    std::string netRange = m.ping_p50 ? ("通常 " + std::to_string(*m.ping_p50) + " ms · 峰值 " + MatchPresentation::FmtNumInt(m.ping_p98) + " ms") : (m.mode_tag == "offline" ? "离线" : "-");
    std::string dropPair = m.ping_p50 ? ("下载 " + MatchPresentation::FmtNum(m.dl_drop_pct, 2) + "% · 上传 " + MatchPresentation::FmtNum(m.ul_drop_pct, 2) + "%") : "-";

    float col3W = (cw - 48.0f - 48.0f) / 3.0f;
    std::string qK[3] = { "画面", "延迟范围", "收发丢包" };
    std::string qV[3] = { screenStr, netRange, dropPair };
    for (int i = 0; i < 3; i++) {
        float qx = x0 + 24.0f + i * (col3W + 24.0f);
        gfx.DrawTextStr(qK[i], D2D1::RectF(qx, y, qx + col3W, y + 18.0f), 12.0f, 400, p.text_muted);
        gfx.DrawTextStr(qV[i], D2D1::RectF(qx, y + 20.0f, qx + col3W, y + 40.0f), 13.0f, 400, p.text);
    }
    y += 50.0f;

    // 3x2 Current Host section (directly below Match Quick Summary for recent matches)
    if (MatchPresentation::IsRecentMatch(m)) {
        gfx.DrawLine(x0, std::round(y) + 0.5f, x0 + cw, std::round(y) + 0.5f, p.border, 1.0f);
        y += 14.0f;
        gfx.DrawTextStr("当前主机", D2D1::RectF(x0 + 24.0f, y, x0 + 200.0f, y + 18.0f), 12.0f, 700, p.text_muted);
        gfx.DrawTextStr("当前机器配置（非历史局快照）", D2D1::RectF(x0 + cw - 260.0f, y, x0 + cw - 24.0f, y + 18.0f), 12.0f, 400, p.text_muted, TextAlign::Right);
        y += 26.0f;

        const auto& hw = core_.hardware;
        std::string boardStr = !hw.board_short.empty() ? hw.board_short : hw.board_summary;
        if (!hw.bios_version.empty()) boardStr = boardStr.empty() ? ("BIOS " + hw.bios_version) : (boardStr + " · BIOS " + hw.bios_version);
        std::string hK[6] = { "处理器", "显卡", "内存", "主板", "系统", "显示器" };
        std::string hV[6] = {
            !hw.cpu_short.empty() ? hw.cpu_short : "-",
            !hw.gpu_name.empty() ? hw.gpu_name : (!m.gpu_name.empty() ? m.gpu_name : "-"),
            !hw.ram_full.empty() ? hw.ram_full : "-",
            !boardStr.empty() ? boardStr : "-",
            !hw.os_full.empty() ? hw.os_full : "-",
            !hw.monitor_full.empty() ? hw.monitor_full : "-"
        };
        for (int i = 0; i < 6; i++) {
            int r = i / 3, c = i % 3;
            float hx = x0 + 24.0f + c * (col3W + 24.0f);
            float hy = y + r * 48.0f;
            gfx.DrawTextStr(hK[i], D2D1::RectF(hx, hy, hx + col3W, hy + 17.0f), 12.0f, 400, p.text_muted);
            gfx.DrawTextStr(hV[i], D2D1::RectF(hx, hy + 19.0f, hx + col3W, hy + 38.0f), 13.0f, 400, p.text);
        }
        y += 102.0f;
        gfx.DrawLine(x0, std::round(y) + 0.5f, x0 + cw, std::round(y) + 0.5f, p.border, 1.0f);
    }
    y += 14.0f;

    // Pro Action Bar
    D2D1_RECT_F rProBtn = D2D1::RectF(x0, y, x0 + 128.0f, y + 32.0f);
    {
        float ht = ButtonHoverProgress("btn_pro_toggle");
        float pt = btnFb_.PressProgress("btn_pro_toggle");
        D2D1_RECT_F drawR = rProBtn;
        if (pt > 0.005f) {
            drawR.left += 1.0f * pt; drawR.right -= 1.0f * pt;
            drawR.top += 0.9f * pt;  drawR.bottom += 0.1f * pt;
        }
        D2D1_COLOR_F bg = LerpColor(p.surface, p.surface_hover, ht);
        if (pt > 0.01f) bg = LerpColor(bg, p.seg_track, 0.35f * std::min(1.0f, pt));
        gfx.FillRoundRect(drawR, 6.0f, bg);
        gfx.StrokeRoundRect(drawR, 6.0f, LerpColor(p.border, p.border_strong, std::max(ht, std::min(1.0f, pt))));
        const char* lbl = proExpanded_ ? "收起专业明细" : "展开专业明细";
        float tw = gfx.MeasureTextWidth(lbl, 13.0f, 400);
        float groupW = tw + 14.0f;
        float gx = drawR.left + ((drawR.right - drawR.left) - groupW) * 0.5f;
        D2D1_COLOR_F cc = LerpColor(p.text_sec, p.text, std::max(ht, std::min(1.0f, pt)));
        gfx.DrawTextStr(lbl, D2D1::RectF(gx, drawR.top, gx + tw + 2.0f, drawR.bottom), 13.0f, 400, cc);
        float cx = gx + tw + 10.0f, cy = (drawR.top + drawR.bottom) * 0.5f;
        float proFlip = std::clamp(proAnim_.initialized ? proAnim_.value : (proExpanded_ ? 1.0f : 0.0f), 0.0f, 1.0f);
        float cdy = 1.75f * (1.0f - 2.0f * proFlip);
        gfx.DrawLine(cx - 3.5f, cy - cdy, cx, cy + cdy, cc, 1.4f);
        gfx.DrawLine(cx, cy + cdy, cx + 3.5f, cy - cdy, cc, 1.4f);
        RegisterHit(rProBtn, "btn_pro_toggle", [this]() { SetProExpanded(!proExpanded_); });
    }
    D2D1_RECT_F rCopyTxt = D2D1::RectF(x0 + 138.0f, y, x0 + 250.0f, y + 32.0f);
    DrawButton(gfx, p, rCopyTxt, "btn_copy_txt", "复制文字战报", false, [this, rCopyTxt]() {
        if (currentMatch_) {
            CopyToClipboard(MatchPresentation::BuildShortTextSummary(*currentMatch_, &core_.hardware));
            TriggerButtonConfirm("btn_copy_txt", "已复制", rCopyTxt);
            ShowToast("已复制文字战报");
        }
    }, "复制简洁的 3–4 行纯文本战报");
    D2D1_RECT_F rCopyAi = D2D1::RectF(x0 + 260.0f, y, x0 + 376.0f, y + 32.0f);
    DrawButton(gfx, p, rCopyAi, "btn_copy_ai", "复制给 AI 分析", false, [this, rCopyAi]() {
        if (currentMatch_) {
            AiPromptContext ctx = core_.BuildAiPromptContext(*currentMatch_);
            CopyToClipboard(MatchPresentation::BuildAiPrompt(*currentMatch_, &core_.hardware, &ctx));
            TriggerButtonConfirm("btn_copy_ai", "已复制", rCopyAi);
            ShowToast("已复制 AI 分析提示词");
        }
    }, "复制本局完整性能、同图基线与排障协议给 AI 分析");
    y += 48.0f;

    // Collapsible Pro Details with organic spring drawer unfold & staggered VProf bars
    float proProg = proAnim_.initialized ? proAnim_.value : (proExpanded_ ? 1.0f : 0.0f);
    if (proProg > 0.004f) {
        float proStartY = y;
        bool clippingPro = (proAnim_.active || proProg < 0.996f);
        if (clippingPro) {
            gfx.PushClip(D2D1::RectF(x0 - 4.0f, proStartY, x0 + cw + 4.0f, proStartY + std::max(1.0f, proFullHeight_ * proProg)));
        }
        gfx.DrawLine(x0, std::round(y) + 0.5f, x0 + cw, std::round(y) + 0.5f, p.border, 1.0f);
        y += 20.0f;
        float gutter = 44.0f;
        float leftW = (cw - gutter) * 0.55f;
        float rightW = cw - gutter - leftW;
        float rx0 = x0 + leftW + gutter;

        // Left: VProf bars
        float ly = y;
        gfx.DrawTextStr("帧耗时拆解", D2D1::RectF(x0, ly, x0 + 140.0f, ly + 30.0f), 17.0f, 700, p.text);
        std::vector<SelectOption> vOpts = {
            { "max1s_p50_ms", "每秒最慢帧" },
            { "max1s_p95_ms", "偶发卡顿峰值" },
            { "avg_ms", "平均耗时" }
        };
        std::vector<std::string> vTips = {
            "每 1 秒最慢帧的中位耗时（日志 1s max P50，专抓 1 Hz 周期掉帧）",
            "对局中偶发剧烈卡顿时的峰值耗时（日志 1s max P95，约每 20 秒最卡那一瞬）",
            "整局单帧平均耗时（日志 Avg）"
        };
        float segW = MeasureSegGroupWidth(gfx, vOpts);
        DrawSegGroup(gfx, p, x0 + leftW - segW, ly + 1.0f, 28.0f, vOpts, vprofMetric_, "vprof_seg",
                     [this](const std::string& v) { vprofMetric_ = v; Invalidate(); }, &vTips);
        ly += 36.0f;
        gfx.DrawTextStr("各子项独立采样且存在多线程并行，数值不累加等于总耗时",
                        D2D1::RectF(x0, ly, x0 + leftW, ly + 18.0f), 12.0f, 400, p.text_muted);
        ly += 28.0f;

        auto valOf = [&](const VProfDetail& d) {
            if (vprofMetric_ == "max1s_p95_ms") return d.max1s_p95_ms;
            if (vprofMetric_ == "avg_ms") return d.avg_ms;
            return d.max1s_p50_ms;
        };
        std::vector<VProfDetail> sortedVp = m.vprof_details;
        double maxV = 1.0;
        for (const auto& d : sortedVp) maxV = std::max(maxV, valOf(d));
        // Order by VprofOrder first
        const auto& ord = MatchPresentation::VprofOrder();
        std::sort(sortedVp.begin(), sortedVp.end(), [&](const VProfDetail& a, const VProfDetail& b) {
            auto idxOf = [&](const std::string& n) {
                for (size_t i = 0; i < ord.size(); i++) if (ord[i] == n) return (int)i;
                return 999;
            };
            int ia = idxOf(a.metric_name), ib = idxOf(b.metric_name);
            if (ia != ib) return ia < ib;
            return valOf(a) > valOf(b);
        });
        int maxRows = std::min<int>(10, (int)sortedVp.size());
        for (int i = 0; i < maxRows; i++) {
            const auto& d = sortedVp[(size_t)i];
            double v = valOf(d);
            bool isBadPres = (d.metric_name == "Present_RenderDevice" && v >= 1.2 && vprofMetric_ == "max1s_p50_ms");
            gfx.DrawTextStr(MatchPresentation::VprofZh(d.metric_name), D2D1::RectF(x0, ly, x0 + leftW - 90.0f, ly + 18.0f), 13.0f, 400, p.text);
            gfx.DrawTextStr(MatchPresentation::FmtNum(v, 2) + " ms", D2D1::RectF(x0 + leftW - 90.0f, ly, x0 + leftW, ly + 18.0f),
                            13.0f, 400, isBadPres ? p.bad : p.text, TextAlign::Right);
            float frac = (float)std::clamp(v / maxV, 0.01, 1.0);
            float barScale = 1.0f;
            if (proExpanded_ && proElapsed_ >= 0.0f) {
                barScale = EvalUnitSpring(proElapsed_ - (float)i * 0.026f, 14.0f, 0.78f);
            }
            D2D1_RECT_F tr = D2D1::RectF(x0, ly + 22.0f, x0 + leftW, ly + 28.0f);
            gfx.FillRoundRect(tr, 3.0f, p.track_bg);
            if (barScale > 0.01f) {
                float bw = std::min(leftW, leftW * frac * barScale);
                gfx.FillRoundRect(D2D1::RectF(x0, ly + 22.0f, x0 + bw, ly + 28.0f), 3.0f, isBadPres ? p.bad : p.blue);
            }
            ly += 38.0f;
        }

        // Right: Network + System params
        float ry = y;
        gfx.DrawTextStr("网络与系统参数", D2D1::RectF(rx0, ry, rx0 + rightW, ry + 30.0f), 17.0f, 700, p.text);
        ry += 40.0f;
        if (m.ping_p50) {
            float c0 = rx0, c1 = rx0 + rightW * 0.46f, c2 = rx0 + rightW * 0.64f, c3 = rx0 + rightW * 0.82f;
            gfx.DrawTextStr("方向", D2D1::RectF(c0, ry, c1, ry + 22), 12.5f, 400, p.text_muted);
            gfx.DrawTextStr("丢包", D2D1::RectF(c1, ry, c2, ry + 22), 12.5f, 400, p.text_muted, TextAlign::Right);
            gfx.DrawTextStr("乱序", D2D1::RectF(c2, ry, c3, ry + 22), 12.5f, 400, p.text_muted, TextAlign::Right);
            gfx.DrawTextStr("抖动 <1ms", D2D1::RectF(c3, ry, rx0 + rightW, ry + 22), 12.5f, 400, p.text_muted, TextAlign::Right);
            ry += 26.0f;
            gfx.DrawLine(rx0, std::round(ry) + 0.5f, rx0 + rightW, std::round(ry) + 0.5f, p.border, 1.0f);

            auto netRow = [&](const char* dir, std::optional<double> drop, std::optional<double> ooo, std::optional<double> jit, bool checkOoo) {
                ry += 4.0f;
                gfx.DrawTextStr(dir, D2D1::RectF(c0, ry, c1, ry + 26), 13.0f, 400, p.text);
                gfx.DrawTextStr(MatchPresentation::FmtNum(drop, 2) + "%", D2D1::RectF(c1, ry, c2, ry + 26), 13.0f, 400,
                                (drop && *drop >= 0.5) ? p.bad : p.text, TextAlign::Right);
                gfx.DrawTextStr(MatchPresentation::FmtNum(ooo, 2) + "%", D2D1::RectF(c2, ry, c3, ry + 26), 13.0f, 400,
                                (checkOoo && ooo && *ooo >= 2.0) ? p.warn : p.text, TextAlign::Right);
                gfx.DrawTextStr(MatchPresentation::FmtNum(jit, 1) + "%", D2D1::RectF(c3, ry, rx0 + rightW, ry + 26), 13.0f, 400, p.text, TextAlign::Right);
                ry += 30.0f;
                gfx.DrawLine(rx0, std::round(ry) + 0.5f, rx0 + rightW, std::round(ry) + 0.5f, p.border_hair, 1.0f);
            };
            netRow("下载（服务器→本机）", m.dl_drop_pct, m.dl_ooo_pct, m.dl_jitter_lt1_pct, true);
            netRow("上传（本机→服务器）", m.ul_drop_pct, m.ul_ooo_pct, m.ul_jitter_lt1_pct, false);
            ry += 16.0f;
        } else {
            gfx.DrawTextStr("本局为离线对局，无联机网络统计", D2D1::RectF(rx0, ry, rx0 + rightW, ry + 24.0f), 13.0f, 400, p.text_muted);
            ry += 34.0f;
            gfx.DrawLine(rx0, std::round(ry) + 0.5f, rx0 + rightW, std::round(ry) + 0.5f, p.border_hair, 1.0f);
            ry += 14.0f;
        }

        std::string pingDist = m.ping_p50 ? ("通常 " + std::to_string(*m.ping_p50) + " / P95 " + MatchPresentation::FmtNumInt(m.ping_p95) + " / 峰值 " + MatchPresentation::FmtNumInt(m.ping_p98) + " ms") : "-";
        std::string spikeStr = m.spike_p95_fps ? (MatchPresentation::FmtNum(*m.spike_p95_fps, 0) + " FPS · " + MatchPresentation::FmtNum(m.frame_1s95_ms, 2) + " ms") : "-";
        std::string kvs[8][2] = {
            { "本局显卡", m.gpu_name.empty() ? "-" : m.gpu_name },
            { "显卡驱动版本", m.driver_ver.empty() ? "-" : m.driver_ver },
            { "底层显示模式", MatchPresentation::FmtDisplayModeRaw(m.swapchain_mode) },
            { "延迟分布", pingDist },
            { "对局服务器 IP", m.server_ip.empty() ? "-" : m.server_ip },
            { "有效 / 排除帧数", std::to_string(m.total_frames) + " / " + std::to_string(m.excluded_frames) },
            { "偶发卡顿低帧", spikeStr },
            { "显卡提交 (每秒最慢)", m.present_1s50_ms ? (MatchPresentation::FmtNum(*m.present_1s50_ms, 2) + " ms") : "-" }
        };
        float halfW = (rightW - 18.0f) * 0.5f;
        for (int i = 0; i < 8; i++) {
            int r = i / 2, c = i % 2;
            float ix = rx0 + c * (halfW + 18.0f);
            float iy = ry + r * 52.0f;
            gfx.DrawTextStr(kvs[i][0], D2D1::RectF(ix, iy, ix + halfW, iy + 18.0f), 12.0f, 400, p.text_muted);
            gfx.DrawTextStr(kvs[i][1], D2D1::RectF(ix, iy + 20.0f, ix + halfW, iy + 40.0f), 13.0f, 400, p.text);
            gfx.DrawLine(ix, std::round(iy + 46.0f) + 0.5f, ix + halfW, std::round(iy + 46.0f) + 0.5f, p.border_hair, 1.0f);
        }
        ry += 4 * 52.0f + 12.0f;
        float fullEndY = std::max(ly, ry) + 14.0f;
        proFullHeight_ = std::max(120.0f, fullEndY - proStartY);
        if (clippingPro) {
            gfx.PopClip();
            y = proStartY + proFullHeight_ * proProg;
        } else {
            y = fullEndY;
        }
    }

    // Recent Matches Table
    gfx.DrawLine(x0, std::round(y) + 0.5f, x0 + cw, std::round(y) + 0.5f, p.border, 1.0f);
    y += 14.0f;
    gfx.DrawTextStr("最近对局", D2D1::RectF(x0, y, x0 + 160.0f, y + 30.0f), 17.0f, 700, p.text);
    // Navigation button with subtle directional → hover nudge + universal press spring
    {
        D2D1_RECT_F rAll = D2D1::RectF(x0 + cw - 96.0f, y, x0 + cw, y + 30.0f);
        float ht = ButtonHoverProgress("btn_all_matches");
        float pt = btnFb_.PressProgress("btn_all_matches");
        D2D1_RECT_F drawR = rAll;
        if (pt > 0.005f) {
            drawR.left += 1.0f * pt; drawR.right -= 1.0f * pt;
            drawR.top += 0.9f * pt;  drawR.bottom += 0.1f * pt;
        }
        D2D1_COLOR_F bg = LerpColor(p.surface, p.surface_hover, ht);
        if (pt > 0.01f) bg = LerpColor(bg, p.seg_track, 0.35f * std::min(1.0f, pt));
        D2D1_COLOR_F bd = LerpColor(p.border, p.border_strong, std::max(ht, std::min(1.0f, pt)));
        D2D1_COLOR_F fg = LerpColor(p.text_sec, p.text, std::max(ht, std::min(1.0f, pt)));
        gfx.FillRoundRect(drawR, 6.0f, bg);
        gfx.StrokeRoundRect(drawR, 6.0f, bd);
        float tw = gfx.MeasureTextWidth("查看全部", 13.0f, 400);
        float ax = drawR.left + ((drawR.right - drawR.left) - (tw + 14.0f)) * 0.5f;
        gfx.DrawTextStr("查看全部", D2D1::RectF(ax, drawR.top, ax + tw + 2.0f, drawR.bottom), 13.0f, 400, fg);
        float arrowShift = 3.2f * ht;
        gfx.DrawTextStr("→", D2D1::RectF(ax + tw + 2.0f + arrowShift, drawR.top, drawR.right - 2.0f, drawR.bottom), 13.0f, 400, fg);
        RegisterHit(rAll, "btn_all_matches", [this]() { SwitchTab("matches"); });
    }
    y += 38.0f;

    // Columns (10 columns: Time, Map, Mode/Source, Note, Duration, Avg, 1% Low, 0.1% Low, Ping/Loss, Status)
    // Guaranteed to fit within cw - 20 without clipping past the right edge
    float innerW = std::max(320.0f, cw - 20.0f);
    float fixedSum = 92 + 68 + 68 + 60 + 62 + 86 + 96; // 532
    float colW[10];
    if (innerW >= fixedSum + 280.0f) {
        float remW = innerW - fixedSum;
        colW[0] = 92;
        colW[1] = remW * 0.24f; // Map
        colW[2] = 68;           // Type
        colW[3] = remW * 0.26f; // Note (independent column!)
        colW[4] = 68;           // Duration
        colW[5] = 60;           // Avg
        colW[6] = 62;           // 1% Low
        colW[7] = 86;           // 0.1% Low ≈
        colW[8] = 96;           // Ping / Loss
        colW[9] = remW * 0.50f; // Status (clean, uncrowded)
    } else {
        float base[10] = { 92, 68, 68, 72, 68, 60, 62, 86, 96, 140 };
        float sumB = 812.0f;
        for (int i = 0; i < 10; i++) colW[i] = innerW * (base[i] / sumB);
    }
    float colX[10];
    colX[0] = x0 + 10.0f;
    for (int i = 1; i < 10; i++) colX[i] = colX[i - 1] + colW[i - 1];

    const char* hdr[10] = { "时间", "地图", "类型", "备注", "时长", "平均帧", "1% Low", "0.1% Low ≈", "延迟 / 丢包", "状态" };
    TextAlign alg[10] = { TextAlign::Left, TextAlign::Left, TextAlign::Left, TextAlign::Left, TextAlign::Right, TextAlign::Right, TextAlign::Right, TextAlign::Right, TextAlign::Right, TextAlign::Left };
    for (int i = 0; i < 10; i++) {
        float lx = colX[i] + (i == 9 ? 16.0f : (i == 3 ? 6.0f : 0.0f));
        D2D1_RECT_F hr = D2D1::RectF(lx, y, colX[i] + colW[i], y + 28.0f);
        gfx.DrawTextStr(hdr[i], hr, 12.5f, 400, p.text_muted, alg[i]);
        if (i == 7) RegisterHit(hr, "rec_p01_tip", nullptr, MatchPresentation::P01TooltipText());
    }
    y += 30.0f;
    gfx.DrawLine(x0, std::round(y) + 0.5f, x0 + cw, std::round(y) + 0.5f, p.border, 1.0f);

    int take = std::min<int>(6, (int)recentMatches_.size());
    for (int i = 0; i < take; i++) {
        const auto& rm = recentMatches_[(size_t)i];
        bool isSel = (rm.id == m.id);
        std::string rid = "rec_row_" + std::to_string(rm.id);
        std::string rNoteId = "rec_note_" + std::to_string(rm.id);
        float rowHt = std::max(ButtonHoverProgress(rid), ButtonHoverProgress(rNoteId));
        bool rowHov = IsHovered(rid) || IsHovered(rNoteId);
        D2D1_RECT_F rr = D2D1::RectF(x0, y, x0 + cw, y + 36.0f);
        if (isSel) gfx.FillRect(rr, p.selected_row);
        else if (rowHt > 0.01f) gfx.FillRect(rr, LerpColor(p.bg, p.surface_hover, rowHt));

        auto st = MatchPresentation::GetShortStatus(rm);
        std::string effNote = MatchPresentation::EffectiveNote(rm);
        D2D1_COLOR_F stCol = st.level == "bad" ? p.bad : (st.level == "warn" ? p.warn : (isSel ? p.text_sec : p.text_muted));
        D2D1_COLOR_F noteCol = !rm.user_note.empty() ? p.text : (!effNote.empty() ? p.text_sec : p.text_muted);
        std::string noteDisp = !effNote.empty() ? effNote : (rowHov ? "+ 备注" : "-");

        std::string netStr = rm.ping_p50 ? (std::to_string(*rm.ping_p50) + "ms / " + MatchPresentation::FmtNum(std::max(rm.dl_drop_pct.value_or(0.0), rm.ul_drop_pct.value_or(0.0)), 1) + "%") : "-";
        std::string vals[10] = {
            MatchPresentation::FmtShortTime(rm.ended_at),
            MatchPresentation::MapZh(rm.map_name),
            MatchPresentation::FormatModeWithSource(rm),
            noteDisp,
            MatchPresentation::FmtDur(rm.valid_sec),
            MatchPresentation::FmtNum(rm.avg_fps, 0),
            MatchPresentation::FmtNum(rm.p1_fps, 0),
            MatchPresentation::FmtNum(rm.p01_fps_est, 0),
            netStr,
            st.text
        };
        for (int c = 0; c < 10; c++) {
            if (c == 3) {
                D2D1_RECT_F ncRect = D2D1::RectF(colX[3], y + 5.0f, colX[3] + colW[3] - 6.0f, y + 31.0f);
                bool nh = IsHovered(rNoteId);
                if (nh) {
                    gfx.FillRoundRect(ncRect, 4.0f, p.surface);
                    gfx.StrokeRoundRect(ncRect, 4.0f, p.border_strong);
                }
                gfx.DrawTextStr(vals[3], D2D1::RectF(colX[3] + 6.0f, y, colX[3] + colW[3] - 12.0f, y + 36.0f),
                                13.0f, 400, nh ? p.text : noteCol, TextAlign::Left);
                continue;
            }
            float lx = colX[c] + (c == 9 ? 16.0f : 0.0f);
            D2D1_COLOR_F col = (c == 9) ? stCol : (c == 2 ? p.text_sec : p.text);
            gfx.DrawTextStr(vals[c], D2D1::RectF(lx, y, colX[c] + colW[c], y + 36.0f), 13.0f, 400, col, alg[c]);
        }
        int mid = rm.id;
        RegisterHit(rr, rid, [this, mid]() { LoadReportData(mid); Invalidate(); }, "", false,
                    [this, mid]() { OpenMatchNoteModalById(mid); });
        D2D1_RECT_F nHit = D2D1::RectF(colX[3] + 2.0f, y + 4.0f, colX[3] + colW[3] - 4.0f, y + 32.0f);
        std::string nTip = !effNote.empty() ? ("备注：" + effNote + "（点击编辑）") : "点击给这局添加备注";
        RegisterHit(nHit, rNoteId, [this, mid]() { OpenMatchNoteModalById(mid); }, nTip, false,
                    [this, mid]() { OpenMatchNoteModalById(mid); });
        y += 36.0f;
        gfx.DrawLine(x0, std::round(y) + 0.5f, x0 + cw, std::round(y) + 0.5f, p.border_hair, 1.0f);
    }
}

// ---------------- Tab 2: Trends (统计) Page ----------------
void AppWindow::RenderTrendsPage(D2DEngine& gfx, const Palette& p, float x0, float cw, float& y) {
    // Filter toolbar (orthogonal: Map x Platform/Type x Duration x Days)
    float fx = x0;
    DrawDropdownBtn(gfx, p, D2D1::RectF(fx, y, fx + 166.0f, y + 32.0f), "tr_map", trMapOpts_, trMap_, [this](const std::string& v) {
        trMap_ = v; SyncTrendFilters("map"); LoadTrendsData();
    });
    fx += 174.0f;
    DrawDropdownBtn(gfx, p, D2D1::RectF(fx, y, fx + 116.0f, y + 32.0f), "tr_mode", trModeOpts_, trMode_, [this](const std::string& v) {
        trMode_ = v; SyncTrendFilters("mode"); LoadTrendsData();
    });
    fx += 124.0f;
    DrawDropdownBtn(gfx, p, D2D1::RectF(fx, y, fx + 160.0f, y + 32.0f), "tr_dur", trDurationOpts_, trDuration_, [this](const std::string& v) {
        trDuration_ = v; SyncTrendFilters("duration"); LoadTrendsData();
    });
    fx += 168.0f;
    DrawDropdownBtn(gfx, p, D2D1::RectF(fx, y, fx + 106.0f, y + 32.0f), "tr_days", trDaysOpts_, trDays_, [this](const std::string& v) {
        trDays_ = v; SyncTrendFilters("days"); LoadTrendsData();
    });

    DrawButton(gfx, p, D2D1::RectF(x0 + cw - 118.0f, y, x0 + cw, y + 32.0f), "btn_add_ms", "添加变更节点", true, [this]() {
        OpenMilestoneModal(nullptr);
    });
    y += 48.0f;

    // Chart Card
    float cardH = 330.0f;
    gfx.FillRoundRect(D2D1::RectF(x0, y, x0 + cw, y + cardH), 6.0f, p.surface);
    gfx.StrokeRoundRect(D2D1::RectF(x0, y, x0 + cw, y + cardH), 6.0f, p.border);

    std::string title = (!trMap_.empty() ? (MatchPresentation::MapZh(trMap_) + " ") : "") +
                        "帧率统计 (" + std::to_string(trendMatches_.size()) + " 局)";
    gfx.DrawTextStr(title, D2D1::RectF(x0 + 20.0f, y + 14.0f, x0 + 420.0f, y + 42.0f), 17.5f, 700, p.text);

    // Right header: [折线 | 柱状] + divider + 3 series legend toggles
    std::vector<SelectOption> cOpts = { { "line", "折线" }, { "bar", "柱状" } };
    float segW = MeasureSegGroupWidth(gfx, cOpts);
    float segX = x0 + cw - 20.0f - segW;
    DrawSegGroup(gfx, p, segX, y + 14.0f, 28.0f, cOpts, trendChart_.is_bar_mode ? "bar" : "line", "chart_mode",
                 [this](const std::string& v) { SetTrendChartBar(v == "bar", true); });

    float sepX = segX - 15.0f;
    gfx.DrawLine(std::round(sepX) + 0.5f, y + 21.0f, std::round(sepX) + 0.5f, y + 35.0f, p.border, 1.0f);

    struct LegSpec { const char* lbl; D2D1_COLOR_F col; bool* flag; const char* id; const char* tip; };
    LegSpec legs[3] = {
        { "0.1% Low ≈", p.ok, &trendChart_.show_p01, "leg_p01", MatchPresentation::P01TooltipText() },
        { "1% Low", p.blue, &trendChart_.show_p1, "leg_p1", "" },
        { "平均帧", p.accent, &trendChart_.show_avg, "leg_avg", "" }
    };
    float lx = sepX - 14.0f;
    for (int i = 0; i < 3; i++) {
        float lw = gfx.MeasureTextWidth(legs[i].lbl, 13.0f, 400);
        float itemW = 18.0f + lw;
        lx -= itemW;
        D2D1_RECT_F hr = D2D1::RectF(lx, y + 14.0f, lx + itemW, y + 42.0f);
        D2D1_RECT_F sw = D2D1::RectF(lx, y + 23.0f, lx + 10.0f, y + 33.0f);
        float lht = ButtonHoverProgress(legs[i].id);
        if (*legs[i].flag) gfx.FillRoundRect(sw, 2.5f, legs[i].col);
        else gfx.StrokeRoundRect(sw, 2.5f, legs[i].col, 1.5f);
        D2D1_COLOR_F lfg = *legs[i].flag ? LerpColor(p.text_sec, p.text, lht) : LerpColor(p.text_muted, p.text_sec, lht);
        gfx.DrawTextStr(legs[i].lbl, D2D1::RectF(lx + 16.0f, y + 14.0f, lx + itemW + 4.0f, y + 42.0f),
                        13.0f, 400, lfg);
        bool* flagPtr = legs[i].flag;
        RegisterHit(hr, legs[i].id, [this, flagPtr]() {
            *flagPtr = !(*flagPtr);
            TriggerChartEnterAnim();
            Invalidate();
        }, legs[i].tip);
        lx -= 16.0f;
    }

    trendChart_.Render(gfx, p, D2D1::RectF(x0 + 12.0f, y + 50.0f, x0 + cw - 12.0f, y + cardH - 10.0f));
    y += cardH + 20.0f;

    // 2-Column Compare (1.35*) & Milestones (0.65*)
    gfx.DrawLine(x0, std::round(y) + 0.5f, x0 + cw, std::round(y) + 0.5f, p.border, 1.0f);
    y += 18.0f;
    float gap2 = 36.0f;
    float leftW = (cw - gap2) * (1.35f / 2.0f);
    float rightW = cw - gap2 - leftW;
    float rx0 = x0 + leftW + gap2;

    // Left: A/B Compare
    float ly = y;
    gfx.DrawTextStr("变更前后对比", D2D1::RectF(x0, ly, x0 + 160.0f, ly + 32.0f), 17.5f, 700, p.text);
    std::vector<SelectOption> msOpts;
    if (milestones_.empty()) msOpts.push_back({ "", "请先添加变更节点" });
    else for (const auto& ms : milestones_) {
        std::string tStr = MatchPresentation::FmtMilestoneTime(ms.event_date);
        if (tStr.size() > 16) tStr = tStr.substr(0, 16);
        msOpts.push_back({ std::to_string(ms.id), tStr + " · " + ms.title });
    }
    std::vector<SelectOption> winOpts = { {"7","±7 天"},{"14","±14 天"},{"30","±30 天"},{"adj","相邻节点"} };
    DrawDropdownBtn(gfx, p, D2D1::RectF(x0 + leftW - 96.0f, ly, x0 + leftW, ly + 32.0f), "ab_win", winOpts, abWindow_, [this](const std::string& v) {
        abWindow_ = v; LoadAbCompareData();
    });
    float msDdLeft = std::max(x0 + 124.0f, x0 + leftW - 364.0f);
    DrawDropdownBtn(gfx, p, D2D1::RectF(msDdLeft, ly, x0 + leftW - 104.0f, ly + 32.0f), "ab_ms", msOpts,
                    abMilestoneId_ > 0 ? std::to_string(abMilestoneId_) : "", [this](const std::string& v) {
        abMilestoneId_ = std::atoi(v.c_str()); LoadAbCompareData();
    });
    ly += 42.0f;

    if (milestones_.empty()) {
        gfx.DrawTextStr("添加变更节点后，这里会自动统计该日期前后各 14 天的帧率变化。", D2D1::RectF(x0, ly, x0 + leftW, ly + 40.0f), 13.0f, 400, p.text_sec, TextAlign::Left, VAlign::Top, true);
        ly += 44.0f;
    } else if (abResult_) {
        if (trMap_.empty()) {
            gfx.DrawTextStr("提示：建议筛选单张地图对比，避免不同地图负载差异", D2D1::RectF(x0, ly, x0 + leftW, ly + 18.0f), 12.0f, 400, p.text_muted);
            ly += 22.0f;
        }
        gfx.DrawTextStr(abCaption_, D2D1::RectF(x0, ly, x0 + leftW, ly + 18.0f), 12.0f, 400, p.text_sec);
        ly += 22.0f;
        if (!abSnapshotSummary_.empty()) {
            D2D1_RECT_F sr = D2D1::RectF(x0, ly, x0 + leftW, ly + 18.0f);
            gfx.DrawTextStr(abSnapshotSummary_, sr, 12.0f, 400, p.text_muted);
            RegisterHit(sr, "ab_snap_tip", nullptr, abSnapshotTip_);
            ly += 24.0f;
        }
        float ac0 = x0, ac1 = x0 + leftW * 0.42f, ac2 = x0 + leftW * 0.62f, ac3 = x0 + leftW * 0.82f;
        auto abRow = [&](const char* k, const std::string& bv, const std::string& av, const std::string& dv, D2D1_COLOR_F dCol, bool isHdr) {
            D2D1_COLOR_F bc = isHdr ? p.text_muted : p.text;
            gfx.DrawTextStr(k, D2D1::RectF(ac0, ly, ac1, ly + 30.0f), 13.0f, 400, bc);
            gfx.DrawTextStr(bv, D2D1::RectF(ac1, ly, ac2, ly + 30.0f), 13.0f, 400, bc, TextAlign::Right);
            gfx.DrawTextStr(av, D2D1::RectF(ac2, ly, ac3, ly + 30.0f), 13.0f, 400, bc, TextAlign::Right);
            gfx.DrawTextStr(dv, D2D1::RectF(ac3, ly, x0 + leftW, ly + 30.0f), 13.0f, isHdr ? 400 : 700, isHdr ? p.text_muted : dCol, TextAlign::Right);
            ly += 31.0f;
            gfx.DrawLine(x0, std::round(ly) + 0.5f, x0 + leftW, std::round(ly) + 0.5f, isHdr ? p.border : p.border_hair, 1.0f);
        };
        auto abMetric = [&](const char* k, std::optional<double> bv, std::optional<double> av, int dig, bool lowerBetter) {
            std::string diffTxt = "-";
            D2D1_COLOR_F dc = p.text;
            if (bv && av) {
                double d = *av - *bv;
                diffTxt = (d >= 0 ? "+" : "") + MatchPresentation::FmtNum(d, dig);
                bool good = lowerBetter ? (d < -0.05) : (d > 0.5);
                bool bad = lowerBetter ? (d > 0.05) : (d < -0.5);
                if (good) dc = p.ok; else if (bad) dc = p.bad;
            }
            abRow(k, MatchPresentation::FmtNum(bv, dig), MatchPresentation::FmtNum(av, dig), diffTxt, dc, false);
        };
        abRow("指标", "变更前", "变更后", "变化", p.text_muted, true);
        abRow("对局数", std::to_string(abResult_->before.count), std::to_string(abResult_->after.count), "-", p.text_muted, false);
        abMetric("平均帧", abResult_->before.avg_fps.avg, abResult_->after.avg_fps.avg, 0, false);
        abMetric("1% Low", abResult_->before.p1_fps.avg, abResult_->after.p1_fps.avg, 0, false);
        abMetric("0.1% Low ≈", abResult_->before.p01_fps_est.avg, abResult_->after.p01_fps_est.avg, 0, false);
        abMetric("显卡提交 (ms)", abResult_->before.present_1s50_ms.avg, abResult_->after.present_1s50_ms.avg, 2, true);
    }

    // Right: Milestones list
    float ry = y;
    gfx.DrawTextStr("已记录的变更节点", D2D1::RectF(rx0, ry, rx0 + rightW, ry + 32.0f), 17.5f, 700, p.text);
    ry += 42.0f;
    if (milestones_.empty()) {
        gfx.DrawTextStr("还没有变更节点。点击右上角“添加变更节点”，例如记录换 CPU、换驱动或卸载监控软件的时间。",
                        D2D1::RectF(rx0, ry, rx0 + rightW, ry + 64.0f), 13.0f, 400, p.text_sec, TextAlign::Left, VAlign::Top, true);
        ry += 68.0f;
    } else {
        for (size_t i = 0; i < milestones_.size(); i++) {
            const auto& ms = milestones_[i];
            float rowStart = ry;
            gfx.DrawTextStr(ms.title, D2D1::RectF(rx0, ry, rx0 + rightW - 76.0f, ry + 20.0f), 13.5f, 600, p.text);
            std::string meta = MatchPresentation::FmtMilestoneTime(ms.event_date);
            if (!ms.category.empty()) meta += " · " + ms.category;
            if (!ms.note.empty()) meta += " · " + ms.note;
            gfx.DrawTextStr(meta, D2D1::RectF(rx0, ry + 22.0f, rx0 + rightW - 76.0f, ry + 40.0f), 12.5f, 400, p.text_sec);
            float rh = 48.0f;
            if (ms.hw_snapshot && !ms.hw_snapshot->summary.empty()) {
                D2D1_RECT_F sr = D2D1::RectF(rx0, ry + 42.0f, rx0 + rightW - 10.0f, ry + 60.0f);
                gfx.DrawTextStr("快照：" + ms.hw_snapshot->summary, sr, 11.5f, 400, p.text_muted);
                RegisterHit(sr, "ms_snap_" + std::to_string(ms.id), nullptr, ms.hw_snapshot->BuildToolTip());
                rh = 66.0f;
            }
            Milestone copyMs = ms;
            int mid = ms.id;
            D2D1_RECT_F rEdit = D2D1::RectF(rx0 + rightW - 72.0f, rowStart + 2.0f, rx0 + rightW - 38.0f, rowStart + 24.0f);
            D2D1_RECT_F rDel = D2D1::RectF(rx0 + rightW - 34.0f, rowStart + 2.0f, rx0 + rightW, rowStart + 24.0f);
            gfx.DrawTextStr("编辑", rEdit, 12.5f, 400, IsHovered("ms_edit_" + std::to_string(mid)) ? p.text : p.text_sec, TextAlign::Center);
            gfx.DrawTextStr("删除", rDel, 12.5f, 400, IsHovered("ms_del_" + std::to_string(mid)) ? p.bad : p.text_sec, TextAlign::Center);
            RegisterHit(rEdit, "ms_edit_" + std::to_string(mid), [this, copyMs]() { OpenMilestoneModal(&copyMs); });
            RegisterHit(rDel, "ms_del_" + std::to_string(mid), [this, mid]() {
                core_.store.DeleteMilestone(mid);
                LoadTrendsData();
                ShowToast("已删除节点");
                Invalidate();
            });
            ry += rh;
            gfx.DrawLine(rx0, std::round(ry) + 0.5f, rx0 + rightW, std::round(ry) + 0.5f, p.border_hair, 1.0f);
            ry += 6.0f;
        }
    }
    y = std::max(ly, ry) + 24.0f;

    // Server stats table
    gfx.DrawLine(x0, std::round(y) + 0.5f, x0 + cw, std::round(y) + 0.5f, p.border, 1.0f);
    y += 16.0f;
    gfx.DrawTextStr("服务器线路统计", D2D1::RectF(x0, y, x0 + 240.0f, y + 26.0f), 17.5f, 700, p.text);
    y += 34.0f;
    if (serverStats_.empty()) {
        gfx.DrawTextStr("当前时间范围内暂无联机服务器统计", D2D1::RectF(x0, y, x0 + 360.0f, y + 24.0f), 13.0f, 400, p.text_sec);
        y += 30.0f;
    } else {
        float scX[7] = { x0 + 8, x0 + cw * 0.28f, x0 + cw * 0.37f, x0 + cw * 0.50f, x0 + cw * 0.63f, x0 + cw * 0.76f, x0 + cw * 0.88f };
        float scR[7] = { scX[1], scX[2], scX[3], scX[4], scX[5], scX[6], x0 + cw - 8 };
        const char* sh[7] = { "服务器 / 节点", "局数", "通常延迟", "下载丢包", "上传丢包", "下载乱序", "1ms 稳定率" };
        for (int i = 0; i < 7; i++) gfx.DrawTextStr(sh[i], D2D1::RectF(scX[i], y, scR[i], y + 26.0f), 12.5f, 400, p.text_muted, i == 0 ? TextAlign::Left : TextAlign::Right);
        y += 28.0f;
        gfx.DrawLine(x0, std::round(y) + 0.5f, x0 + cw, std::round(y) + 0.5f, p.border, 1.0f);

        int maxS = std::min<int>(12, (int)serverStats_.size());
        for (int i = 0; i < maxS; i++) {
            const auto& sr = serverStats_[(size_t)i];
            std::string ipLbl = sr.server_ip;
            if (!sr.region_label.empty()) ipLbl += " (" + sr.region_label + ")";
            std::string sv[7] = {
                ipLbl, std::to_string(sr.matches),
                sr.avg_ping_p50 ? (MatchPresentation::FmtNum(*sr.avg_ping_p50, 0) + " ms") : "-",
                MatchPresentation::FmtNum(sr.avg_dl_drop, 2) + "%",
                MatchPresentation::FmtNum(sr.avg_ul_drop, 2) + "%",
                MatchPresentation::FmtNum(sr.avg_dl_ooo, 2) + "%",
                MatchPresentation::FmtNum(sr.avg_jitter_lt1, 1) + "%"
            };
            for (int c = 0; c < 7; c++) {
                D2D1_COLOR_F col = p.text;
                if (c == 3 && sr.avg_dl_drop && *sr.avg_dl_drop >= 0.5) col = p.bad;
                if (c == 4 && sr.avg_ul_drop && *sr.avg_ul_drop >= 0.5) col = p.bad;
                if (c == 5 && sr.avg_dl_ooo && *sr.avg_dl_ooo >= 2.0) col = p.warn;
                gfx.DrawTextStr(sv[c], D2D1::RectF(scX[c], y, scR[c], y + 34.0f), 13.0f, 400, col, c == 0 ? TextAlign::Left : TextAlign::Right);
            }
            y += 34.0f;
            gfx.DrawLine(x0, std::round(y) + 0.5f, x0 + cw, std::round(y) + 0.5f, p.border_hair, 1.0f);
        }
    }
}

// ---------------- Tab 3: Matches (对局) Page ----------------
void AppWindow::RenderMatchesPage(D2DEngine& gfx, const Palette& p, float x0, float cw, float& y) {
    // Row 1: Filter toolbar (Map x Type x Duration x Note x AnomalyOnly) — fits cleanly at Min 1040px & 1180px
    float fx = x0;
    DrawDropdownBtn(gfx, p, D2D1::RectF(fx, y, fx + 154.0f, y + 32.0f), "m_map", mMapOpts_, mMap_, [this](const std::string& v) {
        mMap_ = v; SyncMatchFilters("map"); LoadMatchesData(); ScrollTo(0.0f);
    });
    fx += 162.0f;
    DrawDropdownBtn(gfx, p, D2D1::RectF(fx, y, fx + 112.0f, y + 32.0f), "m_mode", mModeOpts_, mMode_, [this](const std::string& v) {
        mMode_ = v; SyncMatchFilters("mode"); LoadMatchesData(); ScrollTo(0.0f);
    });
    fx += 120.0f;
    DrawDropdownBtn(gfx, p, D2D1::RectF(fx, y, fx + 148.0f, y + 32.0f), "m_dur", mDurationOpts_, mDuration_, [this](const std::string& v) {
        mDuration_ = v; SyncMatchFilters("duration"); LoadMatchesData(); ScrollTo(0.0f);
    });
    fx += 156.0f;
    DrawDropdownBtn(gfx, p, D2D1::RectF(fx, y, fx + 136.0f, y + 32.0f), "m_note", mNoteOpts_, mNote_, [this](const std::string& v) {
        mNote_ = v; LoadMatchesData(); ScrollTo(0.0f);
    });
    fx += 144.0f;
    DrawCheckbox(gfx, p, fx, y, "m_anom", "只看异常局", mAnomalyOnly_, [this]() {
        mAnomalyOnly_ = !mAnomalyOnly_; SyncMatchFilters("flag"); LoadMatchesData(); ScrollTo(0.0f);
    });
    gfx.DrawTextStr("共 " + std::to_string(matchesSummary_.count) + " 局",
                    D2D1::RectF(x0 + cw - 120.0f, y, x0 + cw, y + 32.0f), 13.0f, 400, p.text_sec, TextAlign::Right);
    y += 42.0f;

    // Row 2: Compact analytical summary strip for current filter set + 1-click Reset when filtered
    bool hasActiveFilter = !mMap_.empty() || !mMode_.empty() || mDuration_ != "ge1m" || !mNote_.empty() || mAnomalyOnly_;
    float sy = y;
    float sx = x0 + 2.0f;
    auto drawStatItem = [&](const std::string& lbl, const std::string& val, D2D1_COLOR_F valCol) {
        float lw = std::ceil(gfx.MeasureTextWidth(lbl, 12.0f, 400));
        gfx.DrawTextStr(lbl, D2D1::RectF(sx, sy, sx + lw + 4.0f, sy + 26.0f), 12.0f, 400, p.text_muted, TextAlign::Left);
        sx += lw + 5.0f;
        float vw = std::ceil(gfx.MeasureTextWidth(val, 12.5f, 600));
        gfx.DrawTextStr(val, D2D1::RectF(sx, sy, sx + vw + 4.0f, sy + 26.0f), 12.5f, 600, valCol, TextAlign::Left);
        sx += vw + 18.0f;
    };
    if (matchesSummary_.count > 0) {
        drawStatItem("筛选均值", std::to_string((int)std::llround(matchesSummary_.avg_fps)) + " FPS", p.text);
        drawStatItem("1% Low", std::to_string((int)std::llround(matchesSummary_.avg_p1)), p.text);
        if (matchesSummary_.p01_count > 0) {
            drawStatItem("0.1% Low ≈", std::to_string((int)std::llround(matchesSummary_.avg_p01)), p.text);
        }
        if (matchesSummary_.anomaly_count > 0) {
            drawStatItem("异常", std::to_string(matchesSummary_.anomaly_count) + " 局", p.warn);
        }
    } else {
        gfx.DrawTextStr("当前筛选条件下无匹配对局", D2D1::RectF(sx, sy, sx + 260.0f, sy + 26.0f), 12.5f, 400, p.text_muted, TextAlign::Left);
    }
    if (hasActiveFilter) {
        float rw = 68.0f;
        D2D1_RECT_F rr = D2D1::RectF(x0 + cw - rw, sy + 1.0f, x0 + cw, sy + 25.0f);
        float rht = ButtonHoverProgress("m_reset_filters");
        if (rht > 0.01f) {
            gfx.FillRoundRect(rr, 4.0f, WithAlpha(p.surface_hover, rht));
        }
        gfx.DrawTextStr("重置筛选", rr, 12.5f, 500, LerpColor(p.text_sec, p.accent, rht), TextAlign::Center);
        RegisterHit(rr, "m_reset_filters", [this]() {
            mMap_.clear(); mMode_.clear(); mDuration_ = "ge1m"; mNote_.clear(); mAnomalyOnly_ = false;
            SyncMatchFilters("none"); LoadMatchesData(); ScrollTo(0.0f);
        }, "恢复默认筛选条件");
    }
    y += 34.0f;

    // Columns (11 columns: Time, Map, Type, Note, Duration, Avg, 1% Low, 0.1% Low, Gap, Ping/Loss, Status)
    float innerW = std::max(320.0f, cw - 20.0f);
    float fixedSum = 92 + 68 + 68 + 60 + 62 + 86 + 54 + 96; // 586
    float colW[11];
    if (innerW >= fixedSum + 260.0f) {
        float remW = innerW - fixedSum;
        colW[0] = 92;
        colW[1] = remW * 0.24f; // Map
        colW[2] = 68;           // Type
        colW[3] = remW * 0.26f; // Note (independent column!)
        colW[4] = 68;           // Duration
        colW[5] = 60;           // Avg
        colW[6] = 62;           // 1% Low
        colW[7] = 86;           // 0.1% Low ≈ (+ sort arrow room)
        colW[8] = 54;           // Gap
        colW[9] = 96;           // Ping / Loss
        colW[10] = remW * 0.50f; // Status (dedicated diagnostic column)
    } else {
        float base[11] = { 92, 64, 68, 68, 68, 60, 62, 86, 54, 96, 128 };
        float sumB = 846.0f;
        for (int i = 0; i < 11; i++) colW[i] = innerW * (base[i] / sumB);
    }
    float colX[11];
    colX[0] = x0 + 10.0f;
    for (int i = 1; i < 11; i++) colX[i] = colX[i - 1] + colW[i - 1];

    const char* hdrs[11] = { "时间", "地图", "类型", "备注", "时长", "平均帧", "1% Low", "0.1% Low ≈", "落差", "延迟 / 丢包", "状态" };
    const char* sKeys[11] = { "ended_at", "", "", "", "valid_sec", "avg_fps", "p1_fps", "p01_fps_est", "gap", "ping_p50", "" };
    TextAlign alg[11] = { TextAlign::Left, TextAlign::Left, TextAlign::Left, TextAlign::Left, TextAlign::Right, TextAlign::Right, TextAlign::Right, TextAlign::Right, TextAlign::Right, TextAlign::Right, TextAlign::Left };

    // Reserve header slot in document flow (so contentHeight_ never shifts when sticky toggles!)
    float hdrNaturalY = y;
    bool isSticky = (!allMatches_.empty() && scrollY_ > kMatchesStickyTriggerY);
    y += kMatchesStickyHdrH;

    auto paintHeader = [&](float hy, bool sticky) {
        if (sticky) {
            gfx.FillRect(D2D1::RectF(0.0f, hy, winW_ - 14.0f, hy + kMatchesStickyHdrH), p.bg);
        }
        for (int i = 0; i < 11; i++) {
            bool sortable = (sKeys[i][0] != '\0');
            bool act = sortable && matchSortField_ == sKeys[i];
            std::string hid = sortable ? (std::string("sort_") + sKeys[i]) : "";
            float hht = sortable ? ButtonHoverProgress(hid) : 0.0f;
            std::string txt = act ? (std::string(hdrs[i]) + (matchSortDesc_ ? " ▾" : " ▴")) : hdrs[i];
            float lx = colX[i] + (i == 10 ? 16.0f : (i == 3 ? 6.0f : 0.0f));
            D2D1_RECT_F hr = D2D1::RectF(lx, hy + 1.0f, colX[i] + colW[i], hy + 31.0f);
            if (sortable && hht > 0.01f) {
                D2D1_RECT_F bgR = D2D1::RectF(hr.left - 3.0f, hy + 3.0f, hr.right + 3.0f, hy + 29.0f);
                gfx.FillRoundRect(bgR, 4.0f, WithAlpha(p.surface_hover, hht * 0.8f));
            }
            D2D1_COLOR_F col = act ? p.text : LerpColor(p.text_muted, p.text, hht);
            gfx.DrawTextStr(txt, hr, 12.5f, act ? 700 : 400, col, alg[i]);
            if (sortable) {
                std::string sk = sKeys[i];
                RegisterHit(hr, hid, [this, sk]() {
                    if (matchSortField_ == sk) matchSortDesc_ = !matchSortDesc_;
                    else { matchSortField_ = sk; matchSortDesc_ = (sk != "ping_p50"); }
                    SortMatchesCache();
                    Invalidate();
                }, i == 7 ? MatchPresentation::P01TooltipText() : "点击按此列排序");
            }
        }
        gfx.DrawLine(x0, std::round(hy + kMatchesStickyHdrH - 1.0f) + 0.5f, x0 + cw,
                     std::round(hy + kMatchesStickyHdrH - 1.0f) + 0.5f, p.border, 1.0f);
    };

    if (!isSticky) {
        paintHeader(hdrNaturalY, false);
    }

    if (allMatches_.empty()) {
        gfx.DrawTextStr("无匹配对局", D2D1::RectF(x0 + 10.0f, y + 12.0f, x0 + 200.0f, y + 36.0f), 13.0f, 400, p.text_sec);
        y += 44.0f;
        return;
    }

    // Virtualized row loop with lazy zero-churn MatchRowDisplay cache & zero per-frame MatchRecord copies
    int showCount = std::min<int>(matchesDisplayLimit_, (int)matchOrder_.size());
    float rowClipTop = isSticky ? (kTopBarH + kMatchesStickyHdrH) : kTopBarH;
    float viewTop = rowClipTop - 36.0f;
    float viewBot = winH_ + 36.0f;
    int selMatchId = currentMatch_ ? currentMatch_->id : -1;

    if (isSticky) {
        gfx.PushClip(D2D1::RectF(0.0f, rowClipTop, winW_, winH_));
    }
    for (int i = 0; i < showCount; i++) {
        D2D1_RECT_F rr = D2D1::RectF(x0, y, x0 + cw, y + 36.0f);
        if (rr.bottom >= viewTop && rr.top <= viewBot) {
            size_t idx = matchOrder_[(size_t)i];
            const auto& m = allMatches_[idx];
            auto& rc = matchRowCache_[idx];
            if (!rc.formatted) {
                rc.formatted = true;
                rc.rid = "mrow_" + std::to_string(m.id);
                rc.note_btn_id = "mnote_" + std::to_string(m.id);
                std::optional<int> gap;
                if (m.p1_fps > 0 && m.p01_fps_est) gap = std::max(0, (int)std::llround(m.p1_fps - *m.p01_fps_est));
                rc.p01_sev = MatchPresentation::P01DropSeverity(m);
                rc.gap_is_zero = (gap && *gap == 0);
                std::string gapTxt = gap ? (*gap > 0 ? ("-" + std::to_string(*gap)) : "0") : "-";
                std::string netStr = m.ping_p50 ? (std::to_string(*m.ping_p50) + "ms / " + MatchPresentation::FmtNum(std::max(m.dl_drop_pct.value_or(0.0), m.ul_drop_pct.value_or(0.0)), 1) + "%") : "-";
                auto st = MatchPresentation::GetShortStatus(m);
                rc.st_level = st.level;
                std::string effNote = MatchPresentation::EffectiveNote(m);
                rc.has_user_note = !m.user_note.empty();
                rc.has_eff_note = !effNote.empty();
                rc.note_tip = rc.has_eff_note ? ("备注：" + effNote + "（点击编辑）") : "点击给这局添加备注";

                rc.vals[0] = MatchPresentation::FmtShortTime(m.ended_at);
                rc.vals[1] = MatchPresentation::MapZh(m.map_name);
                rc.vals[2] = MatchPresentation::FormatModeWithSource(m);
                rc.vals[3] = effNote;
                rc.vals[4] = MatchPresentation::FmtDur(m.valid_sec);
                rc.vals[5] = MatchPresentation::FmtNum(m.avg_fps, 0);
                rc.vals[6] = MatchPresentation::FmtNum(m.p1_fps, 0);
                rc.vals[7] = MatchPresentation::FmtNum(m.p01_fps_est, 0);
                rc.vals[8] = gapTxt;
                rc.vals[9] = netStr;
                rc.vals[10] = st.text;
            }

            bool isSel = (selMatchId >= 0 && m.id == selMatchId);
            float rowHt = std::max(ButtonHoverProgress(rc.rid), ButtonHoverProgress(rc.note_btn_id));
            bool rowHov = IsHovered(rc.rid) || IsHovered(rc.note_btn_id);
            if (isSel) {
                gfx.FillRect(rr, p.selected_row);
                gfx.FillRoundRect(D2D1::RectF(x0, y + 7.0f, x0 + 2.5f, y + 29.0f), 1.25f, p.accent);
            } else if (rowHt > 0.01f) {
                gfx.FillRect(rr, LerpColor(p.bg, p.surface_hover, rowHt));
            }

            D2D1_COLOR_F gapCol = (rc.p01_sev >= 2) ? p.bad : ((rc.p01_sev == 1) ? p.warn : (rc.gap_is_zero ? p.text_muted : p.text));
            D2D1_COLOR_F stCol = rc.st_level == "bad" ? p.bad : (rc.st_level == "warn" ? p.warn : (isSel ? p.text_sec : p.text_muted));
            D2D1_COLOR_F noteCol = rc.has_user_note ? p.text : (rc.has_eff_note ? p.text_sec : p.text_muted);

            for (int c = 0; c < 11; c++) {
                if (c == 3) {
                    D2D1_RECT_F ncRect = D2D1::RectF(colX[3], y + 5.0f, colX[3] + colW[3] - 6.0f, y + 31.0f);
                    float nht = ButtonHoverProgress(rc.note_btn_id);
                    if (nht > 0.01f) {
                        gfx.FillRoundRect(ncRect, 4.0f, WithAlpha(p.surface, nht));
                        gfx.StrokeRoundRect(ncRect, 4.0f, WithAlpha(p.border_strong, nht));
                    }
                    static const std::string kAddNote = "+ 备注";
                    static const std::string kDash = "-";
                    const std::string& noteText = rc.has_eff_note ? rc.vals[3] : (rowHov ? kAddNote : kDash);
                    gfx.DrawTextStr(noteText, D2D1::RectF(colX[3] + 6.0f, y, colX[3] + colW[3] - 12.0f, y + 36.0f),
                                    13.0f, 400, LerpColor(noteCol, p.text, nht), TextAlign::Left);
                    continue;
                }
                float lx = colX[c] + (c == 10 ? 16.0f : 0.0f);
                D2D1_COLOR_F col = p.text;
                if (c == 2) col = p.text_sec;
                else if (c == 8) col = gapCol;
                else if (c == 10) col = stCol;
                gfx.DrawTextStr(rc.vals[c], D2D1::RectF(lx, y, colX[c] + colW[c], y + 36.0f), 13.0f, 400, col, alg[c]);
            }

            // Clamp hit rects strictly below sticky header so hidden upper rows never intercept sort clicks
            if (rr.bottom > rowClipTop + 1.0f) {
                D2D1_RECT_F rHit = rr;
                if (rHit.top < rowClipTop) rHit.top = rowClipTop;
                int mid = m.id;
                RegisterHit(rHit, rc.rid, [this, mid]() { LoadReportData(mid); SwitchTab("report"); }, "", false,
                            [this, mid]() { OpenMatchNoteModalById(mid); });
                D2D1_RECT_F nHit = D2D1::RectF(colX[3] + 2.0f, std::max(rowClipTop, y + 4.0f), colX[3] + colW[3] - 4.0f, y + 32.0f);
                if (nHit.bottom > nHit.top + 2.0f) {
                    RegisterHit(nHit, rc.note_btn_id, [this, mid]() { OpenMatchNoteModalById(mid); }, rc.note_tip, false,
                                [this, mid]() { OpenMatchNoteModalById(mid); });
                }
            }
            gfx.DrawLine(x0, std::round(y + 36.0f) + 0.5f, x0 + cw, std::round(y + 36.0f) + 0.5f, p.border_hair, 1.0f);
        }
        y += 36.0f;
    }

    if ((int)matchOrder_.size() > showCount) {
        int rem = (int)matchOrder_.size() - showCount;
        DrawButton(gfx, p, D2D1::RectF(x0 + (cw - 160.0f) * 0.5f, y + 14.0f, x0 + (cw + 160.0f) * 0.5f, y + 46.0f),
                   "m_more", "展开剩余 " + std::to_string(rem) + " 局", false, [this]() {
            matchesDisplayLimit_ += 250;
            Invalidate();
        });
        y += 58.0f;
    }

    if (isSticky) {
        gfx.PopClip();
        paintHeader(kTopBarH, true);
    }
}

// ---------------- Modals (Bilinear Spring Bubble Morph from Button Origin) ----------------
D2D1_RECT_F AppWindow::ComputeModalTargetRect(ModalType type, float W, float H) const {
    float tW = 516.0f, tH = 254.0f;
    if (type == ModalType::DirAndGuide) {
        tW = std::min(680.0f, W - 48.0f); tH = 510.0f;
    } else if (type == ModalType::Milestone) {
        tW = 480.0f; tH = msUseNow_ ? 360.0f : 434.0f;
    } else if (type == ModalType::MatchNote) {
        tW = 440.0f; tH = 276.0f;
    } else if (type == ModalType::AboutUpdate) {
        tW = 516.0f; tH = 254.0f;
    }
    float tX = std::floor((W - tW) * 0.5f);
    float tY = std::floor((H - tH) * 0.5f);
    return D2D1::RectF(tX, tY, tX + tW, tY + tH);
}

void AppWindow::RenderModal(D2DEngine& gfx, const Palette& p, float W, float H) {
    D2D1_RECT_F target = ComputeModalTargetRect(modal_, W, H);
    modalTargetRect_ = target;

    bool animating = (modalClosing_ || modalAnim_.active);
    float prog = animating ? modalAnim_.value : 1.0f;
    float scrimA = std::clamp(prog, 0.0f, 1.0f);
    gfx.FillRect(D2D1::RectF(0, 0, W, H), WithAlpha(p.modal_scrim, scrimA));

    if (animating && !modalSnapBuf_.empty()) {
        bool hasOrigin = (modalOriginRect_.right > modalOriginRect_.left && modalOriginRect_.bottom > modalOriginRect_.top);
        auto lerpF = [](float a, float b, float t) { return a + (b - a) * t; };
        auto smoothstep = [](float e0, float e1, float x) {
            float t = std::clamp((x - e0) / std::max(1e-4f, e1 - e0), 0.0f, 1.0f);
            return t * t * (3.0f - 2.0f * t);
        };

        float targetW = target.right - target.left;
        float targetH = target.bottom - target.top;
        // True button-origin expanding bubble:
        // Original button stays cleanly in place (with active highlight, never deleted into a hole),
        // while an unlabelled soft rounded bubble (zero duplicate button text!) blooms smoothly out
        // from the button's bottom-center into the centered modal card, fading in 1:1 crisp ClearType content.
        D2D1_RECT_F src{};
        if (hasOrigin) {
            float ox = (modalOriginRect_.left + modalOriginRect_.right) * 0.5f;
            float oy = modalOriginRect_.bottom;
            src = D2D1::RectF(ox - 16.0f, oy - 10.0f, ox + 16.0f, oy + 10.0f);
        } else {
            src = D2D1::RectF(target.left + targetW * 0.06f, target.top + targetH * 0.06f,
                              target.right - targetW * 0.06f, target.bottom - targetH * 0.06f);
        }

        float pClamped = std::clamp(prog, 0.0f, 1.0f);
        D2D1_RECT_F cur = D2D1::RectF(
            lerpF(src.left, target.left, prog),
            lerpF(src.top, target.top, prog),
            lerpF(src.right, target.right, prog),
            lerpF(src.bottom, target.bottom, prog));
        float rad = lerpF(18.0f, 8.0f, pClamped);
        float shellAlpha = smoothstep(0.0f, 0.18f, pClamped);

        gfx.FillRoundRect(D2D1::RectF(cur.left, cur.top + 5.0f * pClamped, cur.right, cur.bottom + 10.0f * pClamped),
                          rad + 2.0f, Rgba(0x000000, (p.is_light ? 0.11f : 0.36f) * pClamped));
        gfx.FillRoundRect(cur, rad, WithAlpha(p.surface, shellAlpha));

        float contentA = modalClosing_
            ? smoothstep(0.46f, 0.94f, pClamped)
            : smoothstep(0.38f, 0.94f, pClamped);
        if (contentA > 0.005f) {
            float curCx = (cur.left + cur.right) * 0.5f;
            float curCy = (cur.top + cur.bottom) * 0.5f;
            float yDrift = (1.0f - contentA) * 5.0f;
            float originX = curCx - targetW * 0.5f;
            float originY = curCy - targetH * 0.5f + yDrift;
            gfx.BlitAlphaRoundedSurface(modalSnapBuf_, modalSnapW_, modalSnapH_, modalSnapStride_,
                                        cur, rad, originX, originY, contentA);
        }

        gfx.StrokeRoundRect(cur, rad, WithAlpha(p.border_strong, shellAlpha));
        return;
    }

    gfx.FillRoundRect(D2D1::RectF(target.left, target.top + 5.0f, target.right, target.bottom + 10.0f), 10.0f,
                      Rgba(0x000000, p.is_light ? 0.11f : 0.36f));
    gfx.FillRoundRect(target, 8.0f, p.surface);
    gfx.StrokeRoundRect(target, 8.0f, p.border_strong);
    RenderModalCardContent(gfx, p, target, false);
}

void AppWindow::RenderModalCardContent(D2DEngine& gfx, const Palette& p, D2D1_RECT_F cardRect, bool forSnapshot) {
    float mx = cardRect.left, my = cardRect.top;
    float mw = cardRect.right - cardRect.left, mh = cardRect.bottom - cardRect.top;
    auto regHit = [&](D2D1_RECT_F r, const std::string& id, std::function<void()> cb, const std::string& tip = "") {
        if (!forSnapshot) RegisterHit(r, id, std::move(cb), tip, true);
    };
    auto drawBtn = [&](D2D1_RECT_F r, const std::string& id, const std::string& text, bool primary,
                       std::function<void()> cb, const std::string& tip = "") {
        if (forSnapshot) {
            if (primary) {
                gfx.FillRoundRect(r, 5.0f, p.pri_bg);
                gfx.DrawTextStr(text, r, 13.0f, 450, p.pri_text, TextAlign::Center, VAlign::Center, false, true);
            } else {
                gfx.FillRoundRect(r, 6.0f, p.surface);
                gfx.StrokeRoundRect(r, 6.0f, p.border);
                gfx.DrawTextStr(text, r, 13.0f, 400, p.text_sec, TextAlign::Center, VAlign::Center);
            }
        } else {
            DrawButton(gfx, p, r, id, text, primary, std::move(cb), tip, true);
        }
    };

    if (modal_ == ModalType::DirAndGuide) {
        gfx.DrawTextStr("日志目录与全平台配置引导", D2D1::RectF(mx + 24, my + 18, mx + mw - 60, my + 46), 18.0f, 700, p.text);
        drawBtn(D2D1::RectF(mx + mw - 52, my + 18, mx + mw - 24, my + 46), "m_close", "×", false, [this]() { CloseModal(); });

        // Status cards
        float y = my + 62.0f;
        gfx.FillRoundRect(D2D1::RectF(mx + 24, y, mx + mw - 24, y + 104), 6.0f, p.bg);
        gfx.StrokeRoundRect(D2D1::RectF(mx + 24, y, mx + mw - 24, y + 104), 6.0f, p.border);
        gfx.DrawTextStr("完美世界竞技平台（pwa_*.log）：已检测到 " + std::to_string(modalDiag_.pwa_log_count) + " 份日志（免配置）",
                        D2D1::RectF(mx + 38, y + 12, mx + mw - 38, y + 34), 13.0f, 400, modalDiag_.pwa_log_count > 0 ? p.ok : p.text_sec);
        std::string optSt = modalDiag_.has_condebug
            ? (modalDiag_.has_append ? "Steam 启动选项：已配置 -condebug -consolelog_append" : "Steam 启动选项：已配 -condebug（建议补 -consolelog_append 防覆盖）")
            : "Steam 启动选项：未检测到 -condebug（仅影响官匹/FACEIT/5E/社区服）";
        gfx.DrawTextStr(optSt, D2D1::RectF(mx + 38, y + 40, mx + mw - 38, y + 62), 13.0f, 400,
                        (modalDiag_.has_condebug && modalDiag_.has_append) ? p.ok : p.warn);
        std::string conSt = modalDiag_.has_console_log
            ? ("通用日志 console.log：存在（当前 " + MatchPresentation::FmtNum(modalDiag_.console_log_size_mb, 2) + " MB）")
            : "通用日志 console.log：尚未生成";
        gfx.DrawTextStr(conSt, D2D1::RectF(mx + 38, y + 68, mx + mw - 38, y + 90), 13.0f, 400, p.text_sec);
        y += 118.0f;

        // 3-step Steam guide
        gfx.DrawTextStr("全平台通用配置（Steam 官匹 / 国际服 / FACEIT / 5E / 社区服）：",
                        D2D1::RectF(mx + 24, y, mx + mw - 24, y + 22), 13.5f, 700, p.text);
        y += 26.0f;
        gfx.DrawTextStr("1. 在 Steam 库右键 Counter-Strike 2 → 属性 → 通用 → 启动选项", D2D1::RectF(mx + 24, y, mx + mw - 24, y + 20), 13.0f, 400, p.text_sec);
        y += 22.0f;
        gfx.DrawTextStr("2. 在原有启动参数末尾加空格，粘贴下方参数后重启 CS2：", D2D1::RectF(mx + 24, y, mx + mw - 24, y + 20), 13.0f, 400, p.text_sec);
        y += 26.0f;
        gfx.FillRoundRect(D2D1::RectF(mx + 24, y, mx + mw - 144, y + 32), 5.0f, p.bg);
        gfx.StrokeRoundRect(D2D1::RectF(mx + 24, y, mx + mw - 144, y + 32), 5.0f, p.border);
        gfx.DrawTextStr("-condebug -consolelog_append", D2D1::RectF(mx + 34, y, mx + mw - 150, y + 32), 13.0f, 600, p.text);
        D2D1_RECT_F rCopyFlag = D2D1::RectF(mx + mw - 134, y, mx + mw - 24, y + 32);
        drawBtn(rCopyFlag, "m_copy_flag", "一键复制参数", true, [this, rCopyFlag]() {
            CopyToClipboard("-condebug -consolelog_append");
            TriggerButtonConfirm("m_copy_flag", "已复制", rCopyFlag);
            ShowToast("已复制 -condebug -consolelog_append");
        });
        y += 48.0f;

        // Manual path input frame (hosts native EDIT hEditPath_)
        gfx.DrawTextStr("当前日志目录（" + MatchPresentation::SourceLabel(core_.log_source) + "）：",
                        D2D1::RectF(mx + 24, y, mx + mw - 24, y + 20), 13.0f, 400, p.text_sec);
        y += 24.0f;
        D2D1_RECT_F rPathBox = D2D1::RectF(mx + 24, my + 340, mx + mw - 104, my + 374);
        gfx.FillRoundRect(rPathBox, 5.0f, p.surface);
        gfx.StrokeRoundRect(rPathBox, 5.0f, p.border_strong);
        regHit(rPathBox, "editbox_path", [this]() { if (hEditPath_) SetFocus(hEditPath_); });
        if (!IsWindowVisible(hwnd_) || forSnapshot) {
            std::string pathPreview = GetEditTextUtf8(hEditPath_);
            if (pathPreview.empty()) pathPreview = core_.log_dir;
            gfx.DrawTextStr(pathPreview, D2D1::RectF(mx + 32, my + 340, mx + mw - 112, my + 374), 13.0f, 400, p.text);
        }
        drawBtn(D2D1::RectF(mx + mw - 96, my + 340, mx + mw - 24, my + 374), "m_browse", "浏览...", false, [this]() {
            BrowseDirDialog();
        });

        if (!modalError_.empty()) {
            gfx.DrawTextStr(modalError_, D2D1::RectF(mx + 24, my + 384, mx + mw - 24, my + 408), 12.5f, 400, p.bad);
        }

        // Bottom actions
        float by = my + mh - 52.0f;
        drawBtn(D2D1::RectF(mx + 24, by, mx + 126, by + 32), "m_auto_dir", "重新自动检测", false, [this]() {
            std::string err;
            if (core_.SetLogDir("", true, err)) {
                SetEditTextUtf8(hEditPath_, core_.log_dir);
                modalDiag_ = core_.GetLogDiagnostics();
                modalError_.clear();
                ReloadAllData();
                ShowToast("已自动定位目录");
            } else {
                modalError_ = err;
            }
            Invalidate();
        });

        if (modalDiag_.has_console_log) {
            drawBtn(D2D1::RectF(mx + 136, by, mx + 266, by + 32), "m_clear_con", "清空 console.log", false, [this]() {
                std::string err;
                if (core_.ClearConsoleLog(err)) {
                    modalDiag_ = core_.GetLogDiagnostics();
                    modalError_.clear();
                    ShowToast("已安全归档并清空 console.log");
                } else {
                    modalError_ = err;
                }
                Invalidate();
            }, "会先安全归档所有对局再清空日志文件释放空间");
        }

        drawBtn(D2D1::RectF(mx + mw - 186, by, mx + mw - 106, by + 32), "m_cancel", "取消", false, [this]() { CloseModal(); });
        drawBtn(D2D1::RectF(mx + mw - 98, by, mx + mw - 24, by + 32), "m_apply", "应用", true, [this]() {
            std::string raw = GetEditTextUtf8(hEditPath_);
            std::string err;
            if (core_.SetLogDir(raw, false, err)) {
                ReloadAllData();
                CloseModal();
                ShowToast("已更新日志目录");
            } else {
                modalError_ = err;
                Invalidate();
            }
        });
    } else if (modal_ == ModalType::Milestone) {
        gfx.DrawTextStr(editMilestoneId_ > 0 ? "编辑变更节点" : "添加变更节点",
                        D2D1::RectF(mx + 24, my + 18, mx + mw - 60, my + 46), 18.0f, 700, p.text);
        drawBtn(D2D1::RectF(mx + mw - 52, my + 18, mx + mw - 24, my + 46), "ms_close", "×", false, [this]() { CloseModal(); });

        gfx.DrawTextStr("变更名称（例如：换 9800X3D、卸载游戏加加）", D2D1::RectF(mx + 24, my + 60, mx + mw - 24, my + 80), 12.5f, 400, p.text_sec);
        D2D1_RECT_F rTitleBox = D2D1::RectF(mx + 24, my + 84, mx + mw - 24, my + 118);
        gfx.FillRoundRect(rTitleBox, 5.0f, p.surface);
        gfx.StrokeRoundRect(rTitleBox, 5.0f, p.border_strong);
        regHit(rTitleBox, "editbox_title", [this]() { if (hEditMsTitle_) SetFocus(hEditMsTitle_); });
        if (forSnapshot) {
            gfx.DrawTextStr(GetEditTextUtf8(hEditMsTitle_), D2D1::RectF(mx + 32, my + 84, mx + mw - 32, my + 118), 13.0f, 400, p.text);
        }

        // Category pills
        std::vector<SelectOption> cats = { {"硬件","硬件"},{"系统","系统"},{"驱动","驱动"},{"软件","软件"},{"设置","设置"} };
        if (forSnapshot) {
            float cx = mx + 24.0f;
            gfx.FillRoundRect(D2D1::RectF(cx, my + 130, cx + MeasureSegGroupWidth(gfx, cats), my + 158), 6.0f, p.seg_track);
            cx += 2.0f;
            for (const auto& c : cats) {
                float w = std::ceil(gfx.MeasureTextWidth(c.label, 12.5f, 600)) + 20.0f;
                bool act = (c.value == msCategory_);
                D2D1_RECT_F br = D2D1::RectF(cx, my + 132, cx + w, my + 156);
                if (act) gfx.FillRoundRect(br, 4.0f, p.seg_active);
                gfx.DrawTextStr(c.label, br, 12.5f, act ? 700 : 400, act ? p.text : p.text_sec, TextAlign::Center, VAlign::Center);
                cx += w;
            }
        } else {
            DrawSegGroup(gfx, p, mx + 24, my + 130, 28, cats, msCategory_, "ms_cat", [this](const std::string& v) {
                msCategory_ = v; Invalidate();
            }, nullptr, true);
        }

        // Time mode toggle
        std::vector<SelectOption> tModes = { {"now","当前时间（附带硬件快照）"},{"custom","指定历史时间"} };
        if (forSnapshot) {
            float cx = mx + 24.0f;
            gfx.FillRoundRect(D2D1::RectF(cx, my + 168, cx + MeasureSegGroupWidth(gfx, tModes), my + 196), 6.0f, p.seg_track);
            cx += 2.0f;
            for (const auto& tm : tModes) {
                float w = std::ceil(gfx.MeasureTextWidth(tm.label, 12.5f, 600)) + 20.0f;
                bool act = (tm.value == (msUseNow_ ? "now" : "custom"));
                D2D1_RECT_F br = D2D1::RectF(cx, my + 170, cx + w, my + 194);
                if (act) gfx.FillRoundRect(br, 4.0f, p.seg_active);
                gfx.DrawTextStr(tm.label, br, 12.5f, act ? 700 : 400, act ? p.text : p.text_sec, TextAlign::Center, VAlign::Center);
                cx += w;
            }
        } else {
            DrawSegGroup(gfx, p, mx + 24, my + 168, 28, tModes, msUseNow_ ? "now" : "custom", "ms_tmode", [this](const std::string& v) {
                msUseNow_ = (v == "now");
                SyncModalEditControls();
                Invalidate();
            }, nullptr, true);
        }

        float yNoteLbl = msUseNow_ ? (my + 206.0f) : (my + 272.0f);
        if (!msUseNow_) {
            gfx.DrawTextStr("时间（格式 YYYY-MM-DD HH:MM）", D2D1::RectF(mx + 24, my + 206, mx + mw - 24, my + 224), 12.0f, 400, p.text_sec);
            D2D1_RECT_F rTimeBox = D2D1::RectF(mx + 24, my + 226, mx + mw - 24, my + 260);
            gfx.FillRoundRect(rTimeBox, 5.0f, p.surface);
            gfx.StrokeRoundRect(rTimeBox, 5.0f, p.border_strong);
            regHit(rTimeBox, "editbox_time", [this]() { if (hEditMsTime_) SetFocus(hEditMsTime_); });
            if (forSnapshot) {
                gfx.DrawTextStr(GetEditTextUtf8(hEditMsTime_), D2D1::RectF(mx + 32, my + 226, mx + mw - 32, my + 260), 13.0f, 400, p.text);
            }
        }

        gfx.DrawTextStr("备注（选填）", D2D1::RectF(mx + 24, yNoteLbl, mx + mw - 24, yNoteLbl + 18), 12.5f, 400, p.text_sec);
        float yNoteBox = yNoteLbl + 20.0f;
        D2D1_RECT_F rNoteBox = D2D1::RectF(mx + 24, yNoteBox, mx + mw - 24, yNoteBox + 34);
        gfx.FillRoundRect(rNoteBox, 5.0f, p.surface);
        gfx.StrokeRoundRect(rNoteBox, 5.0f, p.border_strong);
        regHit(rNoteBox, "editbox_note", [this]() { if (hEditMsNote_) SetFocus(hEditMsNote_); });
        if (forSnapshot) {
            gfx.DrawTextStr(GetEditTextUtf8(hEditMsNote_), D2D1::RectF(mx + 32, yNoteBox, mx + mw - 32, yNoteBox + 34), 13.0f, 400, p.text);
        }

        if (!modalError_.empty()) {
            gfx.DrawTextStr(modalError_, D2D1::RectF(mx + 24, my + mh - 74, mx + mw - 24, my + mh - 54), 12.5f, 400, p.bad);
        }

        float by = my + mh - 48.0f;
        drawBtn(D2D1::RectF(mx + mw - 186, by, mx + mw - 106, by + 32), "ms_cancel", "取消", false, [this]() { CloseModal(); });
        drawBtn(D2D1::RectF(mx + mw - 98, by, mx + mw - 24, by + 32), "ms_save", "保存", true, [this]() {
            std::string title = GetEditTextUtf8(hEditMsTitle_);
            while (!title.empty() && (unsigned char)title.front() <= ' ') title.erase(title.begin());
            while (!title.empty() && (unsigned char)title.back() <= ' ') title.pop_back();
            if (title.empty()) { modalError_ = "请输入变更名称"; Invalidate(); return; }
            std::string note = GetEditTextUtf8(hEditMsNote_);
            std::string ts;
            std::optional<HardwareSnapshot> snap;
            if (msUseNow_) {
                SYSTEMTIME st{}; GetLocalTime(&st);
                char buf[32];
                std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d", (int)st.wYear, (int)st.wMonth, (int)st.wDay, (int)st.wHour, (int)st.wMinute, (int)st.wSecond);
                ts = buf;
                snap = HardwareSnapshot::FromHardware(core_.hardware);
            } else {
                ts = GetEditTextUtf8(hEditMsTime_);
                if (ts.size() < 10) { modalError_ = "时间格式需为 YYYY-MM-DD 或 YYYY-MM-DD HH:MM"; Invalidate(); return; }
            }
            if (editMilestoneId_ > 0) {
                core_.store.UpdateMilestone(editMilestoneId_, ts, title, msCategory_, note);
                ShowToast("已更新变更节点");
            } else {
                core_.store.AddMilestone(ts, title, msCategory_, note, snap);
                ShowToast("已添加变更节点");
            }
            LoadTrendsData();
            CloseModal();
        });
    } else if (modal_ == ModalType::MatchNote) {
        gfx.DrawTextStr("对局备注", D2D1::RectF(mx + 24, my + 18, mx + mw - 60, my + 46), 18.0f, 700, p.text);
        drawBtn(D2D1::RectF(mx + mw - 52, my + 18, mx + mw - 24, my + 46), "mn_close", "×", false, [this]() { CloseModal(); });
        gfx.DrawTextStr(editNoteSubtitle_, D2D1::RectF(mx + 24, my + 50, mx + mw - 24, my + 70), 12.5f, 400, p.text_sec);

        D2D1_RECT_F rNoteBox = D2D1::RectF(mx + 24, my + 82, mx + mw - 24, my + 116);
        gfx.FillRoundRect(rNoteBox, 5.0f, p.surface);
        gfx.StrokeRoundRect(rNoteBox, 5.0f, p.border_strong);
        regHit(rNoteBox, "editbox_match_note", [this]() { if (hEditMsNote_) SetFocus(hEditMsNote_); });
        if (forSnapshot) {
            gfx.DrawTextStr(GetEditTextUtf8(hEditMsNote_), D2D1::RectF(mx + 32, my + 82, mx + mw - 32, my + 116), 13.0f, 400, p.text);
        }

        gfx.DrawTextStr("快捷填入（点击直接填入，支持继续补充，留空保存即清除）",
                        D2D1::RectF(mx + 24, my + 126, mx + mw - 24, my + 144), 12.0f, 400, p.text_muted);

        auto drawPresetRow = [&](float ry, const std::vector<const char*>& items, const char* prefix) {
            float cx = mx + 24.0f;
            for (size_t i = 0; i < items.size(); i++) {
                std::string lbl = items[i];
                float bw = gfx.MeasureTextWidth(lbl, 12.5f, 400) + 18.0f;
                if (cx + bw > mx + mw - 22.0f) break;
                D2D1_RECT_F br = D2D1::RectF(cx, ry, cx + bw, ry + 26.0f);
                std::string bid = std::string(prefix) + std::to_string(i);
                bool hov = (!forSnapshot && IsHovered(bid));
                gfx.FillRoundRect(br, 4.0f, hov ? p.surface_hover : p.bg);
                gfx.StrokeRoundRect(br, 4.0f, hov ? p.border_strong : p.border);
                gfx.DrawTextStr(lbl, br, 12.5f, 400, hov ? p.text : p.text_sec, TextAlign::Center);
                regHit(br, bid, [this, lbl]() {
                    std::string cur = GetEditTextUtf8(hEditMsNote_);
                    while (!cur.empty() && (unsigned char)cur.front() <= ' ') cur.erase(cur.begin());
                    while (!cur.empty() && (unsigned char)cur.back() <= ' ') cur.pop_back();
                    std::string next = cur.empty() ? lbl : (cur.find(lbl) != std::string::npos ? cur : (cur + " · " + lbl));
                    SetEditTextUtf8(hEditMsNote_, next);
                    if (hEditMsNote_) {
                        SetFocus(hEditMsNote_);
                        int len = GetWindowTextLengthW(hEditMsNote_);
                        SendMessageW(hEditMsNote_, EM_SETSEL, len, len);
                    }
                });
                cx += bw + 6.0f;
            }
        };
        drawPresetRow(my + 148.0f, { "死斗", "回防", "单挑", "排位", "休闲", "Benchmark" }, "mn_p1_");
        drawPresetRow(my + 180.0f, { "开录屏", "改画质", "练枪" }, "mn_p2_");

        if (!modalError_.empty()) {
            gfx.DrawTextStr(modalError_, D2D1::RectF(mx + 24, my + mh - 66, mx + mw - 24, my + mh - 48), 12.0f, 400, p.bad);
        }

        float by = my + mh - 48.0f;
        if (editNoteHasUserNote_) {
            drawBtn(D2D1::RectF(mx + 24, by, mx + 88, by + 32), "mn_clear", "清空", false, [this]() {
                SubmitMatchNote(true);
            });
        }
        drawBtn(D2D1::RectF(mx + mw - 186, by, mx + mw - 106, by + 32), "mn_cancel", "取消", false, [this]() { CloseModal(); });
        drawBtn(D2D1::RectF(mx + mw - 98, by, mx + mw - 24, by + 32), "mn_save", "保存", true, [this]() {
            SubmitMatchNote(false);
        });
    } else if (modal_ == ModalType::AboutUpdate) {
        gfx.DrawTextStr("关于 CS2Log", D2D1::RectF(mx + 24, my + 20, mx + mw - 60, my + 48), 18.0f, 700, p.text);
        drawBtn(D2D1::RectF(mx + mw - 52, my + 20, mx + mw - 24, my + 48), "ab_close_x", "×", false, [this]() { CloseModal(); });

        gfx.DrawTextStr(std::string("v") + AppUpdater::kAppVersion + " · 纯原生 C++20 离线分析 · 默认零联网",
                        D2D1::RectF(mx + 24, my + 52, mx + mw - 24, my + 70), 13.0f, 400, p.text_sec);

        bool checking = isCheckingUpdate_.load() || updateSpinActive_;
        std::optional<UpdateCheckResult> res;
        if (!checking) {
            std::lock_guard<std::mutex> lk(updateMtx_);
            res = updateResult_;
        }
        float rv = (!checking && res) ? std::clamp(updateRevealAnim_.active ? updateRevealAnim_.value : 1.0f, 0.0f, 1.0f) : 1.0f;

        // Update status card (unified focal badge on left: idle dot -> 180Hz calm spinner -> animated ✓ / ↑ / !)
        D2D1_RECT_F uBox = D2D1::RectF(mx + 24, my + 86, mx + mw - 24, my + 150);
        updateCardRect_ = D2D1::RectF(uBox.left - 2.0f, uBox.top - 2.0f, uBox.right + 2.0f, uBox.bottom + 2.0f);
        D2D1_COLOR_F cardBorder = p.border;
        if (checking) {
            cardBorder = LerpColor(p.border, p.accent, 0.40f);
        } else if (res && res->ok && res->has_update) {
            cardBorder = LerpColor(p.border, p.accent, 0.45f * rv);
        } else if (res && res->ok && !res->has_update && rv < 0.99f) {
            cardBorder = LerpColor(p.border, p.ok, (1.0f - rv) * 0.55f);
        }
        gfx.FillRoundRect(uBox, 6.0f, p.bg);
        gfx.StrokeRoundRect(uBox, 6.0f, cardBorder);

        // Left status emblem (24x24 center at uBox.left + 26, card midY)
        float icx = uBox.left + 26.0f;
        float icy = (uBox.top + uBox.bottom) * 0.5f;
        if (checking && !forSnapshot) {
            gfx.DrawArc(icx, icy, 8.5f, 1.7f, 0.0f, 6.283f, WithAlpha(p.accent, 0.18f));
            gfx.DrawArc(icx, icy, 8.5f, 1.8f, updateSpinAngle_, 3.8f, p.accent);
        } else if (res) {
            if (res->ok && !res->has_update) {
                gfx.FillRoundRect(D2D1::RectF(icx - 11.0f, icy - 11.0f, icx + 11.0f, icy + 11.0f), 11.0f,
                                  WithAlpha(p.ok, 0.14f * rv));
                gfx.DrawCheckmark(icx, icy, 10.5f, 1.8f, rv, WithAlpha(p.ok, rv));
            } else if (res->ok && res->has_update) {
                gfx.FillRoundRect(D2D1::RectF(icx - 11.0f, icy - 11.0f, icx + 11.0f, icy + 11.0f), 11.0f,
                                  WithAlpha(p.accent, 0.15f * rv));
                D2D1_COLOR_F ac = WithAlpha(p.accent, rv);
                float dy = (1.0f - rv) * 2.5f;
                gfx.DrawLine(icx, icy - 4.5f + dy, icx, icy + 4.5f + dy, ac, 1.7f);
                gfx.DrawLine(icx - 3.6f, icy - 0.8f + dy, icx, icy - 4.5f + dy, ac, 1.7f);
                gfx.DrawLine(icx + 3.6f, icy - 0.8f + dy, icx, icy - 4.5f + dy, ac, 1.7f);
            } else {
                gfx.FillRoundRect(D2D1::RectF(icx - 11.0f, icy - 11.0f, icx + 11.0f, icy + 11.0f), 11.0f,
                                  WithAlpha(p.warn, 0.15f * rv));
                D2D1_COLOR_F wc = WithAlpha(p.warn, rv);
                gfx.DrawLine(icx, icy - 4.5f, icx, icy + 1.2f, wc, 1.8f);
                gfx.FillRoundRect(D2D1::RectF(icx - 1.1f, icy + 3.2f, icx + 1.1f, icy + 5.4f), 1.1f, wc);
            }
        } else {
            gfx.FillRoundRect(D2D1::RectF(icx - 11.0f, icy - 11.0f, icx + 11.0f, icy + 11.0f), 11.0f,
                              WithAlpha(p.text_muted, 0.12f));
            gfx.FillRoundRect(D2D1::RectF(icx - 3.5f, icy - 3.5f, icx + 3.5f, icy + 3.5f), 3.5f, p.text_muted);
        }

        std::string stTitle = "检查更新";
        std::string stDesc = "仅在手动点击时查询线上版本号，不自动下载";
        D2D1_COLOR_F stCol = p.text;
        float textSlideY = 0.0f;
        float textAlpha = 1.0f;
        if (checking) {
            int dots = ((int)(updateSpinAngle_ * 0.75f)) % 3 + 1;
            stTitle = "正在检查更新";
            stDesc = std::string("正在查询 Gitee / GitHub 最新版本") + std::string((size_t)dots, '.');
            stCol = p.text;
        } else if (res) {
            textSlideY = (1.0f - rv) * 3.5f;
            textAlpha = 0.25f + 0.75f * rv;
            if (res->ok) {
                if (res->has_update) {
                    stTitle = "发现新版本 " + res->latest_tag;
                    stDesc = "来源 " + res->source_name + "，可点击下方链接下载升级";
                    stCol = p.accent;
                } else {
                    stTitle = "已是最新版本";
                    stDesc = "线上最新 " + res->latest_tag + "（" + res->source_name + "）";
                    stCol = p.ok;
                }
            } else {
                stTitle = "查询失败";
                stDesc = "请检查网络，或直接点下方链接查看";
                stCol = p.warn;
            }
        }
        gfx.DrawTextStr(stTitle, D2D1::RectF(uBox.left + 48, uBox.top + 11 + textSlideY, uBox.right - 110, uBox.top + 31 + textSlideY),
                        13.0f, 600, WithAlpha(stCol, textAlpha));
        gfx.DrawTextStr(stDesc, D2D1::RectF(uBox.left + 48, uBox.top + 33 + textSlideY, uBox.right - 110, uBox.top + 53 + textSlideY),
                        12.0f, 400, WithAlpha(p.text_sec, textAlpha));

        D2D1_RECT_F rAbCheck = D2D1::RectF(uBox.right - 98, uBox.top + 16, uBox.right - 12, uBox.top + 48);
        updateCheckBtnRect_ = rAbCheck;
        if (checking && !forSnapshot) {
            gfx.FillRoundRect(rAbCheck, 6.0f, p.combo_sel_bg);
            gfx.StrokeRoundRect(rAbCheck, 6.0f, WithAlpha(p.accent, 0.55f));
            gfx.DrawTextStr("查询中", rAbCheck, 12.5f, 500, p.accent, TextAlign::Center, VAlign::Center);
            regHit(rAbCheck, "ab_check", nullptr, "正在查询 Gitee / GitHub...");
        } else {
            bool alreadyLatest = (res && res->ok && !res->has_update);
            std::string btnLbl = res ? (res->ok ? "重新检查" : "重试") : "检查更新";
            drawBtn(rAbCheck, "ab_check", btnLbl, !alreadyLatest, [this]() {
                StartUpdateCheck();
            }, "优先走 Gitee 国内节点只读查询");
        }

        gfx.DrawTextStr("升级方式：数据独立存放不会丢失，关闭程序后用新安装包替换覆盖即可。",
                        D2D1::RectF(mx + 24, my + 164, mx + mw - 24, my + 184), 12.5f, 400, p.text_muted);

        // 3 balanced full-width action buttons aligned flush with card & top-right × (168 + 10 + 140 + 10 + 140 = 468px)
        bool hasUpd = (!checking && res && res->ok && res->has_update);
        float by = my + 198.0f;
        drawBtn(D2D1::RectF(mx + 24, by, mx + 192, by + 32), "ab_gitee", "Gitee 下载（国内）", hasUpd, [this]() {
            if (!AppUpdater::OpenUrlInBrowser(AppUpdater::kGiteeReleasesUrl)) ShowToast("无法打开浏览器");
        }, "打开 Gitee 国内发布页");
        drawBtn(D2D1::RectF(mx + 202, by, mx + 342, by + 32), "ab_github", "GitHub 下载", false, [this]() {
            if (!AppUpdater::OpenUrlInBrowser(AppUpdater::kGithubReleasesUrl)) ShowToast("无法打开浏览器");
        }, "打开 GitHub 发布页");
        drawBtn(D2D1::RectF(mx + 352, by, mx + mw - 24, by + 32), "ab_locate", "打开程序位置", false, [this]() {
            if (!AppUpdater::RevealCurrentExeInExplorer()) ShowToast("无法打开资源管理器");
        }, "高亮定位当前 CS2Log.exe");
    }
}

} // namespace cs2log
