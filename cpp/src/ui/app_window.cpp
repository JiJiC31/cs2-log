#include "app_window.h"
#include "../core/presentation.h"
#include "../gfx/export_png.h"

#include <dwmapi.h>
#include <malloc.h>
#include <windowsx.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <thread>

namespace cs2log {

namespace {
constexpr UINT WM_APP_SYNC_DONE = WM_APP + 101;
constexpr UINT WM_APP_UPDATE_DONE = WM_APP + 102;
constexpr UINT WM_APP_ANIM_TICK = WM_APP + 103;
constexpr UINT WM_APP_DIAG_DONE = WM_APP + 104;
constexpr UINT_PTR TIMER_TOAST = 1001;
constexpr UINT_PTR TIMER_INIT_SYNC = 1002;
constexpr UINT_PTR TIMER_ANIM = 1003;
constexpr UINT_PTR TIMER_BTN_CONFIRM = 1004;

bool PtInRectF(D2D1_RECT_F r, float x, float y) {
    return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}

std::string TodayNowLocalStr() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d",
                  (int)st.wYear, (int)st.wMonth, (int)st.wDay, (int)st.wHour, (int)st.wMinute);
    return std::string(buf);
}

int GetDpiMetric(HWND hwnd, int index) {
    using FnMetricsDpi = int (WINAPI*)(int, UINT);
    using FnGetDpiWin = UINT (WINAPI*)(HWND);
    static FnMetricsDpi pMetricsDpi = reinterpret_cast<FnMetricsDpi>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetSystemMetricsForDpi"));
    static FnGetDpiWin pGetDpiWin = reinterpret_cast<FnGetDpiWin>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow"));
    if (pMetricsDpi && pGetDpiWin && hwnd) {
        UINT dpi = pGetDpiWin(hwnd);
        if (dpi >= 72 && dpi <= 480) return pMetricsDpi(index, dpi);
    }
    return GetSystemMetrics(index);
}

} // namespace

AppWindow::AppWindow(AppCore& core, bool enableAsyncSync)
    : core_(core), enableAsyncSync_(enableAsyncSync) {
    QueryPerformanceFrequency(&qpcFreq_);
    systemAnimEnabled_ = QuerySystemAnimationsEnabled();
    std::string savedChart = core_.store.GetSetting("trend_chart_mode", "bar");
    trendChart_.is_bar_mode = (savedChart != "line");
}

AppWindow::~AppWindow() {
    ShutdownVsyncThread();
    ReleaseThemeRippleBuffers();
    ReleaseTabPushBuffers();
    ReleaseModalSnapshot();
    if (aliveFlag_) aliveFlag_->store(false);
    DestroyModalEditControls();
    if (hEditFont_) { DeleteObject(hEditFont_); hEditFont_ = nullptr; }
    if (hEditBgBrush_) { DeleteObject(hEditBgBrush_); hEditBgBrush_ = nullptr; }
    gfx_.Shutdown();
}

bool AppWindow::Create(HINSTANCE hInst, bool showWindow, bool isLight) {
    isLight_ = isLight;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = StaticWndProc;
    wc.hInstance = hInst;
    wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(101));
    wc.hIconSm = wc.hIcon;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = L"CS2LogNativeV2Window";
    RegisterClassExW(&wc);

    RECT wa{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int waW = wa.right - wa.left;
    int waH = wa.bottom - wa.top;
    HDC sdc = GetDC(nullptr);
    float initScale = sdc ? (float)GetDeviceCaps(sdc, LOGPIXELSX) / 96.0f : 1.0f;
    if (sdc) ReleaseDC(nullptr, sdc);
    if (initScale < 1.0f) initScale = 1.0f;
    int targetW = (int)std::lround(1180.0f * initScale);
    int targetH = (int)std::lround(780.0f * initScale);
    int minInitW = (int)std::lround(1056.0f * initScale);
    int minInitH = (int)std::lround(660.0f * initScale);
    int w = std::min(targetW, std::max(std::min(minInitW, waW - 24), waW - 40));
    int h = std::min(targetH, std::max(std::min(minInitH, waH - 24), waH - 40));
    int x = wa.left + std::max(0, (waW - w) / 2);
    int y = wa.top + std::max(0, (waH - h) / 2);

    hwnd_ = CreateWindowExW(
        0, wc.lpszClassName, L"CS2Log", WS_OVERLAPPEDWINDOW,
        x, y, w, h, nullptr, nullptr, hInst, this);
    if (!hwnd_) return false;

    // Unified Win11 custom titlebar: extend 1px DWM shadow margin + native rounded corners
    MARGINS dwmMargins{ 0, 0, 0, 1 };
    DwmExtendFrameIntoClientArea(hwnd_, &dwmMargins);
    DWORD cornerPref = 2; // DWMWCP_ROUND on Win11 (harmlessly ignored on Win10)
    DwmSetWindowAttribute(hwnd_, 33, &cornerPref, sizeof(cornerPref));
    SetWindowPos(hwnd_, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);

    if (!gfx_.Init(hwnd_)) return false;
    ApplyTitleBarTheme();
    ReloadAllData();

    if (showWindow) {
        animEnabled_ = true;
        ShowWindow(hwnd_, SW_SHOW);
        UpdateWindow(hwnd_);
    } else {
        // Headless capture/test mode disables animations for deterministic frames
        animEnabled_ = false;
        RECT cr{};
        GetClientRect(hwnd_, &cr);
        winW_ = (cr.right - cr.left) / gfx_.DpiScale();
        winH_ = (cr.bottom - cr.top) / gfx_.DpiScale();
    }

    if (enableAsyncSync_) {
        SetTimer(hwnd_, TIMER_INIT_SYNC, 150, nullptr);
    }
    return true;
}

int AppWindow::RunMessageLoop() {
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN) {
            if (msg.wParam == VK_ESCAPE) {
                if (dropdown_) { dropdown_.reset(); Invalidate(); continue; }
                if (modal_ != ModalType::None) { CloseModal(); continue; }
            } else if (msg.wParam == VK_RETURN && modal_ == ModalType::MatchNote) {
                SubmitMatchNote(false);
                continue;
            }
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return (int)msg.wParam;
}

void AppWindow::ApplyTitleBarTheme() {
    if (!hwnd_) return;
    BOOL dark = isLight_ ? FALSE : TRUE;
    // Try Win10 2004+/Win11 attr 20, fallback Win10 1809 attr 19
    if (FAILED(DwmSetWindowAttribute(hwnd_, 20, &dark, sizeof(dark)))) {
        DwmSetWindowAttribute(hwnd_, 19, &dark, sizeof(dark));
    }
    COLORREF cap = isLight_ ? RGB(244, 246, 249) : RGB(12, 15, 20);
    DwmSetWindowAttribute(hwnd_, 35, &cap, sizeof(cap));
    COLORREF txt = isLight_ ? RGB(17, 24, 39) : RGB(236, 239, 244);
    DwmSetWindowAttribute(hwnd_, 36, &txt, sizeof(txt));
    if (hEditBgBrush_) { DeleteObject(hEditBgBrush_); hEditBgBrush_ = nullptr; }
}

void AppWindow::Invalidate() {
    if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void AppWindow::InvalidateDipRect(D2D1_RECT_F r) {
    if (!hwnd_ || r.right <= r.left || r.bottom <= r.top) return;
    float s = gfx_.DpiScale();
    RECT rc{
        std::max(0, (int)std::floor(r.left * s) - 3),
        std::max(0, (int)std::floor(r.top * s) - 3),
        (int)std::ceil(r.right * s) + 3,
        (int)std::ceil(r.bottom * s) + 3
    };
    InvalidateRect(hwnd_, &rc, FALSE);
}

void AppWindow::EnsureVsyncThread() {
    if (animThread_.joinable() || !hwnd_ || !animEnabled_) return;
    animWakeEvt_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!animWakeEvt_) return;
    animThreadStop_.store(false);
    HWND targetHwnd = hwnd_;
    animThread_ = std::thread([this, targetHwnd]() {
        while (!animThreadStop_.load()) {
            if (!animRunning_.load()) {
                WaitForSingleObject(animWakeEvt_, INFINITE);
                continue;
            }
            if (FAILED(DwmFlush())) {
                Sleep(8);
            }
            if (animThreadStop_.load() || !animRunning_.load()) continue;
            ULONGLONG nowMs = GetTickCount64();
            if (animTickPending_.load() && nowMs - animTickPostedMs_.load() > 45) {
                animTickPending_.store(false);
            }
            if (!animTickPending_.exchange(true)) {
                animTickPostedMs_.store(nowMs);
                PostMessageW(targetHwnd, WM_APP_ANIM_TICK, 0, 0);
            }
        }
    });
}

void AppWindow::ShutdownVsyncThread() {
    animRunning_.store(false);
    animThreadStop_.store(true);
    if (animWakeEvt_) SetEvent(animWakeEvt_);
    if (animThread_.joinable()) animThread_.join();
    if (animWakeEvt_) {
        CloseHandle(animWakeEvt_);
        animWakeEvt_ = nullptr;
    }
    animTimerActive_ = false;
    animTickPending_.store(false);
}

void AppWindow::StartAnimTimer() {
    if (!hwnd_ || !AnimationsEnabled()) return;
    if (animTimerActive_) return;
    QueryPerformanceCounter(&lastAnimQpc_);
    animTimerActive_ = true;
    EnsureVsyncThread();
    if (animThread_.joinable() && animWakeEvt_) {
        animRunning_.store(true);
        SetEvent(animWakeEvt_);
    } else {
        SetTimer(hwnd_, TIMER_ANIM, 15, nullptr);
    }
}

void AppWindow::StopAnimTimer() {
    animRunning_.store(false);
    if (hwnd_ && animTimerActive_ && !animThread_.joinable()) {
        KillTimer(hwnd_, TIMER_ANIM);
    }
    animTimerActive_ = false;
}

void AppWindow::ReleaseThemeRippleBuffers() {
    bool had = !themeOldBuf_.empty() || !themeNewBuf_.empty();
    std::vector<uint8_t>().swap(themeOldBuf_);
    std::vector<uint8_t>().swap(themeNewBuf_);
    themeSnapW_ = themeSnapH_ = themeSnapStride_ = 0;
    if (had) { _heapmin(); HeapCompact(GetProcessHeap(), 0); }
}

void AppWindow::ReleaseTabPushBuffers() {
    bool had = !tabOldBuf_.empty() || !tabNewBuf_.empty();
    std::vector<uint8_t>().swap(tabOldBuf_);
    std::vector<uint8_t>().swap(tabNewBuf_);
    tabSnapW_ = tabSnapH_ = tabSnapStride_ = 0;
    if (had) { _heapmin(); HeapCompact(GetProcessHeap(), 0); }
}

void AppWindow::ReleaseModalSnapshot() {
    bool had = !modalSnapBuf_.empty();
    std::vector<uint8_t>().swap(modalSnapBuf_);
    modalSnapW_ = modalSnapH_ = modalSnapStride_ = 0;
    if (had) { _heapmin(); HeapCompact(GetProcessHeap(), 0); }
}

void AppWindow::ReleaseFabBgBuffer() {
    fabBgValid_ = false;
    fabBgX_ = fabBgY_ = fabBgW_ = fabBgH_ = 0;
    if (!fabBgBuf_.empty()) {
        std::vector<uint8_t>().swap(fabBgBuf_);
    }
}

float AppWindow::MatchesStickyHeaderH() const {
    if (activeTab_ == "matches" && !allMatches_.empty() && scrollY_ > kMatchesStickyTriggerY) {
        return kMatchesStickyHdrH;
    }
    return 0.0f;
}

D2D1_RECT_F AppWindow::ComputeBackToTopCapRect(float W, float H) const {
    return D2D1::RectF(W - 56.0f, H - 56.0f, W - 14.0f, H - 4.0f);
}

void AppWindow::UpdateBackToTopVisibility() {
    // 60px hysteresis band (show > 260, hide <= 200) prevents edge flicker
    bool want = backToTopTarget_ ? (scrollY_ > 200.0f) : (scrollY_ > 260.0f);
    if (contentHeight_ <= (winH_ - kTopBarH) + 120.0f) want = false;
    if (want != backToTopTarget_) {
        backToTopTarget_ = want;
        if (!backToTopAnim_.initialized) backToTopAnim_.Snap(want ? 0.0f : 1.0f);
        backToTopAnim_.SetTarget(want ? 1.0f : 0.0f, AnimationsEnabled(), 0.004f);
        if (backToTopAnim_.active) StartAnimTimer();
    }
}

void AppWindow::CaptureModalSnapshot() {
    ReleaseModalSnapshot();
    if (!hwnd_ || modal_ == ModalType::None) return;
    RECT cr{};
    GetClientRect(hwnd_, &cr);
    int pw = std::max<int>(1, cr.right - cr.left);
    int ph = std::max<int>(1, cr.bottom - cr.top);
    winW_ = pw / gfx_.DpiScale();
    winH_ = ph / gfx_.DpiScale();
    modalTargetRect_ = ComputeModalTargetRect(modal_, winW_, winH_);
    if (!gfx_.BeginFrame(pw, ph, nullptr)) return;
    Palette pal = Palette::Get(isLight_);
    gfx_.FillRect(modalTargetRect_, pal.surface);
    RenderModalCardContent(gfx_, pal, modalTargetRect_, true);
    gfx_.CaptureRect(modalTargetRect_, modalSnapBuf_, modalSnapW_, modalSnapH_, modalSnapStride_);
}

void AppWindow::FinishModalClose() {
    modal_ = ModalType::None;
    modalClosing_ = false;
    modalAnim_.Snap(0.0f);
    ReleaseModalSnapshot();
    modalError_.clear();
    dropdown_.reset();
    DestroyModalEditControls();
}

void AppWindow::TriggerChartEnterAnim() {
    if (!AnimationsEnabled()) {
        chartEnterElapsed_ = -1.0f;
        trendChart_.SetEnterElapsed(-1.0f);
        return;
    }
    chartEnterElapsed_ = 0.0f;
    trendChart_.SetEnterElapsed(0.0f, 0.74f);
    StartAnimTimer();
}

void AppWindow::SetModalEditVisibility(bool visible) {
    int cmd = visible ? SW_SHOW : SW_HIDE;
    if (hEditPath_) ShowWindow(hEditPath_, cmd);
    if (hEditMsTitle_) ShowWindow(hEditMsTitle_, cmd);
    if (hEditMsTime_) ShowWindow(hEditMsTime_, (visible && !msUseNow_) ? SW_SHOW : SW_HIDE);
    if (hEditMsNote_) ShowWindow(hEditMsNote_, cmd);
}

void AppWindow::StartThemeRipple(bool light, bool persist, float originX, float originY) {
    if (isLight_ == light) return;
    if (!AnimationsEnabled() || !hwnd_ || !IsWindowVisible(hwnd_)) {
        SetTheme(light, persist);
        return;
    }
    // 1. Dismiss hover tooltip and cancel any in-flight ripple/tab push before capturing clean old frame
    bool hadTooltip = !hoverTip_.empty();
    hoverTip_.clear();
    scrollCacheValid_ = false;
    if (tabPushAnim_.active) {
        tabPushAnim_.Snap(1.0f);
        ReleaseTabPushBuffers();
    }
    themeRippleAnim_.Snap(0.0f);
    ReleaseThemeRippleBuffers();
    if (hadTooltip) {
        RenderFrame(nullptr);
    }
    int w1 = 0, h1 = 0, s1 = 0;
    if (!gfx_.CaptureFramebuffer(themeOldBuf_, w1, h1, s1)) {
        SetTheme(light, persist);
        return;
    }

    // 2. Flip theme & render new theme ONCE into offscreen buffer (~3ms)
    isLight_ = light;
    if (persist) core_.store.SetSetting("theme", light ? "light" : "dark");
    RenderFrame(nullptr);
    int w2 = 0, h2 = 0, s2 = 0;
    if (!gfx_.CaptureFramebuffer(themeNewBuf_, w2, h2, s2) || w1 != w2 || h1 != h2 || s1 != s2) {
        ReleaseThemeRippleBuffers();
        ApplyTitleBarTheme();
        Invalidate();
        return;
    }

    themeSnapW_ = w1; themeSnapH_ = h1; themeSnapStride_ = s1;
    themeRippleX_ = originX;
    themeRippleY_ = originY;
    float dx = std::max(originX, winW_ - originX);
    float dy = std::max(originY, winH_ - originY);
    themeRippleMaxR_ = std::sqrt(dx * dx + dy * dy) + 16.0f;
    // Balanced 440ms S-curve (View Transitions / Telegram sweet spot)
    themeRippleAnim_.Start(0.0f, 1.0f, 0.44f, EaseKind::SmoothInOut, true);
    StartAnimTimer();
    Invalidate();
}

void AppWindow::SnapAllAnimations() {
    StopAnimTimer();
    if (themeRippleAnim_.active) {
        themeRippleAnim_.Snap(1.0f);
        ReleaseThemeRippleBuffers();
        ApplyTitleBarTheme();
    }
    if (tabPushAnim_.active) {
        tabPushAnim_.Snap(1.0f);
        ReleaseTabPushBuffers();
    }
    btnFb_.SnapAll();
    scrollCacheValid_ = false;
    if (tabIndX_.initialized) { tabIndX_.Snap(tabIndX_.target); tabIndW_.Snap(tabIndW_.target); }
    for (auto& kv : segAnims_) {
        if (kv.second.x.initialized) { kv.second.x.Snap(kv.second.x.target); kv.second.w.Snap(kv.second.w.target); }
    }
    if (scrollAnim_.initialized) {
        scrollAnim_.Snap(scrollAnim_.target);
        scrollY_ = scrollAnim_.value;
    }
    bool wantTop = (scrollY_ > 260.0f) && (contentHeight_ > (winH_ - kTopBarH) + 120.0f);
    backToTopTarget_ = wantTop;
    backToTopAnim_.Snap(wantTop ? 1.0f : 0.0f);
    ReleaseFabBgBuffer();
    if (ddScrollAnim_.initialized && dropdown_) {
        ddScrollAnim_.Snap(ddScrollAnim_.target);
        dropdown_->scroll_y = ddScrollAnim_.value;
    }
    if (ddOpenAnim_.active) ddOpenAnim_.Snap(ddOpenAnim_.target);
    if (hoverAnim_.active) hoverAnim_.Snap(1.0f);
    if (toastAnim_.active) {
        toastAnim_.Snap(toastAnim_.to);
        if (toastExiting_) { toastMsg_.clear(); toastExiting_ = false; toastRect_ = {}; }
    }
    proAnim_.Snap(proExpanded_ ? 1.0f : 0.0f);
    proElapsed_ = -1.0f;
    chartEnterElapsed_ = -1.0f;
    trendChart_.SetEnterElapsed(-1.0f);
    if (modalClosing_) {
        FinishModalClose();
    } else if (modalAnim_.active) {
        modalAnim_.Snap(1.0f);
        ReleaseModalSnapshot();
        if (modal_ != ModalType::None) SetModalEditVisibility(true);
    }
}

float AppWindow::ButtonHoverProgress(const std::string& id) const {
    if (hoverId_ == id) return hoverAnim_.active ? hoverAnim_.value : 1.0f;
    if (prevHoverId_ == id && hoverAnim_.active) return 1.0f - hoverAnim_.value;
    return 0.0f;
}

void AppWindow::OnAnimTimer() {
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    float dt = (qpcFreq_.QuadPart > 0)
        ? (float)(now.QuadPart - lastAnimQpc_.QuadPart) / (float)qpcFreq_.QuadPart
        : 0.006f;
    lastAnimQpc_ = now;
    dt = std::clamp(dt, 0.001f, 0.050f);

    bool anyActive = false;
    bool needFull = false;
    std::vector<D2D1_RECT_F> dirty;
    dirty.reserve(8);

    // 0. Circular theme reveal (~0.2ms scanline composite at locked 180Hz)
    if (themeRippleAnim_.Step(dt)) {
        needFull = true;
        if (!themeRippleAnim_.active) {
            ReleaseThemeRippleBuffers();
            ApplyTitleBarTheme();
        }
    }
    if (themeRippleAnim_.active) anyActive = true;

    // 0b. Directional horizontal tab push ("推箱子" 180Hz scanline composite, ~0.18ms/frame)
    if (tabPushAnim_.Step(dt, 17.5f, 0.90f, 0.002f)) {
        needFull = true;
        if (!tabPushAnim_.active) {
            ReleaseTabPushBuffers();
            if (activeTab_ == "trends") {
                TriggerChartEnterAnim();
            }
        }
    }
    if (tabPushAnim_.active) anyActive = true;

    // 1. Top nav tab indicator glide (underdamped spatial spring: ~320ms, 1.5% soft cushion)
    bool tabMx = tabIndX_.Step(dt, 17.5f, 0.80f, 0.15f);
    bool tabMw = tabIndW_.Step(dt, 17.5f, 0.80f, 0.15f);
    if (tabMx || tabMw) dirty.push_back(tabBarDirtyRect_);
    if (tabIndX_.active || tabIndW_.active) anyActive = true;

    // 2. Segmented control active pill glide (underdamped spatial spring: ~310ms)
    for (auto& kv : segAnims_) {
        auto& sa = kv.second;
        bool sx = sa.x.Step(dt, 18.0f, 0.80f, 0.15f);
        bool sw = sa.w.Step(dt, 18.0f, 0.80f, 0.15f);
        if (sx || sw) dirty.push_back(sa.bounds);
        if (sa.x.active || sa.w.active) anyActive = true;
    }

    // 3. Locked-180Hz zero-jitter inertial wheel scroll (crisp omega=20 stops cleanly with zero slow 1px tail ticks!)
    if (scrollAnim_.Step(dt, 20.0f, 1.0f, 0.65f)) {
        if (std::fabs(scrollAnim_.value - scrollAnim_.target) < 0.65f && std::fabs(scrollAnim_.vel) < 45.0f) {
            scrollAnim_.Snap(scrollAnim_.target);
        }
        float s = gfx_.DpiScale();
        float snapped = std::round(scrollAnim_.value * s) / s;
        if (!scrollAnim_.active) snapped = std::round(scrollAnim_.target * s) / s;
        if (std::fabs(snapped - scrollY_) >= (0.5f / s)) {
            scrollY_ = snapped;
            UpdateBackToTopVisibility();
            needFull = true;
        }
    }
    if (scrollAnim_.active) anyActive = true;

    // 3b. Floating Back-to-Top button spring (dirty rect when stationary, 180Hz fast-path during scroll)
    if (backToTopAnim_.Step(dt, 17.5f, 0.86f, 0.004f)) {
        if (!needFull) {
            D2D1_RECT_F dr = (backToTopDirtyRect_.right > backToTopDirtyRect_.left)
                ? backToTopDirtyRect_
                : ComputeBackToTopCapRect(winW_, winH_);
            dirty.push_back(dr);
        }
        if (!backToTopAnim_.active && backToTopAnim_.value <= 0.005f) {
            ReleaseFabBgBuffer();
        }
    }
    if (backToTopAnim_.active) anyActive = true;

    if (dropdown_ && ddScrollAnim_.Step(dt, 16.0f, 1.0f, 0.25f)) {
        dropdown_->scroll_y = ddScrollAnim_.value;
        dirty.push_back(dropdownPopupRect_);
    }
    if (dropdown_ && ddScrollAnim_.active) anyActive = true;

    // 4. Dropdown menu spring unfold + chevron flip (~300ms)
    if (ddOpenAnim_.Step(dt, 18.5f, 0.80f, 0.004f)) {
        if (dropdown_) {
            dirty.push_back(dropdown_->anchor);
            dirty.push_back(dropdownPopupRect_);
        }
    }
    if (ddOpenAnim_.active) anyActive = true;

    // 5. Button hover tint transition (dirty rect: old + new button only)
    if (hoverAnim_.Step(dt)) {
        dirty.push_back(prevHoverRect_);
        dirty.push_back(hoverRect_);
    }
    if (hoverAnim_.active) anyActive = true;

    // 6. Toast slide-up / fade-out
    if (toastAnim_.Step(dt)) {
        D2D1_RECT_F tr = toastRect_;
        tr.top -= 14.0f;
        tr.bottom += 14.0f;
        dirty.push_back(tr);
        if (!toastAnim_.active && toastExiting_) {
            toastMsg_.clear();
            toastExiting_ = false;
            toastRect_ = {};
        }
    }
    if (toastAnim_.active) anyActive = true;

    // 7. Pro details organic spring unfold (~430ms) / crisp tuck (~280ms)
    if (proAnim_.Step(dt, proExpanded_ ? 12.5f : 16.5f, proExpanded_ ? 0.86f : 0.96f, 0.003f)) {
        needFull = true;
    }
    if (proElapsed_ >= 0.0f) {
        proElapsed_ += dt;
        needFull = true;
        if (proElapsed_ >= 0.62f) proElapsed_ = -1.0f;
    }
    if (proAnim_.active || proElapsed_ >= 0.0f) anyActive = true;

    // 8. Trend chart staggered X-axis spring bar wave (~740ms; waits cleanly for tab push to land first)
    if (chartEnterElapsed_ >= 0.0f && !tabPushAnim_.active) {
        chartEnterElapsed_ += dt;
        if (chartEnterElapsed_ >= 0.74f) {
            chartEnterElapsed_ = -1.0f;
        }
        trendChart_.SetEnterElapsed(chartEnterElapsed_, 0.74f);
        if (activeTab_ == "trends" && trendChart_.LastBounds().right > trendChart_.LastBounds().left) {
            dirty.push_back(trendChart_.LastBounds());
        } else {
            needFull = true;
        }
        if (chartEnterElapsed_ >= 0.0f) anyActive = true;
    }

    // 9. Unified bidirectional Spring1D for button-origin bubble open & close (identical speed across 目录 & 关于)
    if (modalAnim_.active) {
        float omega = modalClosing_ ? 20.0f : 18.5f;
        float zeta  = modalClosing_ ? 0.94f : 0.90f;
        if (modalAnim_.Step(dt, omega, zeta, 0.0025f)) {
            needFull = true;
            if (!modalAnim_.active) {
                if (modalClosing_) {
                    FinishModalClose();
                } else if (modal_ != ModalType::None) {
                    ReleaseModalSnapshot();
                    SetModalEditVisibility(true);
                    if (modal_ == ModalType::MatchNote && hEditMsNote_) {
                        SetFocus(hEditMsNote_);
                        SendMessageW(hEditMsNote_, EM_SETSEL, 0, -1);
                    }
                }
            }
        }
    }
    if (modalAnim_.active) anyActive = true;

    // 10. Refresh & Update-check 180Hz rotating arc spinners (dirty rect: button only)
    if (refreshSpinActive_) {
        refreshSpinAngle_ += dt * 7.8f;
        if (refreshSpinAngle_ > 628.0f) refreshSpinAngle_ -= 628.0f;
        dirty.push_back(refreshBtnRect_);
        if (!isSyncing_.load() && GetTickCount64() >= refreshMinSpinUntilMs_) {
            refreshSpinActive_ = false;
            TriggerButtonConfirm("btn_refresh", "已同步", refreshBtnRect_);
        } else {
            anyActive = true;
        }
    }
    if (updateSpinActive_) {
        updateSpinAngle_ += dt * 6.2f; // Calm, dignified 180Hz sweep (~1s/rev)
        if (updateSpinAngle_ > 628.0f) updateSpinAngle_ -= 628.0f;
        bool doneNet = !isCheckingUpdate_.load();
        if (doneNet && GetTickCount64() >= updateMinSpinUntilMs_) {
            updateSpinActive_ = false;
            if (modal_ == ModalType::AboutUpdate) {
                updateRevealAnim_.Start(0.0f, 1.0f, 0.28f, EaseKind::OutExpo, AnimationsEnabled());
                std::optional<UpdateCheckResult> resCopy;
                {
                    std::lock_guard<std::mutex> lk(updateMtx_);
                    resCopy = updateResult_;
                }
                if (resCopy && resCopy->ok && !resCopy->has_update) {
                    TriggerButtonConfirm("ab_check", "已是最新", updateCheckBtnRect_);
                }
                if (resCopy && resCopy->ok && resCopy->has_update) {
                    needFull = true; // Promote download button styling in the same modal
                } else {
                    dirty.push_back(updateCardRect_);
                }
                if (updateRevealAnim_.active) anyActive = true;
            } else {
                updateRevealAnim_.Snap(1.0f);
            }
        } else if (modal_ == ModalType::AboutUpdate) {
            dirty.push_back(updateCardRect_);
            anyActive = true;
        }
    }
    if (updateRevealAnim_.Step(dt)) {
        if (modal_ == ModalType::AboutUpdate) {
            dirty.push_back(updateCardRect_);
            anyActive = true;
        } else {
            updateRevealAnim_.Snap(1.0f);
        }
    }

    // 11. Universal button press-rebound spring, inline ✓ confirmation & checkbox strokes
    if (btnFb_.Step(dt, dirty)) {
        anyActive = true;
    }

    if (!anyActive) {
        StopAnimTimer();
    }
    // Paint synchronously right after DwmFlush() so frames hit every 180Hz VSync cleanly without queue jitter!
    if (needFull) {
        Invalidate();
        if (hwnd_) UpdateWindow(hwnd_);
    } else if (!dirty.empty()) {
        for (const auto& r : dirty) InvalidateDipRect(r);
        if (hwnd_) UpdateWindow(hwnd_);
    }
}

static int TabOrderIndex(const std::string& t) {
    if (t == "report") return 0;
    if (t == "trends") return 1;
    return 2;
}

void AppWindow::SwitchTab(const std::string& tab) {
    bool changed = (activeTab_ != tab);
    int oldIdx = TabOrderIndex(activeTab_);
    int newIdx = TabOrderIndex(tab);
    bool doPush = changed && AnimationsEnabled() && hwnd_ && IsWindowVisible(hwnd_) &&
                  !themeRippleAnim_.active && modal_ == ModalType::None;

    std::vector<uint8_t> prevBuf;
    int pw1 = 0, ph1 = 0, ps1 = 0;
    if (doPush) {
        hoverTip_.clear();
        D2D1_RECT_F viewRc = D2D1::RectF(0.0f, kTopBarH, winW_, winH_);
        if (!gfx_.CaptureRect(viewRc, prevBuf, pw1, ph1, ps1)) {
            doPush = false;
        }
    }

    tabPushAnim_.Snap(1.0f);
    ReleaseTabPushBuffers();
    scrollCacheValid_ = false;
    ReleaseFabBgBuffer();
    activeTab_ = tab;
    scrollY_ = 0.0f;
    scrollAnim_.Snap(0.0f);
    backToTopTarget_ = false;
    backToTopAnim_.Snap(0.0f);
    dropdown_.reset();
    ddOpenAnim_.Snap(0.0f);
    if (tab == "trends") {
        if (!trendsLoaded_) LoadTrendsData();
        if (changed) {
            if (doPush) {
                // Hold chart bars neatly at X-axis during slide; launch wave the instant push settles!
                chartEnterElapsed_ = 0.0f;
                trendChart_.SetEnterElapsed(0.0f, 0.74f);
            } else {
                TriggerChartEnterAnim();
            }
        }
    } else if (trendsLoaded_) {
        trendMatches_.clear(); trendMatches_.shrink_to_fit();
        serverStats_.clear(); serverStats_.shrink_to_fit();
        milestones_.clear(); milestones_.shrink_to_fit();
        trendChart_.SetData({}, {});
        trendsLoaded_ = false;
        gfx_.ClearLayoutCache();
    }
    if (tab == "matches") {
        if (!matchesLoaded_) LoadMatchesData();
    } else if (matchesLoaded_) {
        allMatches_.clear();
        allMatches_.shrink_to_fit();
        matchOrder_.clear();
        matchOrder_.shrink_to_fit();
        matchRowCache_.clear();
        matchRowCache_.shrink_to_fit();
        matchesLoaded_ = false;
        // Release stale 250-row DirectWrite layouts when leaving the heavy Matches table
        gfx_.ClearLayoutCache();
    }

    if (doPush) {
        RenderFrame(nullptr);
        D2D1_RECT_F viewRc = D2D1::RectF(0.0f, kTopBarH, winW_, winH_);
        int pw2 = 0, ph2 = 0, ps2 = 0;
        if (gfx_.CaptureRect(viewRc, tabNewBuf_, pw2, ph2, ps2) && pw1 == pw2 && ph1 == ph2 && ps1 == ps2) {
            tabOldBuf_ = std::move(prevBuf);
            tabSnapW_ = pw2; tabSnapH_ = ph2; tabSnapStride_ = ps2;
            tabPushDir_ = (newIdx > oldIdx) ? 1 : -1;
            tabPushAnim_.StartFrom(0.0f, 1.0f, true);
        } else {
            ReleaseTabPushBuffers();
            if (tab == "trends") TriggerChartEnterAnim();
        }
    }
    if (changed && AnimationsEnabled()) {
        StartAnimTimer();
    }
    Invalidate();
}

void AppWindow::SetTheme(bool light, bool persist) {
    isLight_ = light;
    ApplyTitleBarTheme();
    if (persist) core_.store.SetSetting("theme", light ? "light" : "dark");
    Invalidate();
}

void AppWindow::SetProExpanded(bool expanded) {
    if (proExpanded_ == expanded && !proAnim_.active) return;
    proExpanded_ = expanded;
    if (!proAnim_.initialized) proAnim_.Snap(expanded ? 0.0f : 1.0f);
    proAnim_.SetTarget(expanded ? 1.0f : 0.0f, AnimationsEnabled(), 0.003f);
    proElapsed_ = (expanded && AnimationsEnabled()) ? 0.0f : -1.0f;
    if (proAnim_.active || proElapsed_ >= 0.0f) StartAnimTimer();
    Invalidate();
}

void AppWindow::SetTrendChartBar(bool isBar, bool persist) {
    trendChart_.SetBarMode(isBar);
    if (persist) core_.store.SetSetting("trend_chart_mode", isBar ? "bar" : "line");
    if (activeTab_ == "trends") TriggerChartEnterAnim();
    Invalidate();
}

void AppWindow::ScrollTo(float y) {
    float maxScroll = std::max(0.0f, contentHeight_ - (winH_ - kTopBarH));
    scrollY_ = std::clamp(y, 0.0f, maxScroll);
    scrollAnim_.Snap(scrollY_);
    bool wantTop = (scrollY_ > 260.0f) && (contentHeight_ > (winH_ - kTopBarH) + 120.0f);
    backToTopTarget_ = wantTop;
    backToTopAnim_.Snap(wantTop ? 1.0f : 0.0f);
    scrollCacheValid_ = false;
    ReleaseFabBgBuffer();
    Invalidate();
}

void AppWindow::ScrollToSmooth(float targetY) {
    float viewH = std::max(1.0f, winH_ - kTopBarH);
    float maxScroll = std::max(0.0f, contentHeight_ - viewH);
    float next = std::clamp(targetY, 0.0f, maxScroll);
    if (!hoverId_.empty() || !prevHoverId_.empty() || !hoverTip_.empty()) {
        hoverId_.clear(); prevHoverId_.clear(); hoverTip_.clear();
        hoverAnim_.Snap(1.0f);
        scrollCacheValid_ = false;
        ReleaseFabBgBuffer();
    }
    if (!scrollAnim_.initialized) scrollAnim_.Snap(scrollY_);
    scrollAnim_.SetTarget(next, AnimationsEnabled());
    if (scrollAnim_.active) {
        StartAnimTimer();
    } else if (std::fabs(next - scrollY_) > 0.5f) {
        float s = gfx_.DpiScale();
        scrollY_ = std::round(next * s) / s;
        UpdateBackToTopVisibility();
        Invalidate();
    }
}

bool AppWindow::CaptureToPng(const std::string& outPath) {
    SnapAllAnimations();
    if (!hwnd_) return false;
    RECT cr{};
    GetClientRect(hwnd_, &cr);
    int pw = std::max<int>(1, cr.right - cr.left);
    int ph = std::max<int>(1, cr.bottom - cr.top);
    winW_ = pw / gfx_.DpiScale();
    winH_ = ph / gfx_.DpiScale();
    RenderFrame(nullptr);
    return gfx_.SaveLastBufferToPng(outPath);
}

bool AppWindow::AuditLayoutInvariants(std::string& reportOut) {
    if (!hwnd_) return false;
    int fails = 0;
    std::string log;

    auto findHit = [&](const std::string& id) -> const HitZone* {
        for (const auto& h : hits_) if (h.id == id) return &h;
        return nullptr;
    };
    auto checkRects = [&](const std::string& scene, bool overlayOnly) {
        int outOfBounds = 0, overlaps = 0;
        std::vector<const HitZone*> active;
        for (const auto& h : hits_) {
            if (overlayOnly && !h.is_overlay) continue;
            if (!overlayOnly && h.is_overlay) continue;
            if (h.rect.right <= h.rect.left || h.rect.bottom <= h.rect.top) continue;
            if (h.rect.left < -0.5f || h.rect.right > winW_ + 0.5f) {
                outOfBounds++;
                log += "  [OOB] " + scene + " id=" + h.id + " x=[" + std::to_string((int)h.rect.left) + "," + std::to_string((int)h.rect.right) + "] winW=" + std::to_string((int)winW_) + "\n";
            }
            if (overlayOnly && (h.rect.top < -0.5f || h.rect.bottom > winH_ + 0.5f)) {
                outOfBounds++;
                log += "  [OOB-Y] " + scene + " id=" + h.id + " y=[" + std::to_string((int)h.rect.top) + "," + std::to_string((int)h.rect.bottom) + "] winH=" + std::to_string((int)winH_) + "\n";
            }
            active.push_back(&h);
        }
        auto isNestedRowNote = [](const std::string& a, const std::string& b) {
            if (a == "btn_scroll_top" || b == "btn_scroll_top") return true;
            return (a.rfind("rec_row_", 0) == 0 && b.rfind("rec_note_", 0) == 0) ||
                   (b.rfind("rec_row_", 0) == 0 && a.rfind("rec_note_", 0) == 0) ||
                   (a.rfind("mrow_", 0) == 0 && b.rfind("mnote_", 0) == 0) ||
                   (b.rfind("mrow_", 0) == 0 && a.rfind("mnote_", 0) == 0);
        };
        for (size_t i = 0; i < active.size(); i++) {
            for (size_t j = i + 1; j < active.size(); j++) {
                if (isNestedRowNote(active[i]->id, active[j]->id)) continue;
                const auto& a = active[i]->rect;
                const auto& b = active[j]->rect;
                float ox = std::min(a.right, b.right) - std::max(a.left, b.left);
                float oy = std::min(a.bottom, b.bottom) - std::max(a.top, b.top);
                if (ox > 1.0f && oy > 1.0f) {
                    overlaps++;
                    log += "  [OVERLAP] " + scene + " " + active[i]->id + " vs " + active[j]->id + "\n";
                }
            }
        }
        if (outOfBounds > 0 || overlaps > 0) fails += outOfBounds + overlaps;
    };

    auto checkRightEdgeAligned = [&](const std::string& scene, const std::string& idA, const std::string& idB) {
        const HitZone* a = findHit(idA);
        const HitZone* b = findHit(idB);
        if (!a || !b) return;
        if (std::fabs(a->rect.right - b->rect.right) > 1.0f) {
            fails++;
            log += "  [ALIGN-R] " + scene + " " + idA + "(" + std::to_string((int)a->rect.right) + ") != " + idB + "(" + std::to_string((int)b->rect.right) + ")\n";
        }
    };
    auto checkSameRow = [&](const std::string& scene, const std::string& idA, const std::string& idB) {
        const HitZone* a = findHit(idA);
        const HitZone* b = findHit(idB);
        if (!a || !b) return;
        float ca = (a->rect.top + a->rect.bottom) * 0.5f;
        float cb = (b->rect.top + b->rect.bottom) * 0.5f;
        if (std::fabs(ca - cb) > 1.0f) {
            fails++;
            log += "  [ALIGN-Y] " + scene + " " + idA + "(cy=" + std::to_string((int)ca) + ") != " + idB + "(cy=" + std::to_string((int)cb) + ")\n";
        }
    };

    auto renderOne = [&]() {
        HDC dc = GetDC(hwnd_);
        if (dc) {
            RenderFrame(dc, nullptr);
            ReleaseDC(hwnd_, dc);
        }
    };

    float s = gfx_.DpiScale();
    struct SizeCase { const char* name; int cw; int ch; };
    SizeCase sizes[2] = { { "Default_1180x780", 1180, 780 }, { "Min_1040x652", 1040, 652 } };

    for (const auto& sc : sizes) {
        // Custom WM_NCCALCSIZE titlebar: window rect == client rect when unmaximized
        SetWindowPos(hwnd_, nullptr, 0, 0, (int)std::lround(sc.cw * s), (int)std::lround(sc.ch * s), SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);

        // 1. Report + Pro Expanded
        CloseModal(); SetProExpanded(true); SwitchTab("report"); ScrollTo(0); renderOne();
        checkRects(std::string(sc.name) + ":report_pro", false);
        checkSameRow(std::string(sc.name) + ":topbar", "btn_refresh", "btn_about");
        checkSameRow(std::string(sc.name) + ":topbar", "btn_theme", "btn_dir");

        // 2. Trends
        SetProExpanded(false); SwitchTab("trends"); ScrollTo(0); renderOne();
        checkRects(std::string(sc.name) + ":trends", false);
        checkSameRow(std::string(sc.name) + ":trends_bar", "dd_tr_map", "dd_tr_dur");
        checkSameRow(std::string(sc.name) + ":trends_bar", "dd_tr_days", "btn_add_ms");

        // 3. Matches (top + scrolled sticky header + floating back-to-top)
        SwitchTab("matches"); ScrollTo(0); renderOne();
        checkRects(std::string(sc.name) + ":matches", false);
        checkSameRow(std::string(sc.name) + ":matches_bar", "dd_m_map", "dd_m_dur");
        checkSameRow(std::string(sc.name) + ":matches_bar", "dd_m_dur", "dd_m_note");
        if (contentHeight_ > (winH_ - kTopBarH) + 280.0f) {
            ScrollTo(360.0f); renderOne();
            checkRects(std::string(sc.name) + ":matches_sticky", false);
            ScrollTo(0);
        }

        // 4. All 4 Modals (right-edge alignment + bounds + no overlap)
        OpenDirModal(); renderOne();
        checkRects(std::string(sc.name) + ":modal_dir", true);
        checkRightEdgeAligned(std::string(sc.name) + ":modal_dir", "m_close", "m_apply");
        checkRightEdgeAligned(std::string(sc.name) + ":modal_dir", "m_browse", "m_apply");

        OpenMilestoneModal(nullptr); renderOne();
        checkRects(std::string(sc.name) + ":modal_ms", true);
        checkRightEdgeAligned(std::string(sc.name) + ":modal_ms", "ms_close", "ms_save");

        if (currentMatch_) {
            OpenMatchNoteModal(*currentMatch_); renderOne();
            checkRects(std::string(sc.name) + ":modal_note", true);
            checkRightEdgeAligned(std::string(sc.name) + ":modal_note", "mn_close", "mn_save");
        }

        OpenAboutModal(); renderOne();
        checkRects(std::string(sc.name) + ":modal_about", true);
        checkRightEdgeAligned(std::string(sc.name) + ":modal_about", "ab_close_x", "ab_locate");
        CloseModal();
    }

    reportOut = "LAYOUT_AUDIT: " + std::string(fails == 0 ? "PASS" : "FAIL") + " (violations=" + std::to_string(fails) + ")\n" + log;
    return fails == 0;
}

void AppWindow::RunStressStep(int iter) {
    const char* tabs[3] = { "report", "trends", "matches" };
    SwitchTab(tabs[iter % 3]);
    if (iter % 2 == 0) SetTrendChartBar((iter / 2) % 2 == 0, false);
    if (iter % 4 == 0) SetProExpanded((iter / 4) % 2 == 0);
    RenderFrame(nullptr);
}

void AppWindow::ShowToast(const std::string& msg) {
    D2D1_RECT_F oldRect = toastRect_;
    oldRect.top -= 12.0f; oldRect.bottom += 12.0f;
    toastMsg_ = msg;
    toastExiting_ = false;
    float tw = gfx_.MeasureTextWidth(toastMsg_, 13.0f, 400) + 32.0f;
    toastRect_ = D2D1::RectF((winW_ - tw) * 0.5f, winH_ - 56.0f, (winW_ + tw) * 0.5f, winH_ - 20.0f);
    toastAnim_.Start(0.0f, 1.0f, 0.24f, EaseKind::OutExpo, AnimationsEnabled());
    if (toastAnim_.active) StartAnimTimer();
    if (hwnd_) SetTimer(hwnd_, TIMER_TOAST, 2400, nullptr);
    InvalidateDipRect(oldRect);
    D2D1_RECT_F dirty = toastRect_;
    dirty.top -= 12.0f; dirty.bottom += 12.0f;
    InvalidateDipRect(dirty);
}

void AppWindow::TriggerButtonConfirm(const std::string& id, const std::string& label, D2D1_RECT_F r) {
    if (!AnimationsEnabled()) return;
    btnFb_.TriggerConfirm(id, label, r, true);
    StartAnimTimer();
    // 220ms stroke draw + ~600ms clear visual confirmation hold + 160ms fade back (~980ms total)
    if (hwnd_) SetTimer(hwnd_, TIMER_BTN_CONFIRM, 820, nullptr);
    InvalidateDipRect(r);
}

void AppWindow::CopyToClipboard(const std::string& utf8) {
    std::wstring w = Utf8ToWide(utf8);
    if (!OpenClipboard(hwnd_)) return;
    EmptyClipboard();
    size_t bytes = (w.size() + 1) * sizeof(wchar_t);
    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (hg) {
        void* dst = GlobalLock(hg);
        if (dst) {
            std::memcpy(dst, w.c_str(), bytes);
            GlobalUnlock(hg);
            SetClipboardData(CF_UNICODETEXT, hg);
        }
    }
    CloseClipboard();
}

bool AppWindow::RunOutOfProcessPicker(const std::wstring& pickerArgs, std::string& pathOut) {
    pathOut.clear();
    wchar_t exePath[MAX_PATH] = {};
    if (GetModuleFileNameW(nullptr, exePath, MAX_PATH) == 0) return false;

    SECURITY_ATTRIBUTES sa{ sizeof(sa), nullptr, TRUE };
    HANDLE hRead = nullptr, hWrite = nullptr;
    if (!CreatePipe(&hRead, &hWrite, &sa, 0)) return false;
    SetHandleInformation(hRead, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = hWrite;
    si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);

    std::wstring cmd = std::wstring(L"\"") + exePath + L"\" " + pickerArgs;
    std::vector<wchar_t> cmdBuf(cmd.begin(), cmd.end());
    cmdBuf.push_back(L'\0');

    PROCESS_INFORMATION pi{};
    BOOL launched = CreateProcessW(exePath, cmdBuf.data(), nullptr, nullptr, TRUE,
                                   CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    CloseHandle(hWrite);
    if (!launched) {
        CloseHandle(hRead);
        return false;
    }

    // Modal wait while pumping messages so main window stays responsive and never freezes
    inNativeDialog_ = true;
    EnableWindow(hwnd_, FALSE);
    while (true) {
        DWORD wr = MsgWaitForMultipleObjects(1, &pi.hProcess, FALSE, INFINITE, QS_ALLINPUT);
        if (wr == WAIT_OBJECT_0) break;
        if (wr == WAIT_OBJECT_0 + 1) {
            MSG msg{};
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                if (msg.message == WM_QUIT) {
                    PostQuitMessage((int)msg.wParam);
                    break;
                }
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        } else {
            break;
        }
    }
    EnableWindow(hwnd_, TRUE);
    SetForegroundWindow(hwnd_);
    inNativeDialog_ = false;
    lastAutoSyncTick_ = GetTickCount64();

    char buf[4096];
    DWORD rd = 0;
    while (ReadFile(hRead, buf, sizeof(buf), &rd, nullptr) && rd > 0) {
        pathOut.append(buf, rd);
    }
    while (!pathOut.empty() && (pathOut.back() == '\r' || pathOut.back() == '\n')) pathOut.pop_back();

    DWORD exitCode = 1;
    GetExitCodeProcess(pi.hProcess, &exitCode);
    CloseHandle(hRead);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return exitCode == 0 && !pathOut.empty();
}

void AppWindow::SaveShareCardDialog() {
    if (!currentMatch_) return;
    std::string defName = MatchPresentation::BuildShareCardFileName(*currentMatch_);
    wchar_t ownerBuf[32];
    std::swprintf(ownerBuf, 32, L"%llx", (unsigned long long)(uintptr_t)hwnd_);
    std::wstring args = std::wstring(L"--pick-save-png ") + ownerBuf + L" \"" + Utf8ToWide(defName) + L"\"";

    std::string path;
    if (RunOutOfProcessPicker(args, path)) {
        bool ok = ExportMatchShareCardPng(*currentMatch_, path, isLight_, &core_.hardware);
        SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
        if (ok) {
            ShowToast("已保存战报图");
            for (const auto& h : hits_) {
                if (h.id == "btn_save_card") {
                    TriggerButtonConfirm("btn_save_card", "已保存", h.rect);
                    break;
                }
            }
        }
        else ShowToast("保存战报图失败");
    }
}

void AppWindow::BrowseDirDialog() {
    wchar_t ownerBuf[32];
    std::swprintf(ownerBuf, 32, L"%llx", (unsigned long long)(uintptr_t)hwnd_);
    std::wstring args = std::wstring(L"--pick-folder ") + ownerBuf;

    std::string path;
    if (RunOutOfProcessPicker(args, path)) {
        SetEditTextUtf8(hEditPath_, path);
    }
}

void AppWindow::StartBackgroundSync(bool force, bool showToastOnDone) {
    if (isSyncing_.exchange(true)) return;
    pendingToastAfterSync_ = showToastOnDone;
    lastAutoSyncTick_ = GetTickCount64();
    if (showToastOnDone && AnimationsEnabled()) {
        refreshSpinActive_ = true;
        refreshSpinAngle_ = 0.0f;
        refreshMinSpinUntilMs_ = GetTickCount64() + 560;
        StartAnimTimer();
    }
    InvalidateDipRect(refreshBtnRect_);
    auto alive = aliveFlag_;
    HWND targetHwnd = hwnd_;
    std::thread([this, force, alive, targetHwnd]() {
        SyncSummary s = core_.Sync(force);
        LogDiagnostics diag = core_.GetLogDiagnostics();
        if (alive->load()) {
            {
                std::lock_guard<std::mutex> lk(diagMtx_);
                cachedDiag_ = std::move(diag);
                hasCachedDiag_ = true;
            }
            asyncSyncResult_ = s;
            isSyncing_.store(false);
            if (targetHwnd) PostMessageW(targetHwnd, WM_APP_SYNC_DONE, 0, 0);
        }
    }).detach();
}

void AppWindow::ReloadAllData(bool preserveSelection) {
    scrollCacheValid_ = false;
    std::optional<int> keepId;
    if (preserveSelection && currentMatch_ && latestMatchId_ && currentMatch_->id != *latestMatchId_) {
        // User is deliberately viewing a historical match — do not yank them back to latest
        keepId = currentMatch_->id;
    }

    auto meta = core_.store.GetMeta();
    accountOpts_.clear();
    if (meta.steam_ids.size() > 1) {
        accountOpts_.push_back({ "", "全部账号" });
        for (const auto& id : meta.steam_ids) {
            std::string tail = id.size() > 4 ? id.substr(id.size() - 4) : id;
            accountOpts_.push_back({ id, "账号 ..." + tail });
        }
    } else if (meta.steam_ids.size() == 1) {
        steamId_ = meta.steam_ids[0];
    } else {
        steamId_.clear();
    }

    if (!trModeDefaultApplied_ && meta.total_matches > 0) {
        trMode_ = "online";
        bool hasCompLong = core_.store.ListMatches(steamId_, "", "online", true, std::nullopt, false, 3, 0, "ge15m").size() >= 3;
        trDuration_ = hasCompLong ? "ge15m" : "ge1m";
        trModeDefaultApplied_ = true;
    }

    SyncTrendFilters("none");
    SyncMatchFilters("none");
    LoadReportData(keepId);
    if (activeTab_ == "trends") LoadTrendsData();
    else {
        trendMatches_.clear(); trendMatches_.shrink_to_fit();
        serverStats_.clear(); serverStats_.shrink_to_fit();
        milestones_.clear(); milestones_.shrink_to_fit();
        trendChart_.SetData({}, {});
        trendsLoaded_ = false;
    }
    if (activeTab_ == "matches") LoadMatchesData();
    else {
        allMatches_.clear(); allMatches_.shrink_to_fit();
        matchOrder_.clear(); matchOrder_.shrink_to_fit();
        matchRowCache_.clear(); matchRowCache_.shrink_to_fit();
        matchesLoaded_ = false;
    }
}

void AppWindow::LoadReportData(const std::optional<int>& matchId) {
    scrollCacheValid_ = false;
    recentMatches_ = core_.store.ListMatches(steamId_, "", "", true, std::nullopt, false, 6, 0);
    if (recentMatches_.empty()) {
        recentMatches_ = core_.store.ListMatches(steamId_, "", "", false, std::nullopt, false, 6, 0);
    }
    latestMatchId_ = recentMatches_.empty() ? std::nullopt : std::optional<int>(recentMatches_[0].id);
    std::optional<int> target = matchId ? matchId : latestMatchId_;
    currentMatch_ = target ? core_.store.GetMatchDetail(*target) : std::nullopt;
}

static int FacetCountOf(const std::vector<FacetCount>& list, const std::string& val) {
    for (const auto& f : list) if (f.value == val) return f.count;
    return 0;
}

void AppWindow::SyncTrendFilters(const std::string& changedField) {
    auto parseDays = [](const std::string& s) -> std::optional<int> {
        if (s.empty()) return std::nullopt;
        int d = std::atoi(s.c_str());
        return d > 0 ? std::optional<int>(d) : std::nullopt;
    };
    auto pickMode = [](const std::vector<FacetCount>& m) -> std::string {
        return FacetCountOf(m, "online") > 0 ? "online" : "";
    };
    auto pickDur = [](const std::vector<FacetCount>& d) -> std::string {
        if (FacetCountOf(d, "ge1m") > 0) return "ge1m";
        return "all";
    };
    auto pickDays = [](const std::vector<FacetCount>& d) -> std::string {
        if (FacetCountOf(d, "30") > 0) return "30";
        if (FacetCountOf(d, "90") > 0) return "90";
        return "";
    };

    auto f = core_.store.GetFilterFacets(steamId_, trMap_, trMode_, true, parseDays(trDays_), false, trDuration_);
    if (f.total_count == 0) {
        if (changedField == "map") {
            if (!trMode_.empty() && FacetCountOf(f.modes, trMode_) == 0) {
                trMode_ = pickMode(f.modes);
                f = core_.store.GetFilterFacets(steamId_, trMap_, trMode_, true, parseDays(trDays_), false, trDuration_);
            }
            if (f.total_count == 0 && trDuration_ != "all" && FacetCountOf(f.durations, trDuration_) == 0) {
                trDuration_ = pickDur(f.durations);
                f = core_.store.GetFilterFacets(steamId_, trMap_, trMode_, true, parseDays(trDays_), false, trDuration_);
            }
            if (f.total_count == 0 && !trDays_.empty()) {
                trDays_ = pickDays(f.days);
                f = core_.store.GetFilterFacets(steamId_, trMap_, trMode_, true, parseDays(trDays_), false, trDuration_);
            }
            if (f.total_count == 0 && !trMode_.empty()) {
                trMode_.clear();
                f = core_.store.GetFilterFacets(steamId_, trMap_, trMode_, true, parseDays(trDays_), false, trDuration_);
            }
        } else if (changedField == "mode" || changedField == "duration") {
            if (!trMap_.empty() && FacetCountOf(f.maps, trMap_) == 0) {
                trMap_.clear();
                f = core_.store.GetFilterFacets(steamId_, trMap_, trMode_, true, parseDays(trDays_), false, trDuration_);
            }
            if (changedField == "mode" && f.total_count == 0 && trDuration_ != "all") {
                trDuration_ = pickDur(f.durations);
                f = core_.store.GetFilterFacets(steamId_, trMap_, trMode_, true, parseDays(trDays_), false, trDuration_);
            }
            if (changedField == "duration" && f.total_count == 0 && !trMode_.empty()) {
                trMode_ = pickMode(f.modes);
                f = core_.store.GetFilterFacets(steamId_, trMap_, trMode_, true, parseDays(trDays_), false, trDuration_);
            }
            if (f.total_count == 0 && !trDays_.empty()) {
                trDays_ = pickDays(f.days);
                f = core_.store.GetFilterFacets(steamId_, trMap_, trMode_, true, parseDays(trDays_), false, trDuration_);
            }
        } else {
            if (!trMap_.empty() && FacetCountOf(f.maps, trMap_) == 0) {
                trMap_.clear();
                f = core_.store.GetFilterFacets(steamId_, trMap_, trMode_, true, parseDays(trDays_), false, trDuration_);
            }
            if (f.total_count == 0 && !trMode_.empty()) {
                trMode_ = pickMode(f.modes);
                f = core_.store.GetFilterFacets(steamId_, trMap_, trMode_, true, parseDays(trDays_), false, trDuration_);
            }
            if (f.total_count == 0 && trDuration_ != "all") {
                trDuration_ = pickDur(f.durations);
                f = core_.store.GetFilterFacets(steamId_, trMap_, trMode_, true, parseDays(trDays_), false, trDuration_);
            }
            if (f.total_count == 0 && !trDays_.empty()) {
                trDays_ = pickDays(f.days);
                f = core_.store.GetFilterFacets(steamId_, trMap_, trMode_, true, parseDays(trDays_), false, trDuration_);
            }
        }
    }

    trMapOpts_.clear();
    trMapOpts_.push_back({ "", "全部地图" });
    for (const auto& fc : f.maps) {
        if (fc.count > 0) trMapOpts_.push_back({ fc.value, MatchPresentation::MapZh(fc.value) + " · " + std::to_string(fc.count) + "局" });
    }

    trModeOpts_.clear();
    const char* mKeys[6] = { "", "online", "pwa", "sdr", "console", "offline" };
    const char* mLbls[6] = { "全部类型", "仅联机", "完美平台", "Steam 官匹", "通用联机", "离线" };
    for (int i = 0; i < 6; i++) {
        if (FacetCountOf(f.modes, mKeys[i]) > 0 || (i == 0 && trModeOpts_.empty())) {
            trModeOpts_.push_back({ mKeys[i], mLbls[i] });
        }
    }

    trDurationOpts_.clear();
    const char* durKeys[5] = { "ge1m", "all", "1to5m", "ge5m", "ge15m" };
    const char* durLbls[5] = { "≥ 1 分钟（去秒退）", "全部时长", "1–5 分钟（短热身）", "≥ 5 分钟", "≥ 15 分钟（竞技）" };
    for (int i = 0; i < 5; i++) {
        if (durKeys[i] == trDuration_ || std::string(durKeys[i]) == "all" || FacetCountOf(f.durations, durKeys[i]) > 0) {
            trDurationOpts_.push_back({ durKeys[i], durLbls[i] });
        }
    }

    trDaysOpts_.clear();
    const char* dKeys[4] = { "7", "30", "90", "" };
    const char* dLbls[4] = { "近 7 天", "近 30 天", "近 90 天", "全部记录" };
    for (int i = 0; i < 4; i++) {
        if (dKeys[i][0] == '\0' || FacetCountOf(f.days, dKeys[i]) > 0) {
            trDaysOpts_.push_back({ dKeys[i], dLbls[i] });
        }
    }
}

void AppWindow::LoadTrendsData() {
    scrollCacheValid_ = false;
    std::optional<int> days = trDays_.empty() ? std::nullopt : std::optional<int>(std::atoi(trDays_.c_str()));
    trendMatches_ = core_.store.GetTrends(steamId_, trMap_, trMode_, true, days, trDuration_);
    milestones_ = core_.store.ListMilestones();
    serverStats_ = core_.store.GetServerStats(steamId_, days);
    trendChart_.SetData(trendMatches_, milestones_);
    trendsLoaded_ = true;
    if (activeTab_ == "trends") TriggerChartEnterAnim();
    if (!milestones_.empty()) {
        bool exists = false;
        for (const auto& m : milestones_) if (m.id == abMilestoneId_) { exists = true; break; }
        if (!exists) abMilestoneId_ = milestones_[0].id;
    } else {
        abMilestoneId_ = 0;
    }
    LoadAbCompareData();
}

void AppWindow::LoadAbCompareData() {
    abResult_.reset();
    abCaption_.clear();
    abSnapshotSummary_.clear();
    abSnapshotTip_.clear();
    const Milestone* ms = nullptr;
    for (const auto& x : milestones_) if (x.id == abMilestoneId_) { ms = &x; break; }
    if (!ms) return;

    std::string norm = StatsStore::NormalizeMilestoneTime(ms->event_date);
    std::tm tm{};
    if (std::sscanf(norm.c_str(), "%d-%d-%d %d:%d:%d", &tm.tm_year, &tm.tm_mon, &tm.tm_mday, &tm.tm_hour, &tm.tm_min, &tm.tm_sec) != 6) return;
    tm.tm_year -= 1900; tm.tm_mon -= 1; tm.tm_isdst = -1;
    std::time_t msTime = std::mktime(&tm);
    if (msTime == (std::time_t)-1) return;

    auto fmtFull = [](std::time_t t) -> std::string {
        std::tm lt{}; localtime_s(&lt, &t);
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d", lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday, lt.tm_hour, lt.tm_min, lt.tm_sec);
        return std::string(buf);
    };
    auto fmtShort = [](std::time_t t) -> std::string {
        std::tm lt{}; localtime_s(&lt, &t);
        char buf[24];
        std::snprintf(buf, sizeof(buf), "%02d-%02d %02d:%02d", lt.tm_mon + 1, lt.tm_mday, lt.tm_hour, lt.tm_min);
        return std::string(buf);
    };

    std::string bStart, aEnd, dispB, dispA;
    if (abWindow_ == "adj") {
        auto chrono = milestones_;
        std::sort(chrono.begin(), chrono.end(), [](const Milestone& a, const Milestone& b) {
            std::string na = StatsStore::NormalizeMilestoneTime(a.event_date);
            std::string nb = StatsStore::NormalizeMilestoneTime(b.event_date);
            return na != nb ? na < nb : a.id < b.id;
        });
        int idx = -1;
        for (size_t i = 0; i < chrono.size(); i++) if (chrono[i].id == ms->id) { idx = (int)i; break; }
        if (idx > 0) {
            bStart = StatsStore::NormalizeMilestoneTime(chrono[(size_t)(idx - 1)].event_date);
            dispB = bStart.size() >= 16 ? bStart.substr(5, 11) : bStart;
        } else { bStart = "2000-01-01 00:00:00"; dispB = "最早"; }
        if (idx >= 0 && idx + 1 < (int)chrono.size()) {
            aEnd = StatsStore::NormalizeMilestoneTime(chrono[(size_t)(idx + 1)].event_date);
            dispA = (aEnd.size() >= 16 ? aEnd.substr(5, 11) : aEnd) + " 前";
        } else { aEnd = "2099-12-31 23:59:59"; dispA = "最新"; }
    } else {
        int days = std::max(1, std::atoi(abWindow_.c_str()));
        bStart = fmtFull(msTime - (std::time_t)days * 86400);
        aEnd = fmtFull(msTime + (std::time_t)days * 86400);
        dispB = fmtShort(msTime - (std::time_t)days * 86400);
        dispA = fmtShort(msTime + (std::time_t)days * 86400);
    }

    abResult_ = core_.store.GetAbCompare(bStart, norm, norm, aEnd, trMap_, steamId_, trMode_, true, trDuration_);
    std::string dispMs = fmtShort(msTime);
    abCaption_ = "变更前 (" + dispB + " ~ " + dispMs + ") vs 变更后 (" + dispMs + " ~ " + dispA + ")";
    if (ms->hw_snapshot && !ms->hw_snapshot->summary.empty()) {
        abSnapshotSummary_ = "节点快照：" + ms->hw_snapshot->summary;
        abSnapshotTip_ = ms->hw_snapshot->BuildToolTip();
    }
}

void AppWindow::SyncMatchFilters(const std::string& changedField) {
    auto f = core_.store.GetFilterFacets(steamId_, mMap_, mMode_, true, std::nullopt, mAnomalyOnly_, mDuration_);
    if (f.total_count == 0) {
        if (changedField == "map") {
            if (!mMode_.empty() && FacetCountOf(f.modes, mMode_) == 0) {
                mMode_ = FacetCountOf(f.modes, "online") > 0 ? "online" : "";
                f = core_.store.GetFilterFacets(steamId_, mMap_, mMode_, true, std::nullopt, mAnomalyOnly_, mDuration_);
            }
            if (f.total_count == 0 && mDuration_ != "all" && FacetCountOf(f.durations, mDuration_) == 0) {
                mDuration_ = FacetCountOf(f.durations, "ge1m") > 0 ? "ge1m" : "all";
                f = core_.store.GetFilterFacets(steamId_, mMap_, mMode_, true, std::nullopt, mAnomalyOnly_, mDuration_);
            }
            if (f.total_count == 0 && !mMode_.empty()) {
                mMode_.clear();
                f = core_.store.GetFilterFacets(steamId_, mMap_, mMode_, true, std::nullopt, mAnomalyOnly_, mDuration_);
            }
        } else {
            if (!mMap_.empty() && FacetCountOf(f.maps, mMap_) == 0) {
                mMap_.clear();
                f = core_.store.GetFilterFacets(steamId_, mMap_, mMode_, true, std::nullopt, mAnomalyOnly_, mDuration_);
            }
            if (f.total_count == 0 && changedField != "duration" && mDuration_ != "all" && FacetCountOf(f.durations, mDuration_) == 0) {
                mDuration_ = FacetCountOf(f.durations, "ge1m") > 0 ? "ge1m" : "all";
                f = core_.store.GetFilterFacets(steamId_, mMap_, mMode_, true, std::nullopt, mAnomalyOnly_, mDuration_);
            }
            if (f.total_count == 0 && !mMode_.empty() && FacetCountOf(f.modes, mMode_) == 0) {
                mMode_.clear();
                f = core_.store.GetFilterFacets(steamId_, mMap_, mMode_, true, std::nullopt, mAnomalyOnly_, mDuration_);
            }
        }
    }

    mMapOpts_.clear();
    mMapOpts_.push_back({ "", "全部地图" });
    for (const auto& fc : f.maps) {
        if (fc.count > 0) mMapOpts_.push_back({ fc.value, MatchPresentation::MapZh(fc.value) + " · " + std::to_string(fc.count) + "局" });
    }
    mModeOpts_.clear();
    const char* mKeys[6] = { "", "online", "pwa", "sdr", "console", "offline" };
    const char* mLbls[6] = { "全部类型", "仅联机", "完美平台", "Steam 官匹", "通用联机", "离线" };
    for (int i = 0; i < 6; i++) {
        if (FacetCountOf(f.modes, mKeys[i]) > 0 || (i == 0 && mModeOpts_.empty())) {
            mModeOpts_.push_back({ mKeys[i], mLbls[i] });
        }
    }
    mDurationOpts_.clear();
    const char* durKeys[5] = { "ge1m", "all", "1to5m", "ge5m", "ge15m" };
    const char* durLbls[5] = { "≥ 1 分钟（去秒退）", "全部时长", "1–5 分钟（短热身）", "≥ 5 分钟", "≥ 15 分钟（竞技）" };
    for (int i = 0; i < 5; i++) {
        if (durKeys[i] == mDuration_ || std::string(durKeys[i]) == "all" || FacetCountOf(f.durations, durKeys[i]) > 0) {
            mDurationOpts_.push_back({ durKeys[i], durLbls[i] });
        }
    }
}

void AppWindow::LoadMatchesData() {
    scrollCacheValid_ = false;
    ReleaseFabBgBuffer();
    auto base = core_.store.ListMatches(steamId_, mMap_, mMode_, true, std::nullopt, mAnomalyOnly_, 5000, 0, mDuration_);

    // Build dynamic note filter options in a single O(N) pass (zero extra DB locks)
    std::unordered_map<std::string, int> noteCounts;
    int withNoteCount = 0;
    int noNoteCount = 0;
    for (const auto& m : base) {
        std::string en = MatchPresentation::EffectiveNote(m);
        if (!en.empty()) {
            withNoteCount++;
            noteCounts[en]++;
        } else {
            noNoteCount++;
        }
    }
    mNoteOpts_.clear();
    mNoteOpts_.push_back({ "", "全部备注" });
    if (withNoteCount > 0) {
        mNoteOpts_.push_back({ "__has__", "仅有备注 (" + std::to_string(withNoteCount) + ")" });
        if (noNoteCount > 0) {
            mNoteOpts_.push_back({ "__none__", "无备注 (" + std::to_string(noNoteCount) + ")" });
        }
        std::vector<std::pair<std::string, int>> sortedNotes(noteCounts.begin(), noteCounts.end());
        std::sort(sortedNotes.begin(), sortedNotes.end(), [](const auto& a, const auto& b) {
            if (a.second != b.second) return a.second > b.second;
            return a.first < b.first;
        });
        for (const auto& kv : sortedNotes) {
            mNoteOpts_.push_back({ kv.first, kv.first + " (" + std::to_string(kv.second) + ")" });
        }
    }
    // Auto-reset stale note selection if map/mode change removed all matching notes
    if (!mNote_.empty()) {
        bool valid = false;
        for (const auto& opt : mNoteOpts_) {
            if (opt.value == mNote_) { valid = true; break; }
        }
        if (!valid) mNote_.clear();
    }

    if (mNote_.empty()) {
        allMatches_ = std::move(base);
    } else {
        allMatches_.clear();
        allMatches_.reserve(base.size());
        for (auto& m : base) {
            std::string en = MatchPresentation::EffectiveNote(m);
            bool keep = false;
            if (mNote_ == "__has__") keep = !en.empty();
            else if (mNote_ == "__none__") keep = en.empty();
            else keep = (en == mNote_);
            if (keep) allMatches_.push_back(std::move(m));
        }
    }

    // Precompute aggregate summary once (O(N) < 0.05ms, zero per-frame arithmetic)
    matchesSummary_ = {};
    matchesSummary_.count = (int)allMatches_.size();
    if (!allMatches_.empty()) {
        double sumAvg = 0.0, sumP1 = 0.0, sumP01 = 0.0;
        for (const auto& m : allMatches_) {
            sumAvg += m.avg_fps;
            sumP1 += m.p1_fps;
            if (m.p01_fps_est) {
                sumP01 += *m.p01_fps_est;
                matchesSummary_.p01_count++;
            }
            if (m.health_status == "warn" || m.health_status == "bad") {
                matchesSummary_.anomaly_count++;
            }
        }
        double invN = 1.0 / (double)allMatches_.size();
        matchesSummary_.avg_fps = sumAvg * invN;
        matchesSummary_.avg_p1 = sumP1 * invN;
        if (matchesSummary_.p01_count > 0) {
            matchesSummary_.avg_p01 = sumP01 / (double)matchesSummary_.p01_count;
        }
    }

    matchOrder_.resize(allMatches_.size());
    for (size_t i = 0; i < allMatches_.size(); i++) matchOrder_[i] = i;
    matchRowCache_.assign(allMatches_.size(), {});
    matchesDisplayLimit_ = 250;
    matchesLoaded_ = true;
    SortMatchesCache();
}

void AppWindow::SortMatchesCache() {
    scrollCacheValid_ = false;
    ReleaseFabBgBuffer();
    if (matchOrder_.size() != allMatches_.size()) {
        matchOrder_.resize(allMatches_.size());
        for (size_t i = 0; i < allMatches_.size(); i++) matchOrder_[i] = i;
    }
    std::string f = matchSortField_;
    bool desc = matchSortDesc_;
    auto cmpOpt = [desc](const std::optional<double>& a, const std::optional<double>& b) -> int {
        if (!a && !b) return 0;
        if (!a) return 1;
        if (!b) return -1;
        int c = (*a < *b) ? -1 : (*a > *b ? 1 : 0);
        return desc ? -c : c;
    };
    // Sort 8-byte index vector instead of swapping 500-byte MatchRecord structs (preserves matchRowCache_!)
    std::sort(matchOrder_.begin(), matchOrder_.end(), [&](size_t ia, size_t ib) {
        const MatchRecord& a = allMatches_[ia];
        const MatchRecord& b = allMatches_[ib];
        int c = 0;
        if (f == "valid_sec") { c = (a.valid_sec < b.valid_sec) ? -1 : (a.valid_sec > b.valid_sec ? 1 : 0); if (desc) c = -c; }
        else if (f == "avg_fps") { c = (a.avg_fps < b.avg_fps) ? -1 : (a.avg_fps > b.avg_fps ? 1 : 0); if (desc) c = -c; }
        else if (f == "p1_fps") { c = (a.p1_fps < b.p1_fps) ? -1 : (a.p1_fps > b.p1_fps ? 1 : 0); if (desc) c = -c; }
        else if (f == "p01_fps_est") c = cmpOpt(a.p01_fps_est, b.p01_fps_est);
        else if (f == "gap") {
            std::optional<double> ga = (a.p1_fps > 0 && a.p01_fps_est) ? std::optional<double>(a.p1_fps - *a.p01_fps_est) : std::nullopt;
            std::optional<double> gb = (b.p1_fps > 0 && b.p01_fps_est) ? std::optional<double>(b.p1_fps - *b.p01_fps_est) : std::nullopt;
            c = cmpOpt(ga, gb);
        } else if (f == "ping_p50") {
            std::optional<double> pa = a.ping_p50 ? std::optional<double>(*a.ping_p50) : std::nullopt;
            std::optional<double> pb = b.ping_p50 ? std::optional<double>(*b.ping_p50) : std::nullopt;
            c = cmpOpt(pa, pb);
        } else {
            c = a.ended_at < b.ended_at ? -1 : (a.ended_at > b.ended_at ? 1 : 0);
            if (desc) c = -c;
        }
        return c != 0 ? (c < 0) : (a.id > b.id);
    });
}

// ---------------- Shared UI Primitives ----------------
void AppWindow::RegisterHit(D2D1_RECT_F r, const std::string& id, std::function<void()> onClick,
                            const std::string& tip, bool overlay, std::function<void()> onRightClick) {
    hits_.push_back({ r, id, tip, std::move(onClick), overlay, std::move(onRightClick) });
}

void AppWindow::DrawButton(D2DEngine& gfx, const Palette& p, D2D1_RECT_F r, const std::string& id,
                           const std::string& text, bool primary, std::function<void()> onClick,
                           const std::string& tip, bool overlay, bool active) {
    float ht = ButtonHoverProgress(id);
    float pt = btnFb_.PressProgress(id);
    btnFb_.UpdateConfirmRect(id, r);

    // Universal tactile spring press-scale (~0.975x micro-inset + subtle vertical depress)
    D2D1_RECT_F drawR = r;
    if (pt > 0.005f) {
        float insetX = std::min(1.4f, (r.right - r.left) * 0.012f) * pt;
        float insetY = 0.55f * pt;
        drawR.left   += insetX;
        drawR.right  -= insetX;
        drawR.top    += insetY + 0.55f * pt;
        drawR.bottom -= insetY - 0.55f * pt;
    }

    std::string confLbl;
    float confCheck = 0.0f, confAlpha = 0.0f;
    bool hasConfirm = btnFb_.GetConfirm(id, confLbl, confCheck, confAlpha);

    if (hasConfirm) {
        D2D1_COLOR_F okTint = p.is_light ? Rgba(0xECFDF5) : Rgba(0x102920);
        D2D1_COLOR_F baseBg = primary ? p.pri_bg : p.surface;
        D2D1_COLOR_F bg = LerpColor(baseBg, okTint, confAlpha);
        D2D1_COLOR_F bd = LerpColor(primary ? p.pri_bg : p.border, p.ok, confAlpha);
        gfx.FillRoundRect(drawR, primary ? 5.0f : 6.0f, bg);
        gfx.StrokeRoundRect(drawR, primary ? 5.0f : 6.0f, bd);
        float tw = gfx.MeasureTextWidth(confLbl, 13.0f, 600);
        float iconW = 13.0f;
        float totalW = iconW + 4.0f + tw;
        float gx = (drawR.left + drawR.right - totalW) * 0.5f;
        float cy = (drawR.top + drawR.bottom) * 0.5f;
        D2D1_COLOR_F fg = LerpColor(bg, p.ok, confAlpha);
        gfx.DrawCheckmark(gx + 5.5f, cy, 10.5f, 1.75f, confCheck, fg);
        gfx.DrawTextStr(confLbl, D2D1::RectF(gx + iconW + 2.0f, drawR.top, gx + totalW + 4.0f, drawR.bottom),
                        13.0f, 600, fg, TextAlign::Left, VAlign::Center);
    } else if (primary) {
        D2D1_COLOR_F bg = LerpColor(p.pri_bg, p.pri_hover, ht);
        if (pt > 0.01f) bg = LerpColor(bg, p.bg, 0.14f * std::min(1.0f, pt));
        gfx.FillRoundRect(drawR, 5.0f, bg);
        gfx.DrawTextStr(text, drawR, 13.0f, 450, p.pri_text, TextAlign::Center, VAlign::Center, false, true);
    } else if (active) {
        D2D1_COLOR_F bg = LerpColor(p.combo_sel_bg, p.surface_hover, ht * 0.35f);
        gfx.FillRoundRect(drawR, 6.0f, bg);
        gfx.StrokeRoundRect(drawR, 6.0f, p.accent);
        gfx.DrawTextStr(text, drawR, 13.0f, 600, p.accent, TextAlign::Center, VAlign::Center);
    } else {
        D2D1_COLOR_F bg = LerpColor(p.surface, p.surface_hover, ht);
        if (pt > 0.01f) bg = LerpColor(bg, p.seg_track, 0.35f * std::min(1.0f, pt));
        D2D1_COLOR_F bd = LerpColor(p.border, p.border_strong, std::max(ht, std::min(1.0f, pt)));
        D2D1_COLOR_F fg = LerpColor(p.text_sec, p.text, std::max(ht, std::min(1.0f, pt)));
        gfx.FillRoundRect(drawR, 6.0f, bg);
        gfx.StrokeRoundRect(drawR, 6.0f, bd);
        gfx.DrawTextStr(text, drawR, 13.0f, 400, fg, TextAlign::Center, VAlign::Center);
    }
    RegisterHit(r, id, std::move(onClick), tip, overlay);
}

float AppWindow::MeasureSegGroupWidth(D2DEngine& gfx, const std::vector<SelectOption>& opts) {
    float totalW = 4.0f;
    for (const auto& o : opts) {
        totalW += std::ceil(gfx.MeasureTextWidth(o.label, 12.5f, 600)) + 20.0f;
    }
    return totalW;
}

void AppWindow::DrawSegGroup(D2DEngine& gfx, const Palette& p, float x, float y, float h,
                             const std::vector<SelectOption>& opts, const std::string& activeVal,
                             const std::string& idPrefix, std::function<void(const std::string&)> onPick,
                             const std::vector<std::string>* tips, bool overlay) {
    std::vector<float> ws;
    float totalW = 4.0f;
    for (const auto& o : opts) {
        float w = std::ceil(gfx.MeasureTextWidth(o.label, 12.5f, 600)) + 20.0f;
        ws.push_back(w);
        totalW += w;
    }
    D2D1_RECT_F trackR = D2D1::RectF(x, y, x + totalW, y + h);
    gfx.FillRoundRect(trackR, 6.0f, p.seg_track);
    gfx.StrokeRoundRect(trackR, 6.0f, p.border);

    // Find active segment target geometry (relative to track left so window resize never lags)
    float targetRelX = 2.0f, targetW = ws.empty() ? 0.0f : ws[0];
    bool foundActive = false;
    float cx = 2.0f;
    for (size_t i = 0; i < opts.size(); i++) {
        if (opts[i].value == activeVal) {
            targetRelX = cx;
            targetW = ws[i];
            foundActive = true;
            break;
        }
        cx += ws[i];
    }

    // Critically-damped sliding active pill
    if (foundActive && targetW > 0.0f) {
        auto& sa = segAnims_[idPrefix];
        sa.bounds = trackR;
        bool valChanged = (!sa.last_val.empty() && sa.last_val != activeVal);
        sa.last_val = activeVal;
        if (!sa.x.initialized || (!valChanged && !sa.x.active)) {
            sa.x.Snap(targetRelX);
            sa.w.Snap(targetW);
        } else if (valChanged) {
            sa.x.SetTarget(targetRelX, AnimationsEnabled());
            sa.w.SetTarget(targetW, AnimationsEnabled());
            if (sa.x.active || sa.w.active) StartAnimTimer();
        }
        D2D1_RECT_F pillR = D2D1::RectF(x + sa.x.value, y + 2.0f, x + sa.x.value + sa.w.value, y + h - 2.0f);
        gfx.FillRoundRect(pillR, 4.0f, p.seg_active);
    }

    cx = x + 2.0f;
    for (size_t i = 0; i < opts.size(); i++) {
        D2D1_RECT_F br = D2D1::RectF(cx, y + 2.0f, cx + ws[i], y + h - 2.0f);
        bool act = (opts[i].value == activeVal);
        std::string id = idPrefix + "_" + std::to_string(i);
        D2D1_COLOR_F fg = act ? p.text : LerpColor(p.text_sec, p.text, ButtonHoverProgress(id));
        gfx.DrawTextStr(opts[i].label, br, 12.5f, act ? 700 : 400, fg, TextAlign::Center, VAlign::Center);
        std::string val = opts[i].value;
        std::string tip = (tips && i < tips->size()) ? (*tips)[i] : "";
        RegisterHit(br, id, [onPick, val]() { onPick(val); }, tip, overlay);
        cx += ws[i];
    }
}

void AppWindow::DrawDropdownBtn(D2DEngine& gfx, const Palette& p, D2D1_RECT_F r, const std::string& key,
                                const std::vector<SelectOption>& opts, const std::string& curVal,
                                std::function<void(const std::string&)> onPick, bool overlay) {
    bool open = dropdown_ && dropdown_->key == key;
    std::string id = "dd_" + key;
    float ht = ButtonHoverProgress(id);
    gfx.FillRoundRect(r, 6.0f, LerpColor(p.surface, p.surface_hover, ht));
    gfx.StrokeRoundRect(r, 6.0f, open ? p.accent : LerpColor(p.border, p.border_strong, ht));

    std::string lbl = opts.empty() ? "-" : opts[0].label;
    for (const auto& o : opts) if (o.value == curVal) { lbl = o.label; break; }
    gfx.DrawTextStr(lbl, D2D1::RectF(r.left + 10.0f, r.top, r.right - 24.0f, r.bottom), 13.0f, 400, p.text);

    // Smoothly flipping chevron (down when closed -> up when open)
    float flip = open ? ddOpenAnim_.value : 0.0f;
    float ax = r.right - 14.0f, ayCenter = (r.top + r.bottom) * 0.5f;
    float dy = 1.75f * (1.0f - 2.0f * flip); // +1.75 (v) -> -1.75 (^)
    gfx.DrawLine(ax - 3.5f, ayCenter - dy, ax, ayCenter + dy, open ? p.accent : p.text_sec, 1.4f);
    gfx.DrawLine(ax, ayCenter + dy, ax + 3.5f, ayCenter - dy, open ? p.accent : p.text_sec, 1.4f);

    RegisterHit(r, id, [this, key, r, opts, curVal, onPick]() {
        if (dropdown_ && dropdown_->key == key) {
            dropdown_.reset();
            ddOpenAnim_.Snap(0.0f);
        } else {
            dropdown_ = OpenDropdown{ key, r, opts, curVal, onPick, 0.0f };
            ddScrollAnim_.Snap(0.0f);
            ddOpenAnim_.StartFrom(0.0f, 1.0f, AnimationsEnabled());
            if (ddOpenAnim_.active) StartAnimTimer();
        }
        Invalidate();
    }, "", overlay);
}

void AppWindow::DrawCheckbox(D2DEngine& gfx, const Palette& p, float x, float y, const std::string& id,
                             const std::string& label, bool checked, std::function<void()> onToggle, bool overlay) {
    float lw = gfx.MeasureTextWidth(label, 13.0f, 400);
    D2D1_RECT_F hit = D2D1::RectF(x, y, x + 24.0f + lw, y + 32.0f);
    D2D1_RECT_F box = D2D1::RectF(x, y + 8.5f, x + 15.0f, y + 23.5f);
    float ht = ButtonHoverProgress(id);
    float ct = btnFb_.CheckboxProgress(id, checked);
    D2D1_COLOR_F fillCol = LerpColor(p.surface, p.accent, ct);
    D2D1_COLOR_F bdCol = LerpColor(LerpColor(p.border_strong, p.accent, ht), p.accent, ct);
    gfx.FillRoundRect(box, 3.0f, fillCol);
    if (ct < 0.99f) gfx.StrokeRoundRect(box, 3.0f, bdCol);
    if (ct > 0.05f) {
        gfx.DrawCheckmark((box.left + box.right) * 0.5f, (box.top + box.bottom) * 0.5f, 10.5f, 1.8f, ct, p.pri_text);
    }
    gfx.DrawTextStr(label, D2D1::RectF(x + 22.0f, y, hit.right + 4.0f, y + 32.0f), 13.0f, 400, LerpColor(p.text_sec, p.text, ht));
    RegisterHit(hit, id, [this, id, checked, hit, cb = std::move(onToggle)]() {
        btnFb_.OnCheckboxToggled(id, !checked, hit, AnimationsEnabled());
        if (btnFb_.HasActive()) StartAnimTimer();
        if (cb) cb();
    }, "", overlay);
}

// ---------------- Frame Rendering ----------------
void AppWindow::RenderWindowCaptionButtons(D2DEngine& gfx, const Palette& p, float W) {
    const float btnW = 46.0f;
    const float btnH = kTitleBarH;
    const float xClose = W - btnW;
    const float xMax   = W - btnW * 2.0f;
    const float xMin   = W - btnW * 3.0f;

    D2D1_COLOR_F iconIdle = winActive_ ? p.text_sec : p.text_muted;

    // Minimize (—)
    D2D1_RECT_F rMin = D2D1::RectF(xMin, 0.0f, xMax, btnH);
    if (ncPressedBtn_ == 1) gfx.FillRect(rMin, p.seg_track);
    else if (ncHoverBtn_ == 1) gfx.FillRect(rMin, p.surface_hover);
    float mcx = (rMin.left + rMin.right) * 0.5f, mcy = (rMin.top + rMin.bottom) * 0.5f;
    gfx.DrawLine(std::round(mcx - 5.0f), std::round(mcy) + 0.5f, std::round(mcx + 5.0f), std::round(mcy) + 0.5f,
                 ncHoverBtn_ == 1 ? p.text : iconIdle, 1.1f);

    // Maximize / Restore (□)
    D2D1_RECT_F rMax = D2D1::RectF(xMax, 0.0f, xClose, btnH);
    if (ncPressedBtn_ == 2) gfx.FillRect(rMax, p.seg_track);
    else if (ncHoverBtn_ == 2) gfx.FillRect(rMax, p.surface_hover);
    float xcx = std::round((rMax.left + rMax.right) * 0.5f), xcy = std::round((rMax.top + rMax.bottom) * 0.5f);
    D2D1_COLOR_F maxCol = ncHoverBtn_ == 2 ? p.text : iconIdle;
    if (hwnd_ && IsZoomed(hwnd_)) {
        gfx.StrokeRect(D2D1::RectF(xcx - 4.5f, xcy - 2.5f, xcx + 2.5f, xcy + 4.5f), maxCol, 1.05f);
        gfx.DrawLine(xcx - 2.0f, xcy - 4.5f, xcx + 4.5f, xcy - 4.5f, maxCol, 1.05f);
        gfx.DrawLine(xcx + 4.5f, xcy - 4.5f, xcx + 4.5f, xcy + 2.0f, maxCol, 1.05f);
    } else {
        gfx.StrokeRect(D2D1::RectF(xcx - 4.5f, xcy - 4.5f, xcx + 4.5f, xcy + 4.5f), maxCol, 1.05f);
    }

    // Close (×) — Windows 11 signature red hover
    D2D1_RECT_F rClose = D2D1::RectF(xClose, 0.0f, W, btnH);
    bool closeHot = (ncHoverBtn_ == 3 || ncPressedBtn_ == 3);
    if (ncPressedBtn_ == 3) gfx.FillRect(rClose, Rgba(0xB02517));
    else if (ncHoverBtn_ == 3) gfx.FillRect(rClose, Rgba(0xC42B1C));
    float ccx = std::round((rClose.left + rClose.right) * 0.5f), ccy = std::round((rClose.top + rClose.bottom) * 0.5f);
    D2D1_COLOR_F closeCol = closeHot ? Rgba(0xFFFFFF) : iconIdle;
    gfx.DrawLine(ccx - 4.5f, ccy - 4.5f, ccx + 4.5f, ccy + 4.5f, closeCol, 1.2f);
    gfx.DrawLine(ccx + 4.5f, ccy - 4.5f, ccx - 4.5f, ccy + 4.5f, closeCol, 1.2f);
}

void AppWindow::RenderTopBar(D2DEngine& gfx, const Palette& p, float W) {
    // 1. Dedicated 32px native-style titlebar (rendered inside our framebuffer so circular theme wave sweeps 100% seamlessly across it!)
    gfx.FillRect(D2D1::RectF(0, 0, W, kTopBarH), p.bg);
    D2D1_RECT_F miniLogo = D2D1::RectF(12.0f, 8.0f, 28.0f, 24.0f);
    gfx.FillRoundRect(miniLogo, 3.5f, Rgba(0x131720));
    gfx.StrokeRoundRect(miniLogo, 3.5f, Rgba(0x283244));
    gfx.FillRoundRect(D2D1::RectF(15.0f, 15.5f, 17.4f, 20.5f), 0.7f, Rgba(0x34D399));
    gfx.FillRoundRect(D2D1::RectF(18.8f, 13.0f, 21.2f, 20.5f), 0.7f, Rgba(0x58A6FF));
    gfx.FillRoundRect(D2D1::RectF(22.6f, 10.5f, 25.0f, 20.5f), 0.7f, Rgba(0xE5A93C));
    gfx.DrawTextStr("CS2Log", D2D1::RectF(35.0f, 0.0f, 120.0f, kTitleBarH), 12.0f, 400, winActive_ ? p.text : p.text_muted);
    RenderWindowCaptionButtons(gfx, p, W);

    // 2. Original spacious 54px navigation bar directly beneath the 32px titlebar
    const float ny = kTitleBarH;
    gfx.DrawLine(0, kTopBarH - 0.5f, W, kTopBarH - 0.5f, p.border, 1.0f);

    float maxW = std::min(1180.0f, W);
    float x0 = std::floor((W - maxW) * 0.5f) + 24.0f;
    float xRight = std::floor((W - maxW) * 0.5f + maxW) - 24.0f;

    // Left brand
    D2D1_RECT_F logoR = D2D1::RectF(x0, ny + 15.0f, x0 + 24.0f, ny + 39.0f);
    gfx.FillRoundRect(logoR, 5.0f, Rgba(0x131720));
    gfx.StrokeRoundRect(logoR, 5.0f, Rgba(0x283244));
    gfx.FillRoundRect(D2D1::RectF(x0 + 4.5f, ny + 26.5f, x0 + 8.3f, ny + 33.5f), 1.0f, Rgba(0x34D399));
    gfx.FillRoundRect(D2D1::RectF(x0 + 10.1f, ny + 22.8f, x0 + 13.9f, ny + 33.5f), 1.0f, Rgba(0x58A6FF));
    gfx.FillRoundRect(D2D1::RectF(x0 + 15.7f, ny + 19.0f, x0 + 19.5f, ny + 33.5f), 1.0f, Rgba(0xE5A93C));
    gfx.DrawTextStr("CS2Log", D2D1::RectF(x0 + 34.0f, ny, x0 + 104.0f, ny + kNavBarH), 16.0f, 700, p.text);
    RegisterHit(D2D1::RectF(x0, ny + 6.0f, x0 + 98.0f, ny + kNavBarH - 6.0f), "brand", [this]() {
        LoadReportData(latestMatchId_);
        SwitchTab("report");
    });

    // Static subtle version label baseline-aligned with 16px CS2Log brand title
    gfx.DrawTextStr(std::string("v") + AppUpdater::kAppVersion,
                    D2D1::RectF(x0 + 100.0f, ny + 19.5f, x0 + 160.0f, ny + 38.5f), 11.5f, 400, p.text_muted);

    // Dead-center tabs with smooth spatial spring underline indicator
    float cx = W * 0.5f;
    const char* tKeys[3] = { "report", "trends", "matches" };
    const char* tLbls[3] = { "战报", "统计", "对局" };
    float tabW = 64.0f;
    float targetIndRelX = 0.0f, targetIndW = tabW - 24.0f;
    float firstTx = cx - 1.5f * (tabW + 8.0f) + 4.0f;
    float lastTxEnd = firstTx + 2.0f * (tabW + 8.0f) + tabW;
    tabBarDirtyRect_ = D2D1::RectF(firstTx, kTopBarH - 5.0f, lastTxEnd, kTopBarH + 1.0f);

    for (int i = 0; i < 3; i++) {
        float tx = cx + (i - 1.5f) * (tabW + 8.0f) + 4.0f;
        D2D1_RECT_F tr = D2D1::RectF(tx, ny, tx + tabW, ny + kNavBarH);
        bool act = (activeTab_ == tKeys[i]);
        std::string id = std::string("tab_") + tKeys[i];
        D2D1_COLOR_F fg = act ? p.text : LerpColor(p.text_sec, p.text, ButtonHoverProgress(id));
        gfx.DrawTextStr(tLbls[i], tr, 15.0f, act ? 700 : 400, fg, TextAlign::Center, VAlign::Center);
        if (act) {
            targetIndRelX = (tx + 12.0f) - cx;
            targetIndW = tabW - 24.0f;
        }
        std::string k = tKeys[i];
        RegisterHit(tr, id, [this, k]() { SwitchTab(k); });
    }
    tabIndX_.SetTarget(targetIndRelX, AnimationsEnabled());
    tabIndW_.SetTarget(targetIndW, AnimationsEnabled());
    if (tabIndX_.active || tabIndW_.active) StartAnimTimer();
    float ix = cx + tabIndX_.value;
    gfx.FillRoundRect(D2D1::RectF(ix, kTopBarH - 2.5f, ix + tabIndW_.value, kTopBarH), 1.0f, p.accent);

    // Right actions: original spacious 4 balanced buttons (刷新 / 深色 / 目录 / 关于), always visible with active highlight
    float rx = xRight;
    D2D1_RECT_F rAbout = D2D1::RectF(rx - 60.0f, ny + 11.0f, rx, ny + 43.0f);
    bool aboutAct = (modal_ == ModalType::AboutUpdate && !modalClosing_);
    if (modal_ == ModalType::AboutUpdate) modalOriginRect_ = rAbout;
    DrawButton(gfx, p, rAbout, "btn_about", "关于", false, [this, rAbout]() {
        lastClickRect_ = rAbout;
        OpenAboutModal();
    }, "查看版本、手动检查更新与下载地址", false, aboutAct);
    rx -= 68.0f;

    D2D1_RECT_F rDir = D2D1::RectF(rx - 60.0f, ny + 11.0f, rx, ny + 43.0f);
    bool dirAct = (modal_ == ModalType::DirAndGuide && !modalClosing_);
    if (modal_ == ModalType::DirAndGuide) modalOriginRect_ = rDir;
    DrawButton(gfx, p, rDir, "btn_dir", "目录", false, [this, rDir]() {
        lastClickRect_ = rDir;
        OpenDirModal();
    }, "查看日志目录与全平台配置引导", false, dirAct);
    rx -= 68.0f;

    D2D1_RECT_F rTheme = D2D1::RectF(rx - 60.0f, ny + 11.0f, rx, ny + 43.0f);
    DrawButton(gfx, p, rTheme, "btn_theme", isLight_ ? "深色" : "浅色", false, [this, rTheme]() {
        StartThemeRipple(!isLight_, true, (rTheme.left + rTheme.right) * 0.5f, (rTheme.top + rTheme.bottom) * 0.5f);
    }, "切换深色/浅色主题");
    rx -= 68.0f;

    D2D1_RECT_F rRef = D2D1::RectF(rx - 66.0f, ny + 11.0f, rx, ny + 43.0f);
    refreshBtnRect_ = rRef;
    if (refreshSpinActive_) {
        bool pressed = (pressedId_ == "btn_refresh" && IsHovered("btn_refresh"));
        D2D1_RECT_F drawR = rRef;
        if (pressed) { drawR.top += 0.8f; drawR.bottom += 0.8f; }
        gfx.FillRoundRect(drawR, 6.0f, p.combo_sel_bg);
        gfx.StrokeRoundRect(drawR, 6.0f, p.accent);
        float scx = drawR.left + 16.0f;
        float scy = (drawR.top + drawR.bottom) * 0.5f;
        gfx.DrawArc(scx, scy, 5.2f, 1.5f, 0.0f, 6.283f, WithAlpha(p.accent, 0.22f));
        gfx.DrawArc(scx, scy, 5.2f, 1.6f, refreshSpinAngle_, 4.1f, p.accent);
        gfx.DrawTextStr("刷新", D2D1::RectF(drawR.left + 25.0f, drawR.top, drawR.right - 4.0f, drawR.bottom),
                        13.0f, 600, p.accent, TextAlign::Center, VAlign::Center);
        RegisterHit(rRef, "btn_refresh", [this]() { StartBackgroundSync(false, true); }, "正在同步最新对局日志");
    } else {
        DrawButton(gfx, p, rRef, "btn_refresh", isSyncing_.load() ? "同步中" : "刷新", false, [this]() {
            StartBackgroundSync(false, true);
        }, "读取最新对局日志");
    }
    rx -= 74.0f;

    if (accountOpts_.size() > 1) {
        D2D1_RECT_F rAcc = D2D1::RectF(rx - 106.0f, ny + 11.0f, rx, ny + 43.0f);
        DrawDropdownBtn(gfx, p, rAcc, "account", accountOpts_, steamId_, [this](const std::string& v) {
            steamId_ = v;
            SyncTrendFilters("none");
            SyncMatchFilters("none");
            LoadReportData(std::nullopt);
            LoadTrendsData();
            LoadMatchesData();
            Invalidate();
        });
    }
}

void AppWindow::RenderDropdownPopup(D2DEngine& gfx, const Palette& p, float W, float H) {
    if (!dropdown_) return;
    auto& dd = *dropdown_;
    float itemH = 32.0f;
    float popW = std::max(dd.anchor.right - dd.anchor.left, 168.0f);
    for (const auto& o : dd.options) {
        popW = std::max(popW, gfx.MeasureTextWidth(o.label, 13.0f, 400) + 28.0f);
    }
    float maxH = std::min(300.0f, H - dd.anchor.bottom - 16.0f);
    float totalH = (float)dd.options.size() * itemH + 8.0f;
    float popH = std::min(maxH, totalH);
    float left = std::min(dd.anchor.left, W - popW - 12.0f);
    float top = dd.anchor.bottom + 4.0f;

    float prog = ddOpenAnim_.active ? ddOpenAnim_.value : 1.0f;
    float alpha = std::clamp(prog, 0.0f, 1.0f);
    float curH = popH * std::max(0.15f, 0.28f + 0.72f * prog);
    float slideY = -6.0f * (1.0f - alpha);
    dropdownPopupRect_ = D2D1::RectF(left - 2.0f, top - 8.0f, left + popW + 2.0f, top + popH + 14.0f);

    D2D1_RECT_F pr = D2D1::RectF(left, top + slideY, left + popW, top + slideY + curH);
    // Subtle drop shadow simulation (zero bitmap effect blur)
    gfx.FillRoundRect(D2D1::RectF(pr.left, pr.top + 3.0f, pr.right, pr.bottom + 5.0f), 7.0f, Rgba(0x000000, (p.is_light ? 0.10f : 0.32f) * alpha));
    gfx.FillRoundRect(pr, 6.0f, p.surface);
    gfx.StrokeRoundRect(pr, 6.0f, WithAlpha(p.border_strong, 0.35f + 0.65f * alpha));

    gfx.PushClip(D2D1::RectF(pr.left + 1.0f, pr.top + 3.0f, pr.right - 1.0f, pr.bottom - 3.0f));
    float y = pr.top + 4.0f - dd.scroll_y;
    for (size_t i = 0; i < dd.options.size(); i++) {
        D2D1_RECT_F ir = D2D1::RectF(pr.left + 4.0f, y, pr.right - 4.0f, y + itemH);
        bool sel = (dd.options[i].value == dd.selected);
        std::string id = "ddopt_" + std::to_string(i);
        bool hov = IsHovered(id);
        if (sel) gfx.FillRoundRect(ir, 4.0f, p.combo_sel_bg);
        else if (hov) gfx.FillRoundRect(ir, 4.0f, p.surface_hover);
        D2D1_COLOR_F txtCol = sel ? p.accent : p.text;
        if (alpha < 0.99f) txtCol = LerpColor(p.surface, txtCol, alpha);
        gfx.DrawTextStr(dd.options[i].label, D2D1::RectF(ir.left + 10.0f, ir.top, ir.right - 8.0f, ir.bottom),
                        13.0f, sel ? 700 : 400, txtCol);
        std::string val = dd.options[i].value;
        auto cb = dd.on_pick;
        RegisterHit(ir, id, [this, cb, val]() {
            dropdown_.reset();
            ddOpenAnim_.Snap(0.0f);
            if (cb) cb(val);
            Invalidate();
        }, "", true);
        y += itemH;
    }
    gfx.PopClip();
}

D2D1_RECT_F AppWindow::ComputeChartTooltipRect(float W, float H) const {
    if (modal_ != ModalType::None || dropdown_ || activeTab_ != "trends" || !trendChart_.HasHover()) return {};
    const MatchRecord* d = trendChart_.HoveredMatch();
    if (!d) return {};
    float tw = 216.0f, th = 128.0f;
    auto st = MatchPresentation::GetShortStatus(*d);
    if (st.level == "bad" || st.level == "warn") th += 20.0f;
    float ax = trendChart_.HoveredAnchorX();
    float ay = trendChart_.HoveredAnchorY();
    D2D1_RECT_F cb = trendChart_.LastBounds();
    float left = (ax + 16.0f + tw > W - 20.0f) ? (ax - tw - 16.0f) : (ax + 16.0f);
    left = std::clamp(left, 12.0f, std::max(12.0f, W - tw - 12.0f));
    // Keep tooltip strictly inside chart bounds & viewport so it never clips or leaves artifacts
    float maxBot = std::min(H - 12.0f, (cb.bottom > cb.top ? cb.bottom - 6.0f : H - 12.0f));
    float minTop = std::max(kTopBarH + 10.0f, (cb.bottom > cb.top ? cb.top + 4.0f : kTopBarH + 10.0f));
    float top = ay - 24.0f;
    if (top + th > maxBot) top = std::max(minTop, maxBot - th);
    if (top < minTop) top = minTop;
    return D2D1::RectF(std::round(left), std::round(top), std::round(left + tw), std::round(top + th));
}

void AppWindow::RenderTooltip(D2DEngine& gfx, const Palette& p, float W, float H) {
    if (dropdown_) return;

    // Chart hover rich tooltip (only when no modal is open)
    if (modal_ == ModalType::None && activeTab_ == "trends" && trendChart_.HasHover()) {
        const MatchRecord* d = trendChart_.HoveredMatch();
        if (d) {
            auto st = MatchPresentation::GetShortStatus(*d);
            bool showSt = (st.level == "bad" || st.level == "warn");
            D2D1_RECT_F tr = ComputeChartTooltipRect(W, H);
            chartTipRect_ = tr;
            gfx.FillRoundRect(D2D1::RectF(tr.left, tr.top + 3.0f, tr.right, tr.bottom + 4.0f), 7.0f, Rgba(0x000000, p.is_light ? 0.08f : 0.28f));
            gfx.FillRoundRect(tr, 6.0f, p.tooltip_bg);
            gfx.StrokeRoundRect(tr, 6.0f, p.border_strong);

            float y = tr.top + 10.0f;
            std::string head = MatchPresentation::MapZh(d->map_name) + " · " + MatchPresentation::FmtShortTime(d->ended_at);
            gfx.DrawTextStr(head, D2D1::RectF(tr.left + 12.0f, y, tr.right - 12.0f, y + 20.0f), 12.5f, 700, p.text);
            y += 24.0f;
            auto row = [&](const char* k, const std::string& v, D2D1_COLOR_F col) {
                gfx.DrawTextStr(k, D2D1::RectF(tr.left + 12.0f, y, tr.left + 100.0f, y + 20.0f), 12.5f, 400, p.text_sec);
                gfx.DrawTextStr(v, D2D1::RectF(tr.left + 100.0f, y, tr.right - 12.0f, y + 20.0f), 12.5f, 700, col, TextAlign::Right);
                y += 21.0f;
            };
            row("平均帧", MatchPresentation::FmtNum(d->avg_fps, 0), p.accent);
            row("1% Low", MatchPresentation::FmtNum(d->p1_fps, 0), p.blue);
            row("0.1% Low ≈", MatchPresentation::FmtNum(d->p01_fps_est, 0), p.ok);
            if (showSt) {
                gfx.DrawTextStr(st.text, D2D1::RectF(tr.left + 12.0f, y + 2.0f, tr.right - 12.0f, y + 20.0f), 11.5f, 400, st.level == "bad" ? p.bad : p.warn);
                y += 20.0f;
            }
            gfx.DrawTextStr("点击查看该局战报", D2D1::RectF(tr.left + 12.0f, y + 2.0f, tr.right - 12.0f, y + 18.0f), 11.5f, 400, p.text_muted);
            return;
        }
    }

    if (hoverTip_.empty()) return;
    float maxW = 300.0f;
    float tw = std::min(maxW, gfx.MeasureTextWidth(hoverTip_, 12.0f, 400) + 22.0f);
    float th = gfx.MeasureTextHeight(hoverTip_, 12.0f, 400, tw - 18.0f) + 14.0f;

    // Anchor cleanly to the hovered control's bounds so the bubble never covers the button
    bool hasAnchor = (hoverRect_.right > hoverRect_.left && hoverRect_.bottom > hoverRect_.top);
    float anchorW = hasAnchor ? (hoverRect_.right - hoverRect_.left) : 0.0f;
    float anchorCx = (!hasAnchor || anchorW > 360.0f) ? mouseX_ : ((hoverRect_.left + hoverRect_.right) * 0.5f);
    float anchorTop = hasAnchor ? hoverRect_.top : mouseY_;
    float anchorBot = hasAnchor ? hoverRect_.bottom : mouseY_;

    constexpr float kGap = 8.0f;
    constexpr float kArrowH = 5.0f;
    bool placeBelow = (anchorBot + kGap + th <= H - 10.0f) || (anchorTop - kGap - th < 10.0f);
    float top = placeBelow ? (anchorBot + kGap) : std::max(10.0f, anchorTop - kGap - th);
    float left = std::clamp(anchorCx - tw * 0.5f, 12.0f, std::max(12.0f, W - tw - 12.0f));
    float tipX = std::clamp(anchorCx, left + 12.0f, left + tw - 12.0f);

    D2D1_RECT_F tr = D2D1::RectF(std::round(left), std::round(top), std::round(left + tw), std::round(top + th));
    gfx.FillRoundRect(tr, 6.0f, p.tooltip_bg);
    gfx.StrokeRoundRect(tr, 6.0f, p.border_strong);

    // Lightweight analytical caret pointing toward the hovered button (~40 px total, <0.002 ms)
    float ax = std::round(tipX);
    if (placeBelow) {
        for (int dy = 0; dy <= (int)kArrowH; dy++) {
            float half = (float)dy;
            gfx.FillRect(D2D1::RectF(ax - half, tr.top - kArrowH + dy, ax + half + 1.0f, tr.top - kArrowH + dy + 1.0f), p.tooltip_bg);
        }
        gfx.DrawLine(ax - kArrowH, tr.top + 0.5f, ax, tr.top - kArrowH + 0.5f, p.border_strong, 1.0f);
        gfx.DrawLine(ax, tr.top - kArrowH + 0.5f, ax + kArrowH, tr.top + 0.5f, p.border_strong, 1.0f);
    } else {
        for (int dy = 0; dy <= (int)kArrowH; dy++) {
            float half = (float)(kArrowH - dy);
            gfx.FillRect(D2D1::RectF(ax - half, tr.bottom + dy - 1.0f, ax + half + 1.0f, tr.bottom + dy), p.tooltip_bg);
        }
        gfx.DrawLine(ax - kArrowH, tr.bottom - 0.5f, ax, tr.bottom + kArrowH - 0.5f, p.border_strong, 1.0f);
        gfx.DrawLine(ax, tr.bottom + kArrowH - 0.5f, ax + kArrowH, tr.bottom - 0.5f, p.border_strong, 1.0f);
    }

    gfx.DrawTextStr(hoverTip_, D2D1::RectF(tr.left + 9.0f, tr.top + 7.0f, tr.right - 9.0f, tr.bottom - 7.0f), 12.0f, 400, p.text, TextAlign::Left, VAlign::Top, true, false, false);
}

void AppWindow::RenderBackToTopButton(D2DEngine& gfx, const Palette& p, float W, float H) {
    if (modal_ != ModalType::None || dropdown_) return;
    float vis = std::clamp(backToTopAnim_.value, 0.0f, 1.0f);
    if (vis <= 0.005f) {
        backToTopDirtyRect_ = {};
        return;
    }

    float ht = ButtonHoverProgress("btn_scroll_top");
    float pt = btnFb_.PressProgress("btn_scroll_top");
    float size = 36.0f * (0.88f + 0.12f * vis) - 1.2f * pt;
    float cx = W - 34.0f;
    float cy = H - 34.0f + (1.0f - vis) * 10.0f + 0.6f * pt;
    float half = size * 0.5f;
    D2D1_RECT_F br = D2D1::RectF(cx - half, cy - half, cx + half, cy + half);
    float rad = half;
    backToTopDirtyRect_ = ComputeBackToTopCapRect(W, H);

    // Subtle 1px grounded elevation halo (zero heavy blur cost)
    D2D1_RECT_F sh = D2D1::RectF(br.left - 0.5f, br.top + 1.0f, br.right + 0.5f, br.bottom + 2.0f);
    gfx.FillRoundRect(sh, rad + 0.5f, D2D1::ColorF(0.0f, 0.0f, 0.0f, (isLight_ ? 0.07f : 0.24f) * vis));

    D2D1_COLOR_F bgCol = LerpColor(p.surface, p.surface_hover, ht);
    D2D1_COLOR_F bdCol = LerpColor(p.border_strong, p.text_muted, ht);
    gfx.FillRoundRect(br, rad, WithAlpha(bgCol, vis));
    gfx.StrokeRoundRect(br, rad, WithAlpha(bdCol, vis));

    // Crisp vector "Back to Top" glyph (top bar + upward arrow, nudges up 1.5px on hover)
    D2D1_COLOR_F icCol = WithAlpha(LerpColor(p.text_sec, p.text, ht), vis);
    float iy = cy - 1.5f * ht;
    float barY = iy - 5.2f;
    gfx.DrawLine(cx - 4.8f, barY, cx + 4.8f, barY, icCol, 1.5f);
    gfx.DrawLine(cx, iy - 1.8f, cx, iy + 5.8f, icCol, 1.5f);
    gfx.DrawLine(cx - 4.2f, iy + 2.2f, cx, iy - 2.0f, icCol, 1.5f);
    gfx.DrawLine(cx + 4.2f, iy + 2.2f, cx, iy - 2.0f, icCol, 1.5f);

    if (vis > 0.35f) {
        D2D1_RECT_F hitR = D2D1::RectF(W - 52.0f, H - 52.0f, W - 16.0f, H - 16.0f);
        RegisterHit(hitR, "btn_scroll_top", [this]() { ScrollToSmooth(0.0f); }, "回到顶部 (Home)");
    }
}

void AppWindow::RenderToast(D2DEngine& gfx, const Palette& p, float W, float H) {
    if (toastMsg_.empty()) return;
    float alpha = toastAnim_.active ? toastAnim_.value : (toastExiting_ ? 0.0f : 1.0f);
    if (alpha <= 0.01f) return;
    float tw = gfx.MeasureTextWidth(toastMsg_, 13.0f, 400) + 32.0f;
    float th = 36.0f;
    float yOff = 8.0f * (1.0f - alpha);
    D2D1_RECT_F r = D2D1::RectF((W - tw) * 0.5f, H - 56.0f + yOff, (W + tw) * 0.5f, H - 56.0f + th + yOff);
    toastRect_ = D2D1::RectF((W - tw) * 0.5f, H - 56.0f, (W + tw) * 0.5f, H - 56.0f + th);
    D2D1_COLOR_F bg = WithAlpha(p.pri_bg, alpha);
    D2D1_COLOR_F effBg = LerpColor(p.bg, p.pri_bg, alpha);
    D2D1_COLOR_F fg = LerpColor(effBg, p.pri_text, alpha);
    gfx.FillRoundRect(r, 6.0f, bg);
    gfx.DrawTextStr(toastMsg_, r, 13.0f, 450, fg, TextAlign::Center, VAlign::Center, false, true);
}

void AppWindow::RenderFrame(HDC paintDc, const RECT* dirtyRc) {
    RECT cr{};
    GetClientRect(hwnd_, &cr);
    int pw = std::max<int>(1, cr.right - cr.left);
    int ph = std::max<int>(1, cr.bottom - cr.top);
    winW_ = pw / gfx_.DpiScale();
    winH_ = ph / gfx_.DpiScale();

    if (!gfx_.BeginFrame(pw, ph, dirtyRc)) return;

    // Fast path 1: 180Hz scanline circular theme reveal (~0.2ms/frame, zero text re-shaping)
    if (themeRippleAnim_.active && !themeOldBuf_.empty() && !themeNewBuf_.empty() &&
        pw == themeSnapW_ && ph == themeSnapH_) {
        gfx_.CompositeCircularReveal(themeOldBuf_, themeNewBuf_, themeSnapW_, themeSnapH_, themeSnapStride_,
                                     themeRippleX_, themeRippleY_, themeRippleMaxR_ * themeRippleAnim_.value);
        gfx_.EndFrameAndBlit(paintDc, nullptr);
        scrollCacheValid_ = false;
        return;
    }

    // Fast path 2: 180Hz directional horizontal tab push ("推箱子", ~0.18ms/frame, live topbar)
    if (tabPushAnim_.active && !tabOldBuf_.empty() && !tabNewBuf_.empty()) {
        Palette pal = Palette::Get(isLight_);
        hits_.clear();
        gfx_.CompositeHorizontalPush(tabOldBuf_, tabNewBuf_, tabSnapW_, tabSnapH_, tabSnapStride_,
                                     kTopBarH, tabPushAnim_.value, tabPushDir_);
        RenderTopBar(gfx_, pal, winW_);
        RenderToast(gfx_, pal, winW_, winH_);
        gfx_.EndFrameAndBlit(paintDc, nullptr);
        scrollCacheValid_ = false;
        return;
    }

    Palette pal = Palette::Get(isLight_);
    float dpi = gfx_.DpiScale();
    float viewH = std::max(1.0f, winH_ - kTopBarH);
    float maxContentW = std::min(1180.0f, winW_);
    float x0 = std::floor((winW_ - maxContentW) * 0.5f) + 24.0f;
    float cw = maxContentW - 48.0f;

    bool cleanViewportState = (paintDc != nullptr) &&
        (modal_ == ModalType::None) && !dropdown_ && hoverTip_.empty() && toastMsg_.empty() &&
        !proAnim_.active && proElapsed_ < 0.0f && chartEnterElapsed_ < 0.0f && !hoverAnim_.active &&
        !btnFb_.HasActive() && hoverId_.empty() && prevHoverId_.empty();
    bool isFullDirty = (dirtyRc == nullptr) ||
        (dirtyRc->left <= 0 && dirtyRc->top <= (int)std::ceil(kTopBarH * dpi) &&
         dirtyRc->right >= pw && dirtyRc->bottom >= ph);

    // Fast path 3: 180Hz exact-pixel ScrollViewport blit-shift (~0.4ms/frame, ZERO ClearType overdraw, ZERO 1px jitter!)
    // Seamlessly supports Sticky Header (shifts only below sticky band) & Floating Back-to-Top (restores ~8KB clean strip)
    int curScrollPhysY = (int)std::lround(scrollY_ * dpi);
    int viewTopPhys = (int)std::ceil(kTopBarH * dpi);
    int curStickyPhysH = (int)std::ceil(MatchesStickyHeaderH() * dpi);
    int scrollBandTopPhys = viewTopPhys + curStickyPhysH;
    int scrollBandPhysH = std::max(0, ph - scrollBandTopPhys);
    int deltaPhysY = curScrollPhysY - scrollCacheScrollPhysY_;
    if (cleanViewportState && isFullDirty && scrollCacheValid_ &&
        scrollCacheTab_ == activeTab_ && scrollCacheLight_ == isLight_ &&
        scrollCacheW_ == pw && scrollCacheH_ == ph &&
        scrollCacheStickyPhysH_ == curStickyPhysH &&
        deltaPhysY != 0 && std::abs(deltaPhysY) < (scrollBandPhysH - 16)) {
        int sbLeftPhys = std::max(0, pw - (int)std::ceil(14.0f * dpi));
        if (fabBgValid_ && fabBgW_ > 0 && fabBgH_ > 0) {
            gfx_.RestoreRectPhys(fabBgX_, fabBgY_, fabBgW_, fabBgH_, fabBgBuf_);
        }
        gfx_.ScrollViewportPixels(scrollBandTopPhys, ph, 0, sbLeftPhys, deltaPhysY);

        // Exact integer physical pixel exposed band (ZERO overlap -> ZERO ClearType double-stamp!)
        int expTopPhys = (deltaPhysY > 0) ? (ph - deltaPhysY) : scrollBandTopPhys;
        int expBotPhys = (deltaPhysY > 0) ? ph : (scrollBandTopPhys - deltaPhysY);
        expTopPhys = std::clamp(expTopPhys, scrollBandTopPhys, ph);
        expBotPhys = std::clamp(expBotPhys, expTopPhys, ph);

        hits_.clear();
        gfx_.PushClipPhys(0, expTopPhys, sbLeftPhys, expBotPhys);
        gfx_.Clear(pal.bg);
        float yStart = std::round((kTopBarH + 22.0f - scrollY_) * dpi) / dpi;
        float y = yStart;
        if (activeTab_ == "report") RenderReportPage(gfx_, pal, x0, cw, y);
        else if (activeTab_ == "trends") RenderTrendsPage(gfx_, pal, x0, cw, y);
        else RenderMatchesPage(gfx_, pal, x0, cw, y);
        contentHeight_ = (y - yStart) + 44.0f;
        gfx_.PopClip();

        // Redraw right scrollbar lane cleanly (~0.01ms)
        float maxScroll = std::max(0.0f, contentHeight_ - viewH);
        gfx_.PushClipPhys(sbLeftPhys, viewTopPhys, pw, ph);
        gfx_.Clear(pal.bg);
        mainScrollTrack_ = {};
        mainScrollThumb_ = {};
        if (contentHeight_ > viewH + 2.0f) {
            float sbX = winW_ - 9.0f;
            mainScrollTrack_ = D2D1::RectF(sbX, kTopBarH + 4.0f, sbX + 5.0f, winH_ - 4.0f);
            float trackH = mainScrollTrack_.bottom - mainScrollTrack_.top;
            float thumbH = std::max(36.0f, trackH * (viewH / contentHeight_));
            float thumbY = mainScrollTrack_.top + (maxScroll > 0.0f ? (scrollY_ / maxScroll) * (trackH - thumbH) : 0.0f);
            mainScrollThumb_ = D2D1::RectF(sbX, thumbY, sbX + 5.0f, thumbY + thumbH);
            gfx_.FillRoundRect(mainScrollThumb_, 2.5f, pal.scroll_thumb);
        }
        gfx_.PopClip();

        // Refresh topbar hits (cheap, zero extra text shaping)
        gfx_.PushClipPhys(0, 0, 0, 0);
        RenderTopBar(gfx_, pal, winW_);
        gfx_.PopClip();

        // Capture clean backing strip & paint floating Back-to-Top button above scrolled rows
        if (backToTopAnim_.value > 0.005f) {
            D2D1_RECT_F capR = ComputeBackToTopCapRect(winW_, winH_);
            int cx0 = std::clamp((int)std::floor(capR.left * dpi), 0, sbLeftPhys);
            int cy0 = std::clamp((int)std::floor(capR.top * dpi), scrollBandTopPhys, ph);
            int cx1 = std::clamp((int)std::ceil(capR.right * dpi), cx0, sbLeftPhys);
            int cy1 = std::clamp((int)std::ceil(capR.bottom * dpi), cy0, ph);
            fabBgX_ = cx0; fabBgY_ = cy0;
            fabBgValid_ = gfx_.CaptureRectPhys(cx0, cy0, cx1, cy1, fabBgBuf_, fabBgW_, fabBgH_);
            gfx_.PushClipPhys(0, scrollBandTopPhys, sbLeftPhys, ph);
            RenderBackToTopButton(gfx_, pal, winW_, winH_);
            gfx_.PopClip();
        } else {
            ReleaseFabBgBuffer();
        }

        scrollCacheScrollPhysY_ = curScrollPhysY;
        scrollCacheStickyPhysH_ = curStickyPhysH;
        RECT viewBlit{ 0, viewTopPhys, pw, ph };
        gfx_.EndFrameAndBlit(paintDc, &viewBlit);
        return;
    }

    hits_.clear();
    gfx_.Clear(pal.bg);

    gfx_.PushClipPhys(0, viewTopPhys, pw, ph);
    float yStart = std::round((kTopBarH + 22.0f - scrollY_) * dpi) / dpi;
    float y = yStart;
    if (activeTab_ == "report") RenderReportPage(gfx_, pal, x0, cw, y);
    else if (activeTab_ == "trends") RenderTrendsPage(gfx_, pal, x0, cw, y);
    else RenderMatchesPage(gfx_, pal, x0, cw, y);
    contentHeight_ = (y - yStart) + 44.0f;

    // Clamp scroll if content shrank
    float maxScroll = std::max(0.0f, contentHeight_ - viewH);
    if (scrollY_ > maxScroll) scrollY_ = maxScroll;
    UpdateBackToTopVisibility();

    // Vertical thin scrollbar
    mainScrollTrack_ = {};
    mainScrollThumb_ = {};
    if (contentHeight_ > viewH + 2.0f) {
        float sbX = winW_ - 9.0f;
        mainScrollTrack_ = D2D1::RectF(sbX, kTopBarH + 4.0f, sbX + 5.0f, winH_ - 4.0f);
        float trackH = mainScrollTrack_.bottom - mainScrollTrack_.top;
        float thumbH = std::max(36.0f, trackH * (viewH / contentHeight_));
        float thumbY = mainScrollTrack_.top + (maxScroll > 0.0f ? (scrollY_ / maxScroll) * (trackH - thumbH) : 0.0f);
        mainScrollThumb_ = D2D1::RectF(sbX, thumbY, sbX + 5.0f, thumbY + thumbH);
        gfx_.FillRoundRect(mainScrollThumb_, 2.5f, pal.scroll_thumb);
    }

    // Floating Back-to-Top button (captures clean backing strip for 180Hz fast-path before drawing)
    int sbLeftFullPhys = std::max(0, pw - (int)std::ceil(14.0f * dpi));
    if (modal_ == ModalType::None && !dropdown_ && backToTopAnim_.value > 0.005f) {
        if (cleanViewportState && isFullDirty) {
            D2D1_RECT_F capR = ComputeBackToTopCapRect(winW_, winH_);
            int cx0 = std::clamp((int)std::floor(capR.left * dpi), 0, sbLeftFullPhys);
            int cy0 = std::clamp((int)std::floor(capR.top * dpi), scrollBandTopPhys, ph);
            int cx1 = std::clamp((int)std::ceil(capR.right * dpi), cx0, sbLeftFullPhys);
            int cy1 = std::clamp((int)std::ceil(capR.bottom * dpi), cy0, ph);
            fabBgX_ = cx0; fabBgY_ = cy0;
            fabBgValid_ = gfx_.CaptureRectPhys(cx0, cy0, cx1, cy1, fabBgBuf_, fabBgW_, fabBgH_);
        } else {
            fabBgValid_ = false;
        }
        RenderBackToTopButton(gfx_, pal, winW_, winH_);
    } else if (isFullDirty) {
        ReleaseFabBgBuffer();
    }
    gfx_.PopClip();

    // Fixed top bar above content
    RenderTopBar(gfx_, pal, winW_);

    // Modal & dropdown overlays
    if (modal_ != ModalType::None) {
        RenderModal(gfx_, pal, winW_, winH_);
        // Keep window caption controls crisp & visible above modal scrim
        RenderWindowCaptionButtons(gfx_, pal, winW_);
    }
    RenderDropdownPopup(gfx_, pal, winW_, winH_);
    RenderTooltip(gfx_, pal, winW_, winH_);
    RenderToast(gfx_, pal, winW_, winH_);

    if (cleanViewportState && isFullDirty) {
        scrollCacheValid_ = true;
        scrollCacheTab_ = activeTab_;
        scrollCacheLight_ = isLight_;
        scrollCacheW_ = pw;
        scrollCacheH_ = ph;
        scrollCacheScrollPhysY_ = (int)std::lround(scrollY_ * dpi);
        scrollCacheStickyPhysH_ = curStickyPhysH;
    } else if (paintDc != nullptr) {
        scrollCacheValid_ = false;
        fabBgValid_ = false;
    }

    gfx_.EndFrameAndBlit(paintDc, dirtyRc);
}

// ---------------- Native Win32 EDIT Controls for Modals (Full IME Support) ----------------
void AppWindow::EnsureEditFont() {
    if (hEditFont_) return;
    int px = -(int)std::lround(13.5f * gfx_.DpiScale());
    hEditFont_ = CreateFontW(px, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                             OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH,
                             gfx_.PrimaryFontName().c_str());
}

void AppWindow::DestroyModalEditControls() {
    auto kill = [](HWND& h) { if (h) { DestroyWindow(h); h = nullptr; } };
    kill(hEditPath_);
    kill(hEditMsTitle_);
    kill(hEditMsTime_);
    kill(hEditMsNote_);
}

std::string AppWindow::GetEditTextUtf8(HWND hEdit) {
    if (!hEdit) return "";
    int len = GetWindowTextLengthW(hEdit);
    if (len <= 0) return "";
    std::wstring w((size_t)len + 1, L'\0');
    GetWindowTextW(hEdit, &w[0], len + 1);
    while (!w.empty() && w.back() == L'\0') w.pop_back();
    return WideToUtf8(w);
}

void AppWindow::SetEditTextUtf8(HWND hEdit, const std::string& s) {
    if (!hEdit) return;
    SetWindowTextW(hEdit, Utf8ToWide(s).c_str());
}

void AppWindow::OpenDirModal() {
    if (modalClosing_) FinishModalClose();
    dropdown_.reset();
    DestroyModalEditControls();
    modal_ = ModalType::DirAndGuide;
    modalClosing_ = false;
    modalError_.clear();
    // Use cached diagnostics immediately for 0ms disk I/O latency, refresh asynchronously in background
    bool usedCache = false;
    {
        std::lock_guard<std::mutex> lk(diagMtx_);
        if (hasCachedDiag_) {
            modalDiag_ = cachedDiag_;
            usedCache = true;
        }
    }
    if (!usedCache && !AnimationsEnabled()) {
        modalDiag_ = core_.GetLogDiagnostics();
    }
    modalOriginRect_ = lastClickRect_;
    lastClickRect_ = {};
    hoverTip_.clear();
    modalAnim_.StartFrom(0.0f, 1.0f, AnimationsEnabled());
    SyncModalEditControls();
    if (modalAnim_.active) {
        SetModalEditVisibility(false);
        CaptureModalSnapshot();
        QueryPerformanceCounter(&lastAnimQpc_);
        StartAnimTimer();
    }
    if (AnimationsEnabled()) {
        auto alive = aliveFlag_;
        HWND targetHwnd = hwnd_;
        std::thread([this, alive, targetHwnd]() {
            LogDiagnostics d = core_.GetLogDiagnostics();
            if (alive->load()) {
                {
                    std::lock_guard<std::mutex> lk(diagMtx_);
                    cachedDiag_ = std::move(d);
                    hasCachedDiag_ = true;
                }
                if (targetHwnd) PostMessageW(targetHwnd, WM_APP_DIAG_DONE, 0, 0);
            }
        }).detach();
    }
    Invalidate();
}

void AppWindow::OpenMilestoneModal(const Milestone* editMs) {
    if (modalClosing_) FinishModalClose();
    dropdown_.reset();
    DestroyModalEditControls();
    modal_ = ModalType::Milestone;
    modalClosing_ = false;
    modalError_.clear();
    modalOriginRect_ = lastClickRect_;
    lastClickRect_ = {};
    hoverTip_.clear();
    if (editMs) {
        editMilestoneId_ = editMs->id;
        msUseNow_ = false;
        msCategory_ = editMs->category.empty() ? "硬件" : editMs->category;
    } else {
        editMilestoneId_ = 0;
        msUseNow_ = true;
        msCategory_ = "硬件";
    }
    modalAnim_.StartFrom(0.0f, 1.0f, AnimationsEnabled());
    SyncModalEditControls();
    if (editMs) {
        SetEditTextUtf8(hEditMsTitle_, editMs->title);
        SetEditTextUtf8(hEditMsTime_, MatchPresentation::FmtMilestoneTime(editMs->event_date));
        SetEditTextUtf8(hEditMsNote_, editMs->note);
    } else {
        SetEditTextUtf8(hEditMsTime_, TodayNowLocalStr());
    }
    if (modalAnim_.active) {
        SetModalEditVisibility(false);
        CaptureModalSnapshot();
        StartAnimTimer();
    }
    Invalidate();
}

void AppWindow::OpenMatchNoteModalById(int matchId) {
    if (currentMatch_ && currentMatch_->id == matchId) {
        OpenMatchNoteModal(*currentMatch_);
        return;
    }
    for (const auto& m : allMatches_) {
        if (m.id == matchId) { OpenMatchNoteModal(m); return; }
    }
    for (const auto& m : recentMatches_) {
        if (m.id == matchId) { OpenMatchNoteModal(m); return; }
    }
    auto detail = core_.store.GetMatchDetail(matchId);
    if (detail) OpenMatchNoteModal(*detail);
}

void AppWindow::OpenMatchNoteModal(const MatchRecord& m) {
    if (m.match_uid.empty()) return;
    if (modalClosing_) FinishModalClose();
    dropdown_.reset();
    DestroyModalEditControls();
    modal_ = ModalType::MatchNote;
    modalClosing_ = false;
    modalError_.clear();
    modalOriginRect_ = lastClickRect_;
    lastClickRect_ = {};
    hoverTip_.clear();
    editNoteMatchUid_ = m.match_uid;
    editNoteHasUserNote_ = !m.user_note.empty();
    editNoteSubtitle_ = MatchPresentation::FmtShortTime(m.ended_at) + " · " +
                        MatchPresentation::MapZh(m.map_name) + " · " +
                        MatchPresentation::FormatModeWithSource(m);
    modalAnim_.StartFrom(0.0f, 1.0f, AnimationsEnabled());
    SyncModalEditControls();
    SetEditTextUtf8(hEditMsNote_, m.user_note);
    if (modalAnim_.active) {
        SetModalEditVisibility(false);
        CaptureModalSnapshot();
        StartAnimTimer();
    } else if (hEditMsNote_) {
        SetFocus(hEditMsNote_);
        SendMessageW(hEditMsNote_, EM_SETSEL, 0, -1);
    }
    Invalidate();
}

void AppWindow::SubmitMatchNote(bool clearNote) {
    if (editNoteMatchUid_.empty()) { CloseModal(); return; }
    std::string text = clearNote ? std::string() : GetEditTextUtf8(hEditMsNote_);
    bool ok = core_.store.SetMatchNote(editNoteMatchUid_, text);
    if (!ok) {
        modalError_ = "保存失败：" + core_.store.GetLastSaveError();
        Invalidate();
        return;
    }
    ReloadAllData(true);
    CloseModal();
    ShowToast(text.empty() ? "已清空对局备注" : "已保存对局备注");
}

void AppWindow::OpenAboutModal() {
    if (modalClosing_) FinishModalClose();
    dropdown_.reset();
    DestroyModalEditControls();
    modal_ = ModalType::AboutUpdate;
    modalClosing_ = false;
    modalError_.clear();
    modalOriginRect_ = lastClickRect_;
    lastClickRect_ = {};
    hoverTip_.clear();
    modalAnim_.StartFrom(0.0f, 1.0f, AnimationsEnabled());
    if (modalAnim_.active) {
        CaptureModalSnapshot();
        QueryPerformanceCounter(&lastAnimQpc_);
        StartAnimTimer();
    } else if (updateSpinActive_ && AnimationsEnabled()) {
        StartAnimTimer();
    }
    Invalidate();
}

void AppWindow::StartUpdateCheck() {
    if (isCheckingUpdate_.exchange(true)) return;
    {
        std::lock_guard<std::mutex> lk(updateMtx_);
        updateResult_.reset();
    }
    updateSpinActive_ = AnimationsEnabled();
    updateSpinAngle_ = 0.0f;
    // Calm minimum 680ms dwell so fast mirror replies don't look like an abrupt flash
    updateMinSpinUntilMs_ = AnimationsEnabled() ? (GetTickCount64() + 680) : 0;
    updateRevealAnim_.Snap(0.0f);
    if (AnimationsEnabled()) {
        QueryPerformanceCounter(&lastAnimQpc_);
        StartAnimTimer();
    }
    Invalidate();
    auto alive = aliveFlag_;
    HWND targetHwnd = hwnd_;
    std::thread([this, alive, targetHwnd]() {
        UpdateCheckResult r = AppUpdater::CheckLatestRelease();
        if (alive->load()) {
            {
                std::lock_guard<std::mutex> lk(updateMtx_);
                updateResult_ = std::move(r);
            }
            isCheckingUpdate_.store(false);
            if (targetHwnd) PostMessageW(targetHwnd, WM_APP_UPDATE_DONE, 0, 0);
        }
    }).detach();
}

void AppWindow::CloseModal() {
    if (modal_ == ModalType::None) return;
    if (!AnimationsEnabled() || !hwnd_ || !IsWindowVisible(hwnd_)) {
        FinishModalClose();
        Invalidate();
        return;
    }
    if (modalClosing_) return;
    if (modalSnapBuf_.empty()) CaptureModalSnapshot();
    DestroyModalEditControls();
    dropdown_.reset();
    hoverTip_.clear();
    modalClosing_ = true;
    // Interruptible symmetric spring back to 0.0 (inherits current velocity if cancelled mid-open!)
    if (!modalAnim_.initialized) modalAnim_.Snap(1.0f);
    modalAnim_.SetTarget(0.0f, true, 0.0025f);
    if (modalAnim_.active) {
        StartAnimTimer();
    } else {
        FinishModalClose();
    }
    Invalidate();
}

void AppWindow::SyncModalEditControls() {
    if (!hwnd_ || modal_ == ModalType::None) return;
    EnsureEditFont();
    float s = gfx_.DpiScale();
    auto px = [s](float dip) { return (int)std::lround(dip * s); };
    DWORD visFlag = modalAnim_.active ? 0u : WS_VISIBLE;

    if (modal_ == ModalType::DirAndGuide) {
        float mw = std::min(680.0f, winW_ - 48.0f);
        float mh = 510.0f;
        float mx = (winW_ - mw) * 0.5f;
        float my = (winH_ - mh) * 0.5f;
        float ex = mx + 32.0f, ey = my + 347.0f, ew = mw - 144.0f;
        if (!hEditPath_) {
            hEditPath_ = CreateWindowExW(0, L"EDIT", Utf8ToWide(core_.log_dir).c_str(),
                WS_CHILD | visFlag | ES_AUTOHSCROLL, px(ex), px(ey), px(ew), px(20), hwnd_, (HMENU)3001, GetModuleHandleW(nullptr), nullptr);
            SendMessageW(hEditPath_, WM_SETFONT, (WPARAM)hEditFont_, TRUE);
        } else {
            MoveWindow(hEditPath_, px(ex), px(ey), px(ew), px(20), TRUE);
        }
    } else if (modal_ == ModalType::Milestone) {
        float mw = 480.0f, mh = msUseNow_ ? 360.0f : 434.0f;
        float mx = (winW_ - mw) * 0.5f, my = (winH_ - mh) * 0.5f;
        float ex = mx + 32.0f, ew = mw - 64.0f;
        float yTitle = my + 91.0f;
        float yTime = my + 233.0f;
        float yNote = msUseNow_ ? (my + 233.0f) : (my + 299.0f);

        if (!hEditMsTitle_) {
            hEditMsTitle_ = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | visFlag | ES_AUTOHSCROLL,
                px(ex), px(yTitle), px(ew), px(20), hwnd_, (HMENU)3002, GetModuleHandleW(nullptr), nullptr);
            SendMessageW(hEditMsTitle_, WM_SETFONT, (WPARAM)hEditFont_, TRUE);
        } else {
            MoveWindow(hEditMsTitle_, px(ex), px(yTitle), px(ew), px(20), TRUE);
        }
        if (!hEditMsTime_) {
            hEditMsTime_ = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL,
                px(ex), px(yTime), px(ew), px(20), hwnd_, (HMENU)3003, GetModuleHandleW(nullptr), nullptr);
            SendMessageW(hEditMsTime_, WM_SETFONT, (WPARAM)hEditFont_, TRUE);
        }
        ShowWindow(hEditMsTime_, (!modalAnim_.active && !msUseNow_) ? SW_SHOW : SW_HIDE);
        if (!msUseNow_) MoveWindow(hEditMsTime_, px(ex), px(yTime), px(ew), px(20), TRUE);

        if (!hEditMsNote_) {
            hEditMsNote_ = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | visFlag | ES_AUTOHSCROLL,
                px(ex), px(yNote), px(ew), px(20), hwnd_, (HMENU)3004, GetModuleHandleW(nullptr), nullptr);
            SendMessageW(hEditMsNote_, WM_SETFONT, (WPARAM)hEditFont_, TRUE);
        } else {
            MoveWindow(hEditMsNote_, px(ex), px(yNote), px(ew), px(20), TRUE);
        }
    } else if (modal_ == ModalType::MatchNote) {
        float mw = 440.0f, mh = 276.0f;
        float mx = (winW_ - mw) * 0.5f, my = (winH_ - mh) * 0.5f;
        float ex = mx + 32.0f, ey = my + 89.0f, ew = mw - 64.0f;
        if (!hEditMsNote_) {
            hEditMsNote_ = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | visFlag | ES_AUTOHSCROLL,
                px(ex), px(ey), px(ew), px(20), hwnd_, (HMENU)3005, GetModuleHandleW(nullptr), nullptr);
            SendMessageW(hEditMsNote_, WM_SETFONT, (WPARAM)hEditFont_, TRUE);
        } else {
            MoveWindow(hEditMsNote_, px(ex), px(ey), px(ew), px(20), TRUE);
        }
    }
}

// ---------------- Win32 WndProc ----------------
LRESULT CALLBACK AppWindow::StaticWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    AppWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = reinterpret_cast<AppWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<AppWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    return self ? self->WndProc(msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT AppWindow::WndProc(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_NCCALCSIZE:
        if (wp == TRUE) {
            auto* ncp = reinterpret_cast<NCCALCSIZE_PARAMS*>(lp);
            if (IsZoomed(hwnd_)) {
                int fx = GetDpiMetric(hwnd_, SM_CXSIZEFRAME) + GetDpiMetric(hwnd_, SM_CXPADDEDBORDER);
                int fy = GetDpiMetric(hwnd_, SM_CYSIZEFRAME) + GetDpiMetric(hwnd_, SM_CXPADDEDBORDER);
                ncp->rgrc[0].left   += fx;
                ncp->rgrc[0].top    += fy;
                ncp->rgrc[0].right  -= fx;
                ncp->rgrc[0].bottom -= fy;
            }
            return 0;
        }
        break;
    case WM_NCACTIVATE:
        winActive_ = (wp != FALSE);
        if (!IsIconic(hwnd_)) {
            InvalidateDipRect(D2D1::RectF(0, 0, winW_, kTopBarH));
            return TRUE;
        }
        break;
    case WM_NCHITTEST: {
        POINT pt{ GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        ScreenToClient(hwnd_, &pt);
        RECT cr{};
        GetClientRect(hwnd_, &cr);
        float s = gfx_.DpiScale();
        float dx = pt.x / s;
        float dy = pt.y / s;
        bool zoomed = IsZoomed(hwnd_) != FALSE;

        if (!zoomed) {
            int bdr = std::max(5, (int)std::lround(6.0f * s));
            int topBdr = std::max(4, (int)std::lround(5.0f * s));
            bool onL = pt.x < bdr;
            bool onR = pt.x >= cr.right - bdr;
            bool onT = pt.y < topBdr;
            bool onB = pt.y >= cr.bottom - bdr;
            if (onT && onL) return HTTOPLEFT;
            if (onT && onR) return HTTOPRIGHT;
            if (onB && onL) return HTBOTTOMLEFT;
            if (onB && onR) return HTBOTTOMRIGHT;
            if (onT) return HTTOP;
            if (onB) return HTBOTTOM;
            if (onL) return HTLEFT;
            if (onR) return HTRIGHT;
        }

        if (dy >= 0.0f && dy < kTitleBarH) {
            if (dx >= winW_ - 46.0f) return HTCLOSE;
            if (dx >= winW_ - 92.0f) return HTMAXBUTTON; // Enables native Win11 Snap Layouts flyout!
            if (dx >= winW_ - 138.0f) return HTMINBUTTON;
            return HTCAPTION;
        }
        return HTCLIENT;
    }
    case WM_NCMOUSEMOVE: {
        int want = (wp == HTMINBUTTON) ? 1 : ((wp == HTMAXBUTTON) ? 2 : ((wp == HTCLOSE) ? 3 : 0));
        if (!trackingNcLeave_) {
            TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE | TME_NONCLIENT, hwnd_, 0 };
            TrackMouseEvent(&tme);
            trackingNcLeave_ = true;
        }
        if (want != ncHoverBtn_) {
            ncHoverBtn_ = want;
            InvalidateDipRect(D2D1::RectF(winW_ - 142.0f, 0.0f, winW_, kTitleBarH));
        }
        if (!hoverTip_.empty()) {
            hoverTip_.clear();
            Invalidate();
        }
        break;
    }
    case WM_NCMOUSELEAVE:
        trackingNcLeave_ = false;
        if (ncHoverBtn_ != 0 || ncPressedBtn_ != 0) {
            ncHoverBtn_ = 0;
            ncPressedBtn_ = 0;
            InvalidateDipRect(D2D1::RectF(winW_ - 142.0f, 0.0f, winW_, kTitleBarH));
        }
        return 0;
    case WM_NCLBUTTONDOWN:
        if (wp == HTMINBUTTON || wp == HTMAXBUTTON || wp == HTCLOSE) {
            ncPressedBtn_ = (wp == HTMINBUTTON) ? 1 : ((wp == HTMAXBUTTON) ? 2 : 3);
            InvalidateDipRect(D2D1::RectF(winW_ - 142.0f, 0.0f, winW_, kTitleBarH));
            return 0;
        }
        break;
    case WM_NCLBUTTONUP:
        if (wp == HTMINBUTTON || wp == HTMAXBUTTON || wp == HTCLOSE) {
            int btn = (wp == HTMINBUTTON) ? 1 : ((wp == HTMAXBUTTON) ? 2 : 3);
            int wasPressed = ncPressedBtn_;
            ncPressedBtn_ = 0;
            InvalidateDipRect(D2D1::RectF(winW_ - 142.0f, 0.0f, winW_, kTitleBarH));
            if (wasPressed == btn) {
                if (btn == 1) ShowWindow(hwnd_, SW_MINIMIZE);
                else if (btn == 2) ShowWindow(hwnd_, IsZoomed(hwnd_) ? SW_RESTORE : SW_MAXIMIZE);
                else if (btn == 3) PostMessageW(hwnd_, WM_CLOSE, 0, 0);
            }
            return 0;
        }
        break;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC dc = BeginPaint(hwnd_, &ps);
        RenderFrame(dc, &ps.rcPaint);
        EndPaint(hwnd_, &ps);
        return 0;
    }
    case WM_SIZE:
        if (wp == SIZE_MINIMIZED) {
            SnapAllAnimations();
            gfx_.ReleaseSurface();
            _heapmin();
            HeapCompact(GetProcessHeap(), 0);
            SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
            return 0;
        }
        SnapAllAnimations();
        if (modal_ != ModalType::None) SyncModalEditControls();
        Invalidate();
        return 0;
    case WM_SETTINGCHANGE:
        systemAnimEnabled_ = QuerySystemAnimationsEnabled();
        if (!AnimationsEnabled()) SnapAllAnimations();
        return 0;
    case WM_SETCURSOR:
        // Only handle cursor for our own main HWND; let child EDIT controls natively show IDC_IBEAM!
        if (reinterpret_cast<HWND>(wp) == hwnd_) {
            WORD ht = LOWORD(lp);
            if (ht == HTCLIENT) {
                LPCWSTR cur = cursorKind_ == 2 ? IDC_IBEAM : (cursorKind_ == 1 ? IDC_HAND : IDC_ARROW);
                SetCursor(LoadCursorW(nullptr, cur));
                return TRUE;
            }
            if (ht == HTMINBUTTON || ht == HTMAXBUTTON || ht == HTCLOSE) {
                SetCursor(LoadCursorW(nullptr, IDC_HAND));
                return TRUE;
            }
            if (ht == HTCAPTION) {
                SetCursor(LoadCursorW(nullptr, IDC_ARROW));
                return TRUE;
            }
        }
        break;
    case WM_GETMINMAXINFO: {
        auto* mmi = reinterpret_cast<MINMAXINFO*>(lp);
        float s = gfx_.DpiScale();
        LONG minW = (LONG)std::lround(1040.0f * s);
        LONG minH = (LONG)std::lround(652.0f * s);
        // Clamp to current monitor work area so tiny displays never get an oversized window
        HMONITOR hMon = hwnd_ ? MonitorFromWindow(hwnd_, MONITOR_DEFAULTTONEAREST) : nullptr;
        if (hMon) {
            MONITORINFO mi{};
            mi.cbSize = sizeof(mi);
            if (GetMonitorInfoW(hMon, &mi)) {
                LONG maxW = std::max<LONG>(640, (mi.rcWork.right - mi.rcWork.left) - 16);
                LONG maxH = std::max<LONG>(480, (mi.rcWork.bottom - mi.rcWork.top) - 16);
                if (minW > maxW) minW = maxW;
                if (minH > maxH) minH = maxH;
            }
        }
        mmi->ptMinTrackSize.x = minW;
        mmi->ptMinTrackSize.y = minH;
        return 0;
    }
    case WM_DPICHANGED: {
        UINT dpi = HIWORD(wp);
        if (dpi >= 72 && dpi <= 480) {
            gfx_.OnDpiChanged(hwnd_, dpi / 96.0f);
            if (hEditFont_) { DeleteObject(hEditFont_); hEditFont_ = nullptr; }
            if (modal_ != ModalType::None) SyncModalEditControls();
        }
        RECT* prc = reinterpret_cast<RECT*>(lp);
        SetWindowPos(hwnd_, nullptr, prc->left, prc->top, prc->right - prc->left, prc->bottom - prc->top, SWP_NOZORDER | SWP_NOACTIVATE);
        Invalidate();
        return 0;
    }
    case WM_CTLCOLOREDIT: {
        HDC hdc = reinterpret_cast<HDC>(wp);
        COLORREF bg = isLight_ ? RGB(255, 255, 255) : RGB(19, 23, 32);
        COLORREF fg = isLight_ ? RGB(17, 24, 39) : RGB(236, 239, 244);
        SetBkColor(hdc, bg);
        SetTextColor(hdc, fg);
        if (!hEditBgBrush_) hEditBgBrush_ = CreateSolidBrush(bg);
        return reinterpret_cast<LRESULT>(hEditBgBrush_);
    }
    case WM_TIMER:
        if (wp == TIMER_TOAST) {
            KillTimer(hwnd_, TIMER_TOAST);
            if (!toastMsg_.empty()) {
                toastExiting_ = true;
                toastAnim_.Start(toastAnim_.value, 0.0f, 0.18f, EaseKind::ModalExit, AnimationsEnabled());
                if (toastAnim_.active) {
                    StartAnimTimer();
                } else {
                    D2D1_RECT_F oldRect = toastRect_;
                    oldRect.top -= 12.0f; oldRect.bottom += 12.0f;
                    toastMsg_.clear();
                    toastExiting_ = false;
                    toastRect_ = {};
                    InvalidateDipRect(oldRect);
                }
            }
        } else if (wp == TIMER_INIT_SYNC) {
            KillTimer(hwnd_, TIMER_INIT_SYNC);
            StartBackgroundSync(false, false);
        } else if (wp == TIMER_ANIM) {
            OnAnimTimer();
        } else if (wp == TIMER_BTN_CONFIRM) {
            KillTimer(hwnd_, TIMER_BTN_CONFIRM);
            btnFb_.BeginConfirmFadeOut(AnimationsEnabled());
            if (btnFb_.HasActive()) StartAnimTimer();
            else Invalidate();
        }
        return 0;
    case WM_APP_SYNC_DONE: {
        if (asyncSyncResult_.matches_added > 0 || asyncSyncResult_.files_parsed > 0 || !currentMatch_) {
            ReloadAllData(true);
        }
        _heapmin();
        HeapCompact(GetProcessHeap(), 0);
        SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
        if (pendingToastAfterSync_) {
            if (asyncSyncResult_.matches_added > 0) ShowToast("已同步 " + std::to_string(asyncSyncResult_.matches_added) + " 局新记录");
            else ShowToast("已是最新日志");
            pendingToastAfterSync_ = false;
        }
        Invalidate();
        return 0;
    }
    case WM_APP_UPDATE_DONE:
        if (!updateSpinActive_) {
            updateRevealAnim_.Snap(1.0f);
            Invalidate();
        } else if (AnimationsEnabled()) {
            StartAnimTimer();
        }
        return 0;
    case WM_APP_DIAG_DONE:
        {
            std::lock_guard<std::mutex> lk(diagMtx_);
            if (hasCachedDiag_) modalDiag_ = cachedDiag_;
        }
        if (modal_ == ModalType::DirAndGuide && !modalAnim_.active && !modalClosing_) {
            Invalidate();
        }
        return 0;
    case WM_APP_ANIM_TICK:
        animTickPending_.store(false);
        OnAnimTimer();
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(wp) != WA_INACTIVE && enableAsyncSync_ && !inNativeDialog_) {
            if (GetTickCount64() - lastAutoSyncTick_ > 15000) {
                StartBackgroundSync(false, false);
            }
        }
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) {
            if (dropdown_) { dropdown_.reset(); Invalidate(); }
            else if (modal_ != ModalType::None) CloseModal();
        } else if (modal_ == ModalType::None && !dropdown_) {
            float viewH = std::max(1.0f, winH_ - kTopBarH);
            float maxScroll = std::max(0.0f, contentHeight_ - viewH);
            if (maxScroll > 1.0f) {
                float baseY = scrollAnim_.active ? scrollAnim_.target : scrollY_;
                if (wp == VK_DOWN) ScrollToSmooth(baseY + 72.0f);
                else if (wp == VK_UP) ScrollToSmooth(baseY - 72.0f);
                else if (wp == VK_NEXT) ScrollToSmooth(baseY + std::max(144.0f, viewH * 0.82f));
                else if (wp == VK_PRIOR) ScrollToSmooth(baseY - std::max(144.0f, viewH * 0.82f));
                else if (wp == VK_HOME) ScrollToSmooth(0.0f);
                else if (wp == VK_END) ScrollToSmooth(maxScroll);
            }
        }
        return 0;
    case WM_MOUSEMOVE: {
        if (ncHoverBtn_ != 0 || ncPressedBtn_ != 0) {
            ncHoverBtn_ = 0;
            ncPressedBtn_ = 0;
            InvalidateDipRect(D2D1::RectF(winW_ - 142.0f, 0.0f, winW_, kTitleBarH));
        }
        if (!trackingLeave_) {
            TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, hwnd_, 0 };
            TrackMouseEvent(&tme);
            trackingLeave_ = true;
        }
        float x = (float)GET_X_LPARAM(lp) / gfx_.DpiScale();
        float y = (float)GET_Y_LPARAM(lp) / gfx_.DpiScale();
        mouseX_ = x; mouseY_ = y;

        if (draggingMainScroll_) {
            float viewH = std::max(1.0f, winH_ - kTopBarH);
            float maxScroll = std::max(0.0f, contentHeight_ - viewH);
            float trackSpan = std::max(1.0f, (mainScrollTrack_.bottom - mainScrollTrack_.top) - (mainScrollThumb_.bottom - mainScrollThumb_.top));
            float raw = std::clamp(mainScrollStart_ + ((y - mainScrollDragY_) / trackSpan) * maxScroll, 0.0f, maxScroll);
            float s = gfx_.DpiScale();
            scrollY_ = std::round(raw * s) / s;
            scrollAnim_.Snap(scrollY_);
            UpdateBackToTopVisibility();
            Invalidate();
            return 0;
        }

        bool chartChanged = false;
        if (modal_ == ModalType::None && !dropdown_ && activeTab_ == "trends") {
            if (trendChart_.OnMouseMove(x, y)) chartChanged = true;
        }

        std::string newHover, newTip;
        D2D1_RECT_F newRect{};
        bool clickable = false;
        bool hasOverlay = dropdown_.has_value() || modal_ != ModalType::None;
        for (int i = (int)hits_.size() - 1; i >= 0; i--) {
            if (hasOverlay && !hits_[(size_t)i].is_overlay) continue;
            if (PtInRectF(hits_[(size_t)i].rect, x, y)) {
                newHover = hits_[(size_t)i].id;
                newRect = hits_[(size_t)i].rect;
                newTip = hits_[(size_t)i].tooltip;
                clickable = static_cast<bool>(hits_[(size_t)i].on_click);
                break;
            }
        }
        int wantCur = 0;
        if (newHover.rfind("editbox_", 0) == 0) {
            wantCur = 2; // IDC_IBEAM over outer padding of modal text boxes
        } else if (clickable ||
                   (modal_ == ModalType::None && !dropdown_ && activeTab_ == "trends" && trendChart_.HasHover()) ||
                   (modal_ == ModalType::None && !dropdown_ && PtInRectF(mainScrollTrack_, x, y))) {
            wantCur = 1; // IDC_HAND
        }
        if (wantCur != cursorKind_) {
            cursorKind_ = wantCur;
            LPCWSTR cur = cursorKind_ == 2 ? IDC_IBEAM : (cursorKind_ == 1 ? IDC_HAND : IDC_ARROW);
            SetCursor(LoadCursorW(nullptr, cur));
        }
        bool tipChanged = (newTip != hoverTip_);
        bool hovChanged = (newHover != hoverId_);
        if (tipChanged) {
            prevHoverId_ = hoverId_;
            prevHoverRect_ = hoverRect_;
            hoverId_ = newHover;
            hoverRect_ = newRect;
            hoverTip_ = newTip;
            if (hovChanged) {
                hoverAnim_.Start(0.0f, 1.0f, 0.16f, EaseKind::OutExpo, AnimationsEnabled());
                if (hoverAnim_.active) StartAnimTimer();
            }
            Invalidate();
        } else {
            if (chartChanged) {
                D2D1_RECT_F oldTip = chartTipRect_;
                D2D1_RECT_F newTip = ComputeChartTooltipRect(winW_, winH_);
                chartTipRect_ = newTip;
                InvalidateDipRect(trendChart_.LastBounds());
                if (oldTip.right > oldTip.left) {
                    oldTip.top -= 2.0f; oldTip.bottom += 6.0f;
                    InvalidateDipRect(oldTip);
                }
                if (newTip.right > newTip.left) {
                    newTip.top -= 2.0f; newTip.bottom += 6.0f;
                    InvalidateDipRect(newTip);
                }
            }
            if (hovChanged) {
                prevHoverId_ = hoverId_;
                prevHoverRect_ = hoverRect_;
                hoverId_ = newHover;
                hoverRect_ = newRect;
                hoverAnim_.Start(0.0f, 1.0f, 0.16f, EaseKind::OutExpo, AnimationsEnabled());
                if (hoverAnim_.active) StartAnimTimer();
                InvalidateDipRect(prevHoverRect_);
                InvalidateDipRect(hoverRect_);
            }
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        trackingLeave_ = false;
        cursorKind_ = 0;
        if (!pressedId_.empty()) {
            D2D1_RECT_F pr = pressedRect_;
            pressedId_.clear();
            pressedRect_ = {};
            InvalidateDipRect(pr);
        }
        if (!hoverTip_.empty()) {
            prevHoverId_ = hoverId_;
            prevHoverRect_ = hoverRect_;
            hoverId_.clear();
            hoverRect_ = {};
            hoverTip_.clear();
            trendChart_.OnMouseLeave();
            chartTipRect_ = {};
            Invalidate();
        } else {
            if (trendChart_.OnMouseLeave()) {
                InvalidateDipRect(trendChart_.LastBounds());
                InvalidateDipRect(chartTipRect_);
                chartTipRect_ = {};
            }
            if (!hoverId_.empty()) {
                prevHoverId_ = hoverId_;
                prevHoverRect_ = hoverRect_;
                hoverId_.clear();
                hoverRect_ = {};
                hoverAnim_.Start(0.0f, 1.0f, 0.16f, EaseKind::OutExpo, AnimationsEnabled());
                if (hoverAnim_.active) StartAnimTimer();
                InvalidateDipRect(prevHoverRect_);
            }
        }
        return 0;
    case WM_LBUTTONDOWN: {
        float x = (float)GET_X_LPARAM(lp) / gfx_.DpiScale();
        float y = (float)GET_Y_LPARAM(lp) / gfx_.DpiScale();

        // Main scrollbar drag
        if (modal_ == ModalType::None && !dropdown_ && PtInRectF(mainScrollTrack_, x, y)) {
            draggingMainScroll_ = true;
            mainScrollDragY_ = y;
            mainScrollStart_ = scrollY_;
            SetCapture(hwnd_);
            return 0;
        }

        // Hit zones (overlay priority) — tactile pressed feedback on mouse-down, invoke on release
        bool hasOverlay = dropdown_.has_value() || modal_ != ModalType::None;
        for (int i = (int)hits_.size() - 1; i >= 0; i--) {
            if (hasOverlay && !hits_[(size_t)i].is_overlay) continue;
            if (PtInRectF(hits_[(size_t)i].rect, x, y)) {
                if (hits_[(size_t)i].on_click) {
                    pressedId_ = hits_[(size_t)i].id;
                    pressedRect_ = hits_[(size_t)i].rect;
                    btnFb_.OnPressDown(pressedId_, pressedRect_, AnimationsEnabled());
                    if (btnFb_.HasActive()) StartAnimTimer();
                    InvalidateDipRect(pressedRect_);
                    SetCapture(hwnd_);
                }
                return 0;
            }
        }

        if (dropdown_) {
            dropdown_.reset();
            ddOpenAnim_.Snap(0.0f);
            Invalidate();
            return 0;
        }
        if (modal_ != ModalType::None) {
            // Prevent accidental dismiss when clicking outside modal card — user must click × / 取消 / 关闭 / Esc
            return 0;
        }

        if (modal_ == ModalType::None && activeTab_ == "trends") {
            int clickedId = -1;
            if (trendChart_.OnMouseDown(x, y, clickedId)) {
                SetCapture(hwnd_);
                Invalidate();
                return 0;
            }
            if (clickedId > 0) {
                LoadReportData(clickedId);
                SwitchTab("report");
                return 0;
            }
        }
        return 0;
    }
    case WM_LBUTTONUP: {
        float x = (float)GET_X_LPARAM(lp) / gfx_.DpiScale();
        float y = (float)GET_Y_LPARAM(lp) / gfx_.DpiScale();
        if (draggingMainScroll_) {
            draggingMainScroll_ = false;
            ReleaseCapture();
        }
        if (trendChart_.OnMouseUp()) {
            ReleaseCapture();
            Invalidate();
        }
        if (!pressedId_.empty()) {
            std::string pid = pressedId_;
            D2D1_RECT_F pr = pressedRect_;
            pressedId_.clear();
            pressedRect_ = {};
            btnFb_.OnPressRelease(AnimationsEnabled());
            if (btnFb_.HasActive()) StartAnimTimer();
            if (GetCapture() == hwnd_) ReleaseCapture();
            InvalidateDipRect(pr);
            bool hasOverlay = dropdown_.has_value() || modal_ != ModalType::None;
            for (int i = (int)hits_.size() - 1; i >= 0; i--) {
                if (hasOverlay && !hits_[(size_t)i].is_overlay) continue;
                if (hits_[(size_t)i].id == pid && PtInRectF(hits_[(size_t)i].rect, x, y)) {
                    lastClickRect_ = hits_[(size_t)i].rect;
                    auto cb = hits_[(size_t)i].on_click;
                    if (cb) cb();
                    break;
                }
            }
        }
        return 0;
    }
    case WM_CAPTURECHANGED:
        if (!pressedId_.empty()) {
            D2D1_RECT_F pr = pressedRect_;
            pressedId_.clear();
            pressedRect_ = {};
            btnFb_.OnPressRelease(AnimationsEnabled());
            if (btnFb_.HasActive()) StartAnimTimer();
            InvalidateDipRect(pr);
        }
        draggingMainScroll_ = false;
        return 0;
    case WM_RBUTTONUP: {
        if (modal_ != ModalType::None || dropdown_) return 0;
        float x = (float)GET_X_LPARAM(lp) / gfx_.DpiScale();
        float y = (float)GET_Y_LPARAM(lp) / gfx_.DpiScale();
        for (int i = (int)hits_.size() - 1; i >= 0; i--) {
            if (hits_[(size_t)i].is_overlay) continue;
            if (PtInRectF(hits_[(size_t)i].rect, x, y) && hits_[(size_t)i].on_right_click) {
                auto cb = hits_[(size_t)i].on_right_click;
                cb();
                return 0;
            }
        }
        return 0;
    }
    case WM_MOUSEWHEEL: {
        int delta = GET_WHEEL_DELTA_WPARAM(wp);
        POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        ScreenToClient(hwnd_, &pt);
        float x = pt.x / gfx_.DpiScale();
        float y = pt.y / gfx_.DpiScale();

        if (dropdown_) {
            float maxS = std::max(0.0f, (float)dropdown_->options.size() * 32.0f + 8.0f - 300.0f);
            float baseS = ddScrollAnim_.active ? ddScrollAnim_.target : dropdown_->scroll_y;
            float nextS = std::clamp(baseS - (delta > 0 ? 52.0f : -52.0f), 0.0f, maxS);
            if (!ddScrollAnim_.initialized) ddScrollAnim_.Snap(dropdown_->scroll_y);
            ddScrollAnim_.SetTarget(nextS, AnimationsEnabled());
            if (ddScrollAnim_.active) {
                StartAnimTimer();
            } else {
                dropdown_->scroll_y = nextS;
                InvalidateDipRect(dropdownPopupRect_);
            }
            return 0;
        }
        if (modal_ != ModalType::None) return 0;

        if (activeTab_ == "trends" && trendChart_.OnMouseWheel(x, y, delta)) {
            Invalidate();
            return 0;
        }

        float baseY = scrollAnim_.active ? scrollAnim_.target : scrollY_;
        float step = (delta > 0 ? 100.0f : -100.0f);
        ScrollToSmooth(baseY - step);
        return 0;
    }
    case WM_DESTROY:
        ShutdownVsyncThread();
        ReleaseThemeRippleBuffers();
        ReleaseTabPushBuffers();
        ReleaseModalSnapshot();
        ReleaseFabBgBuffer();
        DestroyModalEditControls();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd_, msg, wp, lp);
}

} // namespace cs2log
