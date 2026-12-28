#pragma once
#include <string>

namespace cs2log {

struct SemVer {
    int major = 0;
    int minor = 0;
    int patch = 0;
    bool valid = false;
};

struct UpdateCheckResult {
    bool ok = false;
    bool has_update = false;
    std::string latest_tag;
    std::string source_name; // "Gitee" | "GitHub"
    std::string error;
};

class AppUpdater {
public:
    static constexpr const char* kAppVersion = "2.0.4";
    static constexpr const char* kGiteeReleasesUrl = "https://gitee.com/JiJiC31/cs2-log/releases";
    static constexpr const char* kGithubReleasesUrl = "https://github.com/JiJiC31/cs2-log/releases";

    static SemVer ParseSemVer(const std::string& tag);
    static bool IsNewerVersion(const std::string& remoteTag, const std::string& currentVer = kAppVersion);
    static std::string ExtractTagFromLocation(const std::string& location);

    // Pure on-demand read-only HEAD request via dynamically loaded winhttp.dll (0 static imports, 0 idle footprint).
    // Never downloads or modifies any executable on disk.
    static UpdateCheckResult CheckLatestRelease();

    // Pure on-demand browser launch via dynamically loaded shell32.dll (0 static imports).
    static bool OpenUrlInBrowser(const std::string& utf8Url);

    // Highlights the current CS2Log.exe in Windows Explorer so users can easily locate and replace it.
    static bool RevealCurrentExeInExplorer();
};

} // namespace cs2log
