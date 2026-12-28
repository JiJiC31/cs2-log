#include "log_discover.h"
#include <shlobj.h>
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <set>

namespace fs = std::filesystem;

namespace cs2log {

namespace {

std::string ToLowerAscii(std::string s) {
    for (char& c : s) {
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    }
    return s;
}

bool IEquals(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); i++) {
        char ca = a[i], cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca = (char)(ca - 'A' + 'a');
        if (cb >= 'A' && cb <= 'Z') cb = (char)(cb - 'A' + 'a');
        if (ca != cb) return false;
    }
    return true;
}

std::string TrimStr(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && (unsigned char)s[a] <= ' ') a++;
    while (b > a && (unsigned char)s[b - 1] <= ' ') b--;
    return s.substr(a, b - a);
}

std::string TrimQuotes(const std::string& s) {
    std::string t = TrimStr(s);
    while (!t.empty() && (t.front() == '"' || t.front() == '\'')) t.erase(t.begin());
    while (!t.empty() && (t.back() == '"' || t.back() == '\'')) t.pop_back();
    return TrimStr(t);
}

std::string NormalizeWinPath(const std::string& raw) {
    std::string s = raw;
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '\\' && i + 1 < s.size() && s[i + 1] == '\\') {
            out.push_back('\\');
            i++;
        } else if (s[i] == '/') {
            out.push_back('\\');
        } else {
            out.push_back(s[i]);
        }
    }
    return TrimQuotes(out);
}

std::string BaseNameUtf8(const std::string& p) {
    size_t pos = p.find_last_of("\\/");
    return pos == std::string::npos ? p : p.substr(pos + 1);
}

std::string DirNameUtf8(const std::string& p) {
    size_t pos = p.find_last_of("\\/");
    return pos == std::string::npos ? std::string() : p.substr(0, pos);
}

std::string JoinPath(const std::string& a, const std::string& b) {
    if (a.empty()) return b;
    if (b.empty()) return a;
    if (a.back() == '\\' || a.back() == '/') return a + b;
    return a + "\\" + b;
}

bool PathExistsDir(const std::string& p) {
    DWORD attr = GetFileAttributesW(Utf8ToWide(p).c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

bool PathExistsFile(const std::string& p) {
    DWORD attr = GetFileAttributesW(Utf8ToWide(p).c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

bool IsAllDigits(const std::string& s) {
    if (s.empty()) return false;
    for (char c : s) if (c < '0' || c > '9') return false;
    return true;
}

bool ParsePwaLogFilename(const std::string& filename, std::string* steamIdOut = nullptr, std::string* ymdOut = nullptr) {
    std::string low = ToLowerAscii(filename);
    if (low.size() < 17) return false;
    if (low.compare(0, 4, "pwa_") != 0) return false;
    if (low.compare(low.size() - 4, 4, ".log") != 0) return false;
    std::string mid = low.substr(4, low.size() - 8);
    size_t u = mid.find('_');
    if (u == std::string::npos || u == 0) return false;
    std::string sid = mid.substr(0, u);
    std::string ymd = mid.substr(u + 1);
    if (ymd.size() != 8 || !IsAllDigits(sid) || !IsAllDigits(ymd)) return false;
    if (steamIdOut) *steamIdOut = sid;
    if (ymdOut) *ymdOut = ymd;
    return true;
}

void AddUniquePath(std::vector<std::string>& list, const std::string& path) {
    if (path.empty()) return;
    for (const auto& x : list) {
        if (IEquals(x, path)) return;
    }
    list.push_back(path);
}

std::string ReadRegStringW(HKEY root, const wchar_t* subkey, const wchar_t* name) {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(root, subkey, 0, KEY_READ, &hKey) != ERROR_SUCCESS) return "";
    DWORD type = 0, sz = 0;
    std::string res;
    if (RegQueryValueExW(hKey, name, nullptr, &type, nullptr, &sz) == ERROR_SUCCESS &&
        (type == REG_SZ || type == REG_EXPAND_SZ) && sz >= 2) {
        std::wstring buf(sz / sizeof(wchar_t), L'\0');
        if (RegQueryValueExW(hKey, name, nullptr, &type, reinterpret_cast<LPBYTE>(&buf[0]), &sz) == ERROR_SUCCESS) {
            while (!buf.empty() && buf.back() == L'\0') buf.pop_back();
            res = TrimStr(WideToUtf8(buf));
        }
    }
    RegCloseKey(hKey);
    return res;
}

bool ReadFileSharedUtf8(const std::string& path, std::string& out, size_t maxBytes = 64 * 1024 * 1024) {
    HANDLE h = CreateFileW(Utf8ToWide(path).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER li{};
    if (!GetFileSizeEx(h, &li) || li.QuadPart < 0 || (uint64_t)li.QuadPart > maxBytes) {
        CloseHandle(h);
        return false;
    }
    out.resize((size_t)li.QuadPart);
    DWORD total = 0;
    while (total < (DWORD)out.size()) {
        DWORD rd = 0;
        if (!ReadFile(h, &out[total], (DWORD)out.size() - total, &rd, nullptr) || rd == 0) break;
        total += rd;
    }
    out.resize(total);
    CloseHandle(h);
    return true;
}

struct VdfToken {
    bool is_brace = false;
    std::string val;
};

std::vector<VdfToken> TokenizeVdf(const std::string& text) {
    std::vector<VdfToken> tokens;
    size_t n = text.size(), i = 0;
    while (i < n) {
        char ch = text[i];
        if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') { i++; continue; }
        if (ch == '/' && i + 1 < n && text[i + 1] == '/') {
            i += 2;
            while (i < n && text[i] != '\n') i++;
            continue;
        }
        if (ch == '{' || ch == '}') {
            tokens.push_back({true, ch == '{' ? "{" : "}"});
            i++;
            continue;
        }
        if (ch == '"') {
            i++;
            std::string s;
            while (i < n) {
                char c = text[i++];
                if (c == '\\' && i < n) {
                    char e = text[i++];
                    if (e == '\\') s.push_back('\\');
                    else if (e == '"') s.push_back('"');
                    else if (e == 'n') s.push_back('\n');
                    else if (e == 'r') s.push_back('\r');
                    else if (e == 't') s.push_back('\t');
                    else s.push_back(e);
                } else if (c == '"') {
                    break;
                } else {
                    s.push_back(c);
                }
            }
            tokens.push_back({false, std::move(s)});
            continue;
        }
        i++;
    }
    return tokens;
}

std::vector<std::string> GetSteamRoots() {
    std::vector<std::string> roots;
    std::string hkcu = ReadRegStringW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath");
    if (!hkcu.empty()) AddUniquePath(roots, NormalizeWinPath(hkcu));
    std::string hklm = ReadRegStringW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\Valve\\Steam", L"InstallPath");
    if (!hklm.empty()) AddUniquePath(roots, NormalizeWinPath(hklm));
    return roots;
}

void ParseLibraryFolders(const std::string& vdfPath, std::string& libFor730, std::vector<std::string>& allLibs) {
    libFor730.clear();
    allLibs.clear();
    std::string text;
    if (!ReadFileSharedUtf8(vdfPath, text, 8 * 1024 * 1024)) return;
    auto tokens = TokenizeVdf(text);

    std::vector<std::string> stack;
    std::optional<std::string> pendingKey;
    std::string curLibPath;
    bool curHas730 = false;

    for (const auto& tok : tokens) {
        if (tok.is_brace) {
            if (tok.val == "{") {
                std::string sec = pendingKey ? ToLowerAscii(*pendingKey) : "";
                stack.push_back(sec);
                pendingKey.reset();
                if (stack.size() == 2) { curLibPath.clear(); curHas730 = false; }
            } else {
                if (stack.size() == 2 && !curLibPath.empty()) {
                    std::string norm = NormalizeWinPath(curLibPath);
                    AddUniquePath(allLibs, norm);
                    if (curHas730 && libFor730.empty()) libFor730 = norm;
                }
                if (!stack.empty()) stack.pop_back();
                pendingKey.reset();
            }
        } else {
            if (!pendingKey) {
                pendingKey = tok.val;
            } else {
                std::string kLow = ToLowerAscii(*pendingKey);
                if (stack.size() == 1 && stack[0] == "libraryfolders" && IsAllDigits(*pendingKey) && !tok.val.empty()) {
                    AddUniquePath(allLibs, NormalizeWinPath(tok.val));
                } else if (stack.size() == 2 && kLow == "path") {
                    curLibPath = tok.val;
                } else if (stack.size() == 3 && stack.back() == "apps" && *pendingKey == "730") {
                    curHas730 = true;
                }
                pendingKey.reset();
            }
        }
    }
}

std::string ReadAppManifestInstallDir(const std::string& acfPath) {
    std::string text;
    if (!ReadFileSharedUtf8(acfPath, text, 2 * 1024 * 1024)) return "";
    auto tokens = TokenizeVdf(text);
    for (size_t i = 0; i + 1 < tokens.size(); i++) {
        if (!tokens[i].is_brace && !tokens[i + 1].is_brace && IEquals(tokens[i].val, "installdir")) {
            return TrimStr(tokens[i + 1].val);
        }
    }
    return "";
}

bool HasTokenFlag(const std::string& opts, const std::string& flagLower) {
    std::string low = ToLowerAscii(opts);
    size_t pos = 0;
    while ((pos = low.find(flagLower, pos)) != std::string::npos) {
        bool leftOk = (pos == 0 || (unsigned char)low[pos - 1] <= ' ');
        size_t endPos = pos + flagLower.size();
        bool rightOk = (endPos == low.size() || (unsigned char)low[endPos] <= ' ');
        if (leftOk && rightOk) return true;
        pos = endPos;
    }
    return false;
}

void ParseLocalConfig730(const std::string& vdfPath, bool& found730, std::string& launchOpts, int64_t& lastPlayed) {
    found730 = false;
    launchOpts.clear();
    lastPlayed = 0;
    std::string text;
    if (!ReadFileSharedUtf8(vdfPath, text, 32 * 1024 * 1024)) return;
    auto tokens = TokenizeVdf(text);
    std::vector<std::string> stack;
    std::optional<std::string> pendingKey;

    for (const auto& tok : tokens) {
        if (tok.is_brace) {
            if (tok.val == "{") {
                stack.push_back(pendingKey ? ToLowerAscii(*pendingKey) : "");
                pendingKey.reset();
                if (stack.size() >= 2 && stack.back() == "730" && stack[stack.size() - 2] == "apps") {
                    found730 = true;
                }
            } else {
                if (!stack.empty()) stack.pop_back();
                pendingKey.reset();
            }
        } else {
            if (!pendingKey) {
                pendingKey = tok.val;
            } else {
                if (stack.size() >= 2 && stack.back() == "730" && stack[stack.size() - 2] == "apps") {
                    if (IEquals(*pendingKey, "LaunchOptions")) {
                        launchOpts = tok.val;
                    } else if (IEquals(*pendingKey, "LastPlayed")) {
                        lastPlayed = std::strtoll(tok.val.c_str(), nullptr, 10);
                    }
                }
                pendingKey.reset();
            }
        }
    }
}

const char* kCsgoSubPath = "steamapps\\common\\Counter-Strike Global Offensive\\game\\csgo";

void DiscoverViaRegistry(std::vector<std::string>& candidates, std::string& primaryHit) {
    candidates.clear();
    primaryHit.clear();
    auto roots = GetSteamRoots();
    for (const auto& root : roots) {
        std::string vdf = JoinPath(root, "steamapps\\libraryfolders.vdf");
        std::string lib730;
        std::vector<std::string> allLibs;
        ParseLibraryFolders(vdf, lib730, allLibs);

        std::vector<std::string> ordered;
        if (!lib730.empty()) AddUniquePath(ordered, lib730);
        for (const auto& l : allLibs) AddUniquePath(ordered, l);
        AddUniquePath(ordered, root);

        for (const auto& lib : ordered) {
            std::string acf = JoinPath(lib, "steamapps\\appmanifest_730.acf");
            std::string inst = ReadAppManifestInstallDir(acf);
            std::string csgoDir = !inst.empty()
                ? JoinPath(lib, "steamapps\\common\\" + inst + "\\game\\csgo")
                : JoinPath(lib, kCsgoSubPath);
            if (PathExistsDir(csgoDir)) {
                AddUniquePath(candidates, csgoDir);
                if (primaryHit.empty() && !inst.empty()) primaryHit = csgoDir;
            }
        }
    }
}

std::vector<std::string> DiscoverViaAppData() {
    std::vector<std::string> cands;
    wchar_t appDataW[MAX_PATH] = {};
    DWORD n = GetEnvironmentVariableW(L"APPDATA", appDataW, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return cands;
    std::string appData = WideToUtf8(appDataW);
    std::string roots[2] = { JoinPath(appData, "perfectworldarena"), JoinPath(appData, "Wmpvp") };
    const char* needle = "counter-strike global offensive";
    int scanned = 0;

    for (const auto& root : roots) {
        if (!PathExistsDir(root)) continue;
        std::vector<std::string> files;
        std::error_code ec;
        for (auto it = fs::directory_iterator(fs::path(Utf8ToWide(root)), ec); !ec && it != fs::directory_iterator(); ++it) {
            if (files.size() >= 20) break;
            if (it->is_regular_file(ec)) {
                files.push_back(WideToUtf8(it->path().wstring()));
            } else if (it->is_directory(ec)) {
                std::error_code ec2;
                for (auto it2 = fs::directory_iterator(it->path(), ec2); !ec2 && it2 != fs::directory_iterator(); ++it2) {
                    if (files.size() >= 20) break;
                    if (it2->is_regular_file(ec2)) files.push_back(WideToUtf8(it2->path().wstring()));
                }
            }
        }
        for (const auto& fp : files) {
            if (scanned >= 20) break;
            std::string content;
            if (!ReadFileSharedUtf8(fp, content, 512 * 1024)) continue;
            scanned++;
            std::string low = ToLowerAscii(content);
            size_t pos = 0;
            while ((pos = low.find(needle, pos)) != std::string::npos) {
                size_t endPos = pos + std::strlen(needle);
                size_t start = pos;
                while (start > 0 && content[start - 1] != '"' && content[start - 1] != '\'' &&
                       content[start - 1] != '\r' && content[start - 1] != '\n' && content[start - 1] != '\t') {
                    start--;
                }
                if (endPos - start >= 3 && std::isalpha((unsigned char)content[start]) && content[start + 1] == ':') {
                    std::string base = NormalizeWinPath(content.substr(start, endPos - start));
                    std::string csgoDir = JoinPath(base, "game\\csgo");
                    if (PathExistsDir(csgoDir)) AddUniquePath(cands, csgoDir);
                }
                pos = endPos;
            }
        }
    }
    return cands;
}

std::vector<std::string> DiscoverViaFixedDrives() {
    std::vector<std::string> cands;
    const char* rels[] = {
        "SteamLibrary\\steamapps\\common\\Counter-Strike Global Offensive\\game\\csgo",
        "Steam\\steamapps\\common\\Counter-Strike Global Offensive\\game\\csgo",
        "Program Files (x86)\\Steam\\steamapps\\common\\Counter-Strike Global Offensive\\game\\csgo",
        "Program Files\\Steam\\steamapps\\common\\Counter-Strike Global Offensive\\game\\csgo"
    };
    DWORD mask = GetLogicalDrives();
    for (int i = 0; i < 26; i++) {
        if ((mask & (1u << i)) == 0) continue;
        wchar_t rootW[4] = { (wchar_t)(L'A' + i), L':', L'\\', L'\0' };
        if (GetDriveTypeW(rootW) != DRIVE_FIXED) continue;
        std::string root(1, (char)('A' + i));
        root += ":\\";
        for (const char* rel : rels) {
            std::string dir = root + rel;
            if (PathExistsDir(dir)) AddUniquePath(cands, dir);
        }
    }
    return cands;
}

std::string PickBest(const std::vector<std::string>& cands, int& bestCount) {
    std::string best = cands[0];
    bestCount = (int)LogDiscover::ListSupportedLogs(best).size();
    for (size_t i = 1; i < cands.size(); i++) {
        int cnt = (int)LogDiscover::ListSupportedLogs(cands[i]).size();
        if (cnt > bestCount) { bestCount = cnt; best = cands[i]; }
    }
    return best;
}

} // namespace

bool LogDiscover::IsPwaLogFile(const std::string& filepath) {
    if (filepath.empty()) return false;
    return ParsePwaLogFilename(BaseNameUtf8(filepath));
}

bool LogDiscover::IsConsoleLogFile(const std::string& filepath) {
    if (filepath.empty()) return false;
    return IEquals(BaseNameUtf8(filepath), "console.log");
}

bool LogDiscover::IsSupportedLogFile(const std::string& filepath) {
    return IsPwaLogFile(filepath) || IsConsoleLogFile(filepath);
}

bool LogDiscover::LooksLikeCsgoDir(const std::string& dir) {
    if (!PathExistsDir(dir)) return false;
    if (PathExistsFile(JoinPath(dir, "pak01_dir.vpk"))) return true;
    if (PathExistsDir(JoinPath(dir, "cfg"))) return true;
    std::string parent = DirNameUtf8(dir);
    if (!parent.empty()) {
        if (PathExistsFile(JoinPath(parent, "bin\\win64\\cs2.exe"))) return true;
        if (PathExistsFile(JoinPath(parent, "csgo.exe"))) return true;
    }
    return false;
}

std::vector<std::string> LogDiscover::ListPwaLogs(const std::string& dir) {
    std::vector<std::string> out;
    if (!PathExistsDir(dir)) return out;
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW(Utf8ToWide(JoinPath(dir, "pwa_*.log")).c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
            out.push_back(JoinPath(dir, WideToUtf8(fd.cFileName)));
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return out;
}

std::vector<std::string> LogDiscover::ListSupportedLogs(const std::string& dir) {
    std::vector<std::string> logs;
    if (!PathExistsDir(dir)) return logs;
    for (const auto& p : ListPwaLogs(dir)) AddUniquePath(logs, p);
    std::string consolePath = JoinPath(dir, "console.log");
    if (PathExistsFile(consolePath)) AddUniquePath(logs, consolePath);
    return logs;
}

LogDiagnostics LogDiscover::InspectSteamLaunchOptions() {
    LogDiagnostics diag;
    auto roots = GetSteamRoots();
    bool hasBest = false;
    bool bestCondebug = false;
    int64_t bestLastPlayed = -1;

    for (const auto& root : roots) {
        std::string userData = JoinPath(root, "userdata");
        if (!PathExistsDir(userData)) continue;
        WIN32_FIND_DATAW fd{};
        HANDLE h = FindFirstFileW(Utf8ToWide(JoinPath(userData, "*")).c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE) continue;
        do {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) continue;
            std::wstring name = fd.cFileName;
            if (name == L"." || name == L"..") continue;
            std::string vdf = JoinPath(JoinPath(userData, WideToUtf8(name)), "config\\localconfig.vdf");
            if (!PathExistsFile(vdf)) continue;
            bool found730 = false;
            std::string opts;
            int64_t lp = 0;
            ParseLocalConfig730(vdf, found730, opts, lp);
            if (!found730) continue;
            bool hasCd = HasTokenFlag(opts, "-condebug");
            bool take = !hasBest || lp > bestLastPlayed || (lp == bestLastPlayed && hasCd && !bestCondebug);
            if (take) {
                hasBest = true;
                bestCondebug = hasCd;
                bestLastPlayed = lp;
                diag.steam_config_found = true;
                diag.steam_config_path = vdf;
                diag.steam_launch_options = opts;
                diag.has_condebug = hasCd;
                diag.has_append = HasTokenFlag(opts, "-consolelog_append");
            }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    return diag;
}

DiscoverResult LogDiscover::DiscoverCsgoLogDir() {
    DiscoverResult res;
    std::vector<std::string> regCands;
    std::string regPrimary;
    DiscoverViaRegistry(regCands, regPrimary);
    for (const auto& c : regCands) AddUniquePath(res.candidates, c);
    if (!regPrimary.empty()) {
        res.path = regPrimary;
        res.source = "registry+vdf+acf";
        res.log_count = (int)ListSupportedLogs(regPrimary).size();
        return res;
    }
    if (!regCands.empty()) {
        res.path = PickBest(regCands, res.log_count);
        res.source = "registry+vdf+acf";
        return res;
    }

    auto appCands = DiscoverViaAppData();
    for (const auto& c : appCands) AddUniquePath(res.candidates, c);
    if (!appCands.empty()) {
        res.path = PickBest(appCands, res.log_count);
        res.source = "pwa_appdata";
        return res;
    }

    auto drvCands = DiscoverViaFixedDrives();
    for (const auto& c : drvCands) AddUniquePath(res.candidates, c);
    if (!drvCands.empty()) {
        res.path = PickBest(drvCands, res.log_count);
        res.source = "fixed_drive_scan";
        return res;
    }

    res.source = "not_found";
    return res;
}

ValidateResult LogDiscover::ValidateLogDir(const std::string& rawPath) {
    ValidateResult r;
    std::string cleaned = TrimQuotes(rawPath);
    if (cleaned.empty()) {
        r.error = "路径不能为空";
        return r;
    }
    bool isFile = PathExistsFile(cleaned);
    bool isDir = PathExistsDir(cleaned);
    if (!isFile && !isDir) {
        r.path = cleaned;
        r.error = "路径不存在: " + cleaned;
        return r;
    }
    if (isFile && !IsSupportedLogFile(cleaned)) {
        r.path = cleaned;
        r.error = "仅支持 pwa_*.log 或 console.log 日志文件";
        return r;
    }
    std::string target = isFile ? DirNameUtf8(cleaned) : cleaned;
    if (target.empty() || !PathExistsDir(target)) {
        r.path = target;
        r.error = "目标路径不是有效目录";
        return r;
    }
    auto logs = ListSupportedLogs(target);
    std::set<std::string> ids;
    for (const auto& p : logs) {
        std::string sid;
        if (ParsePwaLogFilename(BaseNameUtf8(p), &sid)) ids.insert(sid);
    }
    r.steam_ids.assign(ids.begin(), ids.end());
    r.path = target;
    r.log_count = (int)logs.size();
    if (logs.empty() && !LooksLikeCsgoDir(target)) {
        r.error = "该目录下未找到 CS2 日志文件（pwa_*.log 或 console.log），也不是有效的 game\\csgo 目录";
        return r;
    }
    r.valid = true;
    return r;
}

} // namespace cs2log
