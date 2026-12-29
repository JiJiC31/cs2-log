#pragma once
#include "../core/types.h"
#include "../gfx/d2d_engine.h"
#include "../gfx/theme.h"
#include <algorithm>
#include <vector>

namespace cs2log {

class TrendChart {
public:
    bool is_bar_mode = true;
    bool show_avg = true;
    bool show_p1 = true;
    bool show_p01 = true;

    void SetData(const std::vector<MatchRecord>& items, const std::vector<Milestone>& milestones);
    void SetBarMode(bool isBar);
    // sec < 0 means settled (full static render); otherwise elapsed seconds of spring wave
    void SetEnterElapsed(float sec, float totalDur = 0.72f) { enterElapsed_ = sec; enterDuration_ = totalDur; }

    void Render(D2DEngine& gfx, const Palette& pal, D2D1_RECT_F bounds);

    // Input handling (coords in window DIPs). Returns true if visual redraw needed.
    bool OnMouseMove(float x, float y);
    bool OnMouseLeave();
    bool OnMouseDown(float x, float y, int& clickedMatchIdOut);
    bool OnMouseUp();
    bool OnMouseWheel(float x, float y, int delta);

    bool HasHover() const { return hoveredIdx_ >= 0 && hoveredIdx_ < (int)items_.size(); }
    const MatchRecord* HoveredMatch() const { return HasHover() ? &items_[(size_t)hoveredIdx_] : nullptr; }
    float HoveredAnchorX() const { return hoverAnchorX_; }
    float HoveredAnchorY() const { return hoverAnchorY_; }
    D2D1_RECT_F LastBounds() const { return lastBounds_; }
    bool IsOverChart(float x, float y) const;

private:
    void RenderLine(D2DEngine& gfx, const Palette& pal, D2D1_RECT_F b);
    void RenderBar(D2DEngine& gfx, const Palette& pal, D2D1_RECT_F b);
    void DrawMilestones(D2DEngine& gfx, const Palette& pal,
                        const std::vector<float>& xs, const std::vector<float>* slotLefts,
                        float leftBound, float rightBound, float padTop, float ch, bool isBar);

    std::vector<MatchRecord> items_;
    std::vector<Milestone> milestones_;

    D2D1_RECT_F lastBounds_{};
    float lastChartLeft_ = 0.0f;
    float lastChartRight_ = 0.0f;
    std::vector<float> pointX_;
    std::vector<D2D1_RECT_F> barSlots_;

    int hoveredIdx_ = -1;
    float hoverAnchorX_ = 0.0f;
    float hoverAnchorY_ = 0.0f;

    float barScrollX_ = 0.0f;
    float barMaxScrollX_ = 0.0f;
    bool barStickRight_ = true;
    bool draggingScroll_ = false;
    float dragStartX_ = 0.0f;
    float dragStartScroll_ = 0.0f;
    D2D1_RECT_F scrollTrack_{};
    D2D1_RECT_F scrollThumb_{};
    bool hasScroll_ = false;
    float enterElapsed_ = -1.0f;
    float enterDuration_ = 0.72f;
};

} // namespace cs2log
