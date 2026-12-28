#include "updater.h"
#include "types.h"

#include <cstdio>
#include <cstdlib>
#include <vector>

namespace cs2log {

namespace {

// Minimal WinHTTP ABI declarations so we never statically link winhttp.lib
using HINTERNET = void*;
using INTERNET_PORT = WORD;
constexpr DWORD kWinHttpAccessAutoProxy = 4;
constexpr DWORD kWinHttpAccessDefaultProxy = 0;
constexpr DWORD kWinHttpFlagSecure = 0x00800000;
constexpr DWORD kWinHttpOptionRedirectPolicy = 88;
constexpr DWORD kWinHttpRedirectPolicyNever = 0;
constexpr DWORD kWinHttpQueryLocation = 33;
constexpr DWORD kWinHttpQueryStatusCode = 19;
constexpr DWORD kWinHttpQueryFlagNumber = 0x20000000;

using FnWinHttpOpen = HINTERNET(WINAPI*)(LPCWSTR, DWORD, LPCWSTR, LPCWSTR, DWORD);
using FnWinHttpSetTimeouts = BOOL(WINAPI*)(HINTERNET, int, int, int, int);
using FnWinHttpConnect = HINTERNET(WINAPI*)(HINTERNET, LPCWSTR, INTERNET_PORT, DWORD);
using FnWinHttpOpenRequest = HINTERNET(WINAPI*)(HINTERNET, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR*, DWORD);
using FnWinHttpSetOption = BOOL(WINAPI*)(HINTERNET, DWORD, LPVOID, DWORD);
using FnWinHttpSendRequest = BOOL(WINAPI*)(HINTERNET, LPCWSTR, DWORD, LPVOID, DWORD, DWORD, DWORD_PTR);
using FnWinHttpReceiveResponse = BOOL(WINAPI*)(HINTERNET, LPVOID);
using FnWinHttpQueryHeaders = BOOL(WINAPI*)(HINTERNET, DWORD, LPCWSTR, LPVOID, LPDWORD, LPDWORD);
using FnWinHttpCloseHandle = BOOL(WINAPI*)(HINTERNET);

struct WinHttpApi {
    HMODULE mod = nullptr;
    FnWinHttpOpen Open = nullptr;
    FnWinHttpSetTimeouts SetTimeouts = nullptr;
    FnWinHttpConnect Connect = nullptr;
    FnWinHttpOpenRequest OpenRequest = nullptr;
    FnWinHttpSetOption SetOption = nullptr;
    FnWinHttpSendRequest SendRequest = nullptr;
    FnWinHttpReceiveResponse ReceiveResponse = nullptr;
    FnWinHttpQueryHeaders QueryHeaders = nullptr;
    FnWinHttpCloseHandle CloseHandle = nullptr;

    bool Load() {
        mod = LoadLibraryW(L"winhttp.dll");
        if (!mod) return false;
        Open = reinterpret_cast<FnWinHttpOpen>(GetProcAddress(mod, "WinHttpOpen"));
        SetTimeouts = reinterpret_cast<FnWinHttpSetTimeouts>(GetProcAddress(mod, "WinHttpSetTimeouts"));
        Connect = reinterpret_cast<FnWinHttpConnect>(GetProcAddress(mod, "WinHttpConnect"));
        OpenRequest = reinterpret_cast<FnWinHttpOpenRequest>(GetProcAddress(mod, "WinHttpOpenRequest"));
        SetOption = reinterpret_cast<FnWinHttpSetOption>(GetProcAddress(mod, "WinHttpSetOption"));
        SendRequest = reinterpret_cast<FnWinHttpSendRequest>(GetProcAddress(mod, "WinHttpSendRequest"));
        ReceiveResponse = reinterpret_cast<FnWinHttpReceiveResponse>(GetProcAddress(mod, "WinHttpReceiveResponse"));
        QueryHeaders = reinterpret_cast<FnWinHttpQueryHeaders>(GetProcAddress(mod, "WinHttpQueryHeaders"));
        CloseHandle = reinterpret_cast<FnWinHttpCloseHandle>(GetProcAddress(mod, "WinHttpCloseHandle"));
        return Open && SetTimeouts && Connect && OpenRequest && SetOption &&
               SendRequest && ReceiveResponse && QueryHeaders && CloseHandle;
    }

    ~WinHttpApi() {
        if (mod) FreeLibrary(mod);
    }
};

bool QueryLatestTagViaRedirect(const WinHttpApi& api, const wchar_t* host, const wchar_t* path,
                               int timeoutMs, std::string& tagOut) {
    tagOut.clear();
    HINTERNET hSess = api.Open(L"CS2Log-UpdateCheck/2.0", kWinHttpAccessAutoProxy, nullptr, nullptr, 0);
    if (!hSess) hSess = api.Open(L"CS2Log-UpdateCheck/2.0", kWinHttpAccessDefaultProxy, nullptr, nullptr, 0);
    if (!hSess) return false;

    api.SetTimeouts(hSess, timeoutMs, timeoutMs, timeoutMs, timeoutMs);
    HINTERNET hConn = api.Connect(hSess, host, 443, 0);
    if (!hConn) { api.CloseHandle(hSess); return false; }

    HINTERNET hReq = api.OpenRequest(hConn, L"HEAD", path, nullptr, nullptr, nullptr, kWinHttpFlagSecure);
    if (!hReq) { api.CloseHandle(hConn); api.CloseHandle(hSess); return false; }

    DWORD noRedirect = kWinHttpRedirectPolicyNever;
    api.SetOption(hReq, kWinHttpOptionRedirectPolicy, &noRedirect, sizeof(noRedirect));

    bool ok = false;
    if (api.SendRequest(hReq, nullptr, 0, nullptr, 0, 0, 0) && api.ReceiveResponse(hReq, nullptr)) {
        DWORD statusCode = 0;
        DWORD scSize = sizeof(statusCode);
        if (api.QueryHeaders(hReq, kWinHttpQueryStatusCode | kWinHttpQueryFlagNumber, nullptr, &statusCode, &scSize, nullptr)) {
            if (statusCode == 301 || statusCode == 302 || statusCode == 303 || statusCode == 307 || statusCode == 308) {
                DWORD locBytes = 0;
                api.QueryHeaders(hReq, kWinHttpQueryLocation, nullptr, nullptr, &locBytes, nullptr);
                if (locBytes > 0 && locBytes < 4096) {
                    std::wstring locW(locBytes / sizeof(wchar_t) + 1, L'\0');
                    if (api.QueryHeaders(hReq, kWinHttpQueryLocation, nullptr, &locW[0], &locBytes, nullptr)) {
                        size_t nul = locW.find(L'\0');
                        if (nul != std::wstring::npos) locW.resize(nul);
                        std::string tag = AppUpdater::ExtractTagFromLocation(WideToUtf8(locW));
                        if (AppUpdater::ParseSemVer(tag).valid) {
                            tagOut = tag;
                            ok = true;
                        }
                    }
                }
            }
        }
    }

    api.CloseHandle(hReq);
    api.CloseHandle(hConn);
    api.CloseHandle(hSess);
    return ok;
}

} // namespace

SemVer AppUpdater::ParseSemVer(const std::string& tag) {
    SemVer v;
    size_t i = 0;
    while (i < tag.size() && ((unsigned char)tag[i] <= ' ' || tag[i] == 'v' || tag[i] == 'V')) i++;
    if (i >= tag.size()) return v;
    int a = 0, b = 0, c = 0;
    int n = std::sscanf(tag.c_str() + i, "%d.%d.%d", &a, &b, &c);
    if (n >= 2 && a >= 0 && b >= 0 && c >= 0) {
        v.major = a;
        v.minor = b;
        v.patch = (n == 3) ? c : 0;
        v.valid = true;
    }
    return v;
}

bool AppUpdater::IsNewerVersion(const std::string& remoteTag, const std::string& currentVer) {
    SemVer r = ParseSemVer(remoteTag);
    SemVer c = ParseSemVer(currentVer);
    if (!r.valid || !c.valid) return false;
    if (r.major != c.major) return r.major > c.major;
    if (r.minor != c.minor) return r.minor > c.minor;
    return r.patch > c.patch;
}

std::string AppUpdater::ExtractTagFromLocation(const std::string& location) {
    if (location.empty()) return "";
    std::string s = location;
    size_t q = s.find_first_of("?#");
    if (q != std::string::npos) s.resize(q);
    while (!s.empty() && s.back() == '/') s.pop_back();
    size_t slash = s.rfind('/');
    if (slash == std::string::npos || slash + 1 >= s.size()) return "";
    return s.substr(slash + 1);
}

UpdateCheckResult AppUpdater::CheckLatestRelease() {
    UpdateCheckResult res;
    WinHttpApi api;
    if (!api.Load()) {
        res.error = "系统网络组件不可用";
        return res;
    }

    // Domestic-first: Gitee (~80ms without proxy in China), fallback to GitHub
    std::string tag;
    if (QueryLatestTagViaRedirect(api, L"gitee.com", L"/JiJiC31/cs2-log/releases/latest", 3500, tag)) {
        res.ok = true;
        res.source_name = "Gitee";
        res.latest_tag = tag;
        res.has_update = IsNewerVersion(tag, kAppVersion);
        return res;
    }
    if (QueryLatestTagViaRedirect(api, L"github.com", L"/JiJiC31/cs2-log/releases/latest", 4500, tag)) {
        res.ok = true;
        res.source_name = "GitHub";
        res.latest_tag = tag;
        res.has_update = IsNewerVersion(tag, kAppVersion);
        return res;
    }

    res.error = "未能连接到 Gitee 或 GitHub，可直接点击下方链接手动查看";
    return res;
}

bool AppUpdater::OpenUrlInBrowser(const std::string& utf8Url) {
    if (utf8Url.empty()) return false;
    HMODULE hShell = LoadLibraryW(L"shell32.dll");
    if (!hShell) return false;
    using FnShellExecuteW = HINSTANCE(WINAPI*)(HWND, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, INT);
    auto fn = reinterpret_cast<FnShellExecuteW>(GetProcAddress(hShell, "ShellExecuteW"));
    bool ok = false;
    if (fn) {
        std::wstring wurl = Utf8ToWide(utf8Url);
        HINSTANCE r = fn(nullptr, L"open", wurl.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        ok = (reinterpret_cast<INT_PTR>(r) > 32);
    }
    FreeLibrary(hShell);
    return ok;
}

bool AppUpdater::RevealCurrentExeInExplorer() {
    wchar_t exePath[MAX_PATH]{};
    DWORD n = GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return false;
    std::wstring cmd = L"explorer.exe /select,\"" + std::wstring(exePath) + L"\"";
    std::vector<wchar_t> cmdBuf(cmd.begin(), cmd.end());
    cmdBuf.push_back(L'\0');
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmdBuf.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
        return false;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

} // namespace cs2log
