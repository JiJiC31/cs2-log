#include "trend_chart.h"
#include "motion.h"
#include "../core/store.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace cs2log {

namespace {

float YOf(double v, double yMin, double yRange, float padTop, float ch) {
    return padTop + ch - (float)(((v - yMin) / yRange) * ch);
}

bool RectsIntersect(D2D1_RECT_F a, D2D1_RECT_F b) {
    return a.left < b.right && a.right > b.left && a.top < b.bottom && a.bottom > b.top;
}

D2D1_COLOR_F SetAlpha(D2D1_COLOR_F c, float a) {
    c.a = a;
    return c;
}

std::string NowStrLocal() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d",
                  (int)st.wYear, (int)st.wMonth, (int)st.wDay, (int)st.wHour, (int)st.wMinute, (int)st.wSecond);
    return std::string(buf);
}

} // namespace

void TrendChart::SetData(const std::vector<MatchRecord>& items, const std::vector<Milestone>& milestones) {
    items_ = items;
    milestones_ = milestones;
    hoveredIdx_ = -1;
    barStickRight_ = true;
}

void TrendChart::SetBarMode(bool isBar) {
    if (is_bar_mode == isBar) return;
    is_bar_mode = isBar;
    hoveredIdx_ = -1;
    barStickRight_ = true;
}

bool TrendChart::IsOverChart(float x, float y) const {
    return x >= lastBounds_.left && x <= lastBounds_.right && y >= lastBounds_.top && y <= lastBounds_.bottom;
}

void TrendChart::Render(D2DEngine& gfx, const Palette& pal, D2D1_RECT_F b) {
    lastBounds_ = b;
    pointX_.clear();
    barSlots_.clear();
    hasScroll_ = false;
    scrollTrack_ = {};
    scrollThumb_ = {};

    float w = b.right - b.left;
    float h = b.bottom - b.top;
    if (w < 40.0f || h < 40.0f) return;

    if (items_.empty()) {
        gfx.DrawTextStr("当前筛选条件下暂无对局数据", b, 13.5f, 400, pal.text_muted, TextAlign::Center, VAlign::Center);
        return;
    }
    if (!show_avg && !show_p1 && !show_p01) {
        gfx.DrawTextStr("请至少勾选一项帧率指标", b, 13.0f, 400, pal.text_muted, TextAlign::Center, VAlign::Center);
        return;
    }

    if (is_bar_mode) RenderBar(gfx, pal, b);
    else RenderLine(gfx, pal, b);
}

void TrendChart::RenderLine(D2DEngine& gfx, const Palette& pal, D2D1_RECT_F b) {
    float padLeft = 50.0f, padRight = 18.0f, padTop = 20.0f, padBottom = 32.0f;
    float left = b.left + padLeft, right = b.right - padRight;
    float top = b.top + padTop, cw = right - left, ch = (b.bottom - padBottom) - top;
    if (cw <= 10.0f || ch <= 10.0f) return;

    lastChartLeft_ = left;
    lastChartRight_ = right;
    barMaxScrollX_ = 0.0f;

    double rawMin = 1e18, rawMax = -1e18;
    bool hasVal = false;
    for (const auto& d : items_) {
        if (show_avg && d.avg_fps > 0) { rawMin = std::min(rawMin, d.avg_fps); rawMax = std::max(rawMax, d.avg_fps); hasVal = true; }
        if (show_p1 && d.p1_fps > 0) { rawMin = std::min(rawMin, d.p1_fps); rawMax = std::max(rawMax, d.p1_fps); hasVal = true; }
        if (show_p01 && d.p01_fps_est && *d.p01_fps_est > 0) { rawMin = std::min(rawMin, *d.p01_fps_est); rawMax = std::max(rawMax, *d.p01_fps_est); hasVal = true; }
    }
    if (!hasVal) { rawMin = 0.0; rawMax = 600.0; }

    double yMin = std::max(0.0, std::floor((rawMin - 40.0) / 50.0) * 50.0);
    double yMax = std::ceil((rawMax + 40.0) / 50.0) * 50.0;
    double yRange = std::max(100.0, yMax - yMin);

    size_t count = items_.size();
    pointX_.resize(count);
    for (size_t i = 0; i < count; i++) {
        pointX_[i] = count == 1 ? (left + cw * 0.5f) : (left + ((float)i / (float)(count - 1)) * cw);
    }

    for (int i = 0; i <= 4; i++) {
        double v = yMin + (yRange * i) / 4.0;
        float y = std::round(top + ch - (float)(((v - yMin) / yRange) * ch)) + 0.5f;
        gfx.DrawLine(left, y, right, y, i == 0 ? pal.border_strong : pal.grid_line, 1.0f);
        gfx.DrawTextStr(std::to_string((int)std::llround(v)),
                        D2D1::RectF(b.left, y - 9.0f, left - 8.0f, y + 9.0f),
                        11.5f, 400, pal.text_muted, TextAlign::Right, VAlign::Center);
    }

    bool sameDay = false;
    for (size_t i = 1; i < count; i++) {
        if (items_[i - 1].ended_at.size() >= 10 && items_[i].ended_at.size() >= 10 &&
            items_[i - 1].ended_at.compare(0, 10, items_[i].ended_at, 0, 10) == 0) { sameDay = true; break; }
    }
    float avgStep = count > 1 ? (cw / (float)(count - 1)) : cw;
    bool showTime = sameDay && avgStep >= 84.0f;
    float lastRight = -1e9f;
    for (size_t i = 0; i < count; i++) {
        const std::string& ea = items_[i].ended_at;
        std::string lbl = (showTime && ea.size() >= 16) ? ea.substr(5, 11) : (ea.size() >= 10 ? ea.substr(5, 5) : ea);
        float tw = gfx.MeasureTextWidth(lbl, 11.0f, 400);
        float xl = pointX_[i] - tw * 0.5f;
        if (xl < left - 6.0f) xl = left - 6.0f;
        if (xl + tw > right + 6.0f) xl = right + 6.0f - tw;
        if (xl >= lastRight + 10.0f) {
            gfx.DrawTextStr(lbl, D2D1::RectF(xl, top + ch + 8.0f, xl + tw + 4.0f, top + ch + 26.0f), 11.0f, 400, pal.text_muted);
            lastRight = xl + tw;
        }
    }

    DrawMilestones(gfx, pal, pointX_, nullptr, left, right, top, ch, false);

    auto drawSeries = [&](D2D1_COLOR_F col, auto getter) {
        bool hasPrev = false;
        float prevX = 0.0f, prevY = 0.0f;
        for (size_t i = 0; i < count; i++) {
            double v = getter(items_[i]);
            if (v <= 0.0) continue;
            float cx = pointX_[i], cy = YOf(v, yMin, yRange, top, ch);
            if (hasPrev) gfx.DrawLine(prevX, prevY, cx, cy, col, 2.0f);
            prevX = cx; prevY = cy; hasPrev = true;
        }
    };

    // Line series smooth S-curve left-to-right sweep reveal when entering trends
    bool sweepingLine = (enterElapsed_ >= 0.0f && enterElapsed_ < enterDuration_);
    if (sweepingLine) {
        float u = std::clamp(enterElapsed_ / std::max(0.05f, enterDuration_ * 0.82f), 0.0f, 1.0f);
        float ease = EvalCubicBezier(0.28f, 0.0f, 0.14f, 1.0f, u);
        gfx.PushClip(D2D1::RectF(left - 4.0f, top - 8.0f, left + cw * ease + 4.0f, top + ch + 8.0f));
    }

    if (show_avg) drawSeries(pal.accent, [](const MatchRecord& d) { return d.avg_fps; });
    if (show_p1) drawSeries(pal.blue, [](const MatchRecord& d) { return d.p1_fps; });
    if (show_p01) drawSeries(pal.ok, [](const MatchRecord& d) { return d.p01_fps_est.value_or(0.0); });

    if (count <= 45) {
        for (size_t i = 0; i < count; i++) {
            const auto& d = items_[i];
            if (show_avg && d.avg_fps > 0) gfx.FillCircle(pointX_[i], YOf(d.avg_fps, yMin, yRange, top, ch), 2.8f, pal.accent);
            if (show_p1 && d.p1_fps > 0) gfx.FillCircle(pointX_[i], YOf(d.p1_fps, yMin, yRange, top, ch), 2.8f, pal.blue);
            if (show_p01 && d.p01_fps_est && *d.p01_fps_est > 0) {
                bool bad = d.health_status == "bad";
                gfx.FillCircle(pointX_[i], YOf(*d.p01_fps_est, yMin, yRange, top, ch), bad ? 3.5f : 2.8f, bad ? pal.bad : pal.ok);
            }
        }
    }

    if (sweepingLine) gfx.PopClip();

    if (hoveredIdx_ >= 0 && hoveredIdx_ < (int)count) {
        const auto& d = items_[(size_t)hoveredIdx_];
        float x = std::round(pointX_[(size_t)hoveredIdx_]) + 0.5f;
        gfx.DrawLine(x, top, x, top + ch, pal.crosshair, 1.0f);
        if (show_avg && d.avg_fps > 0) gfx.FillCircle(pointX_[(size_t)hoveredIdx_], YOf(d.avg_fps, yMin, yRange, top, ch), 4.5f, pal.accent);
        if (show_p1 && d.p1_fps > 0) gfx.FillCircle(pointX_[(size_t)hoveredIdx_], YOf(d.p1_fps, yMin, yRange, top, ch), 4.5f, pal.blue);
        if (show_p01 && d.p01_fps_est && *d.p01_fps_est > 0) gfx.FillCircle(pointX_[(size_t)hoveredIdx_], YOf(*d.p01_fps_est, yMin, yRange, top, ch), 4.5f, pal.ok);
    }
}

void TrendChart::RenderBar(D2DEngine& gfx, const Palette& pal, D2D1_RECT_F b) {
    size_t count = items_.size();
    float padLeft = 50.0f, padRight = 18.0f, padTop = 24.0f;
    float left = b.left + padLeft, right = b.right - padRight, cw = right - left;
    if (cw <= 10.0f) return;

    int activeS = (show_avg ? 1 : 0) + (show_p1 ? 1 : 0) + (show_p01 ? 1 : 0);
    float minSlot = activeS == 3 ? 54.0f : (activeS == 2 ? 44.0f : 34.0f);
    float slotW = std::max(minSlot, cw / (float)std::max<size_t>(1, count));
    float contentW = slotW * (float)count;
    bool needScroll = contentW > cw + 1.0f;

    float padBottom = needScroll ? 42.0f : 32.0f;
    float top = b.top + padTop;
    float ch = (b.bottom - padBottom) - top;
    if (ch <= 10.0f) return;

    lastChartLeft_ = left;
    lastChartRight_ = right;
    barMaxScrollX_ = needScroll ? (contentW - cw) : 0.0f;
    if (barStickRight_) { barScrollX_ = barMaxScrollX_; barStickRight_ = false; }
    barScrollX_ = std::clamp(barScrollX_, 0.0f, barMaxScrollX_);

    double rawMax = 0.0;
    for (const auto& d : items_) {
        if (show_avg && d.avg_fps > rawMax) rawMax = d.avg_fps;
        if (show_p1 && d.p1_fps > rawMax) rawMax = d.p1_fps;
        if (show_p01 && d.p01_fps_est && *d.p01_fps_est > rawMax) rawMax = *d.p01_fps_est;
    }
    if (rawMax <= 0.0) rawMax = 600.0;
    double yMax = std::ceil((rawMax * 1.13) / 50.0) * 50.0;
    double yRange = std::max(100.0, yMax);

    for (int i = 0; i <= 4; i++) {
        double v = (yRange * i) / 4.0;
        float y = std::round(top + ch - (float)((v / yRange) * ch)) + 0.5f;
        gfx.DrawLine(left, y, right, y, i == 0 ? pal.border_strong : pal.grid_line, 1.0f);
        gfx.DrawTextStr(std::to_string((int)std::llround(v)),
                        D2D1::RectF(b.left, y - 9.0f, left - 8.0f, y + 9.0f),
                        11.5f, 400, pal.text_muted, TextAlign::Right, VAlign::Center);
    }

    float barGap = activeS >= 3 ? 4.0f : 5.0f;
    float groupMaxW = std::min(slotW * 0.76f, activeS * 22.0f + (activeS - 1) * barGap);
    float barW = std::max(6.0f, std::floor((groupMaxW - (activeS - 1) * barGap) / (float)activeS));
    float groupW = activeS * barW + (activeS - 1) * barGap;
    float baseY = std::round(top + ch);

    int visSlots = std::max(1, (int)std::floor(cw / slotW));
    bool showLabels = visSlots <= 12 && barW >= 14.0f;

    bool sameDay = false;
    for (size_t i = 1; i < count; i++) {
        if (items_[i - 1].ended_at.size() >= 10 && items_[i].ended_at.size() >= 10 &&
            items_[i - 1].ended_at.compare(0, 10, items_[i].ended_at, 0, 10) == 0) { sameDay = true; break; }
    }
    bool showTime = sameDay && slotW >= 82.0f;

    std::vector<float> slotLefts(count), centers(count);
    barSlots_.resize(count);
    for (size_t i = 0; i < count; i++) {
        float sl = left + (float)i * slotW - barScrollX_;
        slotLefts[i] = sl;
        centers[i] = sl + slotW * 0.5f;
        barSlots_[i] = D2D1::RectF(sl, top, sl + slotW, baseY);
    }

    gfx.PushClip(D2D1::RectF(left, top - 20.0f, right, b.bottom - (needScroll ? 12.0f : 0.0f)));
    DrawMilestones(gfx, pal, centers, &slotLefts, left, right, top, ch, true);

    float normAlpha = pal.is_light ? 0.90f : 0.87f;
    float dimAlpha = pal.is_light ? 0.44f : 0.40f;
    D2D1_COLOR_F hoverBand = pal.is_light ? Rgba(0x111827, 0.055f) : Rgba(0xFFFFFF, 0.06f);
    float lastLblRight = -1e9f;

    // Count visible slots for crisp left-to-right staggered X-axis bar rise wave
    int visCount = 0;
    for (size_t i = 0; i < count; i++) {
        if (slotLefts[i] + slotW >= left - 4.0f && slotLefts[i] <= right + 4.0f) visCount++;
    }
    int visOrdinal = 0;

    bool animWave = (enterElapsed_ >= 0.0f && enterElapsed_ < enterDuration_);
    for (size_t i = 0; i < count; i++) {
        float sl = slotLefts[i];
        if (sl + slotW < left - 4.0f || sl > right + 4.0f) continue;

        float groupDelay = (animWave && visCount > 1)
            ? (0.22f * (float)visOrdinal / (float)(visCount - 1))
            : 0.0f;
        visOrdinal++;

        const auto& d = items_[i];
        bool isHover = (hoveredIdx_ == (int)i);
        bool isDim = (hoveredIdx_ >= 0 && !isHover);

        if (isHover) {
            float bp = std::max(3.0f, (slotW - groupW) * 0.30f);
            gfx.FillRoundRect(D2D1::RectF(sl + bp, top + 2.0f, sl + slotW - bp, baseY), 4.0f, hoverBand);
        }

        float gx = std::round(sl + (slotW - groupW) * 0.5f);
        int bi = 0;
        for (int sIdx = 0; sIdx < 3; sIdx++) {
            double val = 0.0;
            D2D1_COLOR_F baseCol{};
            if (sIdx == 0) { if (!show_avg) continue; val = d.avg_fps; baseCol = pal.accent; }
            else if (sIdx == 1) { if (!show_p1) continue; val = d.p1_fps; baseCol = pal.blue; }
            else { if (!show_p01) continue; val = d.p01_fps_est.value_or(0.0); baseCol = pal.ok; }

            float bx = gx + bi * (barW + barGap);
            float barScale = 1.0f;
            if (animWave) {
                float localT = enterElapsed_ - groupDelay - (float)bi * 0.022f;
                // Underdamped spring (omega=14.5, zeta=0.74): smooth v(0)=0 rise from X-axis + ~3% soft cushion
                barScale = EvalUnitSpring(localT, 14.5f, 0.74f);
            }
            bi++;
            if (val <= 0.0) continue;

            float fullTopY = std::round(YOf(val, 0.0, yRange, top, ch));
            float fullH = std::max(2.0f, baseY - fullTopY);
            float curH = std::max(0.0f, fullH * barScale);
            float topY = std::max(top - 12.0f, baseY - curH);
            if (curH >= 1.0f) {
                D2D1_COLOR_F fill = isHover ? baseCol : SetAlpha(baseCol, isDim ? dimAlpha : normAlpha);
                gfx.FillTopRoundRect(D2D1::RectF(bx, topY, bx + barW, baseY), std::min(2.5f, barW * 0.25f), fill);
            }

            if (showLabels && barScale > 0.62f) {
                float lblAlpha = std::clamp((barScale - 0.62f) / 0.36f, 0.0f, 1.0f);
                std::string numTxt = std::to_string((int)std::llround(val));
                float fs = barW >= 20.0f ? 10.5f : 9.5f;
                D2D1_COLOR_F targetCol = isHover ? pal.text : pal.text_sec;
                D2D1_COLOR_F drawCol = (lblAlpha < 0.99f)
                    ? D2D1::ColorF(pal.bg.r + (targetCol.r - pal.bg.r) * lblAlpha,
                                   pal.bg.g + (targetCol.g - pal.bg.g) * lblAlpha,
                                   pal.bg.b + (targetCol.b - pal.bg.b) * lblAlpha, 1.0f)
                    : targetCol;
                gfx.DrawTextStr(numTxt, D2D1::RectF(bx - 5.0f, std::max(top - 16.0f, topY - 16.0f), bx + barW + 5.0f, topY - 1.0f),
                                fs, 400, drawCol, TextAlign::Center, VAlign::Bottom, false, false, false);
            }
        }

        const std::string& ea = d.ended_at;
        std::string xLbl = (showTime && ea.size() >= 16) ? ea.substr(5, 11) : (ea.size() >= 10 ? ea.substr(5, 5) : ea);
        float tw = gfx.MeasureTextWidth(xLbl, 11.0f, 400);
        float xl = centers[i] - tw * 0.5f;
        if (xl >= lastLblRight + 8.0f) {
            gfx.DrawTextStr(xLbl, D2D1::RectF(xl - 2.0f, baseY + 7.0f, xl + tw + 4.0f, baseY + 25.0f),
                            11.0f, 400, isHover ? pal.text : pal.text_muted, TextAlign::Center, VAlign::Center, false, false, false);
            lastLblRight = xl + tw;
        }
    }
    gfx.PopClip();

    if (needScroll) {
        hasScroll_ = true;
        float trackY = b.bottom - 9.0f;
        float trackH = 4.0f;
        scrollTrack_ = D2D1::RectF(left, trackY, right, trackY + trackH);
        float thumbW = std::max(36.0f, cw * (cw / contentW));
        float thumbX = left + (barMaxScrollX_ > 0.0f ? (barScrollX_ / barMaxScrollX_) * (cw - thumbW) : 0.0f);
        scrollThumb_ = D2D1::RectF(thumbX, trackY, thumbX + thumbW, trackY + trackH);
        gfx.FillRoundRect(scrollTrack_, 2.0f, pal.is_light ? Rgba(0x111827, 0.09f) : Rgba(0xFFFFFF, 0.09f));
        gfx.FillRoundRect(scrollThumb_, 2.0f, SetAlpha(pal.scroll_thumb, 0.85f));
    }
}

void TrendChart::DrawMilestones(D2DEngine& gfx, const Palette& pal,
                                const std::vector<float>& xs, const std::vector<float>* slotLefts,
                                float leftBound, float rightBound, float padTop, float ch, bool isBar) {
    if (items_.empty() || milestones_.empty()) return;
    size_t count = items_.size();
    std::vector<std::string> matchTimes(count);
    for (size_t i = 0; i < count; i++) matchTimes[i] = StatsStore::NormalizeMilestoneTime(items_[i].ended_at);

    std::string nowTime = NowStrLocal();
    std::vector<const Milestone*> valid;
    for (const auto& ms : milestones_) {
        if (ms.event_date.empty()) continue;
        std::string mt = StatsStore::NormalizeMilestoneTime(ms.event_date);
        if (mt < matchTimes.front() || mt > nowTime) continue;
        valid.push_back(&ms);
    }
    std::sort(valid.begin(), valid.end(), [](const Milestone* a, const Milestone* b) {
        std::string ma = StatsStore::NormalizeMilestoneTime(a->event_date);
        std::string mb = StatsStore::NormalizeMilestoneTime(b->event_date);
        if (ma != mb) return ma < mb;
        return a->id < b->id;
    });

    std::vector<D2D1_RECT_F> placed;
    for (const Milestone* ms : valid) {
        std::string mt = StatsStore::NormalizeMilestoneTime(ms->event_date);
        int idx = -1;
        for (size_t i = 0; i < count; i++) {
            if (matchTimes[i] >= mt) { idx = (int)i; break; }
        }
        float rawX = 0.0f;
        if (idx < 0) {
            rawX = rightBound - 6.0f;
        } else if (isBar && slotLefts) {
            rawX = (*slotLefts)[(size_t)idx];
        } else if (matchTimes[(size_t)idx] == mt || idx == 0) {
            rawX = xs[(size_t)idx];
        } else {
            rawX = (xs[(size_t)(idx - 1)] + xs[(size_t)idx]) * 0.5f;
        }
        if (rawX < leftBound - 2.0f || rawX > rightBound + 2.0f) continue;

        float x = std::round(rawX) + 0.5f;
        gfx.DrawLine(x, padTop, x, padTop + ch, pal.milestone_line, 1.0f, true);

        float tw = gfx.MeasureTextWidth(ms->title, 11.0f, 400);
        float tx = x > rightBound - 110.0f ? (x - 6.0f - tw) : (x + 6.0f);
        float ty = padTop + 6.0f;
        float lh = 16.0f;
        for (int attempt = 0; attempt < 8; attempt++) {
            D2D1_RECT_F cand = D2D1::RectF(tx - 3.0f, ty - 1.0f, tx + tw + 3.0f, ty + lh);
            bool hit = false;
            for (const auto& pr : placed) if (RectsIntersect(pr, cand)) { hit = true; break; }
            if (!hit) { placed.push_back(cand); break; }
            ty += lh + 2.0f;
            if (ty + lh > padTop + ch - 4.0f) { ty = padTop + 6.0f; break; }
        }
        gfx.FillRoundRect(D2D1::RectF(tx - 3.0f, ty - 1.0f, tx + tw + 3.0f, ty + lh), 2.0f, pal.surface);
        gfx.DrawTextStr(ms->title, D2D1::RectF(tx, ty, tx + tw + 2.0f, ty + lh), 11.0f, 400, pal.accent, TextAlign::Left, VAlign::Center, false, false, false);
    }
}

bool TrendChart::OnMouseMove(float x, float y) {
    if (draggingScroll_ && barMaxScrollX_ > 0.5f && hasScroll_) {
        float span = std::max(1.0f, (scrollTrack_.right - scrollTrack_.left) - (scrollThumb_.right - scrollThumb_.left));
        float next = dragStartScroll_ + ((x - dragStartX_) / span) * barMaxScrollX_;
        float clamped = std::clamp(next, 0.0f, barMaxScrollX_);
        if (std::fabs(clamped - barScrollX_) > 0.3f) {
            barScrollX_ = clamped;
            return true;
        }
        return false;
    }

    if (!IsOverChart(x, y) || items_.empty()) {
        return OnMouseLeave();
    }

    if (is_bar_mode) {
        if (hasScroll_ && y >= scrollTrack_.top - 4.0f) return OnMouseLeave();
        if (x < lastChartLeft_ || x > lastChartRight_) return OnMouseLeave();
        int hit = -1;
        for (size_t i = 0; i < barSlots_.size(); i++) {
            const auto& r = barSlots_[i];
            if (x >= r.left && x <= r.right && y >= r.top && y <= r.bottom) { hit = (int)i; break; }
        }
        bool changed = (hit != hoveredIdx_);
        hoveredIdx_ = hit;
        if (hit >= 0) {
            hoverAnchorX_ = (barSlots_[(size_t)hit].left + barSlots_[(size_t)hit].right) * 0.5f;
            hoverAnchorY_ = y;
        }
        return changed;
    }

    if (pointX_.empty()) return OnMouseLeave();
    int best = -1;
    float bestDist = 1e9f;
    for (size_t i = 0; i < pointX_.size(); i++) {
        float d = std::fabs(pointX_[i] - x);
        if (d < bestDist) { bestDist = d; best = (int)i; }
    }
    int hit = (best >= 0 && bestDist <= 40.0f) ? best : -1;
    bool changed = (hit != hoveredIdx_);
    hoveredIdx_ = hit;
    if (hit >= 0) {
        hoverAnchorX_ = pointX_[(size_t)hit];
        hoverAnchorY_ = y;
    }
    return changed;
}

bool TrendChart::OnMouseLeave() {
    if (hoveredIdx_ != -1) {
        hoveredIdx_ = -1;
        return true;
    }
    return false;
}

bool TrendChart::OnMouseDown(float x, float y, int& clickedMatchIdOut) {
    clickedMatchIdOut = -1;
    if (is_bar_mode && hasScroll_ && barMaxScrollX_ > 0.5f && y >= scrollTrack_.top - 5.0f && y <= lastBounds_.bottom) {
        if (x >= scrollThumb_.left && x <= scrollThumb_.right) {
            draggingScroll_ = true;
            dragStartX_ = x;
            dragStartScroll_ = barScrollX_;
        } else {
            float thumbW = scrollThumb_.right - scrollThumb_.left;
            float span = std::max(1.0f, (scrollTrack_.right - scrollTrack_.left) - thumbW);
            float ratio = (x - scrollTrack_.left - thumbW * 0.5f) / span;
            barScrollX_ = std::clamp(ratio * barMaxScrollX_, 0.0f, barMaxScrollX_);
            draggingScroll_ = true;
            dragStartX_ = x;
            dragStartScroll_ = barScrollX_;
        }
        return true;
    }
    if (hoveredIdx_ >= 0 && hoveredIdx_ < (int)items_.size()) {
        clickedMatchIdOut = items_[(size_t)hoveredIdx_].id;
        return false;
    }
    return false;
}

bool TrendChart::OnMouseUp() {
    if (draggingScroll_) {
        draggingScroll_ = false;
        return true;
    }
    return false;
}

bool TrendChart::OnMouseWheel(float x, float y, int delta) {
    if (!is_bar_mode || barMaxScrollX_ <= 0.5f || !IsOverChart(x, y)) return false;
    float step = (delta > 0 ? -1.0f : 1.0f) * 110.0f;
    float next = std::clamp(barScrollX_ + step, 0.0f, barMaxScrollX_);
    if (std::fabs(next - barScrollX_) > 0.5f) {
        barScrollX_ = next;
        hoveredIdx_ = -1;
        return true;
    }
    return true; // consumed
}

} // namespace cs2log
