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
constexpr UINT_PTR TIMER_TOAST = 1001;
constexpr UINT_PTR TIMER_INIT_SYNC = 1002;
constexpr float kTopBarH = 54.0f;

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

} // namespace

AppWindow::AppWindow(AppCore& core, bool enableAsyncSync)
    : core_(core), enableAsyncSync_(enableAsyncSync) {
    std::string savedChart = core_.store.GetSetting("trend_chart_mode", "bar");
    trendChart_.is_bar_mode = (savedChart != "line");
}

AppWindow::~AppWindow() {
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

    if (!gfx_.Init(hwnd_)) return false;
    ApplyTitleBarTheme();
    ReloadAllData();

    if (showWindow) {
        ShowWindow(hwnd_, SW_SHOW);
        UpdateWindow(hwnd_);
    } else {
        // Headless capture still needs valid client rect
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

void AppWindow::SwitchTab(const std::string& tab) {
    activeTab_ = tab;
    scrollY_ = 0.0f;
    dropdown_.reset();
    if (tab == "trends") {
        if (!trendsLoaded_) LoadTrendsData();
    } else if (trendsLoaded_) {
        trendMatches_.clear(); trendMatches_.shrink_to_fit();
        serverStats_.clear(); serverStats_.shrink_to_fit();
        milestones_.clear(); milestones_.shrink_to_fit();
        trendChart_.SetData({}, {});
        trendsLoaded_ = false;
    }
    if (tab == "matches") {
        if (!matchesLoaded_) LoadMatchesData();
    } else if (matchesLoaded_) {
        allMatches_.clear();
        allMatches_.shrink_to_fit();
        matchesLoaded_ = false;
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
    proExpanded_ = expanded;
    Invalidate();
}

void AppWindow::SetTrendChartBar(bool isBar, bool persist) {
    trendChart_.SetBarMode(isBar);
    if (persist) core_.store.SetSetting("trend_chart_mode", isBar ? "bar" : "line");
    Invalidate();
}

void AppWindow::ScrollTo(float y) {
    float maxScroll = std::max(0.0f, contentHeight_ - (winH_ - kTopBarH));
    scrollY_ = std::clamp(y, 0.0f, maxScroll);
    Invalidate();
}

bool AppWindow::CaptureToPng(const std::string& outPath) {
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
    SizeCase sizes[2] = { { "Default_1180x780", 1164, 741 }, { "Min_1040x620", 1040, 620 } };

    for (const auto& sc : sizes) {
        RECT rc{ 0, 0, (LONG)std::lround(sc.cw * s), (LONG)std::lround(sc.ch * s) };
        AdjustWindowRectEx(&rc, (DWORD)GetWindowLongW(hwnd_, GWL_STYLE), FALSE, (DWORD)GetWindowLongW(hwnd_, GWL_EXSTYLE));
        SetWindowPos(hwnd_, nullptr, 0, 0, rc.right - rc.left, rc.bottom - rc.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);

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

        // 3. Matches
        SwitchTab("matches"); ScrollTo(0); renderOne();
        checkRects(std::string(sc.name) + ":matches", false);
        checkSameRow(std::string(sc.name) + ":matches_bar", "dd_m_map", "dd_m_dur");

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
        checkRightEdgeAligned(std::string(sc.name) + ":modal_about", "ab_close_x", "ab_done");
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
    toastMsg_ = msg;
    toastUntilMs_ = GetTickCount64() + 2600;
    float tw = gfx_.MeasureTextWidth(toastMsg_, 13.0f, 400) + 32.0f;
    toastRect_ = D2D1::RectF((winW_ - tw) * 0.5f, winH_ - 56.0f, (winW_ + tw) * 0.5f, winH_ - 20.0f);
    if (hwnd_) SetTimer(hwnd_, TIMER_TOAST, 2700, nullptr);
    InvalidateDipRect(oldRect);
    InvalidateDipRect(toastRect_);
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
        if (ok) ShowToast("已保存战报图");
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
    Invalidate();
    std::thread([this, force]() {
        SyncSummary s = core_.Sync(force);
        asyncSyncResult_ = s;
        isSyncing_.store(false);
        if (hwnd_) PostMessageW(hwnd_, WM_APP_SYNC_DONE, 0, 0);
    }).detach();
}

void AppWindow::ReloadAllData(bool preserveSelection) {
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
    else { allMatches_.clear(); allMatches_.shrink_to_fit(); matchesLoaded_ = false; }
}

void AppWindow::LoadReportData(const std::optional<int>& matchId) {
    recentMatches_ = core_.store.ListMatches(steamId_, "", "", true, std::nullopt, false, 12, 0);
    if (recentMatches_.empty()) {
        recentMatches_ = core_.store.ListMatches(steamId_, "", "", false, std::nullopt, false, 12, 0);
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
    std::optional<int> days = trDays_.empty() ? std::nullopt : std::optional<int>(std::atoi(trDays_.c_str()));
    trendMatches_ = core_.store.GetTrends(steamId_, trMap_, trMode_, true, days, trDuration_);
    milestones_ = core_.store.ListMilestones();
    serverStats_ = core_.store.GetServerStats(steamId_, days);
    trendChart_.SetData(trendMatches_, milestones_);
    trendsLoaded_ = true;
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
    allMatches_ = core_.store.ListMatches(steamId_, mMap_, mMode_, true, std::nullopt, mAnomalyOnly_, 5000, 0, mDuration_);
    matchesDisplayLimit_ = 250;
    matchesLoaded_ = true;
    SortMatchesCache();
}

void AppWindow::SortMatchesCache() {
    std::string f = matchSortField_;
    bool desc = matchSortDesc_;
    auto cmpOpt = [desc](const std::optional<double>& a, const std::optional<double>& b) -> int {
        if (!a && !b) return 0;
        if (!a) return 1;
        if (!b) return -1;
        int c = (*a < *b) ? -1 : (*a > *b ? 1 : 0);
        return desc ? -c : c;
    };
    std::sort(allMatches_.begin(), allMatches_.end(), [&](const MatchRecord& a, const MatchRecord& b) {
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
                           const std::string& tip, bool overlay) {
    bool hov = IsHovered(id);
    if (primary) {
        gfx.FillRoundRect(r, 5.0f, hov ? p.pri_hover : p.pri_bg);
        gfx.DrawTextStr(text, r, 13.0f, 450, p.pri_text, TextAlign::Center, VAlign::Center, false, true);
    } else {
        gfx.FillRoundRect(r, 6.0f, hov ? p.surface_hover : p.surface);
        gfx.StrokeRoundRect(r, 6.0f, hov ? p.border_strong : p.border);
        gfx.DrawTextStr(text, r, 13.0f, 400, hov ? p.text : p.text_sec, TextAlign::Center, VAlign::Center);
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
    gfx.FillRoundRect(D2D1::RectF(x, y, x + totalW, y + h), 6.0f, p.seg_track);
    gfx.StrokeRoundRect(D2D1::RectF(x, y, x + totalW, y + h), 6.0f, p.border);

    float cx = x + 2.0f;
    for (size_t i = 0; i < opts.size(); i++) {
        D2D1_RECT_F br = D2D1::RectF(cx, y + 2.0f, cx + ws[i], y + h - 2.0f);
        bool act = (opts[i].value == activeVal);
        std::string id = idPrefix + "_" + std::to_string(i);
        if (act) gfx.FillRoundRect(br, 4.0f, p.seg_active);
        gfx.DrawTextStr(opts[i].label, br, 12.5f, act ? 700 : 400, act ? p.text : (IsHovered(id) ? p.text : p.text_sec), TextAlign::Center, VAlign::Center);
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
    bool hov = IsHovered("dd_" + key);
    gfx.FillRoundRect(r, 6.0f, hov ? p.surface_hover : p.surface);
    gfx.StrokeRoundRect(r, 6.0f, open ? p.accent : (hov ? p.border_strong : p.border));

    std::string lbl = opts.empty() ? "-" : opts[0].label;
    for (const auto& o : opts) if (o.value == curVal) { lbl = o.label; break; }
    gfx.DrawTextStr(lbl, D2D1::RectF(r.left + 10.0f, r.top, r.right - 24.0f, r.bottom), 13.0f, 400, p.text);

    // Chevron
    float ax = r.right - 14.0f, ay = (r.top + r.bottom) * 0.5f - 1.5f;
    gfx.DrawLine(ax - 3.5f, ay, ax, ay + 3.5f, p.text_sec, 1.4f);
    gfx.DrawLine(ax, ay + 3.5f, ax + 3.5f, ay, p.text_sec, 1.4f);

    RegisterHit(r, "dd_" + key, [this, key, r, opts, curVal, onPick]() {
        if (dropdown_ && dropdown_->key == key) {
            dropdown_.reset();
        } else {
            dropdown_ = OpenDropdown{ key, r, opts, curVal, onPick, 0.0f };
        }
        Invalidate();
    }, "", overlay);
}

void AppWindow::DrawCheckbox(D2DEngine& gfx, const Palette& p, float x, float y, const std::string& id,
                             const std::string& label, bool checked, std::function<void()> onToggle, bool overlay) {
    float lw = gfx.MeasureTextWidth(label, 13.0f, 400);
    D2D1_RECT_F hit = D2D1::RectF(x, y, x + 24.0f + lw, y + 32.0f);
    D2D1_RECT_F box = D2D1::RectF(x, y + 8.5f, x + 15.0f, y + 23.5f);
    bool hov = IsHovered(id);
    if (checked) {
        gfx.FillRoundRect(box, 3.0f, p.accent);
        gfx.DrawLine(box.left + 3.2f, box.top + 7.5f, box.left + 6.2f, box.top + 10.6f, p.pri_text, 1.8f);
        gfx.DrawLine(box.left + 6.2f, box.top + 10.6f, box.left + 11.8f, box.top + 4.5f, p.pri_text, 1.8f);
    } else {
        gfx.FillRoundRect(box, 3.0f, p.surface);
        gfx.StrokeRoundRect(box, 3.0f, hov ? p.accent : p.border_strong);
    }
    gfx.DrawTextStr(label, D2D1::RectF(x + 22.0f, y, hit.right + 4.0f, y + 32.0f), 13.0f, 400, hov ? p.text : p.text_sec);
    RegisterHit(hit, id, std::move(onToggle), "", overlay);
}

// ---------------- Frame Rendering ----------------
void AppWindow::RenderTopBar(D2DEngine& gfx, const Palette& p, float W) {
    gfx.FillRect(D2D1::RectF(0, 0, W, kTopBarH), p.bg);
    gfx.DrawLine(0, kTopBarH - 0.5f, W, kTopBarH - 0.5f, p.border, 1.0f);

    float maxW = std::min(1180.0f, W);
    float x0 = std::floor((W - maxW) * 0.5f) + 24.0f;
    float xRight = std::floor((W - maxW) * 0.5f + maxW) - 24.0f;

    // Left brand
    D2D1_RECT_F logoR = D2D1::RectF(x0, 15.0f, x0 + 24.0f, 39.0f);
    gfx.FillRoundRect(logoR, 5.0f, Rgba(0x131720));
    gfx.StrokeRoundRect(logoR, 5.0f, Rgba(0x283244));
    gfx.FillRoundRect(D2D1::RectF(x0 + 4.5f, 26.5f, x0 + 8.3f, 33.5f), 1.0f, Rgba(0x34D399));
    gfx.FillRoundRect(D2D1::RectF(x0 + 10.1f, 22.8f, x0 + 13.9f, 33.5f), 1.0f, Rgba(0x58A6FF));
    gfx.FillRoundRect(D2D1::RectF(x0 + 15.7f, 19.0f, x0 + 19.5f, 33.5f), 1.0f, Rgba(0xE5A93C));
    gfx.DrawTextStr("CS2Log", D2D1::RectF(x0 + 34.0f, 0, x0 + 104.0f, kTopBarH), 16.0f, 700, p.text);
    RegisterHit(D2D1::RectF(x0, 6.0f, x0 + 98.0f, kTopBarH - 6.0f), "brand", [this]() {
        LoadReportData(latestMatchId_);
        SwitchTab("report");
    });

    // Static subtle version label baseline-aligned with 16px CS2Log brand title
    gfx.DrawTextStr(std::string("v") + AppUpdater::kAppVersion,
                    D2D1::RectF(x0 + 100.0f, 19.5f, x0 + 160.0f, 38.5f), 11.5f, 400, p.text_muted);

    // Dead-center tabs
    float cx = W * 0.5f;
    const char* tKeys[3] = { "report", "trends", "matches" };
    const char* tLbls[3] = { "战报", "统计", "对局" };
    float tabW = 64.0f;
    for (int i = 0; i < 3; i++) {
        float tx = cx + (i - 1.5f) * (tabW + 8.0f) + 4.0f;
        D2D1_RECT_F tr = D2D1::RectF(tx, 0, tx + tabW, kTopBarH);
        bool act = (activeTab_ == tKeys[i]);
        std::string id = std::string("tab_") + tKeys[i];
        gfx.DrawTextStr(tLbls[i], tr, 15.0f, act ? 700 : 400, act ? p.text : (IsHovered(id) ? p.text : p.text_sec), TextAlign::Center, VAlign::Center);
        if (act) gfx.FillRect(D2D1::RectF(tx + 12.0f, kTopBarH - 2.0f, tx + tabW - 12.0f, kTopBarH), p.accent);
        std::string k = tKeys[i];
        RegisterHit(tr, id, [this, k]() { SwitchTab(k); });
    }

    // Right actions: 4 clean balanced two-char buttons (刷新 / 深色 / 目录 / 关于)
    float rx = xRight;
    D2D1_RECT_F rAbout = D2D1::RectF(rx - 60.0f, 11.0f, rx, 43.0f);
    DrawButton(gfx, p, rAbout, "btn_about", "关于", false, [this]() { OpenAboutModal(); }, "查看版本、手动检查更新与下载地址");
    rx -= 68.0f;

    D2D1_RECT_F rDir = D2D1::RectF(rx - 60.0f, 11.0f, rx, 43.0f);
    DrawButton(gfx, p, rDir, "btn_dir", "目录", false, [this]() { OpenDirModal(); }, "查看日志目录与全平台配置引导");
    rx -= 68.0f;

    D2D1_RECT_F rTheme = D2D1::RectF(rx - 60.0f, 11.0f, rx, 43.0f);
    DrawButton(gfx, p, rTheme, "btn_theme", isLight_ ? "深色" : "浅色", false, [this]() { SetTheme(!isLight_, true); }, "切换深色/浅色主题");
    rx -= 68.0f;

    D2D1_RECT_F rRef = D2D1::RectF(rx - 66.0f, 11.0f, rx, 43.0f);
    DrawButton(gfx, p, rRef, "btn_refresh", isSyncing_.load() ? "同步中" : "刷新", false, [this]() {
        StartBackgroundSync(false, true);
    }, "读取最新对局日志");
    rx -= 74.0f;

    if (accountOpts_.size() > 1) {
        D2D1_RECT_F rAcc = D2D1::RectF(rx - 106.0f, 11.0f, rx, 43.0f);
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

    D2D1_RECT_F pr = D2D1::RectF(left, top, left + popW, top + popH);
    // Subtle drop shadow simulation (3 layered translucent rects — zero bitmap effect blur)
    gfx.FillRoundRect(D2D1::RectF(pr.left, pr.top + 3.0f, pr.right, pr.bottom + 5.0f), 7.0f, Rgba(0x000000, p.is_light ? 0.10f : 0.32f));
    gfx.FillRoundRect(pr, 6.0f, p.surface);
    gfx.StrokeRoundRect(pr, 6.0f, p.border_strong);

    gfx.PushClip(D2D1::RectF(pr.left + 1.0f, pr.top + 3.0f, pr.right - 1.0f, pr.bottom - 3.0f));
    float y = pr.top + 4.0f - dd.scroll_y;
    for (size_t i = 0; i < dd.options.size(); i++) {
        D2D1_RECT_F ir = D2D1::RectF(pr.left + 4.0f, y, pr.right - 4.0f, y + itemH);
        bool sel = (dd.options[i].value == dd.selected);
        std::string id = "ddopt_" + std::to_string(i);
        bool hov = IsHovered(id);
        if (sel) gfx.FillRoundRect(ir, 4.0f, p.combo_sel_bg);
        else if (hov) gfx.FillRoundRect(ir, 4.0f, p.surface_hover);
        gfx.DrawTextStr(dd.options[i].label, D2D1::RectF(ir.left + 10.0f, ir.top, ir.right - 8.0f, ir.bottom),
                        13.0f, sel ? 700 : 400, sel ? p.accent : p.text);
        std::string val = dd.options[i].value;
        auto cb = dd.on_pick;
        RegisterHit(ir, id, [this, cb, val]() {
            dropdown_.reset();
            if (cb) cb(val);
            Invalidate();
        }, "", true);
        y += itemH;
    }
    gfx.PopClip();
}

void AppWindow::RenderTooltip(D2DEngine& gfx, const Palette& p, float W, float H) {
    if (dropdown_) return;

    // Chart hover rich tooltip (only when no modal is open)
    if (modal_ == ModalType::None && activeTab_ == "trends" && trendChart_.HasHover()) {
        const MatchRecord* d = trendChart_.HoveredMatch();
        if (d) {
            float tw = 216.0f, th = 128.0f;
            auto st = MatchPresentation::GetShortStatus(*d);
            bool showSt = (st.level == "bad" || st.level == "warn");
            if (showSt) th += 20.0f;
            float ax = trendChart_.HoveredAnchorX();
            float left = (ax + 16.0f + tw > W - 20.0f) ? (ax - tw - 16.0f) : (ax + 16.0f);
            float top = std::max(kTopBarH + 12.0f, trendChart_.HoveredAnchorY() - 24.0f);
            if (top + th > H - 12.0f) top = H - 12.0f - th;
            D2D1_RECT_F tr = D2D1::RectF(std::max(12.0f, left), top, std::max(12.0f, left) + tw, top + th);
            chartTipRect_ = tr;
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

void AppWindow::RenderToast(D2DEngine& gfx, const Palette& p, float W, float H) {
    if (toastMsg_.empty() || GetTickCount64() > toastUntilMs_) return;
    float tw = gfx.MeasureTextWidth(toastMsg_, 13.0f, 400) + 32.0f;
    float th = 36.0f;
    D2D1_RECT_F r = D2D1::RectF((W - tw) * 0.5f, H - 56.0f, (W + tw) * 0.5f, H - 56.0f + th);
    gfx.FillRoundRect(r, 6.0f, p.pri_bg);
    gfx.DrawTextStr(toastMsg_, r, 13.0f, 450, p.pri_text, TextAlign::Center, VAlign::Center, false, true);
}

void AppWindow::RenderFrame(HDC paintDc, const RECT* dirtyRc) {
    RECT cr{};
    GetClientRect(hwnd_, &cr);
    int pw = std::max<int>(1, cr.right - cr.left);
    int ph = std::max<int>(1, cr.bottom - cr.top);
    winW_ = pw / gfx_.DpiScale();
    winH_ = ph / gfx_.DpiScale();

    if (!gfx_.BeginFrame(pw, ph, dirtyRc)) return;
    Palette pal = Palette::Get(isLight_);
    hits_.clear();
    gfx_.Clear(pal.bg);

    // Main scrollable content area below top bar
    float viewH = std::max(1.0f, winH_ - kTopBarH);
    float maxContentW = std::min(1180.0f, winW_);
    float x0 = std::floor((winW_ - maxContentW) * 0.5f) + 24.0f;
    float cw = maxContentW - 48.0f;

    gfx_.PushClip(D2D1::RectF(0, kTopBarH, winW_, winH_));
    float yStart = kTopBarH + 22.0f - scrollY_;
    float y = yStart;
    if (activeTab_ == "report") RenderReportPage(gfx_, pal, x0, cw, y);
    else if (activeTab_ == "trends") RenderTrendsPage(gfx_, pal, x0, cw, y);
    else RenderMatchesPage(gfx_, pal, x0, cw, y);
    contentHeight_ = (y - yStart) + 44.0f;

    // Clamp scroll if content shrank
    float maxScroll = std::max(0.0f, contentHeight_ - viewH);
    if (scrollY_ > maxScroll) scrollY_ = maxScroll;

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
    gfx_.PopClip();

    // Fixed top bar above content
    RenderTopBar(gfx_, pal, winW_);

    // Modal & dropdown overlays
    if (modal_ != ModalType::None) RenderModal(gfx_, pal, winW_, winH_);
    RenderDropdownPopup(gfx_, pal, winW_, winH_);
    RenderTooltip(gfx_, pal, winW_, winH_);
    RenderToast(gfx_, pal, winW_, winH_);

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
    modalEditsCreated_ = false;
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
    dropdown_.reset();
    DestroyModalEditControls();
    modal_ = ModalType::DirAndGuide;
    modalError_.clear();
    modalDiag_ = core_.GetLogDiagnostics();
    SyncModalEditControls();
    Invalidate();
}

void AppWindow::OpenMilestoneModal(const Milestone* editMs) {
    dropdown_.reset();
    DestroyModalEditControls();
    modal_ = ModalType::Milestone;
    modalError_.clear();
    if (editMs) {
        editMilestoneId_ = editMs->id;
        msUseNow_ = false;
        msCategory_ = editMs->category.empty() ? "硬件" : editMs->category;
    } else {
        editMilestoneId_ = 0;
        msUseNow_ = true;
        msCategory_ = "硬件";
    }
    SyncModalEditControls();
    if (editMs) {
        SetEditTextUtf8(hEditMsTitle_, editMs->title);
        SetEditTextUtf8(hEditMsTime_, MatchPresentation::FmtMilestoneTime(editMs->event_date));
        SetEditTextUtf8(hEditMsNote_, editMs->note);
    } else {
        SetEditTextUtf8(hEditMsTime_, TodayNowLocalStr());
    }
    Invalidate();
}

void AppWindow::OpenMatchNoteModal(const MatchRecord& m) {
    if (m.match_uid.empty()) return;
    dropdown_.reset();
    DestroyModalEditControls();
    modal_ = ModalType::MatchNote;
    modalError_.clear();
    editNoteMatchUid_ = m.match_uid;
    editNoteHasUserNote_ = !m.user_note.empty();
    editNoteSubtitle_ = MatchPresentation::FmtShortTime(m.ended_at) + " · " +
                        MatchPresentation::MapZh(m.map_name) + " · " +
                        MatchPresentation::FormatModeWithSource(m);
    SyncModalEditControls();
    SetEditTextUtf8(hEditMsNote_, m.user_note);
    if (hEditMsNote_) {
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
    dropdown_.reset();
    DestroyModalEditControls();
    modal_ = ModalType::AboutUpdate;
    modalError_.clear();
    Invalidate();
}

void AppWindow::StartUpdateCheck() {
    if (isCheckingUpdate_.exchange(true)) return;
    {
        std::lock_guard<std::mutex> lk(updateMtx_);
        updateResult_.reset();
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
    modal_ = ModalType::None;
    modalError_.clear();
    dropdown_.reset();
    DestroyModalEditControls();
    Invalidate();
}

void AppWindow::SyncModalEditControls() {
    if (!hwnd_ || modal_ == ModalType::None) return;
    EnsureEditFont();
    float s = gfx_.DpiScale();
    auto px = [s](float dip) { return (int)std::lround(dip * s); };

    if (modal_ == ModalType::DirAndGuide) {
        float mw = std::min(680.0f, winW_ - 48.0f);
        float mh = 510.0f;
        float mx = (winW_ - mw) * 0.5f;
        float my = (winH_ - mh) * 0.5f;
        float ex = mx + 32.0f, ey = my + 347.0f, ew = mw - 144.0f;
        if (!hEditPath_) {
            hEditPath_ = CreateWindowExW(0, L"EDIT", Utf8ToWide(core_.log_dir).c_str(),
                WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, px(ex), px(ey), px(ew), px(20), hwnd_, (HMENU)3001, GetModuleHandleW(nullptr), nullptr);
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
            hEditMsTitle_ = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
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
        ShowWindow(hEditMsTime_, msUseNow_ ? SW_HIDE : SW_SHOW);
        if (!msUseNow_) MoveWindow(hEditMsTime_, px(ex), px(yTime), px(ew), px(20), TRUE);

        if (!hEditMsNote_) {
            hEditMsNote_ = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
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
            hEditMsNote_ = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                px(ex), px(ey), px(ew), px(20), hwnd_, (HMENU)3005, GetModuleHandleW(nullptr), nullptr);
            SendMessageW(hEditMsNote_, WM_SETFONT, (WPARAM)hEditFont_, TRUE);
        } else {
            MoveWindow(hEditMsNote_, px(ex), px(ey), px(ew), px(20), TRUE);
        }
    }
    modalEditsCreated_ = true;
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
            gfx_.ReleaseSurface();
            _heapmin();
            HeapCompact(GetProcessHeap(), 0);
            SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
            return 0;
        }
        if (modal_ != ModalType::None) SyncModalEditControls();
        Invalidate();
        return 0;
    case WM_SETCURSOR:
        // Only handle cursor for our own main HWND; let child EDIT controls natively show IDC_IBEAM!
        if (reinterpret_cast<HWND>(wp) == hwnd_ && LOWORD(lp) == HTCLIENT) {
            LPCWSTR cur = cursorKind_ == 2 ? IDC_IBEAM : (cursorKind_ == 1 ? IDC_HAND : IDC_ARROW);
            SetCursor(LoadCursorW(nullptr, cur));
            return TRUE;
        }
        break;
    case WM_GETMINMAXINFO: {
        auto* mmi = reinterpret_cast<MINMAXINFO*>(lp);
        float s = gfx_.DpiScale();
        RECT rc{ 0, 0, (LONG)std::lround(1040.0f * s), (LONG)std::lround(620.0f * s) };
        DWORD style = hwnd_ ? (DWORD)GetWindowLongW(hwnd_, GWL_STYLE) : WS_OVERLAPPEDWINDOW;
        DWORD exStyle = hwnd_ ? (DWORD)GetWindowLongW(hwnd_, GWL_EXSTYLE) : 0;
        AdjustWindowRectEx(&rc, style, FALSE, exStyle);
        LONG minW = rc.right - rc.left;
        LONG minH = rc.bottom - rc.top;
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
            D2D1_RECT_F oldRect = toastRect_;
            toastMsg_.clear();
            toastRect_ = {};
            InvalidateDipRect(oldRect);
        } else if (wp == TIMER_INIT_SYNC) {
            KillTimer(hwnd_, TIMER_INIT_SYNC);
            StartBackgroundSync(false, false);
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
        Invalidate();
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
        }
        return 0;
    case WM_MOUSEMOVE: {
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
            scrollY_ = std::clamp(mainScrollStart_ + ((y - mainScrollDragY_) / trackSpan) * maxScroll, 0.0f, maxScroll);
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
            hoverId_ = newHover;
            hoverRect_ = newRect;
            hoverTip_ = newTip;
            Invalidate();
        } else {
            if (chartChanged) {
                InvalidateDipRect(trendChart_.LastBounds());
                InvalidateDipRect(chartTipRect_);
                if (!trendChart_.HasHover()) chartTipRect_ = {};
            }
            if (hovChanged) {
                D2D1_RECT_F oldRect = hoverRect_;
                hoverId_ = newHover;
                hoverRect_ = newRect;
                InvalidateDipRect(oldRect);
                InvalidateDipRect(newRect);
            }
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        trackingLeave_ = false;
        cursorKind_ = 0;
        if (!hoverTip_.empty()) {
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
                D2D1_RECT_F oldRect = hoverRect_;
                hoverId_.clear();
                hoverRect_ = {};
                InvalidateDipRect(oldRect);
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

        // Hit zones (overlay priority)
        bool hasOverlay = dropdown_.has_value() || modal_ != ModalType::None;
        for (int i = (int)hits_.size() - 1; i >= 0; i--) {
            if (hasOverlay && !hits_[(size_t)i].is_overlay) continue;
            if (PtInRectF(hits_[(size_t)i].rect, x, y)) {
                auto cb = hits_[(size_t)i].on_click;
                if (cb) cb();
                return 0;
            }
        }

        if (dropdown_) {
            dropdown_.reset();
            Invalidate();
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
    case WM_LBUTTONUP:
        if (draggingMainScroll_) {
            draggingMainScroll_ = false;
            ReleaseCapture();
        }
        if (trendChart_.OnMouseUp()) {
            ReleaseCapture();
            Invalidate();
        }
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
            dropdown_->scroll_y = std::clamp(dropdown_->scroll_y - (delta > 0 ? 48.0f : -48.0f), 0.0f, maxS);
            Invalidate();
            return 0;
        }
        if (modal_ != ModalType::None) return 0;

        if (activeTab_ == "trends" && trendChart_.OnMouseWheel(x, y, delta)) {
            Invalidate();
            return 0;
        }

        float viewH = std::max(1.0f, winH_ - kTopBarH);
        float maxScroll = std::max(0.0f, contentHeight_ - viewH);
        float next = std::clamp(scrollY_ - (delta > 0 ? 72.0f : -72.0f), 0.0f, maxScroll);
        if (std::fabs(next - scrollY_) > 0.5f) {
            scrollY_ = next;
            Invalidate();
        }
        return 0;
    }
    case WM_DESTROY:
        DestroyModalEditControls();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd_, msg, wp, lp);
}

} // namespace cs2log
