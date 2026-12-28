#include "hardware.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>

namespace cs2log {

namespace {

std::string Trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && (unsigned char)s[a] <= ' ') a++;
    while (b > a && (unsigned char)s[b - 1] <= ' ') b--;
    return s.substr(a, b - a);
}

std::string CollapseSpaces(const std::string& s) {
    std::string out;
    bool sp = false;
    for (char c : s) {
        if ((unsigned char)c <= ' ') {
            if (!sp && !out.empty()) { out.push_back(' '); sp = true; }
        } else { out.push_back(c); sp = false; }
    }
    if (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

bool ContainsCi(const std::string& hay, const std::string& needle) {
    if (needle.empty() || hay.size() < needle.size()) return false;
    auto toLow = [](char c) { return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c; };
    for (size_t i = 0; i + needle.size() <= hay.size(); i++) {
        bool ok = true;
        for (size_t j = 0; j < needle.size(); j++) {
            if (toLow(hay[i + j]) != toLow(needle[j])) { ok = false; break; }
        }
        if (ok) return true;
    }
    return false;
}

bool StartsWithCi(const std::string& s, const std::string& pre) {
    if (s.size() < pre.size()) return false;
    auto toLow = [](char c) { return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c; };
    for (size_t i = 0; i < pre.size(); i++) if (toLow(s[i]) != toLow(pre[i])) return false;
    return true;
}

bool IEquals(const std::string& a, const std::string& b) {
    return a.size() == b.size() && StartsWithCi(a, b);
}

std::string JoinVec(const std::vector<std::string>& v, const std::string& sep) {
    std::string out;
    for (size_t i = 0; i < v.size(); i++) {
        if (i > 0) out += sep;
        out += v[i];
    }
    return out;
}

std::string ReadRegStr(HKEY root, const wchar_t* subkey, const wchar_t* name) {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(root, subkey, 0, KEY_READ, &hKey) != ERROR_SUCCESS) return "";
    DWORD type = 0, sz = 0;
    std::string res;
    if (RegQueryValueExW(hKey, name, nullptr, &type, nullptr, &sz) == ERROR_SUCCESS &&
        (type == REG_SZ || type == REG_EXPAND_SZ) && sz >= 2) {
        std::wstring buf(sz / sizeof(wchar_t), L'\0');
        if (RegQueryValueExW(hKey, name, nullptr, &type, reinterpret_cast<LPBYTE>(&buf[0]), &sz) == ERROR_SUCCESS) {
            while (!buf.empty() && buf.back() == L'\0') buf.pop_back();
            res = Trim(WideToUtf8(buf));
        }
    }
    RegCloseKey(hKey);
    return res;
}

int ReadRegInt(HKEY root, const wchar_t* subkey, const wchar_t* name) {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(root, subkey, 0, KEY_READ, &hKey) != ERROR_SUCCESS) return 0;
    DWORD type = 0, sz = 0;
    int res = 0;
    if (RegQueryValueExW(hKey, name, nullptr, &type, nullptr, &sz) == ERROR_SUCCESS) {
        if (type == REG_DWORD && sz == 4) {
            DWORD v = 0;
            if (RegQueryValueExW(hKey, name, nullptr, &type, reinterpret_cast<LPBYTE>(&v), &sz) == ERROR_SUCCESS) res = (int)v;
        } else if (type == REG_SZ && sz >= 2) {
            std::wstring buf(sz / sizeof(wchar_t), L'\0');
            if (RegQueryValueExW(hKey, name, nullptr, &type, reinterpret_cast<LPBYTE>(&buf[0]), &sz) == ERROR_SUCCESS) {
                while (!buf.empty() && buf.back() == L'\0') buf.pop_back();
                res = std::atoi(WideToUtf8(buf).c_str());
            }
        }
    }
    RegCloseKey(hKey);
    return res;
}

void ReadCpu(HardwareInfo& hw) {
    std::string raw = CollapseSpaces(ReadRegStr(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString"));
    hw.cpu_full = raw;
    std::string sh = raw;
    const char* tails[] = { "-Core Processor", " CPU @", " with Radeon", " APU " };
    for (const char* t : tails) {
        std::string lowSh = sh, lowT = t;
        for (char& c : lowSh) if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        for (char& c : lowT) if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        size_t pos = lowSh.find(lowT);
        if (pos != std::string::npos) {
            if (std::strcmp(t, "-Core Processor") == 0) {
                while (pos > 0 && sh[pos - 1] >= '0' && sh[pos - 1] <= '9') pos--;
            }
            sh = Trim(sh.substr(0, pos));
        }
    }
    hw.cpu_short = sh.empty() ? raw : CollapseSpaces(sh);
}

std::string ShortenVendor(const std::string& v) {
    if (ContainsCi(v, "Micro-Star International")) return "MSI";
    if (ContainsCi(v, "ASUSTeK COMPUTER")) return "ASUS";
    if (ContainsCi(v, "Gigabyte Technology")) return "Gigabyte";
    if (ContainsCi(v, "ASRock")) return "ASRock";
    if (ContainsCi(v, "Colorful")) return "Colorful";
    if (ContainsCi(v, "Hewlett-Packard")) return "HP";
    if (ContainsCi(v, "Dell Inc.")) return "Dell";
    if (ContainsCi(v, "LENOVO")) return "Lenovo";
    return Trim(v);
}

void ReadBoardAndBios(HardwareInfo& hw) {
    const wchar_t* k = L"HARDWARE\\DESCRIPTION\\System\\BIOS";
    std::string vendor = ShortenVendor(ReadRegStr(HKEY_LOCAL_MACHINE, k, L"BaseBoardManufacturer"));
    std::string prod = ReadRegStr(HKEY_LOCAL_MACHINE, k, L"BaseBoardProduct");
    std::string bver = ReadRegStr(HKEY_LOCAL_MACHINE, k, L"BIOSVersion");
    std::string bdate = ReadRegStr(HKEY_LOCAL_MACHINE, k, L"BIOSReleaseDate");
    hw.board_vendor = vendor;
    hw.board_product = prod;
    hw.bios_version = bver;
    hw.bios_date = bdate;

    std::string full;
    if (!vendor.empty() && !prod.empty()) full = StartsWithCi(prod, vendor) ? prod : (vendor + " " + prod);
    else full = !prod.empty() ? prod : vendor;
    hw.board_summary = full;

    std::string bsh = full;
    size_t lp = bsh.rfind(" (");
    if (lp != std::string::npos && !bsh.empty() && bsh.back() == ')') bsh = Trim(bsh.substr(0, lp));
    hw.board_short = bsh;

    if (!bver.empty() && !bdate.empty()) hw.bios_summary = bver + " (" + bdate + ")";
    else hw.bios_summary = !bver.empty() ? bver : bdate;
}

void ReadOs(HardwareInfo& hw) {
    const wchar_t* k = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
    int build = ReadRegInt(HKEY_LOCAL_MACHINE, k, L"CurrentBuild");
    if (build <= 0) build = ReadRegInt(HKEY_LOCAL_MACHINE, k, L"CurrentBuildNumber");
    int ubr = ReadRegInt(HKEY_LOCAL_MACHINE, k, L"UBR");
    std::string dver = ReadRegStr(HKEY_LOCAL_MACHINE, k, L"DisplayVersion");
    if (dver.empty()) dver = ReadRegStr(HKEY_LOCAL_MACHINE, k, L"ReleaseId");
    hw.os_build_num = build;
    hw.os_ubr = ubr;
    hw.os_display_ver = dver;
    if (ubr > 0) hw.os_build = std::to_string(build) + "." + std::to_string(ubr);
    else if (build > 0) hw.os_build = std::to_string(build);

    std::string osName = build >= 22000 ? "Windows 11" : "Windows 10";
    std::string osShort = build >= 22000 ? "Win11" : "Win10";
    hw.os_short = !dver.empty() ? (osShort + " " + dver) : osShort;
    hw.os_full = !dver.empty() ? (osName + " " + dver) : osName;
    if (!hw.os_build.empty()) hw.os_full += " (" + hw.os_build + ")";
}

void ReadMemorySmbios(HardwareInfo& hw) {
    const DWORD RSMB = 0x52534D42u;
    UINT sz = GetSystemFirmwareTable(RSMB, 0, nullptr, 0);
    if (sz >= 8 && sz <= 4 * 1024 * 1024) {
        std::vector<uint8_t> buf(sz);
        UINT wr = GetSystemFirmwareTable(RSMB, 0, buf.data(), sz);
        if (wr >= 8) {
            uint32_t tableLen = 0;
            std::memcpy(&tableLen, buf.data() + 4, 4);
            size_t endPos = std::min<size_t>(wr, (size_t)8 + tableLen);
            double totalMb = 0.0;
            int sticks = 0;
            std::vector<int> stickGbs;
            std::string memType;
            uint32_t effSpeed = 0;
            std::vector<std::string> parts;
            std::set<std::string> partSeen;

            size_t pos = 8;
            while (pos + 4 <= endPos) {
                uint8_t type = buf[pos];
                size_t len = buf[pos + 1];
                if (len < 4 || pos + len > endPos) break;
                size_t scan = pos + len;
                std::vector<std::string> strings;
                if (scan + 1 < endPos && buf[scan] == 0 && buf[scan + 1] == 0) {
                    scan += 2;
                } else {
                    while (scan < endPos) {
                        size_t s0 = scan;
                        while (scan < endPos && buf[scan] != 0) scan++;
                        if (type == 17) strings.emplace_back(reinterpret_cast<const char*>(buf.data() + s0), scan - s0);
                        scan++;
                        if (scan < endPos && buf[scan] == 0) { scan++; break; }
                    }
                }
                if (type == 17 && len >= 0x17) {
                    uint16_t sizeRaw = 0;
                    std::memcpy(&sizeRaw, buf.data() + pos + 0x0C, 2);
                    if (sizeRaw != 0 && sizeRaw != 0xFFFF) {
                        double mb = 0.0;
                        if (sizeRaw == 0x7FFF && len >= 0x20) {
                            uint32_t ext = 0; std::memcpy(&ext, buf.data() + pos + 0x1C, 4);
                            mb = (double)(ext & 0x7FFFFFFFu);
                        } else if ((sizeRaw & 0x8000) != 0) {
                            mb = (sizeRaw & 0x7FFF) / 1024.0;
                        } else {
                            mb = (double)sizeRaw;
                        }
                        if (mb > 0.0) {
                            sticks++;
                            totalMb += mb;
                            stickGbs.push_back((int)std::llround(mb / 1024.0));
                            if (memType.empty()) memType = SystemHardwareReader::MapMemoryType(buf[pos + 0x12]);

                            uint16_t rated16 = 0; std::memcpy(&rated16, buf.data() + pos + 0x15, 2);
                            uint32_t rated = SystemHardwareReader::SanitizeSmbiosSpeed(rated16);
                            if (rated == 0 && rated16 == 0xFFFF && len >= 0x58) {
                                uint32_t r32 = 0; std::memcpy(&r32, buf.data() + pos + 0x54, 4);
                                rated = SystemHardwareReader::SanitizeSmbiosSpeed(r32);
                            }
                            uint32_t cfg = 0;
                            if (len >= 0x22) {
                                uint16_t cfg16 = 0; std::memcpy(&cfg16, buf.data() + pos + 0x20, 2);
                                cfg = SystemHardwareReader::SanitizeSmbiosSpeed(cfg16);
                                if (cfg == 0 && cfg16 == 0xFFFF && len >= 0x5C) {
                                    uint32_t c32 = 0; std::memcpy(&c32, buf.data() + pos + 0x58, 4);
                                    cfg = SystemHardwareReader::SanitizeSmbiosSpeed(c32);
                                }
                            }
                            uint32_t cur = cfg > 0 ? cfg : rated;
                            if (cur > 0 && effSpeed == 0) effSpeed = cur;

                            if (len > 0x1A) {
                                uint8_t idx = buf[pos + 0x1A];
                                if (idx > 0 && idx <= strings.size()) {
                                    std::string pn = Trim(strings[idx - 1]);
                                    if (!pn.empty() && !IEquals(pn, "Unknown") && !IEquals(pn, "Not Specified") && !IEquals(pn, "None")) {
                                        std::string low = pn;
                                        for (char& c : low) if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
                                        if (partSeen.insert(low).second) parts.push_back(pn);
                                    }
                                }
                            }
                        }
                    }
                }
                pos = scan;
            }
            if (sticks > 0 && totalMb > 0) {
                int totalGb = (int)std::llround(totalMb / 1024.0);
                hw.ram_total_gb = totalGb;
                hw.ram_sticks = sticks;
                hw.ram_type = memType;
                hw.ram_speed_mts = (int)effSpeed;
                hw.ram_part = JoinVec(parts, " / ");

                std::string full = std::to_string(totalGb) + " GB";
                if (sticks > 1 && !stickGbs.empty() && stickGbs[0] > 0) {
                    bool uni = true;
                    for (size_t i = 1; i < stickGbs.size(); i++) if (stickGbs[i] != stickGbs[0]) { uni = false; break; }
                    if (uni) full += " (" + std::to_string(sticks) + "×" + std::to_string(stickGbs[0]) + " GB)";
                }
                if (!memType.empty()) full += " " + memType;
                if (effSpeed > 0) full += " · " + std::to_string(effSpeed) + " MT/s";
                hw.ram_full = full;

                std::string sh = std::to_string(totalGb) + "GB";
                if (!memType.empty()) sh += " " + memType;
                if (effSpeed > 0) sh += " " + std::to_string(effSpeed);
                hw.ram_short = sh;
            }
        }
    }
    if (hw.ram_total_gb <= 0) {
        MEMORYSTATUSEX ms{};
        ms.dwLength = sizeof(ms);
        if (GlobalMemoryStatusEx(&ms) && ms.ullTotalPhys > 0) {
            int gb = (int)std::llround(ms.ullTotalPhys / (1024.0 * 1024.0 * 1024.0));
            if (gb > 0) {
                hw.ram_total_gb = gb;
                hw.ram_full = std::to_string(gb) + " GB";
                hw.ram_short = std::to_string(gb) + "GB";
            }
        }
    }
}

std::string ParseMonitorNameFromEdid(const std::vector<uint8_t>& edid) {
    if (edid.size() < 126) return "";
    const int offs[4] = { 54, 72, 90, 108 };
    for (int off : offs) {
        if ((size_t)(off + 18) > edid.size()) continue;
        if (edid[off] == 0 && edid[off + 1] == 0 && edid[off + 2] == 0 && edid[off + 3] == 0xFC && edid[off + 4] == 0) {
            int s0 = off + 5, sl = 0;
            while (s0 + sl < off + 18 && edid[s0 + sl] != 0x0A && edid[s0 + sl] != 0x00) sl++;
            if (sl > 0) return Trim(std::string(reinterpret_cast<const char*>(edid.data() + s0), (size_t)sl));
        }
    }
    return "";
}

std::string LookupMonitorModelByHwId(const std::string& hwId) {
    if (hwId.empty()) return "";
    std::wstring path = L"SYSTEM\\CurrentControlSet\\Enum\\DISPLAY\\" + Utf8ToWide(hwId);
    HKEY hBase = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, path.c_str(), 0, KEY_READ, &hBase) != ERROR_SUCCESS) return "";
    wchar_t sub[256];
    for (DWORD i = 0; ; i++) {
        DWORD len = 256;
        if (RegEnumKeyExW(hBase, i, sub, &len, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
        std::wstring dpPath = std::wstring(sub, len) + L"\\Device Parameters";
        HKEY hDp = nullptr;
        if (RegOpenKeyExW(hBase, dpPath.c_str(), 0, KEY_READ, &hDp) == ERROR_SUCCESS) {
            DWORD type = 0, sz = 0;
            if (RegQueryValueExW(hDp, L"EDID", nullptr, &type, nullptr, &sz) == ERROR_SUCCESS && type == REG_BINARY && sz >= 126 && sz <= 4096) {
                std::vector<uint8_t> edid(sz);
                if (RegQueryValueExW(hDp, L"EDID", nullptr, &type, edid.data(), &sz) == ERROR_SUCCESS) {
                    std::string m = ParseMonitorNameFromEdid(edid);
                    if (!m.empty()) { RegCloseKey(hDp); RegCloseKey(hBase); return m; }
                }
            }
            RegCloseKey(hDp);
        }
    }
    RegCloseKey(hBase);
    return "";
}

bool IsVirtualGpu(const std::string& n) {
    return n.empty() || ContainsCi(n, "GameViewer") || ContainsCi(n, "Microsoft Basic") ||
           ContainsCi(n, "Microsoft Remote") || ContainsCi(n, "Parsec") || ContainsCi(n, "Virtual") || ContainsCi(n, "IDD");
}

bool IsDiscreteGpu(const std::string& n) {
    return ContainsCi(n, "NVIDIA") || ContainsCi(n, "GeForce") || ContainsCi(n, "RTX") ||
           ContainsCi(n, "GTX") || ContainsCi(n, "Radeon RX") || ContainsCi(n, "Intel Arc");
}

void ReadMonitorAndGpu(HardwareInfo& hw) {
    std::wstring primaryAdapter, firstAttached;
    std::string primaryGpu, chosenDiscrete, chosenPhysical;
    bool discPri = false, physPri = false;

    for (DWORD i = 0; i < 32; i++) {
        DISPLAY_DEVICEW dd{};
        dd.cb = sizeof(dd);
        if (!EnumDisplayDevicesW(nullptr, i, &dd, 0)) break;
        if ((dd.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP) == 0) continue;
        bool isPri = (dd.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE) != 0;
        std::string gName = Trim(WideToUtf8(dd.DeviceString));
        if (isPri) { primaryAdapter = dd.DeviceName; primaryGpu = gName; }
        if (firstAttached.empty()) firstAttached = dd.DeviceName;
        if (!IsVirtualGpu(gName)) {
            if (IsDiscreteGpu(gName) && (chosenDiscrete.empty() || (isPri && !discPri))) {
                chosenDiscrete = gName; discPri = isPri;
            }
            if (chosenPhysical.empty() || (isPri && !physPri)) {
                chosenPhysical = gName; physPri = isPri;
            }
        }
    }
    if (primaryAdapter.empty()) primaryAdapter = firstAttached;
    if (!chosenDiscrete.empty()) hw.gpu_name = chosenDiscrete;
    else if (!chosenPhysical.empty()) hw.gpu_name = chosenPhysical;
    else if (!IsVirtualGpu(primaryGpu)) hw.gpu_name = primaryGpu;
    hw.gpu_short = hw.gpu_name;

    DEVMODEW dm{};
    dm.dmSize = sizeof(dm);
    bool got = EnumDisplaySettingsExW(primaryAdapter.empty() ? nullptr : primaryAdapter.c_str(), ENUM_CURRENT_SETTINGS, &dm, 0) != FALSE;
    if (!got && !primaryAdapter.empty()) got = EnumDisplaySettingsExW(nullptr, ENUM_CURRENT_SETTINGS, &dm, 0) != FALSE;
    if (got) {
        hw.monitor_w = (int)dm.dmPelsWidth;
        hw.monitor_h = (int)dm.dmPelsHeight;
        hw.monitor_hz = (int)dm.dmDisplayFrequency;
    }

    if (!primaryAdapter.empty()) {
        for (DWORD j = 0; j < 16; j++) {
            DISPLAY_DEVICEW mon{};
            mon.cb = sizeof(mon);
            if (!EnumDisplayDevicesW(primaryAdapter.c_str(), j, &mon, 0)) break;
            if ((mon.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP) == 0) continue;
            std::string devId = WideToUtf8(mon.DeviceID);
            size_t p1 = devId.find_first_of("\\#");
            if (p1 != std::string::npos) {
                size_t p2 = devId.find_first_of("\\#", p1 + 1);
                std::string cand = p2 == std::string::npos ? devId.substr(p1 + 1) : devId.substr(p1 + 1, p2 - p1 - 1);
                std::string model = LookupMonitorModelByHwId(cand);
                if (!model.empty()) { hw.monitor_model = model; break; }
            }
        }
    }

    std::string resFull = (hw.monitor_w > 0 && hw.monitor_h > 0) ? (std::to_string(hw.monitor_w) + "×" + std::to_string(hw.monitor_h)) : "";
    std::string modeFull = resFull;
    if (hw.monitor_hz > 0) {
        modeFull = modeFull.empty() ? (std::to_string(hw.monitor_hz) + " Hz") : (modeFull + " @ " + std::to_string(hw.monitor_hz) + " Hz");
    }
    if (!hw.monitor_model.empty() && !modeFull.empty()) hw.monitor_full = hw.monitor_model + " · " + modeFull;
    else hw.monitor_full = !hw.monitor_model.empty() ? hw.monitor_model : modeFull;

    std::string resSh = resFull;
    if (hw.monitor_w == 1920 && hw.monitor_h == 1080) resSh = "1080p";
    else if (hw.monitor_w == 2560 && hw.monitor_h == 1440) resSh = "2K";
    else if (hw.monitor_w == 3840 && hw.monitor_h == 2160) resSh = "4K";
    std::vector<std::string> sp;
    if (!hw.monitor_model.empty()) sp.push_back(hw.monitor_model);
    if (!resSh.empty()) sp.push_back(resSh);
    if (hw.monitor_hz > 0) sp.push_back(std::to_string(hw.monitor_hz) + "Hz");
    hw.monitor_short = JoinVec(sp, " ");
}

} // namespace

std::string HardwareInfo::BuildSignatureLine() const {
    std::vector<std::string> parts;
    if (!cpu_short.empty()) {
        std::string c = cpu_short;
        if (StartsWithCi(c, "AMD ")) c = Trim(c.substr(4));
        else if (StartsWithCi(c, "Intel(R) Core(TM) ")) c = "Intel Core " + Trim(c.substr(18));
        if (!c.empty()) parts.push_back(c);
    }
    if (!ram_short.empty()) parts.push_back(ram_short);
    if (!monitor_short.empty()) parts.push_back(monitor_short);
    if (!os_short.empty()) parts.push_back(os_short);
    return JoinVec(parts, " · ");
}

HardwareSnapshot HardwareSnapshot::FromHardware(const HardwareInfo& hw) {
    HardwareSnapshot s;
    s.cpu = !hw.cpu_short.empty() ? hw.cpu_short : hw.cpu_full;
    s.gpu = !hw.gpu_name.empty() ? hw.gpu_name : hw.gpu_short;
    s.ram = !hw.ram_full.empty() ? hw.ram_full : hw.ram_short;
    std::string bl = !hw.board_short.empty() ? hw.board_short : hw.board_summary;
    if (!hw.bios_version.empty()) bl = bl.empty() ? ("BIOS " + hw.bios_version) : (bl + " · BIOS " + hw.bios_version);
    s.board = bl;
    std::string ol = !hw.os_short.empty() ? hw.os_short : hw.os_full;
    if (!hw.os_build.empty() && !hw.os_short.empty()) ol = hw.os_short + " (" + hw.os_build + ")";
    s.os = ol;
    s.monitor = !hw.monitor_full.empty() ? hw.monitor_full : hw.monitor_short;
    std::vector<std::string> sum;
    if (!s.cpu.empty()) sum.push_back(s.cpu);
    if (!s.gpu.empty()) sum.push_back(s.gpu);
    if (!hw.ram_short.empty()) sum.push_back(hw.ram_short);
    if (!hw.os_short.empty()) sum.push_back(hw.os_short);
    s.summary = JoinVec(sum, " · ");
    return s;
}

std::string HardwareSnapshot::BuildToolTip() const {
    std::vector<std::string> lines;
    if (!cpu.empty()) lines.push_back("处理器：" + cpu);
    if (!gpu.empty()) lines.push_back("显卡：" + gpu);
    if (!ram.empty()) lines.push_back("内存：" + ram);
    if (!board.empty()) lines.push_back("主板：" + board);
    if (!os.empty()) lines.push_back("系统：" + os);
    if (!monitor.empty()) lines.push_back("显示器：" + monitor);
    return JoinVec(lines, "\n");
}

std::string SystemHardwareReader::MapMemoryType(uint8_t code) {
    switch (code) {
    case 0x18: return "DDR3";
    case 0x1A: return "DDR4";
    case 0x1D: return "LPDDR3";
    case 0x1E: return "LPDDR4";
    case 0x22: return "DDR5";
    case 0x23: return "LPDDR5";
    case 0x24: return "LPDDR5X";
    default: return "";
    }
}

uint32_t SystemHardwareReader::SanitizeSmbiosSpeed(uint32_t raw) {
    return (raw == 0 || raw == 0xFFFFu || raw == 0xFFFFFFFFu) ? 0u : raw;
}

HardwareInfo SystemHardwareReader::ReadOnce() {
    LARGE_INTEGER freq{}, t0{}, t1{};
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&t0);

    HardwareInfo hw;
    ReadCpu(hw);
    ReadBoardAndBios(hw);
    ReadOs(hw);
    ReadMemorySmbios(hw);
    ReadMonitorAndGpu(hw);

    QueryPerformanceCounter(&t1);
    double ms = (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / (double)freq.QuadPart;
    hw.read_ms = std::round(ms * 100.0) / 100.0;
    return hw;
}

HardwareFingerprint SystemHardwareReader::BuildFingerprint(const HardwareInfo& hw) {
    HardwareFingerprint fp;
    fp.cpu = Trim(hw.cpu_short);
    fp.gpu = Trim(!hw.gpu_short.empty() ? hw.gpu_short : hw.gpu_name);
    fp.bios = Trim(hw.bios_version);
    fp.ram = Trim(hw.ram_short);
    fp.os = Trim(hw.os_build);
    return fp;
}

} // namespace cs2log
