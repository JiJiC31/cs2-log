#include "log_parser.h"
#include "log_discover.h"
#include "sha1.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fstream>
#include <sstream>

namespace cs2log {

namespace {

// Civil date helpers (Howard Hinnant algorithm — exact, zero timezone/DST bugs)
int64_t DaysFromCivil(int y, int m, int d) {
    y -= m <= 2;
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = (unsigned)(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (int64_t)doe - 719468;
}

bool IsValidDate(int y, int m, int d) {
    if (y < 1 || m < 1 || m > 12 || d < 1) return false;
    static const int mdays[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
    int maxd = mdays[m - 1];
    if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || (y % 400 == 0))) maxd = 29;
    return d <= maxd;
}

struct YMD { int y = 2026, m = 1, d = 1; };

YMD TodayLocalYMD() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    return { (int)st.wYear, (int)st.wMonth, (int)st.wDay };
}

YMD FileLastWriteLocalYMD(const std::string& path) {
    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (GetFileAttributesExW(Utf8ToWide(path).c_str(), GetFileExInfoStandard, &fad)) {
        FILETIME localFt{};
        SYSTEMTIME st{};
        if (FileTimeToLocalFileTime(&fad.ftLastWriteTime, &localFt) && FileTimeToSystemTime(&localFt, &st)) {
            return { (int)st.wYear, (int)st.wMonth, (int)st.wDay };
        }
    }
    return TodayLocalYMD();
}

std::string FormatTimestamp(int y, int m, int d, int hh, int mi, int ss) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d", y, m, d, hh, mi, ss);
    return std::string(buf);
}

std::string ResolveTimestamp(int mm, int dd, int hh, int mi, int ss, YMD baseDate, bool preferPast) {
    int64_t baseDays = DaysFromCivil(baseDate.y, baseDate.m, baseDate.d);
    YMD best = baseDate;
    if (preferPast) {
        if (IsValidDate(baseDate.y, mm, dd)) {
            int64_t cand = DaysFromCivil(baseDate.y, mm, dd);
            if (cand - baseDays > 2 && IsValidDate(baseDate.y - 1, mm, dd)) {
                best = { baseDate.y - 1, mm, dd };
            } else {
                best = { baseDate.y, mm, dd };
            }
        } else {
            int64_t bestDiff = -1;
            for (int y = baseDate.y; y >= baseDate.y - 4; y--) {
                if (!IsValidDate(y, mm, dd)) continue;
                int64_t cand = DaysFromCivil(y, mm, dd);
                if (cand > baseDays + 2) continue;
                int64_t diff = std::llabs(cand - baseDays);
                if (bestDiff < 0 || diff < bestDiff) { bestDiff = diff; best = { y, mm, dd }; }
            }
        }
        return FormatTimestamp(best.y, best.m, best.d, hh, mi, ss);
    }
    int64_t bestDiff = -1;
    int years[3] = { baseDate.y - 1, baseDate.y, baseDate.y + 1 };
    for (int y : years) {
        if (!IsValidDate(y, mm, dd)) continue;
        int64_t diff = std::llabs(DaysFromCivil(y, mm, dd) - baseDays);
        if (bestDiff < 0 || diff < bestDiff) { bestDiff = diff; best = { y, mm, dd }; }
    }
    return FormatTimestamp(best.y, best.m, best.d, hh, mi, ss);
}

// Match banker's rounding (MidpointRounding.ToEven) used in C# FinalizeMatch
double RoundToEven(double val, int digits) {
    double scale = std::pow(10.0, digits);
    double x = val * scale;
    double r = std::nearbyint(x); // default FE_TONEAREST = round to even
    return r / scale;
}

std::string Trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && (unsigned char)s[a] <= ' ') a++;
    while (b > a && (unsigned char)s[b - 1] <= ' ') b--;
    return s.substr(a, b - a);
}

std::string CollapseSpaces(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    bool inSp = false;
    for (char c : s) {
        if ((unsigned char)c <= ' ') {
            if (!inSp && !out.empty()) { out.push_back(' '); inSp = true; }
        } else {
            out.push_back(c);
            inSp = false;
        }
    }
    if (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

bool IsDigit(char c) { return c >= '0' && c <= '9'; }

bool ParseLeadingTs(const std::string& raw, int& mm, int& dd, int& hh, int& mi, int& ss, std::string& body) {
    size_t off = 0;
    if (raw.size() >= 3 && (unsigned char)raw[0] == 0xEF && (unsigned char)raw[1] == 0xBB && (unsigned char)raw[2] == 0xBF) off = 3;
    size_t end = raw.size();
    while (end > off && (raw[end - 1] == '\r' || raw[end - 1] == '\n')) end--;
    std::string line = raw.substr(off, end - off);
    if (line.size() >= 15 &&
        IsDigit(line[0]) && IsDigit(line[1]) && line[2] == '/' &&
        IsDigit(line[3]) && IsDigit(line[4]) && line[5] == ' ' &&
        IsDigit(line[6]) && IsDigit(line[7]) && line[8] == ':' &&
        IsDigit(line[9]) && IsDigit(line[10]) && line[11] == ':' &&
        IsDigit(line[12]) && IsDigit(line[13]) && (line[14] == ' ' || line[14] == '\t')) {
        mm = (line[0] - '0') * 10 + (line[1] - '0');
        dd = (line[3] - '0') * 10 + (line[4] - '0');
        hh = (line[6] - '0') * 10 + (line[7] - '0');
        mi = (line[9] - '0') * 10 + (line[10] - '0');
        ss = (line[12] - '0') * 10 + (line[13] - '0');
        size_t p = 14;
        while (p < line.size() && (line[p] == ' ' || line[p] == '\t')) p++;
        body = line.substr(p);
        return true;
    }
    body = line;
    return false;
}

std::string StripPrefix(const std::string& raw) {
    int mm, dd, hh, mi, ss;
    std::string body;
    ParseLeadingTs(raw, mm, dd, hh, mi, ss, body);
    return body;
}

std::vector<std::string> SplitTokensAfterTag(const std::string& line) {
    std::string s = StripPrefix(line);
    if (!s.empty() && s[0] == '[') {
        size_t rb = s.find(']');
        if (rb != std::string::npos) {
            s = s.substr(rb + 1);
        }
    }
    std::vector<std::string> toks;
    size_t i = 0, n = s.size();
    while (i < n) {
        while (i < n && (unsigned char)s[i] <= ' ') i++;
        if (i >= n) break;
        size_t st = i;
        while (i < n && (unsigned char)s[i] > ' ') i++;
        toks.push_back(s.substr(st, i - st));
    }
    return toks;
}

bool TryParseIntStrict(const std::string& s, int& out) {
    if (s.empty()) return false;
    char* ep = nullptr;
    long v = std::strtol(s.c_str(), &ep, 10);
    if (!ep || *ep != '\0') return false;
    out = (int)v;
    return true;
}

bool TryParseDoubleStrict(const std::string& s, double& out) {
    if (s.empty()) return false;
    char* ep = nullptr;
    double v = std::strtod(s.c_str(), &ep);
    if (!ep || *ep != '\0') return false;
    out = v;
    return true;
}

std::string RemoveSubstr(const std::string& s, const std::string& sub) {
    if (sub.empty()) return s;
    std::string out = s;
    size_t pos = 0;
    while ((pos = out.find(sub, pos)) != std::string::npos) {
        out.erase(pos, sub.size());
    }
    return out;
}

std::unordered_map<std::string, int> ParseKvDistribution(const std::string& hLine, const std::string& vLine, const std::string& unit) {
    auto keys = SplitTokensAfterTag(hLine);
    auto vals = SplitTokensAfterTag(vLine);
    std::unordered_map<std::string, int> res;
    size_t n = std::min(keys.size(), vals.size());
    for (size_t i = 0; i < n; i++) {
        int v = 0;
        if (TryParseIntStrict(Trim(RemoveSubstr(vals[i], unit)), v)) {
            res[keys[i]] = v;
        }
    }
    return res;
}

std::unordered_map<std::string, double> ParseHistogramPcts(const std::string& hLine, const std::string& pLine) {
    auto keys = SplitTokensAfterTag(hLine);
    auto vals = SplitTokensAfterTag(pLine);
    std::unordered_map<std::string, double> res;
    size_t n = std::min(keys.size(), vals.size());
    for (size_t i = 0; i < n; i++) {
        double v = 0.0;
        if (TryParseDoubleStrict(Trim(RemoveSubstr(vals[i], "%")), v)) {
            res[keys[i]] = v;
        }
    }
    return res;
}

bool ExtractIpPort(const std::string& s, size_t searchFrom, std::string& ipOut) {
    // Match d+.d+.d+.d+:d+
    for (size_t i = searchFrom; i < s.size(); i++) {
        if (!IsDigit(s[i])) continue;
        size_t p = i;
        int dots = 0;
        bool ok = true;
        for (int oct = 0; oct < 4; oct++) {
            size_t d0 = p;
            while (p < s.size() && IsDigit(s[p])) p++;
            if (p == d0 || p - d0 > 3) { ok = false; break; }
            if (oct < 3) {
                if (p >= s.size() || s[p] != '.') { ok = false; break; }
                dots++;
                p++;
            }
        }
        if (!ok || dots != 3 || p >= s.size() || s[p] != ':') continue;
        p++;
        size_t port0 = p;
        while (p < s.size() && IsDigit(s[p])) p++;
        if (p > port0 && p - port0 <= 5) {
            ipOut = s.substr(i, p - i);
            return true;
        }
    }
    return false;
}

bool ExtractFirstPercent(const std::string& payload, double& pctOut) {
    size_t pctPos = payload.find('%');
    if (pctPos == std::string::npos || pctPos == 0) return false;
    size_t st = pctPos;
    while (st > 0 && (IsDigit(payload[st - 1]) || payload[st - 1] == '.')) st--;
    return TryParseDoubleStrict(payload.substr(st, pctPos - st), pctOut);
}

class LookaheadLineReader {
public:
    explicit LookaheadLineReader(const std::string& filepath) {
        hFile_ = CreateFileW(Utf8ToWide(filepath).c_str(), GENERIC_READ,
                             FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                             nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
        rawBuf_.resize(65536);
    }
    ~LookaheadLineReader() {
        if (hFile_ != INVALID_HANDLE_VALUE) CloseHandle(hFile_);
    }

    const std::string* Peek(size_t offset) {
        while (buf_.size() <= offset && !eof_) {
            std::string ln;
            if (!ReadNextLineRaw(ln)) eof_ = true;
            else buf_.push_back(std::move(ln));
        }
        return offset < buf_.size() ? &buf_[offset] : nullptr;
    }

    bool ReadLine(std::string& out) {
        if (!buf_.empty()) {
            out = std::move(buf_.front());
            buf_.pop_front();
            return true;
        }
        if (eof_) return false;
        if (!ReadNextLineRaw(out)) { eof_ = true; return false; }
        return true;
    }

private:
    bool ReadNextLineRaw(std::string& out) {
        if (hFile_ == INVALID_HANDLE_VALUE) return false;
        out.clear();
        bool gotAny = false;
        while (true) {
            if (pos_ >= len_) {
                DWORD rd = 0;
                if (!ReadFile(hFile_, rawBuf_.data(), (DWORD)rawBuf_.size(), &rd, nullptr) || rd == 0) {
                    return gotAny;
                }
                pos_ = 0;
                len_ = rd;
            }
            gotAny = true;
            const char* nl = static_cast<const char*>(std::memchr(rawBuf_.data() + pos_, '\n', len_ - pos_));
            if (nl) {
                size_t chunk = (size_t)(nl - (rawBuf_.data() + pos_));
                out.append(rawBuf_.data() + pos_, chunk);
                pos_ += chunk + 1;
                if (!out.empty() && out.back() == '\r') out.pop_back();
                return true;
            } else {
                out.append(rawBuf_.data() + pos_, len_ - pos_);
                pos_ = len_;
            }
        }
    }

    HANDLE hFile_ = INVALID_HANDLE_VALUE;
    std::vector<char> rawBuf_;
    size_t pos_ = 0, len_ = 0;
    std::deque<std::string> buf_;
    bool eof_ = false;
};

struct LaunchInfo {
    std::string gpu_name;
    std::string driver_ver;
    std::string swapchain_mode;
    std::optional<int> res_w;
    std::optional<int> res_h;
    std::string msaa;
    std::string cmdline;
    std::optional<int> pagefile_free_mb;
};

struct NetInfo {
    std::string server_ip;
    bool is_sdr = false;
    std::string sdr_dc;
    std::optional<double> dl_drop_pct;
    std::optional<double> dl_ooo_pct;
    std::optional<double> dl_dup_pct;
    std::optional<int> dl_pkts_recv;
    std::optional<double> ul_drop_pct;
    std::optional<double> ul_ooo_pct;
    std::optional<int> ul_pkts_recv;
    std::optional<int> ping_p5, ping_p50, ping_p75, ping_p95, ping_p98;
    std::optional<int> quality_p50, quality_p25, quality_p5;
    std::optional<double> dl_jitter_lt1_pct, ul_jitter_lt1_pct;
    std::unordered_map<std::string, double> dl_jitter_hist, ul_jitter_hist, ping_hist;
    bool has_dl_jitter_hist = false, has_ul_jitter_hist = false, has_ping_hist = false;
};

struct VProfInfo {
    std::string ended_at;
    bool has_ts = false;
    int ts_mm = 0, ts_dd = 0, ts_hh = 0, ts_mi = 0, ts_ss = 0;
    int total_frames = 0;
    int valid_sec = 0;
    int excluded_frames = 0;
    double avg_fps = 0.0;
    double p1_fps = 0.0;
    std::vector<VProfDetail> vprof_details;
};

struct PendingMatch {
    std::string steam_id;
    LaunchInfo launch;
    std::string map_name;
    std::string server_ip;
    std::string auto_mode;
    VProfInfo vprof;
};

struct ParsedMatchEntry {
    MatchRecord record;
    bool has_ts = false;
    int mm = 0, dd = 0, hh = 0, mi = 0, ss = 0;
};

NetInfo ParseNetworkingBlock(LookaheadLineReader& reader, const std::string& firstLine) {
    NetInfo net;
    std::string firstBody = StripPrefix(firstLine);
    size_t atPos = firstBody.find('@');
    if (atPos != std::string::npos) {
        std::string ip;
        if (ExtractIpPort(firstBody, atPos + 1, ip)) net.server_ip = ip;
    }
    if (firstBody.find("SDR") != std::string::npos) net.is_sdr = true;

    std::string section;
    bool inRouter = false;
    std::string sdrDc;
    const std::string prefix = "[Networking]";

    while (true) {
        const std::string* nextLine = reader.Peek(0);
        if (!nextLine) break;
        std::string body = StripPrefix(*nextLine);
        if (body.compare(0, prefix.size(), prefix) != 0) break;
        std::string consumed;
        reader.ReadLine(consumed);

        std::string payload = Trim(body.substr(prefix.size()));
        if (payload.empty()) continue;

        if (payload.rfind("End-to-end connection:", 0) == 0) {
            inRouter = false; section.clear(); continue;
        }
        if (payload.rfind("Remote host is in data center", 0) == 0) {
            size_t q1 = payload.find('\'');
            size_t q2 = q1 != std::string::npos ? payload.find('\'', q1 + 1) : std::string::npos;
            if (q1 != std::string::npos && q2 != std::string::npos && q2 > q1 + 1) {
                sdrDc = Trim(payload.substr(q1 + 1, q2 - q1 - 1));
                for (char& c : sdrDc) if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
                net.sdr_dc = sdrDc;
                net.is_sdr = true;
            }
            continue;
        }
        if (payload.rfind("Primary router:", 0) == 0 || payload.rfind("Backup router:", 0) == 0) {
            if (payload.rfind("Primary router:", 0) == 0 && net.server_ip.empty()) {
                size_t lp = payload.find('(');
                if (lp != std::string::npos) {
                    std::string ip;
                    if (ExtractIpPort(payload, lp + 1, ip)) net.server_ip = ip;
                }
            }
            inRouter = true; section.clear(); continue;
        }
        if (inRouter) continue;

        if (payload.rfind("Lifetime stats received from remote host", 0) == 0) { section = "ul"; continue; }
        if (payload.rfind("No lifetime stats received from remote host", 0) == 0) { section.clear(); continue; }
        if (payload.rfind("Rate stats received from remote host", 0) == 0) { section.clear(); continue; }
        if (payload.rfind("Lifetime stats:", 0) == 0) { section = "dl"; continue; }

        if (section == "dl" || section == "ul") {
            if (payload.rfind("Recv", 0) == 0) {
                size_t colon = payload.find(':');
                size_t pk = payload.find("pkts");
                if (colon != std::string::npos && pk != std::string::npos && pk > colon) {
                    std::string num = RemoveSubstr(Trim(payload.substr(colon + 1, pk - colon - 1)), ",");
                    int v = 0;
                    if (TryParseIntStrict(num, v)) {
                        if (section == "dl") net.dl_pkts_recv = v; else net.ul_pkts_recv = v;
                    }
                }
            } else if (payload.rfind("Dropped", 0) == 0) {
                double v = 0.0;
                if (ExtractFirstPercent(payload, v)) {
                    if (section == "dl") net.dl_drop_pct = v; else net.ul_drop_pct = v;
                }
            } else if (payload.rfind("OutOfOrder", 0) == 0) {
                double v = 0.0;
                if (ExtractFirstPercent(payload, v)) {
                    if (section == "dl") net.dl_ooo_pct = v; else net.ul_ooo_pct = v;
                }
            } else if (payload.rfind("Duplicate", 0) == 0 && section == "dl") {
                double v = 0.0;
                if (ExtractFirstPercent(payload, v)) net.dl_dup_pct = v;
            } else if (payload.rfind("Ping histogram:", 0) == 0 && section == "dl") {
                const std::string* hLine = reader.Peek(0);
                const std::string* pLine = reader.Peek(2);
                if (hLine && pLine) {
                    net.ping_hist = ParseHistogramPcts(*hLine, *pLine);
                    net.has_ping_hist = true;
                    std::string tmp; reader.ReadLine(tmp); reader.ReadLine(tmp); reader.ReadLine(tmp);
                }
            } else if (payload.rfind("Ping distribution:", 0) == 0 && section == "dl") {
                const std::string* hLine = reader.Peek(0);
                const std::string* vLine = reader.Peek(1);
                if (hLine && vLine) {
                    auto dist = ParseKvDistribution(*hLine, *vLine, "ms");
                    auto getI = [&](const char* k) -> std::optional<int> {
                        auto it = dist.find(k); return it == dist.end() ? std::nullopt : std::optional<int>(it->second);
                    };
                    net.ping_p5 = getI("5th"); net.ping_p50 = getI("50th"); net.ping_p75 = getI("75th");
                    net.ping_p95 = getI("95th"); net.ping_p98 = getI("98th");
                    std::string tmp; reader.ReadLine(tmp); reader.ReadLine(tmp);
                }
            } else if (payload.rfind("Connection quality distribution:", 0) == 0 && section == "dl") {
                const std::string* hLine = reader.Peek(0);
                const std::string* vLine = reader.Peek(1);
                if (hLine && vLine) {
                    auto dist = ParseKvDistribution(*hLine, *vLine, "%");
                    auto getI = [&](const char* k) -> std::optional<int> {
                        auto it = dist.find(k); return it == dist.end() ? std::nullopt : std::optional<int>(it->second);
                    };
                    net.quality_p50 = getI("50th"); net.quality_p25 = getI("25th"); net.quality_p5 = getI("5th");
                    std::string tmp; reader.ReadLine(tmp); reader.ReadLine(tmp);
                }
            } else if (payload.rfind("Latency variance histogram:", 0) == 0) {
                const std::string* hLine = reader.Peek(0);
                const std::string* pLine = reader.Peek(2);
                if (hLine && pLine) {
                    auto hist = ParseHistogramPcts(*hLine, *pLine);
                    auto it = hist.find("<1");
                    std::optional<double> lt1 = it == hist.end() ? std::nullopt : std::optional<double>(it->second);
                    if (section == "dl") { net.dl_jitter_hist = std::move(hist); net.has_dl_jitter_hist = true; net.dl_jitter_lt1_pct = lt1; }
                    else { net.ul_jitter_hist = std::move(hist); net.has_ul_jitter_hist = true; net.ul_jitter_lt1_pct = lt1; }
                    std::string tmp; reader.ReadLine(tmp); reader.ReadLine(tmp); reader.ReadLine(tmp);
                }
            }
        }
    }

    if (net.server_ip.empty() && !sdrDc.empty()) {
        net.server_ip = "SDR:" + sdrDc;
    }
    return net;
}

bool ParseVProfRow(const std::string& lineBody, VProfDetail& out) {
    // Format: [VProf] <name with spaces> <10 numeric columns: avg p99 activeN ... max1sP50 max1sP95 ...>
    if (lineBody.rfind("[VProf]", 0) != 0) return false;
    std::string rest = Trim(lineBody.substr(7));
    if (rest.empty()) return false;

    // Split from the right: last 10 tokens must be numeric (col indices 2..11 in C# regex)
    std::vector<std::string> toks;
    std::vector<size_t> starts;
    size_t i = 0, n = rest.size();
    while (i < n) {
        while (i < n && (unsigned char)rest[i] <= ' ') i++;
        if (i >= n) break;
        size_t st = i;
        while (i < n && (unsigned char)rest[i] > ' ') i++;
        starts.push_back(st);
        toks.push_back(rest.substr(st, i - st));
    }
    if (toks.size() < 11) return false;
    size_t base = toks.size() - 10;
    // Check metric name chars
    std::string name = Trim(rest.substr(0, starts[base]));
    if (name.empty()) return false;
    for (char c : name) {
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == ' ')) {
            return false;
        }
    }

    double avgMs, p99Ms, v5, v6, max1s50, max1s95, v10, v11;
    int activeN, v9;
    if (!TryParseDoubleStrict(toks[base + 0], avgMs)) return false;
    if (!TryParseDoubleStrict(toks[base + 1], p99Ms)) return false;
    if (!TryParseIntStrict(toks[base + 2], activeN)) return false;
    if (!TryParseDoubleStrict(toks[base + 3], v5)) return false;
    if (!TryParseDoubleStrict(toks[base + 4], v6)) return false;
    if (!TryParseDoubleStrict(toks[base + 5], max1s50)) return false;
    if (!TryParseDoubleStrict(toks[base + 6], max1s95)) return false;
    if (!TryParseIntStrict(toks[base + 7], v9)) return false;
    if (!TryParseDoubleStrict(toks[base + 8], v10)) return false;
    if (!TryParseDoubleStrict(toks[base + 9], v11)) return false;

    out.metric_name = std::move(name);
    out.avg_ms = avgMs;
    out.p99_ms = p99Ms;
    out.active_n = activeN;
    out.max1s_p50_ms = max1s50;
    out.max1s_p95_ms = max1s95;
    return true;
}

std::optional<VProfInfo> ParseVProfBlock(LookaheadLineReader& reader, const std::string& firstLine, YMD baseDate, bool preferPast) {
    int mm = 0, dd = 0, hh = 0, mi = 0, ss = 0;
    std::string body;
    bool hasTs = ParseLeadingTs(firstLine, mm, dd, hh, mi, ss, body);
    std::string endedAt = hasTs
        ? ResolveTimestamp(mm, dd, hh, mi, ss, baseDate, preferPast)
        : FormatTimestamp(baseDate.y, baseDate.m, baseDate.d, 0, 0, 0);

    // [VProf] Summary of <totalFrames> frames and <validSec> 1-second intervals. (<excluded> frames excluded
    size_t pSum = body.find("[VProf] Summary of ");
    if (pSum == std::string::npos) return std::nullopt;
    int totalFrames = 0, validSec = 0, excludedFrames = 0;
    const char* s = body.c_str() + pSum + 19;
    char* ep = nullptr;
    totalFrames = (int)std::strtol(s, &ep, 10);
    if (!ep || std::strncmp(ep, " frames and ", 12) != 0) return std::nullopt;
    s = ep + 12;
    validSec = (int)std::strtol(s, &ep, 10);
    if (!ep || std::strncmp(ep, " 1-second intervals.", 20) != 0) return std::nullopt;
    const char* lp = std::strchr(ep + 20, '(');
    if (!lp) return std::nullopt;
    excludedFrames = (int)std::strtol(lp + 1, &ep, 10);
    if (!ep || std::strncmp(ep, " frames excluded", 16) != 0) return std::nullopt;

    std::optional<double> avgFps, p1Fps;
    std::vector<VProfDetail> details;
    const std::string prefix = "[VProf]";

    while (true) {
        const std::string* nextLine = reader.Peek(0);
        if (!nextLine) break;
        std::string lineBody = StripPrefix(*nextLine);
        if (lineBody.rfind(prefix, 0) != 0) break;
        std::string consumed;
        reader.ReadLine(consumed);

        if (!avgFps) {
            size_t pFps = lineBody.find("[VProf] FPS:");
            if (pFps != std::string::npos) {
                size_t pAvg = lineBody.find("Avg=", pFps);
                size_t pP1 = lineBody.find("P1=", pFps);
                if (pAvg != std::string::npos && pP1 != std::string::npos) {
                    char* e1 = nullptr; char* e2 = nullptr;
                    double af = std::strtod(lineBody.c_str() + pAvg + 4, &e1);
                    double pf = std::strtod(lineBody.c_str() + pP1 + 3, &e2);
                    if (e1 > lineBody.c_str() + pAvg + 4 && e2 > lineBody.c_str() + pP1 + 3) {
                        avgFps = af;
                        p1Fps = pf;
                    }
                }
                continue;
            }
        }

        VProfDetail row;
        if (ParseVProfRow(lineBody, row)) {
            details.push_back(std::move(row));
            continue;
        }

        std::string payload = Trim(lineBody.substr(prefix.size()));
        if (payload.empty() && !details.empty()) break;
    }

    if (!avgFps || !p1Fps) return std::nullopt;

    VProfInfo info;
    info.ended_at = std::move(endedAt);
    info.has_ts = hasTs;
    info.ts_mm = mm; info.ts_dd = dd; info.ts_hh = hh; info.ts_mi = mi; info.ts_ss = ss;
    info.total_frames = totalFrames;
    info.valid_sec = validSec;
    info.excluded_frames = excludedFrames;
    info.avg_fps = *avgFps;
    info.p1_fps = *p1Fps;
    info.vprof_details = std::move(details);
    return info;
}

std::string FmtFixed(double v, int digits) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.*f", digits, v);
    return std::string(buf);
}

MatchRecord FinalizeMatch(
    const std::string& filename,
    const std::string& steamId,
    const LaunchInfo& launch,
    const std::string& mapName,
    const std::string& serverIp,
    const std::string& autoMode,
    const VProfInfo& vprof,
    const NetInfo* netPtr)
{
    NetInfo netData = netPtr ? *netPtr : NetInfo();
    std::string resolvedIp = !serverIp.empty() ? serverIp : netData.server_ip;

    const VProfDetail* frameRow = nullptr;
    const VProfDetail* presentRow = nullptr;
    for (const auto& r : vprof.vprof_details) {
        if (r.metric_name == "FrameTotal") frameRow = &r;
        else if (r.metric_name == "Present_RenderDevice") presentRow = &r;
    }

    std::optional<double> frameAvgMs = frameRow ? std::optional<double>(frameRow->avg_ms) : std::nullopt;
    std::optional<double> frameP99Ms = frameRow ? std::optional<double>(frameRow->p99_ms) : std::nullopt;
    std::optional<double> frame1s50Ms = frameRow ? std::optional<double>(frameRow->max1s_p50_ms) : std::nullopt;
    std::optional<double> frame1s95Ms = frameRow ? std::optional<double>(frameRow->max1s_p95_ms) : std::nullopt;

    std::optional<double> presentAvgMs = presentRow ? std::optional<double>(presentRow->avg_ms) : std::nullopt;
    std::optional<double> present1s50Ms = presentRow ? std::optional<double>(presentRow->max1s_p50_ms) : std::nullopt;
    std::optional<double> present1s95Ms = presentRow ? std::optional<double>(presentRow->max1s_p95_ms) : std::nullopt;

    std::optional<double> spikeP95Fps = (frame1s95Ms && *frame1s95Ms > 0.0)
        ? std::optional<double>(RoundToEven(1000.0 / *frame1s95Ms, 1))
        : std::nullopt;

    int validSec = vprof.valid_sec;
    int totalFrames = vprof.total_frames;
    double avgFps = vprof.avg_fps;
    double p1Fps = vprof.p1_fps;

    int isNoise = (validSec < 60 || totalFrames < 5000) ? 1 : 0;
    bool isOnline = !resolvedIp.empty() || netData.ping_p50.has_value();
    std::string modeTag = !isOnline ? "offline" : (validSec >= 600 ? "match_online" : "short_online");

    auto startsWithCi = [](const std::string& s, const char* pre) -> bool {
        size_t n = std::strlen(pre);
        if (s.size() < n) return false;
        for (size_t i = 0; i < n; i++) {
            char a = s[i], b = pre[i];
            if (a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
            if (b >= 'A' && b <= 'Z') b = (char)(b - 'A' + 'a');
            if (a != b) return false;
        }
        return true;
    };

    std::string sdrDc = Trim(netData.sdr_dc);
    for (char& c : sdrDc) if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    if (sdrDc.empty() && startsWithCi(resolvedIp, "SDR:")) {
        sdrDc = Trim(resolvedIp.substr(4));
        for (char& c : sdrDc) if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    }

    std::string sourceTag;
    if (netData.is_sdr || !sdrDc.empty() || startsWithCi(resolvedIp, "SDR:")) {
        sourceTag = "sdr";
    } else if (LogDiscover::IsPwaLogFile(filename)) {
        sourceTag = "pwa";
    } else {
        sourceTag = "console";
    }

    MatchRecord m;
    m.match_uid = LogParser::ComputeMatchUid(vprof.ended_at, totalFrames, avgFps);
    m.filename = filename;
    m.steam_id = steamId;
    m.ended_at = vprof.ended_at;
    m.map_name = mapName;
    m.server_ip = resolvedIp;
    m.mode_tag = modeTag;
    m.source_tag = sourceTag;
    m.sdr_dc = sdrDc;
    m.auto_mode = autoMode;
    m.total_frames = totalFrames;
    m.valid_sec = validSec;
    m.excluded_frames = vprof.excluded_frames;
    m.avg_fps = avgFps;
    m.p1_fps = p1Fps;
    m.spike_p95_fps = spikeP95Fps;
    m.frame_avg_ms = frameAvgMs;
    m.frame_p99_ms = frameP99Ms;
    m.frame_1s50_ms = frame1s50Ms;
    m.frame_1s95_ms = frame1s95Ms;
    m.present_avg_ms = presentAvgMs;
    m.present_1s50_ms = present1s50Ms;
    m.present_1s95_ms = present1s95Ms;
    m.dl_drop_pct = netData.dl_drop_pct;
    m.dl_ooo_pct = netData.dl_ooo_pct;
    m.dl_dup_pct = netData.dl_dup_pct;
    m.dl_pkts_recv = netData.dl_pkts_recv;
    m.ul_drop_pct = netData.ul_drop_pct;
    m.ul_ooo_pct = netData.ul_ooo_pct;
    m.ul_pkts_recv = netData.ul_pkts_recv;
    m.ping_p5 = netData.ping_p5;
    m.ping_p50 = netData.ping_p50;
    m.ping_p75 = netData.ping_p75;
    m.ping_p95 = netData.ping_p95;
    m.ping_p98 = netData.ping_p98;
    m.quality_p50 = netData.quality_p50;
    m.quality_p25 = netData.quality_p25;
    m.quality_p5 = netData.quality_p5;
    m.dl_jitter_lt1_pct = netData.dl_jitter_lt1_pct;
    m.ul_jitter_lt1_pct = netData.ul_jitter_lt1_pct;
    m.is_noise = isNoise;
    LogParser::RefreshDerivedMetrics(m);
    if (netData.has_dl_jitter_hist) m.net_hist["dl_jitter"] = std::move(netData.dl_jitter_hist);
    if (netData.has_ul_jitter_hist) m.net_hist["ul_jitter"] = std::move(netData.ul_jitter_hist);
    if (netData.has_ping_hist) m.net_hist["ping"] = std::move(netData.ping_hist);
    m.gpu_name = launch.gpu_name;
    m.driver_ver = launch.driver_ver;
    m.swapchain_mode = launch.swapchain_mode;
    m.res_w = launch.res_w;
    m.res_h = launch.res_h;
    m.msaa = launch.msaa;
    m.cmdline = launch.cmdline;
    m.pagefile_free_mb = launch.pagefile_free_mb;
    m.vprof_details = vprof.vprof_details;
    return m;
}

void AddParsedEntry(std::vector<ParsedMatchEntry>& entries, MatchRecord rec, const VProfInfo& vprof) {
    ParsedMatchEntry e;
    e.record = std::move(rec);
    e.has_ts = vprof.has_ts;
    e.mm = vprof.ts_mm; e.dd = vprof.ts_dd; e.hh = vprof.ts_hh; e.mi = vprof.ts_mi; e.ss = vprof.ts_ss;
    entries.push_back(std::move(e));
}

void FlushPending(std::optional<PendingMatch>& pending, const std::string& filename, const std::string& fallbackSid, std::vector<ParsedMatchEntry>& entries) {
    if (!pending) return;
    std::string sid = !pending->steam_id.empty() ? pending->steam_id : fallbackSid;
    MatchRecord rec = FinalizeMatch(filename, sid, pending->launch, pending->map_name, pending->server_ip, pending->auto_mode, pending->vprof, nullptr);
    AddParsedEntry(entries, std::move(rec), pending->vprof);
    pending.reset();
}

void ResolveMonotonicYears(std::vector<ParsedMatchEntry>& entries, YMD lastWriteDate) {
    if (entries.empty()) return;
    YMD anchor = lastWriteDate;
    for (int i = (int)entries.size() - 1; i >= 0; i--) {
        auto& e = entries[(size_t)i];
        if (!e.has_ts) continue;
        int64_t anchorDays = DaysFromCivil(anchor.y, anchor.m, anchor.d);
        YMD resolved = anchor;
        bool ok = false;
        for (int back = 0; back < 8; back++) {
            int cy = anchor.y - back;
            if (cy < 1 || !IsValidDate(cy, e.mm, e.dd)) continue;
            int64_t candDays = DaysFromCivil(cy, e.mm, e.dd);
            if (candDays - anchorDays > 2) continue;
            resolved = { cy, e.mm, e.dd };
            ok = true;
            break;
        }
        if (ok) {
            anchor = resolved;
            std::string newEnded = FormatTimestamp(resolved.y, resolved.m, resolved.d, e.hh, e.mi, e.ss);
            e.record.ended_at = newEnded;
            e.record.match_uid = LogParser::ComputeMatchUid(newEnded, e.record.total_frames, e.record.avg_fps);
        }
    }
}

} // namespace

bool LogParser::IsIndividualSteamId(const std::string& sid) {
    if (sid.size() != 17) return false;
    for (char c : sid) if (!IsDigit(c)) return false;
    uint64_t val = std::strtoull(sid.c_str(), nullptr, 10);
    uint64_t universe = (val >> 56) & 0xFFULL;
    uint64_t accountType = (val >> 52) & 0xFULL;
    return universe == 1ULL && accountType == 1ULL;
}

namespace {

double GpdExcessRatio(double xi, double dT, double dRef) {
    if (std::fabs(xi) < 1e-5) return dT / std::max(1e-9, dRef);
    const double num = std::expm1(xi * dT);
    const double den = std::expm1(xi * dRef);
    if (std::fabs(den) < 1e-12) return dT / std::max(1e-9, dRef);
    return num / den;
}

double SolvePickandsGpdXi(double ratioR, double d2, double d3) {
    if (ratioR <= 1.0 + 1e-6 || d2 <= 1e-6 || d3 <= d2 + 1e-6) return -0.5;
    double lo = -1.5, hi = 2.0;
    for (int i = 0; i < 48; i++) {
        double mid = 0.5 * (lo + hi);
        if (GpdExcessRatio(mid, d3, d2) < ratioR) lo = mid;
        else hi = mid;
    }
    return 0.5 * (lo + hi);
}

double MeanGpdTerm(double xi, double u) {
    if (std::fabs(xi) < 1e-5) return u - 1.0;
    return (std::exp(xi * u) - 1.0 / (1.0 - xi)) / xi;
}

double SolveCensoredMeanGpdXi(double ratioR, double u1, double u3) {
    constexpr double kLo = -1.5;
    constexpr double kHi = 0.98;
    const double rLo = MeanGpdTerm(kLo, u3) / std::max(1e-9, MeanGpdTerm(kLo, u1));
    const double rHi = MeanGpdTerm(kHi, u3) / std::max(1e-9, MeanGpdTerm(kHi, u1));
    if (ratioR <= rLo) return kLo;
    if (ratioR >= rHi) return kHi;
    double lo = kLo, hi = kHi;
    for (int i = 0; i < 48; i++) {
        double mid = 0.5 * (lo + hi);
        double val = MeanGpdTerm(mid, u3) / std::max(1e-9, MeanGpdTerm(mid, u1));
        if (val < ratioR) lo = mid;
        else hi = mid;
    }
    return 0.5 * (lo + hi);
}

} // namespace

std::optional<double> LogParser::CalcEstimatedP01Fps(double avgFps, double p1Fps,
                                                     std::optional<double> frameP99Ms,
                                                     std::optional<double> frame1s50Ms,
                                                     std::optional<double> frame1s95Ms,
                                                     std::optional<double> frameAvgMs)
{
    if (!frame1s50Ms || *frame1s50Ms <= 0.0) return std::nullopt;
    double t99 = (frameP99Ms && *frameP99Ms > 0.0) ? *frameP99Ms : (p1Fps > 0.0 ? (1000.0 / p1Fps) : 0.0);
    if (t99 <= 0.0) {
        return RoundToEven(1000.0 / *frame1s50Ms, 1);
    }

    const double f = std::max(10.0, avgFps > 0.0 ? avgFps : (1000.0 / t99));
    const double tAvg = (frameAvgMs && *frameAvgMs > 0.0) ? *frameAvgMs : (1000.0 / f);
    const double mt50 = std::max(t99, *frame1s50Ms);
    const bool hasT95 = frame1s95Ms && *frame1s95Ms > 0.0;
    const double mt95 = hasT95 ? std::max(mt50, *frame1s95Ms) : mt50;

    if (mt95 <= t99 + 1e-6) {
        double flatFps = RoundToEven(1000.0 / t99, 1);
        if (p1Fps > 0.0 && flatFps > p1Fps) flatFps = RoundToEven(p1Fps, 1);
        return flatFps;
    }

    // Unified Log-GPD Extreme Value Estimator (de Haan & Ferreira 2006):
    //   1% Low  (alpha = 0.01):   u1 = ln(100)
    //   0.1% Low (alpha = 0.001): uT = ln(1000)
    //   1s max P95 (Boole bound): u3 = ln(f / -ln(0.95))   [theta95 = 1.0]
    const double u1 = std::log(100.0);
    const double uT = std::log(1000.0);
    const double u3 = std::log(f / (-std::log(0.95)));
    const double l1 = std::log(t99);
    const double l2 = std::log(mt50);
    const double l3 = std::log(mt95);

    double lEst = l2;
    if (!hasT95) {
        // Only P99 and 1s max P50 exist (legacy/incomplete block)
        lEst = l2;
    } else if (*frame1s50Ms > t99 * 1.01 && mt95 > mt50 * 1.005) {
        // Case A (Fully Identified, 3 distinct tail points above P99):
        //   Leadbetter (1983) continuous extremal index at P50 -> exact Pickands (1975)
        //   3-quantile GPD equation on ln(T): (l3-l1)/(l2-l1) = (exp(xi*d3)-1)/(exp(xi*d2)-1).
        constexpr double kThetaMax = 0.85;
        const double thetaMin = std::min(kThetaMax, std::log(2.0) / (0.01 * f));
        const double clusterFrac = std::clamp((*frame1s50Ms / t99 - 1.0) / 0.45, 0.0, 1.0);
        const double theta50 = thetaMin + (kThetaMax - thetaMin) * clusterFrac;
        const double u2 = std::log((theta50 * f) / std::log(2.0));
        if (u2 > u1 + 0.05 && u2 < u3 - 0.05) {
            const double R = (l3 - l1) / std::max(1e-9, l2 - l1);
            const double xi = std::clamp(SolvePickandsGpdXi(R, u2 - u1, u3 - u1), -0.5, 1.2);
            lEst = l1 + (l2 - l1) * GpdExcessRatio(xi, uT - u1, u2 - u1);
        } else {
            // Fallback when u2 collapses near u1 or u3 at extreme FPS
            constexpr double kPwmXiPrior = 0.36;
            lEst = l1 + (l3 - l1) * GpdExcessRatio(kPwmXiPrior, uT - u1, u3 - u1);
        }
    } else {
        // Case B (Underdetermined, 1s max P50 <= P99, only 2 points above P99):
        //   Combine Hosking & Wallis (1987) PWM domain median prior (xi_0 = 0.36, Coles & Powell 1996)
        //   with analytical Left-Censored Mean-LogGPD identity (captures flat-capped RTSS/driver tails).
        constexpr double kPwmXiPrior = 0.36;
        const double l0 = std::log(std::min(tAvg, 0.995 * t99));
        const double Rmean = (l3 - l0) / std::max(1e-6, l1 - l0);
        const double xiCens = SolveCensoredMeanGpdXi(Rmean, u1, u3);
        const double xi = std::max(kPwmXiPrior, std::min(0.95, xiCens));
        lEst = l1 + (l3 - l1) * GpdExcessRatio(xi, uT - u1, u3 - u1);
    }

    lEst = std::clamp(lEst, l1, l3);
    double estMs = std::exp(lEst);
    double estFps = RoundToEven(1000.0 / std::max(1e-6, estMs), 1);
    if (p1Fps > 0.0 && estFps > p1Fps) {
        estFps = RoundToEven(p1Fps, 1);
    }
    return estFps;
}

int LogParser::ClassifyP01Severity(double p1Fps, std::optional<double> p01Fps) {
    if (p1Fps <= 0.0 || !p01Fps || *p01Fps <= 0.0) return 0;
    const double gap = p1Fps - *p01Fps;
    if (gap <= 0.0) return 0;
    const double ratio = *p01Fps / p1Fps;
    if (ratio <= 0.55 && gap >= 60.0) return 2;
    if (ratio <= 0.65 && gap >= 40.0) return 1;
    return 0;
}

FrameCapMode LogParser::DetectFrameCapMode(const MatchRecord& m) {
    const double tAvg = (m.frame_avg_ms && *m.frame_avg_ms > 0.0)
        ? *m.frame_avg_ms
        : (m.avg_fps > 0.0 ? (1000.0 / m.avg_fps) : 0.0);

    // 1. Source 2 built-in fps_max: Sleeping active on >= 50% frames & >= 15% of avg frame time
    if (m.total_frames > 0 && tAvg > 0.0) {
        for (const auto& d : m.vprof_details) {
            if (d.metric_name == "Sleeping") {
                if (d.active_n >= (int)(0.50 * m.total_frames) && d.avg_ms >= 0.15 * tAvg) {
                    return FrameCapMode::InGameFpsMax;
                }
                break;
            }
        }
    }

    // 2. External Present-boundary frame limiter (RTSS / driver Chill / FRTC):
    //    High steady Present_RenderDevice avg with tiny spike ratio & flat p1/avg ceiling.
    if (m.avg_fps > 0.0 && m.p1_fps > 0.0 && (m.p1_fps / m.avg_fps) >= 0.82 &&
        m.present_avg_ms && *m.present_avg_ms >= 0.40 && m.present_1s50_ms) {
        const double pa = *m.present_avg_ms;
        const double p50 = *m.present_1s50_ms;
        const double p95 = m.present_1s95_ms.value_or(p50);
        if ((p50 / pa) <= 1.55 && (p95 / pa) <= 2.20) {
            return FrameCapMode::ExternalPresentCap;
        }
    }
    return FrameCapMode::None;
}

int LogParser::ClassifyPresentSeverity(const MatchRecord& m) {
    if (!m.present_1s50_ms) return 0;
    if (DetectFrameCapMode(m) == FrameCapMode::ExternalPresentCap) return 0;
    if (*m.present_1s50_ms >= 1.5) return 2;
    if (*m.present_1s50_ms >= 1.2) return 1;
    return 0;
}

void LogParser::RefreshDerivedMetrics(MatchRecord& m) {
    if (m.frame_1s50_ms && *m.frame_1s50_ms > 0.0) {
        m.p01_fps_est = CalcEstimatedP01Fps(m.avg_fps, m.p1_fps, m.frame_p99_ms, m.frame_1s50_ms, m.frame_1s95_ms, m.frame_avg_ms);
    } else if (m.p01_fps_est && m.p1_fps > 0.0 && *m.p01_fps_est > m.p1_fps) {
        m.p01_fps_est = RoundToEven(m.p1_fps, 1);
    }

    const int p01Sev = ClassifyP01Severity(m.p1_fps, m.p01_fps_est);
    const int presSev = ClassifyPresentSeverity(m);
    std::vector<std::string> anomalies;
    if (presSev >= 1 && m.present_1s50_ms) {
        anomalies.push_back("显卡提交偏高 (" + FmtFixed(*m.present_1s50_ms, 2) + " ms)");
    }
    if (p01Sev >= 1 && m.p01_fps_est) {
        int roundedGap = (int)RoundToEven(m.p1_fps - *m.p01_fps_est, 0);
        anomalies.push_back("0.1% Low 落差大 (-" + std::to_string(roundedGap) + ")");
    }
    if (m.dl_drop_pct && *m.dl_drop_pct >= 0.5) {
        anomalies.push_back("下行丢包 " + FmtFixed(*m.dl_drop_pct, 2) + "%");
    }
    if (m.ul_drop_pct && *m.ul_drop_pct >= 0.5) {
        anomalies.push_back("上行丢包 " + FmtFixed(*m.ul_drop_pct, 2) + "%");
    }
    if (m.dl_ooo_pct && *m.dl_ooo_pct >= 2.0) {
        anomalies.push_back("下行乱序 " + FmtFixed(*m.dl_ooo_pct, 2) + "%");
    }
    if (m.dl_jitter_lt1_pct && *m.dl_jitter_lt1_pct < 95.0) {
        anomalies.push_back("网络抖动偏大 (<1ms 仅 " + FmtFixed(*m.dl_jitter_lt1_pct, 1) + "%)");
    }

    std::string healthStatus = "ok";
    if ((presSev >= 2) ||
        (p01Sev >= 2) ||
        (m.dl_drop_pct.value_or(0.0) >= 1.0) ||
        (m.ul_drop_pct.value_or(0.0) >= 1.0)) {
        healthStatus = "bad";
    } else if (!anomalies.empty()) {
        healthStatus = "warn";
    }
    m.anomalies = std::move(anomalies);
    m.health_status = std::move(healthStatus);
}

std::string LogParser::ComputeMatchUid(const std::string& endedAt, int totalFrames, double avgFps) {
    char buf[128];
    std::snprintf(buf, sizeof(buf), "%s|%d|%.2f", endedAt.c_str(), totalFrames, avgFps);
    return ComputeSha1Hex(std::string(buf));
}

std::vector<MatchRecord> LogParser::ParseLogFile(const std::string& filepath) {
    size_t slash = filepath.find_last_of("\\/");
    std::string filename = slash == std::string::npos ? filepath : filepath.substr(slash + 1);

    YMD baseDate = TodayLocalYMD();
    bool isPwaLog = false;
    std::string fileSteamId;

    // Match ^pwa_(\d+)_(\d{4})(\d{2})(\d{2})\.log$
    {
        std::string low = filename;
        for (char& c : low) if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        if (low.size() >= 17 && low.rfind("pwa_", 0) == 0 && low.compare(low.size() - 4, 4, ".log") == 0) {
            std::string mid = low.substr(4, low.size() - 8);
            size_t u = mid.find('_');
            if (u != std::string::npos && u > 0 && mid.size() - u - 1 == 8) {
                std::string sid = mid.substr(0, u);
                std::string ymd = mid.substr(u + 1);
                bool digitsOk = true;
                for (char c : sid) if (!IsDigit(c)) digitsOk = false;
                for (char c : ymd) if (!IsDigit(c)) digitsOk = false;
                if (digitsOk) {
                    int fy = std::stoi(ymd.substr(0, 4));
                    int fm = std::stoi(ymd.substr(4, 2));
                    int fd = std::stoi(ymd.substr(6, 2));
                    if (IsValidDate(fy, fm, fd)) {
                        baseDate = { fy, fm, fd };
                        isPwaLog = true;
                        fileSteamId = sid;
                    }
                }
            }
        }
    }
    if (!isPwaLog) {
        baseDate = FileLastWriteLocalYMD(filepath);
    }

    LaunchInfo launch;
    std::string currentSteamId = isPwaLog ? fileSteamId : "";
    std::string currentMap;
    std::string currentServerIp;
    std::string pendingRemoteIp;
    std::string currentAutoMode;
    bool expectCmdline = false;

    std::optional<NetInfo> pendingNet;
    std::optional<PendingMatch> pendingMatch;
    std::vector<ParsedMatchEntry> entries;

    LookaheadLineReader reader(filepath);
    std::string rawLine;
    while (reader.ReadLine(rawLine)) {
        std::string body = StripPrefix(rawLine);

        if (expectCmdline) {
            expectCmdline = false;
            if (body.rfind("[CommandLine]", 0) == 0) {
                launch.cmdline = Trim(body.substr(13));
                continue;
            }
        }

        if (!isPwaLog) {
            size_t pAuth = body.find("AuthStatus (steamid:");
            if (pAuth != std::string::npos && body.find("[SteamNetSockets]") != std::string::npos) {
                size_t d0 = pAuth + 20;
                size_t d1 = d0;
                while (d1 < body.size() && IsDigit(body[d1])) d1++;
                if (d1 < body.size() && body[d1] == ')' && d1 + 1 < body.size() && body[d1 + 1] == ':') {
                    std::string sid = body.substr(d0, d1 - d0);
                    if (IsIndividualSteamId(sid)) {
                        currentSteamId = sid;
                        if (pendingMatch && pendingMatch->steam_id.empty()) {
                            pendingMatch->steam_id = currentSteamId;
                        }
                    }
                }
            }
        }

        if (body.find("ShutdownSource2Logging") != std::string::npos) {
            FlushPending(pendingMatch, filename, currentSteamId, entries);
            launch = LaunchInfo();
            if (!isPwaLog) currentSteamId.clear();
            currentMap.clear();
            currentServerIp.clear();
            pendingRemoteIp.clear();
            currentAutoMode.clear();
            pendingNet.reset();
            continue;
        }

        if (body.find("[RenderSystem] Creating ") != std::string::npos &&
            body.find("graphics adapter") != std::string::npos) {
            size_t q1 = body.find('\'');
            size_t q2 = q1 != std::string::npos ? body.find('\'', q1 + 1) : std::string::npos;
            size_t br = q2 != std::string::npos ? body.find("]:", q2 + 1) : std::string::npos;
            if (q1 != std::string::npos && q2 != std::string::npos && br != std::string::npos) {
                std::string verStr = Trim(body.substr(br + 2));
                size_t vEnd = 0;
                while (vEnd < verStr.size() && (IsDigit(verStr[vEnd]) || verStr[vEnd] == '.')) vEnd++;
                if (vEnd > 0) {
                    FlushPending(pendingMatch, filename, currentSteamId, entries);
                    launch = LaunchInfo();
                    launch.gpu_name = Trim(body.substr(q1 + 1, q2 - q1 - 1));
                    launch.driver_ver = verStr.substr(0, vEnd);
                    if (!isPwaLog) currentSteamId.clear();
                    currentMap.clear();
                    currentServerIp.clear();
                    pendingRemoteIp.clear();
                    currentAutoMode.clear();
                    pendingNet.reset();
                    continue;
                }
            }
        }

        if (body.find("Successfully created dx11 swap chain [") != std::string::npos) {
            size_t lb = body.find('[');
            size_t rb = lb != std::string::npos ? body.find(']', lb + 1) : std::string::npos;
            // Make sure it's the bracket after "swap chain "
            size_t scPos = body.find("Successfully created dx11 swap chain [");
            lb = scPos + 37;
            rb = body.find(']', lb + 1);
            if (rb != std::string::npos) {
                launch.swapchain_mode = CollapseSpaces(body.substr(lb + 1, rb - lb - 1));
                continue;
            }
        }

        if (body.find("pagefile free") != std::string::npos || body.find("Pagefile free") != std::string::npos) {
            size_t mbPos = body.find("mb pagefile free");
            if (mbPos == std::string::npos) mbPos = body.find("MB pagefile free");
            if (mbPos != std::string::npos && mbPos > 0) {
                size_t d0 = mbPos;
                while (d0 > 0 && IsDigit(body[d0 - 1])) d0--;
                int pfMb = 0;
                if (TryParseIntStrict(body.substr(d0, mbPos - d0), pfMb)) {
                    launch.pagefile_free_mb = pfMb;
                    continue;
                }
            }
        }

        if (body.find("[CommandLine] command line arguments:") != std::string::npos) {
            expectCmdline = true;
            continue;
        }

        if (!launch.res_w && body.find("[RenderPipelineCsgo] RT ") != std::string::npos &&
            body.find("MSAA") != std::string::npos) {
            size_t pRt = body.find("[RenderPipelineCsgo] RT ");
            size_t p0 = pRt + 24;
            char* e1 = nullptr;
            int rw = (int)std::strtol(body.c_str() + p0, &e1, 10);
            if (e1 && *e1 == 'x') {
                char* e2 = nullptr;
                int rh = (int)std::strtol(e1 + 1, &e2, 10);
                size_t pMsaa = body.find("xMSAA", (size_t)(e2 - body.c_str()));
                if (e2 > e1 + 1 && pMsaa != std::string::npos && pMsaa > 0) {
                    size_t m0 = pMsaa;
                    while (m0 > 0 && IsDigit(body[m0 - 1])) m0--;
                    if (m0 < pMsaa) {
                        launch.res_w = rw;
                        launch.res_h = rh;
                        launch.msaa = body.substr(m0, pMsaa + 5 - m0);
                        continue;
                    }
                }
            }
        }

        if (body.find("Remote Connect (") != std::string::npos) {
            size_t pRc = body.find("Remote Connect (");
            std::string ip;
            if (ExtractIpPort(body, pRc + 16, ip)) {
                FlushPending(pendingMatch, filename, currentSteamId, entries);
                pendingRemoteIp = ip;
                currentServerIp = ip;
                pendingNet.reset();
                continue;
            }
        }

        // Deterministic mode hints from CS2 engine logs (no guessing; user_note always overrides)
        if (body.find("addon='3240880604'") != std::string::npos ||
            body.find("addon '3240880604'") != std::string::npos ||
            body.find("benchmark_mainmap") != std::string::npos ||
            body.find("fpsheavenbenchmark.cfg") != std::string::npos) {
            currentAutoMode = "Benchmark";
        } else if (currentAutoMode != "Benchmark" && body.find("execing gamemode_") != std::string::npos) {
            if (body.find("gamemode_deathmatch.cfg") != std::string::npos) currentAutoMode = "死斗";
            else if (body.find("gamemode_competitive2v2.cfg") != std::string::npos) currentAutoMode = "搭档";
            else if (body.find("gamemode_casual.cfg") != std::string::npos) currentAutoMode = "休闲";
            else if (body.find("gamemode_armsrace.cfg") != std::string::npos) currentAutoMode = "军备竞赛";
        }

        if (body.find("[Client] Map: \"") != std::string::npos) {
            size_t pMap = body.find("[Client] Map: \"");
            size_t q1 = pMap + 15;
            size_t q2 = body.find('"', q1);
            if (q2 != std::string::npos) {
                std::string mapVal = Trim(body.substr(q1, q2 - q1));
                if (!mapVal.empty() && mapVal != "<empty>") {
                    FlushPending(pendingMatch, filename, currentSteamId, entries);
                    if (!currentMap.empty() && currentMap != mapVal) currentAutoMode.clear();
                    currentMap = mapVal;
                    if (!pendingRemoteIp.empty()) {
                        currentServerIp = pendingRemoteIp;
                        pendingRemoteIp.clear();
                    } else {
                        currentServerIp.clear();
                    }
                    pendingNet.reset();
                } else if (mapVal == "<empty>") {
                    FlushPending(pendingMatch, filename, currentSteamId, entries);
                    currentMap.clear();
                    currentServerIp.clear();
                    currentAutoMode.clear();
                    pendingNet.reset();
                }
                continue;
            }
        }

        if (body.find("[Networking] Summary of connection") != std::string::npos) {
            NetInfo netData = ParseNetworkingBlock(reader, rawLine);
            if (pendingMatch) {
                std::string sid = !pendingMatch->steam_id.empty() ? pendingMatch->steam_id : currentSteamId;
                MatchRecord rec = FinalizeMatch(filename, sid, pendingMatch->launch, pendingMatch->map_name, pendingMatch->server_ip, pendingMatch->auto_mode, pendingMatch->vprof, &netData);
                AddParsedEntry(entries, std::move(rec), pendingMatch->vprof);
                pendingMatch.reset();
                pendingNet.reset();
                currentServerIp.clear();
            } else {
                pendingNet = std::move(netData);
            }
            continue;
        }

        if (body.find("[VProf] Summary of ") != std::string::npos) {
            auto vprof = ParseVProfBlock(reader, rawLine, baseDate, !isPwaLog);
            if (vprof) {
                FlushPending(pendingMatch, filename, currentSteamId, entries);
                LaunchInfo snap = launch;
                std::string am = currentAutoMode;
                currentAutoMode.clear();
                if (pendingNet) {
                    MatchRecord rec = FinalizeMatch(filename, currentSteamId, snap, currentMap, currentServerIp, am, *vprof, &(*pendingNet));
                    AddParsedEntry(entries, std::move(rec), *vprof);
                    pendingNet.reset();
                    currentServerIp.clear();
                } else {
                    pendingMatch = PendingMatch{ currentSteamId, snap, currentMap, currentServerIp, am, std::move(*vprof) };
                }
            }
            continue;
        }
    }

    FlushPending(pendingMatch, filename, currentSteamId, entries);
    if (!isPwaLog) {
        ResolveMonotonicYears(entries, baseDate);
    }

    std::vector<MatchRecord> matches;
    matches.reserve(entries.size());
    for (auto& e : entries) matches.push_back(std::move(e.record));
    return matches;
}

} // namespace cs2log
