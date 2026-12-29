#pragma once
#include "../gfx/theme.h"
#include <algorithm>
#include <cmath>
#include <windows.h>

namespace cs2log {

// Generalized exact analytical second-order damped harmonic oscillator:
//   x'' + 2*zeta*omega*x' + omega^2*(x - target) = 0
// Supports both underdamped (zeta < 1: soft organic cushion, Apple/Material 3 Expressive)
// and critically damped (zeta >= 1: zero-overshoot inertial glide for scrolling/fades).
// Unconditionally stable at any refresh rate (60Hz / 144Hz / 180Hz / 240Hz),
// C^1 smooth acceleration from rest (v(0) = 0), and live velocity inheritance on interruption.
struct Spring1D {
    float value = 0.0f;
    float target = 0.0f;
    float vel = 0.0f;
    bool initialized = false;
    bool active = false;

    void Snap(float v) {
        value = v;
        target = v;
        vel = 0.0f;
        initialized = true;
        active = false;
    }

    void StartFrom(float startVal, float targetVal, bool animate, float initVel = 0.0f) {
        if (!animate) {
            Snap(targetVal);
            return;
        }
        value = startVal;
        target = targetVal;
        vel = initVel;
        initialized = true;
        active = (std::fabs(value - target) > 1e-4f || std::fabs(vel) > 1e-3f);
    }

    void SetTarget(float t, bool animate, float eps = 0.15f) {
        if (!initialized || !animate) {
            Snap(t);
            return;
        }
        target = t;
        if (std::fabs(value - target) > eps || std::fabs(vel) > eps * 2.0f) {
            active = true;
        } else {
            value = target;
            vel = 0.0f;
            active = false;
        }
    }

    // Returns true if value updated this step.
    bool Step(float dt, float omega, float zeta = 1.0f, float eps = 0.20f) {
        if (!active) return false;
        const float x0 = value - target;
        const float v0 = vel;

        if (zeta < 0.999f) {
            // Exact underdamped analytical solution
            const float root = std::sqrt(std::max(1e-6f, 1.0f - zeta * zeta));
            const float wd = omega * root;
            const float decay = std::exp(-zeta * omega * dt);
            const float c = std::cos(wd * dt);
            const float s = std::sin(wd * dt);
            const float A = x0;
            const float B = (v0 + zeta * omega * x0) / wd;
            value = target + decay * (A * c + B * s);
            vel = decay * ((B * wd - zeta * omega * A) * c - (A * wd + zeta * omega * B) * s);
        } else {
            // Exact critically-damped analytical solution
            const float c1 = x0;
            const float c2 = v0 + omega * c1;
            const float decay = std::exp(-omega * dt);
            value = target + (c1 + c2 * dt) * decay;
            vel = (c2 - omega * (c1 + c2 * dt)) * decay;
        }

        if (std::fabs(value - target) < eps && std::fabs(vel) < eps * omega * 0.45f) {
            value = target;
            vel = 0.0f;
            active = false;
        }
        return true;
    }
};

// Closed-form unit step response (0 -> 1, starting smoothly with v(0) = 0) of a 2nd-order spring.
// Ideal for staggered waves (chart bars, VProf rows) without per-item state allocations.
inline float EvalUnitSpring(float t, float omega, float zeta) {
    if (t <= 0.0f) return 0.0f;
    if (zeta < 0.999f) {
        const float root = std::sqrt(std::max(1e-6f, 1.0f - zeta * zeta));
        const float wd = omega * root;
        const float decay = std::exp(-zeta * omega * t);
        if (decay < 0.0015f) return 1.0f;
        return 1.0f - decay * (std::cos(wd * t) + (zeta / root) * std::sin(wd * t));
    }
    const float decay = std::exp(-omega * t);
    if (decay < 0.0015f) return 1.0f;
    return 1.0f - decay * (1.0f + omega * t);
}

// Exact CSS cubic-bezier(x1, y1, x2, y2) solver via Newton-Raphson with bisection fallback.
inline float EvalCubicBezier(float x1, float y1, float x2, float y2, float u) {
    if (u <= 0.0f) return 0.0f;
    if (u >= 1.0f) return 1.0f;
    const float cx = 3.0f * x1;
    const float bx = 3.0f * (x2 - x1) - cx;
    const float ax = 1.0f - cx - bx;
    const float cy = 3.0f * y1;
    const float by = 3.0f * (y2 - y1) - cy;
    const float ay = 1.0f - cy - by;

    auto sampleX = [&](float t) { return ((ax * t + bx) * t + cx) * t; };
    auto sampleY = [&](float t) { return ((ay * t + by) * t + cy) * t; };
    auto derivX  = [&](float t) { return (3.0f * ax * t + 2.0f * bx) * t + cx; };

    float t = u;
    for (int i = 0; i < 5; i++) {
        float err = sampleX(t) - u;
        if (std::fabs(err) < 1e-5f) break;
        float d = derivX(t);
        if (std::fabs(d) < 1e-5f) break;
        t = std::clamp(t - err / d, 0.0f, 1.0f);
    }
    if (std::fabs(sampleX(t) - u) > 1e-4f) {
        float lo = 0.0f, hi = 1.0f;
        t = u;
        for (int i = 0; i < 10; i++) {
            float x = sampleX(t);
            if (x < u) lo = t; else hi = t;
            t = 0.5f * (lo + hi);
        }
    }
    return sampleY(t);
}

enum class EaseKind { OutCubic, InCubic, OutQuart, OutQuint, SmoothInOut, ModalExit, OutExpo };

// Calibrated curve tween (supports perceptual S-curves and smooth exits).
struct Tween {
    float value = 0.0f;
    float from = 0.0f;
    float to = 0.0f;
    float elapsed = 0.0f;
    float duration = 0.16f;
    EaseKind ease = EaseKind::OutCubic;
    bool active = false;

    void Snap(float v) {
        value = from = to = v;
        elapsed = duration;
        active = false;
    }

    void Start(float startVal, float endVal, float durSec, EaseKind kind, bool animate) {
        if (!animate || durSec <= 0.001f || std::fabs(endVal - startVal) < 1e-4f) {
            Snap(endVal);
            return;
        }
        from = startVal;
        to = endVal;
        value = startVal;
        elapsed = 0.0f;
        duration = durSec;
        ease = kind;
        active = true;
    }

    void Start(float startVal, float endVal, float durSec, bool easeIn, bool animate) {
        Start(startVal, endVal, durSec, easeIn ? EaseKind::InCubic : EaseKind::OutCubic, animate);
    }

    bool Step(float dt) {
        if (!active) return false;
        elapsed += dt;
        float u = std::clamp(elapsed / std::max(1e-4f, duration), 0.0f, 1.0f);
        float k = u;
        float inv = 1.0f - u;
        switch (ease) {
        case EaseKind::InCubic:     k = u * u * u; break;
        case EaseKind::OutCubic:    k = 1.0f - inv * inv * inv; break;
        case EaseKind::OutQuart:    k = 1.0f - inv * inv * inv * inv; break;
        case EaseKind::OutQuint:    k = 1.0f - inv * inv * inv * inv * inv; break;
        case EaseKind::SmoothInOut: k = EvalCubicBezier(0.28f, 0.0f, 0.22f, 1.0f, u); break;
        case EaseKind::ModalExit:   k = EvalCubicBezier(0.25f, 0.10f, 0.25f, 1.0f, u); break;
        case EaseKind::OutExpo:     k = EvalCubicBezier(0.16f, 1.0f, 0.30f, 1.0f, u); break;
        }
        value = from + (to - from) * k;
        if (u >= 1.0f) {
            value = to;
            active = false;
        }
        return true;
    }
};

inline D2D1_COLOR_F LerpColor(D2D1_COLOR_F a, D2D1_COLOR_F b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return D2D1::ColorF(
        a.r + (b.r - a.r) * t,
        a.g + (b.g - a.g) * t,
        a.b + (b.b - a.b) * t,
        a.a + (b.a - a.a) * t);
}

inline D2D1_COLOR_F WithAlpha(D2D1_COLOR_F c, float alphaScale) {
    c.a = std::clamp(c.a * alphaScale, 0.0f, 1.0f);
    return c;
}

inline bool QuerySystemAnimationsEnabled() {
    BOOL enabled = TRUE;
    if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &enabled, 0)) {
        return enabled != FALSE;
    }
    return true;
}

} // namespace cs2log
