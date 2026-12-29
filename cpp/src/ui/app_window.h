#pragma once
#include "../core/app_core.h"
#include "../core/updater.h"
#include "../gfx/d2d_engine.h"
#include "../gfx/theme.h"
#include "button_feedback.h"
#include "motion.h"
#include "trend_chart.h"

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace cs2log {

struct SelectOption {
    std::string value;
    std::string label;
};

struct HitZone {
    D2D1_RECT_F rect{};
    std::string id;
    std::string tooltip;
    std::function<void()> on_click;
    bool is_overlay = false;
    std::function<void()> on_right_click;
};

struct OpenDropdown {
    std::string key;
    D2D1_RECT_F anchor{};
    std::vector<SelectOption> options;
    std::string selected;
    std::function<void(const std::string&)> on_pick;
    float scroll_y = 0.0f;
};

enum class ModalType { None, DirAndGuide, Milestone, MatchNote, AboutUpdate };

inline constexpr float kTitleBarH = 32.0f;
inline constexpr float kNavBarH = 54.0f;
inline constexpr float kTopBarH = kTitleBarH + kNavBarH;
inline constexpr float kMatchesStickyTriggerY = 98.0f;
inline constexpr float kMatchesStickyHdrH = 33.0f;

class AppWindow {
public:
    AppWindow(AppCore& core, bool enableAsyncSync);
    ~AppWindow();

    bool Create(HINSTANCE hInst, bool showWindow, bool isLight);
    int RunMessageLoop();
    HWND Handle() const { return hwnd_; }

    // Programmatic control for automated testing & capture
    void SwitchTab(const std::string& tab);
    void SetTheme(bool light, bool persist);
    void SetProExpanded(bool expanded);
    void SetTrendChartBar(bool isBar, bool persist);
    void OpenDirModal();
    void OpenMilestoneModal(const Milestone* editMs = nullptr);
    void OpenMatchNoteModal(const MatchRecord& m);
    void OpenMatchNoteModalById(int matchId);
    void OpenAboutModal();
    void StartUpdateCheck();
    void SubmitMatchNote(bool clearNote = false);
    void CloseModal();
    void ScrollTo(float y);
    void ScrollToSmooth(float targetY);
    bool CaptureToPng(const std::string& outPath);
    bool AuditLayoutInvariants(std::string& reportOut);
    void RunStressStep(int iter);

    // Public helpers used by app_pages.cpp
    void RenderReportPage(D2DEngine& gfx, const Palette& p, float x0, float cw, float& y);
    void RenderTrendsPage(D2DEngine& gfx, const Palette& p, float x0, float cw, float& y);
    void RenderMatchesPage(D2DEngine& gfx, const Palette& p, float x0, float cw, float& y);
    void RenderModal(D2DEngine& gfx, const Palette& p, float W, float H);
    D2D1_RECT_F ComputeModalTargetRect(ModalType type, float W, float H) const;
    void RenderModalCardContent(D2DEngine& gfx, const Palette& p, D2D1_RECT_F cardRect, bool forSnapshot);

    // Shared widget painters
    void RegisterHit(D2D1_RECT_F r, const std::string& id, std::function<void()> onClick,
                     const std::string& tip = "", bool overlay = false,
                     std::function<void()> onRightClick = nullptr);
    bool IsHovered(const std::string& id) const { return hoverId_ == id; }
    void DrawButton(D2DEngine& gfx, const Palette& p, D2D1_RECT_F r, const std::string& id,
                    const std::string& text, bool primary, std::function<void()> onClick,
                    const std::string& tip = "", bool overlay = false, bool active = false);
    float MeasureSegGroupWidth(D2DEngine& gfx, const std::vector<SelectOption>& opts);
    void DrawSegGroup(D2DEngine& gfx, const Palette& p, float x, float y, float h,
                      const std::vector<SelectOption>& opts, const std::string& activeVal,
                      const std::string& idPrefix, std::function<void(const std::string&)> onPick,
                      const std::vector<std::string>* tips = nullptr, bool overlay = false);
    void DrawDropdownBtn(D2DEngine& gfx, const Palette& p, D2D1_RECT_F r, const std::string& key,
                         const std::vector<SelectOption>& opts, const std::string& curVal,
                         std::function<void(const std::string&)> onPick, bool overlay = false);
    void DrawCheckbox(D2DEngine& gfx, const Palette& p, float x, float y, const std::string& id,
                      const std::string& label, bool checked, std::function<void()> onToggle, bool overlay = false);
    void ShowToast(const std::string& msg);
    void TriggerButtonConfirm(const std::string& id, const std::string& label, D2D1_RECT_F r);
    void CopyToClipboard(const std::string& utf8);
    void SaveShareCardDialog();
    void BrowseDirDialog();
    void StartBackgroundSync(bool force, bool showToastOnDone);

    // Data refresh helpers
    void ReloadAllData(bool preserveSelection = false);
    void LoadReportData(const std::optional<int>& matchId);
    void SyncTrendFilters(const std::string& changedField);
    void LoadTrendsData();
    void LoadAbCompareData();
    void SyncMatchFilters(const std::string& changedField);
    void LoadMatchesData();
    void SortMatchesCache();
    void Invalidate();

private:
    static LRESULT CALLBACK StaticWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT WndProc(UINT msg, WPARAM wp, LPARAM lp);
    void ApplyTitleBarTheme();
    void RenderFrame(HDC paintDc, const RECT* dirtyRc = nullptr);
    void InvalidateDipRect(D2D1_RECT_F r);
    bool RunOutOfProcessPicker(const std::wstring& pickerArgs, std::string& pathOut);
    void RenderTopBar(D2DEngine& gfx, const Palette& p, float W);
    void RenderWindowCaptionButtons(D2DEngine& gfx, const Palette& p, float W);
    void RenderDropdownPopup(D2DEngine& gfx, const Palette& p, float W, float H);
    void RenderBackToTopButton(D2DEngine& gfx, const Palette& p, float W, float H);
    void RenderTooltip(D2DEngine& gfx, const Palette& p, float W, float H);
    void RenderToast(D2DEngine& gfx, const Palette& p, float W, float H);
    float MatchesStickyHeaderH() const;
    void UpdateBackToTopVisibility();
    void ReleaseFabBgBuffer();
    D2D1_RECT_F ComputeBackToTopCapRect(float W, float H) const;
    D2D1_RECT_F ComputeChartTooltipRect(float W, float H) const;
    void StartThemeRipple(bool light, bool persist, float originX, float originY);
    void ReleaseThemeRippleBuffers();
    void ReleaseTabPushBuffers();
    void CaptureModalSnapshot();
    void ReleaseModalSnapshot();
    void FinishModalClose();
    void TriggerChartEnterAnim();
    void SetModalEditVisibility(bool visible);

    // Demand-only 180Hz DwmFlush VSync motion engine (0.0% idle CPU, <1 KB idle RAM)
    bool AnimationsEnabled() const { return animEnabled_ && systemAnimEnabled_; }
    void EnsureVsyncThread();
    void ShutdownVsyncThread();
    void StartAnimTimer();
    void StopAnimTimer();
    void OnAnimTimer();
    void SnapAllAnimations();
    float ButtonHoverProgress(const std::string& id) const;

    struct SegAnim {
        Spring1D x;
        Spring1D w;
        D2D1_RECT_F bounds{};
        std::string last_val;
    };

    // Native EDIT helpers for IME Chinese text input inside modals
    void SyncModalEditControls();
    void DestroyModalEditControls();
    void EnsureEditFont();
    std::string GetEditTextUtf8(HWND hEdit);
    void SetEditTextUtf8(HWND hEdit, const std::string& s);

    AppCore& core_;
    bool enableAsyncSync_ = false;
    D2DEngine gfx_;
    HWND hwnd_ = nullptr;
    bool isLight_ = false;
    float winW_ = 1140.0f;
    float winH_ = 740.0f;

    // Navigation & global state
    std::string activeTab_ = "report"; // report | trends | matches
    std::string steamId_;
    std::vector<SelectOption> accountOpts_;
    float scrollY_ = 0.0f;
    float contentHeight_ = 0.0f;
    bool draggingMainScroll_ = false;
    float mainScrollDragY_ = 0.0f;
    float mainScrollStart_ = 0.0f;
    D2D1_RECT_F mainScrollTrack_{};
    D2D1_RECT_F mainScrollThumb_{};

    // Report tab state
    std::optional<int> latestMatchId_;
    std::optional<MatchRecord> currentMatch_;
    std::vector<MatchRecord> recentMatches_;
    bool proExpanded_ = false;
    std::string vprofMetric_ = "max1s_p50_ms";

    // Trends (统计) tab state
    std::string trMap_;
    std::string trMode_ = "online";
    std::string trDuration_ = "ge1m";
    std::string trDays_ = "30";
    bool trModeDefaultApplied_ = false;
    std::vector<SelectOption> trMapOpts_;
    std::vector<SelectOption> trModeOpts_;
    std::vector<SelectOption> trDurationOpts_;
    std::vector<SelectOption> trDaysOpts_;
    std::vector<MatchRecord> trendMatches_;
    std::vector<Milestone> milestones_;
    std::vector<ServerStatRow> serverStats_;
    TrendChart trendChart_;
    int abMilestoneId_ = 0;
    std::string abWindow_ = "14";
    std::optional<AbCompareResult> abResult_;
    std::string abCaption_;
    std::string abSnapshotSummary_;
    std::string abSnapshotTip_;

    // Matches (对局) tab state
    struct MatchesSummary {
        int count = 0;
        double avg_fps = 0.0;
        double avg_p1 = 0.0;
        double avg_p01 = 0.0;
        int p01_count = 0;
        int anomaly_count = 0;
    };
    struct MatchRowDisplay {
        bool formatted = false;
        std::string vals[11];
        std::string rid;
        std::string note_btn_id;
        std::string note_tip;
        std::string st_level;
        int p01_sev = 0;
        bool gap_is_zero = false;
        bool has_user_note = false;
        bool has_eff_note = false;
    };
    std::string mMap_;
    std::string mMode_;
    std::string mDuration_ = "ge1m";
    std::string mNote_;
    bool mAnomalyOnly_ = false;
    std::vector<SelectOption> mMapOpts_;
    std::vector<SelectOption> mModeOpts_;
    std::vector<SelectOption> mDurationOpts_;
    std::vector<SelectOption> mNoteOpts_;
    std::vector<MatchRecord> allMatches_;
    std::vector<size_t> matchOrder_;
    std::vector<MatchRowDisplay> matchRowCache_;
    MatchesSummary matchesSummary_{};
    std::string matchSortField_ = "ended_at";
    bool matchSortDesc_ = true;
    int matchesDisplayLimit_ = 250;

    // Interaction & overlays
    std::vector<HitZone> hits_;
    std::string hoverId_;
    std::string prevHoverId_;
    D2D1_RECT_F hoverRect_{};
    D2D1_RECT_F prevHoverRect_{};
    std::string pressedId_;
    D2D1_RECT_F pressedRect_{};
    std::string hoverTip_;
    int cursorKind_ = 0; // 0=arrow, 1=hand, 2=ibeam
    bool trackingLeave_ = false;
    bool trackingNcLeave_ = false;
    bool winActive_ = true;
    int ncHoverBtn_ = 0;   // 0=none, 1=min, 2=max, 3=close
    int ncPressedBtn_ = 0;
    bool trendsLoaded_ = false;
    bool matchesLoaded_ = false;
    bool inNativeDialog_ = false;
    float mouseX_ = 0.0f, mouseY_ = 0.0f;
    std::optional<OpenDropdown> dropdown_;
    D2D1_RECT_F dropdownPopupRect_{};
    std::string toastMsg_;
    D2D1_RECT_F toastRect_{};
    D2D1_RECT_F chartTipRect_{};

    // Motion state (demand-only DwmFlush VSync thread, 0% idle CPU)
    bool animEnabled_ = true;
    bool systemAnimEnabled_ = true;
    bool animTimerActive_ = false;
    std::atomic<bool> animRunning_{false};
    std::atomic<bool> animThreadStop_{false};
    std::atomic<bool> animTickPending_{false};
    std::atomic<ULONGLONG> animTickPostedMs_{0};
    HANDLE animWakeEvt_ = nullptr;
    std::thread animThread_;
    LARGE_INTEGER qpcFreq_{};
    LARGE_INTEGER lastAnimQpc_{};
    Spring1D tabIndX_;
    Spring1D tabIndW_;
    D2D1_RECT_F tabBarDirtyRect_{};
    std::unordered_map<std::string, SegAnim> segAnims_;
    Spring1D scrollAnim_;
    Spring1D ddScrollAnim_;
    Spring1D ddOpenAnim_;
    Tween hoverAnim_;
    Tween toastAnim_;
    bool toastExiting_ = false;
    Spring1D proAnim_;
    float proElapsed_ = -1.0f;
    float proFullHeight_ = 410.0f;
    float chartEnterElapsed_ = -1.0f;
    Spring1D modalAnim_;
    bool modalClosing_ = false;
    D2D1_RECT_F modalOriginRect_{};
    D2D1_RECT_F modalTargetRect_{};
    D2D1_RECT_F lastClickRect_{};
    std::vector<uint8_t> modalSnapBuf_;
    int modalSnapW_ = 0, modalSnapH_ = 0, modalSnapStride_ = 0;
    Tween themeRippleAnim_;
    float themeRippleX_ = 0.0f;
    float themeRippleY_ = 0.0f;
    float themeRippleMaxR_ = 0.0f;
    std::vector<uint8_t> themeOldBuf_;
    std::vector<uint8_t> themeNewBuf_;
    int themeSnapW_ = 0, themeSnapH_ = 0, themeSnapStride_ = 0;

    // Directional horizontal tab push ("推箱子" 180Hz scanline compositor, 0 bytes idle RAM)
    Spring1D tabPushAnim_;
    int tabPushDir_ = 1;
    std::vector<uint8_t> tabOldBuf_;
    std::vector<uint8_t> tabNewBuf_;
    int tabSnapW_ = 0, tabSnapH_ = 0, tabSnapStride_ = 0;

    // In-place 180Hz ScrollViewport cache state (0 bytes extra RAM, 0.4ms/frame scroll)
    bool scrollCacheValid_ = false;
    std::string scrollCacheTab_;
    bool scrollCacheLight_ = false;
    int scrollCacheW_ = 0, scrollCacheH_ = 0;
    int scrollCacheScrollPhysY_ = 0;
    int scrollCacheStickyPhysH_ = 0;

    // Floating Back-to-Top button state (~8 KB backing strip only while scrolled, 0 bytes at top)
    Spring1D backToTopAnim_;
    bool backToTopTarget_ = false;
    D2D1_RECT_F backToTopDirtyRect_{};
    bool fabBgValid_ = false;
    int fabBgX_ = 0, fabBgY_ = 0, fabBgW_ = 0, fabBgH_ = 0;
    std::vector<uint8_t> fabBgBuf_;

    // Modal state
    ModalType modal_ = ModalType::None;
    LogDiagnostics modalDiag_;
    std::string modalError_;
    int editMilestoneId_ = 0;
    bool msUseNow_ = true;
    std::string msCategory_ = "硬件";
    std::string editNoteMatchUid_;
    std::string editNoteSubtitle_;
    bool editNoteHasUserNote_ = false;
    HWND hEditPath_ = nullptr;
    HWND hEditMsTitle_ = nullptr;
    HWND hEditMsTime_ = nullptr;
    HWND hEditMsNote_ = nullptr;
    HFONT hEditFont_ = nullptr;
    HBRUSH hEditBgBrush_ = nullptr;

    // Refresh & Update check 180Hz spinner feedback
    bool refreshSpinActive_ = false;
    float refreshSpinAngle_ = 0.0f;
    ULONGLONG refreshMinSpinUntilMs_ = 0;
    D2D1_RECT_F refreshBtnRect_{};
    bool updateSpinActive_ = false;
    float updateSpinAngle_ = 0.0f;
    ULONGLONG updateMinSpinUntilMs_ = 0;
    Tween updateRevealAnim_;
    D2D1_RECT_F updateCardRect_{};
    D2D1_RECT_F updateCheckBtnRect_{};
    ButtonFeedbackTracker btnFb_;

    // Cached async log diagnostics so opening 目录 has 0ms disk I/O stall
    std::mutex diagMtx_;
    LogDiagnostics cachedDiag_{};
    bool hasCachedDiag_ = false;

    // Async sync & on-demand update check
    std::shared_ptr<std::atomic<bool>> aliveFlag_ = std::make_shared<std::atomic<bool>>(true);
    std::atomic<bool> isSyncing_{false};
    std::atomic<bool> isCheckingUpdate_{false};
    std::mutex updateMtx_;
    std::optional<UpdateCheckResult> updateResult_;
    bool pendingToastAfterSync_ = false;
    SyncSummary asyncSyncResult_;
    ULONGLONG lastAutoSyncTick_ = 0;
};

} // namespace cs2log
