#pragma once
#include "motion.h"
#include <string>
#include <unordered_map>
#include <vector>

namespace cs2log {

// Self-contained UI micro-feedback state machine (zero coupling to business logic, <1 KB RAM, 0% idle CPU).
// Unifies:
//   1. Tactile press-depress & spring rebound for all buttons (Apple / Emil Kowalski 0.975x micro-scale).
//   2. Semantic action confirmation (animated stroke checkmark ✓ + label, e.g. 已复制 / 已保存 / 已同步).
//   3. Smooth checkbox fill & checkmark stroke animation.
class ButtonFeedbackTracker {
public:
    void OnPressDown(const std::string& id, D2D1_RECT_F r, bool animate) {
        pressId_ = id;
        pressRect_ = r;
        pressHolding_ = true;
        pressSpring_.StartFrom(0.0f, 1.0f, animate);
    }

    void OnPressRelease(bool animate) {
        pressHolding_ = false;
        if (pressId_.empty()) return;
        if (!animate) {
            pressSpring_.Snap(0.0f);
            pressId_.clear();
            return;
        }
        pressSpring_.SetTarget(0.0f, true, 0.005f);
    }

    // Trigger inline ✓ confirmation inside a button (e.g. "已复制", "已保存", "已同步").
    // Caller schedules a one-shot Win32 timer (e.g. 1250ms) that invokes BeginConfirmFadeOut so VSync sleeps while static!
    void TriggerConfirm(const std::string& id, const std::string& label, D2D1_RECT_F r, bool animate) {
        confirmId_ = id;
        confirmLabel_ = label;
        confirmRect_ = r;
        confirmExiting_ = false;
        confirmAlpha_.Snap(1.0f);
        confirmDraw_.Start(0.0f, 1.0f, 0.22f, EaseKind::OutCubic, animate);
    }

    void BeginConfirmFadeOut(bool animate) {
        if (confirmId_.empty()) return;
        confirmExiting_ = true;
        confirmAlpha_.Start(confirmAlpha_.value, 0.0f, 0.16f, EaseKind::OutExpo, animate);
        if (!confirmAlpha_.active) {
            confirmId_.clear();
            confirmLabel_.clear();
            confirmExiting_ = false;
        }
    }

    void OnCheckboxToggled(const std::string& id, bool nowChecked, D2D1_RECT_F r, bool animate) {
        auto& st = checkAnims_[id];
        st.rect = r;
        float startVal = st.initialized ? st.anim.value : (nowChecked ? 0.0f : 1.0f);
        st.initialized = true;
        st.anim.Start(startVal, nowChecked ? 1.0f : 0.0f, 0.17f, EaseKind::OutCubic, animate);
    }

    float PressProgress(const std::string& id) const {
        if (id.empty() || id != pressId_) return 0.0f;
        return std::clamp(pressSpring_.value, 0.0f, 1.15f);
    }

    bool GetConfirm(const std::string& id, std::string& labelOut, float& checkProgOut, float& alphaOut) const {
        if (id.empty() || id != confirmId_) return false;
        float a = confirmAlpha_.active ? confirmAlpha_.value : (confirmExiting_ ? 0.0f : 1.0f);
        if (a <= 0.01f) return false;
        labelOut = confirmLabel_;
        checkProgOut = confirmDraw_.active ? confirmDraw_.value : 1.0f;
        alphaOut = a;
        return true;
    }

    float CheckboxProgress(const std::string& id, bool checked) const {
        auto it = checkAnims_.find(id);
        if (it != checkAnims_.end() && it->second.anim.active) {
            return std::clamp(it->second.anim.value, 0.0f, 1.0f);
        }
        return checked ? 1.0f : 0.0f;
    }

    void UpdateConfirmRect(const std::string& id, D2D1_RECT_F r) {
        if (!confirmId_.empty() && confirmId_ == id) confirmRect_ = r;
    }

    bool Step(float dt, std::vector<D2D1_RECT_F>& dirtyOut) {
        bool any = false;
        if (pressSpring_.active) {
            float omega = pressHolding_ ? 42.0f : 28.0f;
            float zeta  = pressHolding_ ? 1.00f : 0.78f;
            if (pressSpring_.Step(dt, omega, zeta, 0.005f)) {
                dirtyOut.push_back(pressRect_);
            }
            if (pressSpring_.active) {
                any = true;
            } else if (!pressHolding_) {
                pressId_.clear();
            }
        }

        if (confirmDraw_.active) {
            if (confirmDraw_.Step(dt)) dirtyOut.push_back(confirmRect_);
            if (confirmDraw_.active) any = true;
        }
        if (confirmAlpha_.active) {
            if (confirmAlpha_.Step(dt)) dirtyOut.push_back(confirmRect_);
            if (confirmAlpha_.active) {
                any = true;
            } else if (confirmExiting_) {
                confirmId_.clear();
                confirmLabel_.clear();
                confirmExiting_ = false;
            }
        }

        for (auto& kv : checkAnims_) {
            if (kv.second.anim.active) {
                if (kv.second.anim.Step(dt)) dirtyOut.push_back(kv.second.rect);
                if (kv.second.anim.active) any = true;
            }
        }
        return any;
    }

    bool HasActive() const {
        if (pressSpring_.active || confirmDraw_.active || confirmAlpha_.active) return true;
        for (const auto& kv : checkAnims_) if (kv.second.anim.active) return true;
        return false;
    }

    void SnapAll() {
        pressHolding_ = false;
        pressSpring_.Snap(0.0f);
        pressId_.clear();
        confirmDraw_.Snap(1.0f);
        confirmAlpha_.Snap(0.0f);
        confirmId_.clear();
        confirmLabel_.clear();
        confirmExiting_ = false;
        for (auto& kv : checkAnims_) kv.second.anim.Snap(kv.second.anim.to);
    }

private:
    struct CheckAnim {
        Tween anim;
        D2D1_RECT_F rect{};
        bool initialized = false;
    };

    std::string pressId_;
    D2D1_RECT_F pressRect_{};
    bool pressHolding_ = false;
    Spring1D pressSpring_;

    std::string confirmId_;
    std::string confirmLabel_;
    D2D1_RECT_F confirmRect_{};
    bool confirmExiting_ = false;
    Tween confirmDraw_;
    Tween confirmAlpha_;

    std::unordered_map<std::string, CheckAnim> checkAnims_;
};

} // namespace cs2log
