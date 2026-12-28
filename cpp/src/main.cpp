#include "core/app_core.h"
#include "core/log_discover.h"
#include "core/presentation.h"
#include "gfx/export_png.h"
#include "ui/app_window.h"

#include <commdlg.h>
#include <psapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <tlhelp32.h>
#include <cstdio>
#include <filesystem>
#include <sstream>
#include <string>
#include <vector>

using namespace cs2log;
namespace fs = std::filesystem;

namespace {

std::string GetLocalAppDataDir() {
    wchar_t buf[MAX_PATH] = {};
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", buf, MAX_PATH);
    if (n > 0 && n < MAX_PATH) return WideToUtf8(buf);
    return "";
}

std::string GetStateDir() {
    std::string lad = GetLocalAppDataDir();
    if (!lad.empty()) return lad + "\\CS2Log";
    return "CS2LogData";
}

void MigrateLegacyStateIfNeeded(const std::string& stateDir) {
    std::string newState = stateDir + "\\state.json";
    std::string newSettings = stateDir + "\\settings.json";
    if (GetFileAttributesW(Utf8ToWide(newState).c_str()) != INVALID_FILE_ATTRIBUTES ||
        GetFileAttributesW(Utf8ToWide(newSettings).c_str()) != INVALID_FILE_ATTRIBUTES) {
        return;
    }
    std::string lad = GetLocalAppDataDir();
    if (lad.empty()) return;
    std::string oldDir = lad + "\\PWAStats";
    if (GetFileAttributesW(Utf8ToWide(oldDir).c_str()) == INVALID_FILE_ATTRIBUTES) return;

    std::error_code ec;
    fs::create_directories(fs::path(Utf8ToWide(stateDir)), ec);
    const char* files[4] = { "settings.json", "settings.json.bak", "state.json", "state.json.bak" };
    for (const char* fn : files) {
        std::string src = oldDir + "\\" + fn;
        std::string dst = stateDir + "\\" + fn;
        if (GetFileAttributesW(Utf8ToWide(src).c_str()) != INVALID_FILE_ATTRIBUTES &&
            GetFileAttributesW(Utf8ToWide(dst).c_str()) == INVALID_FILE_ATTRIBUTES) {
            CopyFileW(Utf8ToWide(src).c_str(), Utf8ToWide(dst).c_str(), TRUE);
        }
    }
}

std::vector<std::string> ParseCmdLineArgs(const wchar_t* cmd) {
    std::vector<std::string> out;
    if (!cmd) return out;
    const wchar_t* p = cmd;
    while (*p) {
        while (*p == L' ' || *p == L'\t') p++;
        if (!*p) break;
        std::wstring arg;
        bool inQ = false;
        while (*p) {
            if (*p == L'"') { inQ = !inQ; p++; continue; }
            if (!inQ && (*p == L' ' || *p == L'\t')) break;
            arg.push_back(*p++);
        }
        out.push_back(WideToUtf8(arg));
    }
    return out;
}

double MeasurePrivateWsMb() {
    SIZE_T priv = 0;
    DWORD sz = sizeof(PSAPI_WORKING_SET_INFORMATION) + 131072 * sizeof(PSAPI_WORKING_SET_BLOCK);
    auto* wsi = reinterpret_cast<PSAPI_WORKING_SET_INFORMATION*>(std::malloc(sz));
    if (wsi && QueryWorkingSet(GetCurrentProcess(), wsi, sz)) {
        for (ULONG_PTR i = 0; i < wsi->NumberOfEntries; i++) {
            if (!wsi->WorkingSetInfo[i].Shared) priv += 4096;
        }
    }
    std::free(wsi);
    return (double)priv / (1024.0 * 1024.0);
}

void WriteTextOut(const std::string& content, const std::string& outPath) {
    if (!outPath.empty()) {
        std::string err;
        StatsStore::AtomicWriteUtf8(outPath, content, err);
    } else {
        std::fwrite(content.data(), 1, content.size(), stdout);
        std::fflush(stdout);
    }
}

int RunSelfTest(const std::string& outPath) {
    LARGE_INTEGER freq{}, t0{}, t1{};
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&t0);

    std::ostringstream sb;
    wchar_t tmpW[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, tmpW);
    std::string dir = WideToUtf8(tmpW) + "cs2log_v2_selftest_" + std::to_string(GetCurrentProcessId());
    std::error_code ec;
    fs::remove_all(fs::path(Utf8ToWide(dir)), ec);
    fs::create_directories(fs::path(Utf8ToWide(dir)), ec);

    std::string statePath = dir + "\\state.json";
    auto disc = LogDiscover::DiscoverCsgoLogDir();
    sb << "Discover: source=" << disc.source << " path=" << disc.path << " logs=" << disc.log_count << "\n";

    AppCore core(statePath, false);
    auto meta = core.store.GetMeta();
    QueryPerformanceCounter(&t1);
    int initMs = (int)((t1.QuadPart - t0.QuadPart) * 1000 / freq.QuadPart);
    sb << "Sync: files_total=" << core.last_sync.files_total << " parsed=" << core.last_sync.files_parsed
       << " matches=" << meta.total_matches << " sync_ms=" << core.last_sync.elapsed_ms
       << " total_init_ms=" << initMs << "\n";

    auto recent = core.store.ListMatches("", "", "", true, std::nullopt, false, 1, 0);
    bool hasMatch = !recent.empty();
    bool pngOk = false;
    if (hasMatch) {
        auto fullM = core.store.GetMatchDetail(recent[0].id);
        const MatchRecord& targetM = fullM ? *fullM : recent[0];
        std::string pDark = dir + "\\card_dark.png";
        std::string pLight = dir + "\\card_light.png";
        bool okD = ExportMatchShareCardPng(targetM, pDark, false, &core.hardware);
        bool okL = ExportMatchShareCardPng(targetM, pLight, true, &core.hardware);
        pngOk = okD && okL && fs::file_size(fs::path(Utf8ToWide(pDark)), ec) > 20000;
        sb << "PNG_Export: dark=" << okD << " light=" << okL << " bytes=" << fs::file_size(fs::path(Utf8ToWide(pDark)), ec) << "\n";
    }

    auto f = core.store.GetFilterFacets("", "", "match_online", true, 30, false);
    bool hasAllDays = false;
    for (const auto& d : f.days) if (d.value.empty()) hasAllDays = true;
    sb << "FilterFacets: long30_maps=" << f.maps.size() << " total=" << f.total_count << " allDays=" << hasAllDays << "\n";

    double privMb = MeasurePrivateWsMb();
    DWORD gdiCnt = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    DWORD usrCnt = GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS);
    sb << "Memory_PrivateWS_MB=" << MatchPresentation::FmtNum(privMb, 2)
       << " GDI=" << gdiCnt << " USER=" << usrCnt << "\n";

    bool pass = !core.hardware.cpu_short.empty() && hasAllDays && (!hasMatch || pngOk);
    sb << "RESULT: " << (pass ? "PASS" : "FAIL") << "\n";

    fs::remove_all(fs::path(Utf8ToWide(dir)), ec);
    WriteTextOut(sb.str(), outPath);
    return pass ? 0 : 1;
}

int RunStressBench(HINSTANCE hInst, const std::string& statePath, const std::string& outPath) {
    LARGE_INTEGER freq{}, t0{}, t1{};
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&t0);

    std::ostringstream sb;
    AppCore core(statePath, true);
    AppWindow win(core, false);
    if (!win.Create(hInst, false, true)) return 1;

    win.RunStressStep(0);
    QueryPerformanceCounter(&t1);
    double firstMs = (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / (double)freq.QuadPart;

    DWORD gdi0 = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    DWORD usr0 = GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS);
    double mem0 = MeasurePrivateWsMb();

    for (int i = 1; i <= 200; i++) {
        win.RunStressStep(i);
    }

    DWORD gdi1 = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    DWORD usr1 = GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS);
    double mem1 = MeasurePrivateWsMb();

    // Count threads & list loaded graphics/font DLLs
    int threadCnt = 0;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snap != INVALID_HANDLE_VALUE) {
        THREADENTRY32 te{};
        te.dwSize = sizeof(te);
        DWORD pid = GetCurrentProcessId();
        for (BOOL okT = Thread32First(snap, &te); okT; okT = Thread32Next(snap, &te)) {
            if (te.th32OwnerProcessID == pid) threadCnt++;
        }
        CloseHandle(snap);
    }
    HMODULE mods[256];
    DWORD needed = 0;
    std::string gfxDlls;
    if (EnumProcessModules(GetCurrentProcess(), mods, sizeof(mods), &needed)) {
        int nMod = (int)(std::min<DWORD>(needed, sizeof(mods)) / sizeof(HMODULE));
        for (int i = 0; i < nMod; i++) {
            wchar_t mn[MAX_PATH] = {};
            if (GetModuleBaseNameW(GetCurrentProcess(), mods[i], mn, MAX_PATH)) {
                std::string s = WideToUtf8(mn);
                for (char& ch : s) if (ch >= 'A' && ch <= 'Z') ch = (char)(ch - 'A' + 'a');
                if (s.find("d2d") != std::string::npos || s.find("d3d") != std::string::npos ||
                    s.find("warp") != std::string::npos || s.find("dxgi") != std::string::npos ||
                    s.find("dwrite") != std::string::npos || s.find("windowscodecs") != std::string::npos) {
                    if (!gfxDlls.empty()) gfxDlls += ",";
                    gfxDlls += s;
                }
            }
        }
    }

    sb << "Threads=" << threadCnt << " GfxDLLs=" << gfxDlls << "\n"
       << "ColdFirstFrame_ms=" << MatchPresentation::FmtNum(firstMs, 2) << "\n"
       << "Before200_PrivateWS_MB=" << MatchPresentation::FmtNum(mem0, 2) << " GDI=" << gdi0 << " USER=" << usr0 << "\n"
       << "After200_PrivateWS_MB=" << MatchPresentation::FmtNum(mem1, 2) << " GDI=" << gdi1 << " USER=" << usr1 << "\n"
       << "LeakDelta_GDI=" << ((int)gdi1 - (int)gdi0) << " LeakDelta_USER=" << ((int)usr1 - (int)usr0) << "\n";
    bool ok = (mem1 < 10.5) && (gdi1 <= gdi0 + 2) && (usr1 <= usr0 + 2);
    sb << "STRESS_RESULT: " << (ok ? "PASS" : "FAIL") << "\n";
    WriteTextOut(sb.str(), outPath);
    return ok ? 0 : 1;
}

int RunIsolatedSavePngPicker(const std::string& ownerHex, const std::string& defaultName) {
    HMODULE hComdlg = LoadLibraryW(L"comdlg32.dll");
    if (!hComdlg) return 1;
    typedef BOOL (WINAPI *FnGetSaveFileNameW)(LPOPENFILENAMEW);
    auto fnSave = (FnGetSaveFileNameW)GetProcAddress(hComdlg, "GetSaveFileNameW");
    if (!fnSave) return 1;

    HWND owner = reinterpret_cast<HWND>((uintptr_t)std::strtoull(ownerHex.c_str(), nullptr, 16));
    wchar_t fileBuf[MAX_PATH] = {};
    std::wstring defW = Utf8ToWide(defaultName);
    wcsncpy(fileBuf, defW.c_str(), MAX_PATH - 1);

    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = IsWindow(owner) ? owner : nullptr;
    ofn.lpstrFilter = L"PNG 图片 (*.png)\0*.png\0";
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = L"png";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!fnSave(&ofn)) return 1;

    std::string utf8 = WideToUtf8(fileBuf);
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD wr = 0;
    if (hOut && hOut != INVALID_HANDLE_VALUE) {
        WriteFile(hOut, utf8.data(), (DWORD)utf8.size(), &wr, nullptr);
    }
    return 0;
}

int RunIsolatedFolderPicker(const std::string& ownerHex) {
    HWND owner = reinterpret_cast<HWND>((uintptr_t)std::strtoull(ownerHex.c_str(), nullptr, 16));
    HWND validOwner = IsWindow(owner) ? owner : nullptr;
    std::string picked;

    // Prefer modern Explorer IFileOpenDialog (FOS_PICKFOLDERS)
    IFileOpenDialog* dlg = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg))) && dlg) {
        DWORD opts = 0;
        if (SUCCEEDED(dlg->GetOptions(&opts))) {
            dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR);
        }
        dlg->SetTitle(L"选择 CS2 日志目录（例如 ...\\game\\csgo）");
        if (SUCCEEDED(dlg->Show(validOwner))) {
            IShellItem* item = nullptr;
            if (SUCCEEDED(dlg->GetResult(&item)) && item) {
                PWSTR pathW = nullptr;
                if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &pathW)) && pathW) {
                    picked = WideToUtf8(pathW);
                    CoTaskMemFree(pathW);
                }
                item->Release();
            }
        }
        dlg->Release();
    } else if (HMODULE hShell = LoadLibraryW(L"shell32.dll")) {
        typedef PIDLIST_ABSOLUTE (WINAPI *FnBrowse)(LPBROWSEINFOW);
        typedef BOOL (WINAPI *FnPath)(PCIDLIST_ABSOLUTE, LPWSTR);
        auto fnBrowse = (FnBrowse)GetProcAddress(hShell, "SHBrowseForFolderW");
        auto fnPath = (FnPath)GetProcAddress(hShell, "SHGetPathFromIDListW");
        if (fnBrowse && fnPath) {
            BROWSEINFOW bi{};
            bi.hwndOwner = validOwner;
            bi.lpszTitle = L"选择 CS2 日志目录（例如 ...\\game\\csgo）";
            bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
            if (PIDLIST_ABSOLUTE pidl = fnBrowse(&bi)) {
                wchar_t pathW[MAX_PATH] = {};
                if (fnPath(pidl, pathW)) picked = WideToUtf8(pathW);
                CoTaskMemFree(pidl);
            }
        }
    }

    if (picked.empty()) return 1;
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD wr = 0;
    if (hOut && hOut != INVALID_HANDLE_VALUE) {
        WriteFile(hOut, picked.data(), (DWORD)picked.size(), &wr, nullptr);
    }
    return 0;
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int) {
    // Dynamic PerMonitorV2 DPI awareness (Win10 1703+ & Win11; graceful fallback on older Win10)
    typedef BOOL (WINAPI *FnSetDpiCtx)(HANDLE);
    if (HMODULE u32 = GetModuleHandleW(L"user32.dll")) {
        if (auto fn = (FnSetDpiCtx)GetProcAddress(u32, "SetProcessDpiAwarenessContext")) {
            fn(reinterpret_cast<HANDLE>(-4));
        }
    }
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    auto args = ParseCmdLineArgs(GetCommandLineW());
    // Out-of-process isolated native file/folder picker (exits immediately after dialog closes so 0 Shell DLLs pollute main process)
    if (args.size() >= 4 && args[1] == "--pick-save-png") {
        int rc = RunIsolatedSavePngPicker(args[2], args[3]);
        CoUninitialize();
        return rc;
    }
    if (args.size() >= 3 && args[1] == "--pick-folder") {
        int rc = RunIsolatedFolderPicker(args[2]);
        CoUninitialize();
        return rc;
    }

    std::string mode, argPath, themeOverride;
    for (size_t i = 1; i < args.size(); i++) {
        const std::string& a = args[i];
        if (a == "--theme" && i + 1 < args.size()) themeOverride = args[++i];
        else if (a == "--force-yahei") D2DEngine::SetForceYaHei(true);
        else if (a == "--self-test" || a == "--bench-stress") {
            mode = a.substr(2);
            if (i + 1 < args.size()) {
                const std::string& nxt = args[i + 1];
                if (nxt.rfind("--", 0) != 0) { argPath = nxt; i++; }
            }
        } else if (a == "--audit-layout") {
            mode = "audit-layout";
            if (i + 1 < args.size() && args[i + 1].rfind("--", 0) != 0) argPath = args[++i];
        } else if ((a == "--capture" || a == "--capture-expanded" || a == "--capture-trends" ||
                    a == "--capture-trends-bar" || a == "--capture-matches" ||
                    a == "--capture-guide" || a == "--capture-milestone-dialog" || a == "--capture-note-dialog" || a == "--capture-about-dialog" ||
                    a == "--export-card") && i + 1 < args.size()) {
            mode = a.substr(2);
            argPath = args[++i];
        }
    }

    std::string stateDir = GetStateDir();
    std::string statePath = stateDir + "\\state.json";

    if (mode == "self-test") {
        int rc = RunSelfTest(argPath);
        CoUninitialize();
        return rc;
    }

    MigrateLegacyStateIfNeeded(stateDir);

    if (mode == "bench-stress") {
        int rc = RunStressBench(hInst, statePath, argPath);
        CoUninitialize();
        return rc;
    }

    bool isHeadless = !mode.empty();
    HANDLE hMutex = nullptr;
    if (!isHeadless) {
        hMutex = CreateMutexW(nullptr, TRUE, L"Local\\CS2Log_SingleInstance_v1");
        if (GetLastError() == ERROR_ALREADY_EXISTS) {
            HWND existing = FindWindowW(L"CS2LogNativeV2Window", nullptr);
            if (!existing) existing = FindWindowW(nullptr, L"CS2Log");
            if (existing) {
                ShowWindow(existing, SW_RESTORE);
                SetForegroundWindow(existing);
            }
            if (hMutex) CloseHandle(hMutex);
            CoUninitialize();
            return 0;
        }
    }

    AppCore core(statePath, !isHeadless);
    std::string themeName = !themeOverride.empty() ? themeOverride : core.store.GetSetting("theme", "dark");
    bool isLight = (themeName == "light" || themeName == "LIGHT");

    int rc = 0;
    if (mode == "export-card") {
        auto recent = core.store.ListMatches("", "", "", true, std::nullopt, false, 1, 0);
        if (recent.empty()) recent = core.store.ListMatches("", "", "", false, std::nullopt, false, 1, 0);
        if (!recent.empty()) {
            auto fullM = core.store.GetMatchDetail(recent[0].id);
            const MatchRecord& targetM = fullM ? *fullM : recent[0];
            rc = ExportMatchShareCardPng(targetM, argPath, isLight, &core.hardware) ? 0 : 1;
        } else rc = 1;
    } else if (mode == "audit-layout") {
        AppWindow win(core, false);
        if (win.Create(hInst, false, isLight)) {
            std::string rep;
            bool ok = win.AuditLayoutInvariants(rep);
            if (!argPath.empty()) {
                std::string err;
                StatsStore::AtomicWriteUtf8(argPath, rep, err);
            }
            rc = ok ? 0 : 1;
        } else rc = 1;
    } else if (isHeadless) {
        AppWindow win(core, false);
        if (win.Create(hInst, false, isLight)) {
            if (mode == "capture-expanded") { win.SetProExpanded(true); win.ScrollTo(260.0f); }
            else if (mode == "capture-trends") { win.SetTrendChartBar(false, false); win.SwitchTab("trends"); }
            else if (mode == "capture-trends-bar") { win.SetTrendChartBar(true, false); win.SwitchTab("trends"); }
            else if (mode == "capture-matches") { win.SwitchTab("matches"); }
            else if (mode == "capture-guide") { win.OpenDirModal(); }
            else if (mode == "capture-milestone-dialog") { win.SwitchTab("trends"); win.OpenMilestoneModal(nullptr); }
            else if (mode == "capture-note-dialog") {
                auto recent = core.store.ListMatches("", "", "", false, std::nullopt, false, 1, 0);
                if (!recent.empty()) win.OpenMatchNoteModal(recent[0]);
            }
            else if (mode == "capture-about-dialog") { win.OpenAboutModal(); }
            rc = win.CaptureToPng(argPath) ? 0 : 1;
        } else rc = 1;
    } else {
        AppWindow win(core, true);
        if (win.Create(hInst, true, isLight)) {
            rc = win.RunMessageLoop();
        } else rc = 1;
    }

    if (hMutex) {
        ReleaseMutex(hMutex);
        CloseHandle(hMutex);
    }
    CoUninitialize();
    return rc;
}
