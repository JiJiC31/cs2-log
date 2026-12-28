#pragma once
#include "../core/app_core.h"
#include "../core/updater.h"
#include "../gfx/d2d_engine.h"
#include "../gfx/theme.h"
#include "trend_chart.h"

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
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
    void OpenAboutModal();
    void StartUpdateCheck();
    void SubmitMatchNote(bool clearNote = false);
    void CloseModal();
    void ScrollTo(float y);
    bool CaptureToPng(const std::string& outPath);
    bool AuditLayoutInvariants(std::string& reportOut);
    void RunStressStep(int iter);

    // Public helpers used by app_pages.cpp
    void RenderReportPage(D2DEngine& gfx, const Palette& p, float x0, float cw, float& y);
    void RenderTrendsPage(D2DEngine& gfx, const Palette& p, float x0, float cw, float& y);
    void RenderMatchesPage(D2DEngine& gfx, const Palette& p, float x0, float cw, float& y);
    void RenderModal(D2DEngine& gfx, const Palette& p, float W, float H);

    // Shared widget painters
    void RegisterHit(D2D1_RECT_F r, const std::string& id, std::function<void()> onClick,
                     const std::string& tip = "", bool overlay = false,
                     std::function<void()> onRightClick = nullptr);
    bool IsHovered(const std::string& id) const { return hoverId_ == id; }
    void DrawButton(D2DEngine& gfx, const Palette& p, D2D1_RECT_F r, const std::string& id,
                    const std::string& text, bool primary, std::function<void()> onClick,
                    const std::string& tip = "", bool overlay = false);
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
    void RenderDropdownPopup(D2DEngine& gfx, const Palette& p, float W, float H);
    void RenderTooltip(D2DEngine& gfx, const Palette& p, float W, float H);
    void RenderToast(D2DEngine& gfx, const Palette& p, float W, float H);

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
    std::string mMap_;
    std::string mMode_;
    std::string mDuration_ = "ge1m";
    bool mAnomalyOnly_ = false;
    std::vector<SelectOption> mMapOpts_;
    std::vector<SelectOption> mModeOpts_;
    std::vector<SelectOption> mDurationOpts_;
    std::vector<MatchRecord> allMatches_;
    std::string matchSortField_ = "ended_at";
    bool matchSortDesc_ = true;
    int matchesDisplayLimit_ = 250;

    // Interaction & overlays
    std::vector<HitZone> hits_;
    std::string hoverId_;
    D2D1_RECT_F hoverRect_{};
    std::string hoverTip_;
    int cursorKind_ = 0; // 0=arrow, 1=hand, 2=ibeam
    bool trackingLeave_ = false;
    bool trendsLoaded_ = false;
    bool matchesLoaded_ = false;
    bool inNativeDialog_ = false;
    float mouseX_ = 0.0f, mouseY_ = 0.0f;
    std::optional<OpenDropdown> dropdown_;
    std::string toastMsg_;
    D2D1_RECT_F toastRect_{};
    D2D1_RECT_F chartTipRect_{};
    ULONGLONG toastUntilMs_ = 0;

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
    bool modalEditsCreated_ = false;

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
