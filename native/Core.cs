using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Drawing.Text;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Web.Script.Serialization;
using Microsoft.Win32;

namespace CS2Log
{
    public class VProfDetail
    {
        public string metric_name { get; set; }
        public double avg_ms { get; set; }
        public double p99_ms { get; set; }
        public int active_n { get; set; }
        public double max1s_p50_ms { get; set; }
        public double max1s_p95_ms { get; set; }
    }

    public class MatchRecord
    {
        public int id { get; set; }
        public string match_uid { get; set; }
        public string filename { get; set; }
        public string steam_id { get; set; }
        public string ended_at { get; set; }
        public string map_name { get; set; }
        public string server_ip { get; set; }
        public string mode_tag { get; set; }
        public string source_tag { get; set; }
        public string sdr_dc { get; set; }
        public int total_frames { get; set; }
        public int valid_sec { get; set; }
        public int excluded_frames { get; set; }
        public double avg_fps { get; set; }
        public double p1_fps { get; set; }
        public double? p01_fps_est { get; set; }
        public double? spike_p95_fps { get; set; }
        public double? frame_avg_ms { get; set; }
        public double? frame_p99_ms { get; set; }
        public double? frame_1s50_ms { get; set; }
        public double? frame_1s95_ms { get; set; }
        public double? present_avg_ms { get; set; }
        public double? present_1s50_ms { get; set; }
        public double? present_1s95_ms { get; set; }
        public double? dl_drop_pct { get; set; }
        public double? dl_ooo_pct { get; set; }
        public double? dl_dup_pct { get; set; }
        public int? dl_pkts_recv { get; set; }
        public double? ul_drop_pct { get; set; }
        public double? ul_ooo_pct { get; set; }
        public int? ul_pkts_recv { get; set; }
        public int? ping_p5 { get; set; }
        public int? ping_p50 { get; set; }
        public int? ping_p75 { get; set; }
        public int? ping_p95 { get; set; }
        public int? ping_p98 { get; set; }
        public int? quality_p50 { get; set; }
        public int? quality_p25 { get; set; }
        public int? quality_p5 { get; set; }
        public double? dl_jitter_lt1_pct { get; set; }
        public double? ul_jitter_lt1_pct { get; set; }
        public int is_noise { get; set; }
        public string health_status { get; set; }
        public List<string> anomalies { get; set; }
        public Dictionary<string, Dictionary<string, double>> net_hist { get; set; }
        public string gpu_name { get; set; }
        public string driver_ver { get; set; }
        public string swapchain_mode { get; set; }
        public int? res_w { get; set; }
        public int? res_h { get; set; }
        public string msaa { get; set; }
        public string cmdline { get; set; }
        public int? pagefile_free_mb { get; set; }
        public List<VProfDetail> vprof_details { get; set; }

        public MatchRecord()
        {
            anomalies = new List<string>();
            net_hist = new Dictionary<string, Dictionary<string, double>>();
            vprof_details = new List<VProfDetail>();
        }
    }

    public class HardwareSnapshot
    {
        public string cpu { get; set; }
        public string gpu { get; set; }
        public string ram { get; set; }
        public string board { get; set; }
        public string os { get; set; }
        public string monitor { get; set; }
        public string summary { get; set; }

        public static HardwareSnapshot FromHardware(HardwareInfo hw)
        {
            if (hw == null) return null;
            string boardLine = !string.IsNullOrEmpty(hw.board_short) ? hw.board_short : (hw.board_summary ?? "");
            if (!string.IsNullOrEmpty(hw.bios_version))
            {
                boardLine = string.IsNullOrEmpty(boardLine) ? ("BIOS " + hw.bios_version) : (boardLine + " · BIOS " + hw.bios_version);
            }
            string osLine = !string.IsNullOrEmpty(hw.os_short) ? hw.os_short : (hw.os_full ?? "");
            if (!string.IsNullOrEmpty(hw.os_build) && !string.IsNullOrEmpty(hw.os_short))
            {
                osLine = hw.os_short + " (" + hw.os_build + ")";
            }

            List<string> sumParts = new List<string>();
            if (!string.IsNullOrEmpty(hw.cpu_short)) sumParts.Add(hw.cpu_short);
            else if (!string.IsNullOrEmpty(hw.cpu_full)) sumParts.Add(hw.cpu_full);
            if (!string.IsNullOrEmpty(hw.gpu_short)) sumParts.Add(hw.gpu_short);
            else if (!string.IsNullOrEmpty(hw.gpu_name)) sumParts.Add(hw.gpu_name);
            if (!string.IsNullOrEmpty(hw.ram_short)) sumParts.Add(hw.ram_short);
            if (!string.IsNullOrEmpty(hw.os_short)) sumParts.Add(hw.os_short);

            return new HardwareSnapshot
            {
                cpu = !string.IsNullOrEmpty(hw.cpu_short) ? hw.cpu_short : (hw.cpu_full ?? ""),
                gpu = !string.IsNullOrEmpty(hw.gpu_name) ? hw.gpu_name : (hw.gpu_short ?? ""),
                ram = !string.IsNullOrEmpty(hw.ram_full) ? hw.ram_full : (hw.ram_short ?? ""),
                board = boardLine,
                os = osLine,
                monitor = !string.IsNullOrEmpty(hw.monitor_full) ? hw.monitor_full : (hw.monitor_short ?? ""),
                summary = string.Join(" · ", sumParts.ToArray())
            };
        }

        public string BuildToolTip()
        {
            List<string> lines = new List<string>();
            if (!string.IsNullOrEmpty(cpu)) lines.Add("处理器：" + cpu);
            if (!string.IsNullOrEmpty(gpu)) lines.Add("显卡：" + gpu);
            if (!string.IsNullOrEmpty(ram)) lines.Add("内存：" + ram);
            if (!string.IsNullOrEmpty(board)) lines.Add("主板：" + board);
            if (!string.IsNullOrEmpty(os)) lines.Add("系统：" + os);
            if (!string.IsNullOrEmpty(monitor)) lines.Add("显示器：" + monitor);
            return string.Join("\n", lines.ToArray());
        }
    }

    public class Milestone
    {
        public int id { get; set; }
        public string event_date { get; set; }
        public string title { get; set; }
        public string category { get; set; }
        public string note { get; set; }
        public string created_at { get; set; }
        public HardwareSnapshot hw_snapshot { get; set; }
    }

    public class ServerStatRow
    {
        public string server_ip { get; set; }
        public string sdr_dc { get; set; }
        public string region_label { get; set; }
        public int matches { get; set; }
        public double? avg_ping_p50 { get; set; }
        public double? avg_ping_p95 { get; set; }
        public double? avg_dl_drop { get; set; }
        public double? avg_ul_drop { get; set; }
        public double? avg_dl_ooo { get; set; }
        public double? avg_jitter_lt1 { get; set; }
        public double? avg_quality_p50 { get; set; }
        public string last_played_at { get; set; }
    }

    public class StatusInfo
    {
        public string Text { get; set; }
        public string Level { get; set; }
        public List<string> All { get; set; }

        public StatusInfo()
        {
            All = new List<string>();
        }
    }

    public class CachedLogFile
    {
        public string path { get; set; }
        public string filename { get; set; }
        public long file_size { get; set; }
        public long mtime_utc_ticks { get; set; }
        public string parsed_at { get; set; }
        public List<MatchRecord> matches { get; set; }

        public CachedLogFile()
        {
            matches = new List<MatchRecord>();
        }
    }

    public class PersistedState
    {
        public Dictionary<string, string> settings { get; set; }
        public List<Milestone> milestones { get; set; }
        public int next_milestone_id { get; set; }
        public int next_match_id { get; set; }
        public Dictionary<string, CachedLogFile> files { get; set; }

        public PersistedState()
        {
            settings = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
            milestones = new List<Milestone>();
            next_milestone_id = 1;
            next_match_id = 1;
            files = new Dictionary<string, CachedLogFile>(StringComparer.OrdinalIgnoreCase);
        }
    }

    internal class LaunchInfo
    {
        public string gpu_name;
        public string driver_ver;
        public string swapchain_mode;
        public int? res_w;
        public int? res_h;
        public string msaa;
        public string cmdline;
        public int? pagefile_free_mb;

        public LaunchInfo Clone()
        {
            LaunchInfo c = new LaunchInfo();
            c.gpu_name = gpu_name;
            c.driver_ver = driver_ver;
            c.swapchain_mode = swapchain_mode;
            c.res_w = res_w;
            c.res_h = res_h;
            c.msaa = msaa;
            c.cmdline = cmdline;
            c.pagefile_free_mb = pagefile_free_mb;
            return c;
        }
    }

    internal class NetInfo
    {
        public string server_ip;
        public bool is_sdr;
        public string sdr_dc;
        public double? dl_drop_pct;
        public double? dl_ooo_pct;
        public double? dl_dup_pct;
        public int? dl_pkts_recv;
        public double? ul_drop_pct;
        public double? ul_ooo_pct;
        public int? ul_pkts_recv;
        public int? ping_p5;
        public int? ping_p50;
        public int? ping_p75;
        public int? ping_p95;
        public int? ping_p98;
        public int? quality_p50;
        public int? quality_p25;
        public int? quality_p5;
        public double? dl_jitter_lt1_pct;
        public double? ul_jitter_lt1_pct;
        public Dictionary<string, double> dl_jitter_hist;
        public Dictionary<string, double> ul_jitter_hist;
        public Dictionary<string, double> ping_hist;
    }

    internal class VProfInfo
    {
        public string ended_at;
        public bool has_ts;
        public int ts_mm;
        public int ts_dd;
        public int ts_hh;
        public int ts_mi;
        public int ts_ss;
        public int total_frames;
        public int valid_sec;
        public int excluded_frames;
        public double avg_fps;
        public double p1_fps;
        public List<VProfDetail> vprof_details;
    }

    internal class PendingMatch
    {
        public string steam_id;
        public LaunchInfo launch;
        public string map_name;
        public string server_ip;
        public VProfInfo vprof;
    }

    public class DiscoverResult
    {
        public string path;
        public string source;
        public List<string> candidates;
        public int log_count;
    }

    public class ValidateResult
    {
        public bool valid;
        public string path;
        public int log_count;
        public List<string> steam_ids;
        public string error;
    }

    public class StoreMeta
    {
        public List<string> steam_ids;
        public List<string> maps;
        public int total_matches;
        public int valid_matches;
        public string date_min;
        public string date_max;
        public string log_dir;
        public int log_files_count;
    }

    public class FacetCount
    {
        public string value;
        public int count;
    }

    public class FilterFacets
    {
        public int total_count;
        public List<FacetCount> maps;
        public List<FacetCount> modes;
        public List<FacetCount> days;
    }

    public class SyncSummary
    {
        public int files_total;
        public int files_parsed;
        public int files_failed;
        public int matches_added;
        public int matches_total;
        public bool save_ok;
        public int elapsed_ms;

        public SyncSummary()
        {
            save_ok = true;
        }
    }

    public class LogDiagnostics
    {
        public int pwa_log_count { get; set; }
        public bool has_console_log { get; set; }
        public long console_log_size_bytes { get; set; }
        public double console_log_size_mb { get; set; }
        public string console_log_path { get; set; }
        public bool steam_config_found { get; set; }
        public string steam_config_path { get; set; }
        public string steam_launch_options { get; set; }
        public bool has_condebug { get; set; }
        public bool has_append { get; set; }
    }

    public class AbStatPair
    {
        public double? avg;
        public double? median;
    }

    public class AbPeriod
    {
        public string start;
        public string end;
        public int count;
        public AbStatPair avg_fps;
        public AbStatPair p1_fps;
        public AbStatPair p01_fps_est;
        public AbStatPair present_1s50_ms;
        public AbStatPair ping_p50;
    }

    public class AbCompareResult
    {
        public AbPeriod before;
        public AbPeriod after;
        public Dictionary<string, AbStatPair> delta;
    }

    public static class LogDiscover
    {
        private static readonly Regex PwaLogRe = new Regex(@"^pwa_(\d+)_(\d{8})\.log$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
        private static readonly Regex CondebugOptRe = new Regex(@"(?:^|\s)-condebug(?:\s|$)", RegexOptions.IgnoreCase | RegexOptions.Compiled);
        private static readonly Regex AppendOptRe = new Regex(@"(?:^|\s)-consolelog_append(?:\s|$)", RegexOptions.IgnoreCase | RegexOptions.Compiled);
        private static readonly Regex CsgoPathRe = new Regex(@"([A-Za-z]:(?:\\\\|/|\\)[^""'\r\n<>|*?\t]*?Counter-Strike Global Offensive)", RegexOptions.IgnoreCase | RegexOptions.Compiled);
        private static readonly Regex InstallDirRe = new Regex(@"""installdir""\s*""([^""]+)""", RegexOptions.IgnoreCase | RegexOptions.Compiled);

        private struct VdfToken
        {
            public bool IsBrace;
            public string Value;
        }

        private static List<VdfToken> TokenizeVdf(string text)
        {
            List<VdfToken> tokens = new List<VdfToken>();
            if (string.IsNullOrEmpty(text)) return tokens;
            int n = text.Length;
            int i = 0;
            while (i < n)
            {
                char ch = text[i];
                if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n')
                {
                    i++;
                    continue;
                }
                if (ch == '/' && i + 1 < n && text[i + 1] == '/')
                {
                    i += 2;
                    while (i < n && text[i] != '\n') i++;
                    continue;
                }
                if (ch == '{' || ch == '}')
                {
                    VdfToken bt = new VdfToken();
                    bt.IsBrace = true;
                    bt.Value = ch == '{' ? "{" : "}";
                    tokens.Add(bt);
                    i++;
                    continue;
                }
                if (ch == '"')
                {
                    i++;
                    StringBuilder sb = new StringBuilder();
                    while (i < n)
                    {
                        char c = text[i++];
                        if (c == '\\' && i < n)
                        {
                            char esc = text[i++];
                            if (esc == '\\') sb.Append('\\');
                            else if (esc == '"') sb.Append('"');
                            else if (esc == 'n') sb.Append('\n');
                            else if (esc == 'r') sb.Append('\r');
                            else if (esc == 't') sb.Append('\t');
                            else sb.Append(esc);
                        }
                        else if (c == '"')
                        {
                            break;
                        }
                        else
                        {
                            sb.Append(c);
                        }
                    }
                    VdfToken st = new VdfToken();
                    st.IsBrace = false;
                    st.Value = sb.ToString();
                    tokens.Add(st);
                    continue;
                }
                i++;
            }
            return tokens;
        }

        private static bool IsAllDigits(string s)
        {
            if (string.IsNullOrEmpty(s)) return false;
            for (int i = 0; i < s.Length; i++)
            {
                if (s[i] < '0' || s[i] > '9') return false;
            }
            return true;
        }
        private static readonly HashSet<string> AppDataExts = new HashSet<string>(StringComparer.OrdinalIgnoreCase) { ".json", ".ini", ".cfg", ".txt", ".conf", ".log" };
        private static readonly string CsgoSubPath = Path.Combine("steamapps", "common", "Counter-Strike Global Offensive", "game", "csgo");
        private const string ConsoleLogName = "console.log";
        private const int AppDataMaxFiles = 20;
        private const long AppDataMaxBytes = 512L * 1024L;

        public static bool IsPwaLogFile(string filepath)
        {
            if (string.IsNullOrEmpty(filepath)) return false;
            return PwaLogRe.IsMatch(Path.GetFileName(filepath));
        }

        public static bool IsConsoleLogFile(string filepath)
        {
            if (string.IsNullOrEmpty(filepath)) return false;
            return string.Equals(Path.GetFileName(filepath), ConsoleLogName, StringComparison.OrdinalIgnoreCase);
        }

        public static bool IsSupportedLogFile(string filepath)
        {
            return IsPwaLogFile(filepath) || IsConsoleLogFile(filepath);
        }

        public static bool LooksLikeCsgoDir(string dir)
        {
            if (string.IsNullOrEmpty(dir) || !Directory.Exists(dir)) return false;
            try
            {
                if (File.Exists(Path.Combine(dir, "pak01_dir.vpk"))) return true;
                if (Directory.Exists(Path.Combine(dir, "cfg"))) return true;
                DirectoryInfo parent = Directory.GetParent(dir);
                if (parent != null)
                {
                    if (File.Exists(Path.Combine(parent.FullName, "bin", "win64", "cs2.exe"))) return true;
                    if (File.Exists(Path.Combine(parent.FullName, "csgo.exe"))) return true;
                }
            }
            catch
            {
            }
            return false;
        }

        public static List<string> ListPwaLogs(string dir)
        {
            List<string> logs = new List<string>();
            if (string.IsNullOrEmpty(dir) || !Directory.Exists(dir)) return logs;
            try
            {
                string[] files = Directory.GetFiles(dir, "pwa_*.log");
                for (int i = 0; i < files.Length; i++)
                {
                    logs.Add(files[i]);
                }
            }
            catch
            {
            }
            return logs;
        }

        public static List<string> ListSupportedLogs(string dir)
        {
            List<string> logs = new List<string>();
            if (string.IsNullOrEmpty(dir) || !Directory.Exists(dir)) return logs;
            try
            {
                string[] pwaFiles = Directory.GetFiles(dir, "pwa_*.log");
                for (int i = 0; i < pwaFiles.Length; i++)
                {
                    AddUnique(logs, pwaFiles[i]);
                }
                string consolePath = Path.Combine(dir, ConsoleLogName);
                if (File.Exists(consolePath))
                {
                    AddUnique(logs, consolePath);
                }
                else
                {
                    string[] allLogs = Directory.GetFiles(dir, "*.log");
                    for (int i = 0; i < allLogs.Length; i++)
                    {
                        if (IsConsoleLogFile(allLogs[i]))
                        {
                            AddUnique(logs, allLogs[i]);
                        }
                    }
                }
            }
            catch
            {
            }
            return logs;
        }

        private static List<string> ExtractSteamIds(List<string> logs)
        {
            HashSet<string> ids = new HashSet<string>(StringComparer.Ordinal);
            for (int i = 0; i < logs.Count; i++)
            {
                string name = Path.GetFileName(logs[i]);
                Match m = PwaLogRe.Match(name);
                if (m.Success) ids.Add(m.Groups[1].Value);
            }
            List<string> sorted = ids.ToList();
            sorted.Sort(StringComparer.Ordinal);
            return sorted;
        }

        private static string NormalizeWinPath(string raw)
        {
            if (raw == null) return "";
            return raw.Replace("\\\\", "\\").Replace("/", "\\").Trim().Trim('"', '\'');
        }

        private static bool ContainsPath(List<string> list, string path)
        {
            for (int i = 0; i < list.Count; i++)
            {
                if (string.Equals(list[i], path, StringComparison.OrdinalIgnoreCase)) return true;
            }
            return false;
        }

        private static void AddUnique(List<string> list, string path)
        {
            if (!string.IsNullOrEmpty(path) && !ContainsPath(list, path))
            {
                list.Add(path);
            }
        }

        private static string ReadRegValue(RegistryKey root, string subkey, string name)
        {
            try
            {
                using (RegistryKey key = root.OpenSubKey(subkey))
                {
                    if (key == null) return null;
                    object val = key.GetValue(name);
                    string s = val as string;
                    if (!string.IsNullOrEmpty(s))
                    {
                        s = s.Trim();
                        if (s.Length > 0) return s;
                    }
                }
            }
            catch
            {
            }
            return null;
        }

        private static void ParseLibraryFolders(string vdfPath, out string libFor730, out List<string> allLibs)
        {
            libFor730 = null;
            allLibs = new List<string>();
            if (!File.Exists(vdfPath)) return;

            string text;
            try
            {
                text = File.ReadAllText(vdfPath, new UTF8Encoding(false, false));
            }
            catch
            {
                return;
            }

            List<string> stack = new List<string>();
            string pendingKey = null;
            string currentLibPath = null;
            bool currentLibHas730 = false;

            List<VdfToken> tokens = TokenizeVdf(text);
            for (int i = 0; i < tokens.Count; i++)
            {
                VdfToken tok = tokens[i];
                if (tok.IsBrace)
                {
                    string brace = tok.Value;
                    if (brace == "{")
                    {
                        string sec = (pendingKey ?? "").ToLowerInvariant();
                        stack.Add(sec);
                        pendingKey = null;
                        if (stack.Count == 2)
                        {
                            currentLibPath = null;
                            currentLibHas730 = false;
                        }
                    }
                    else if (brace == "}")
                    {
                        if (stack.Count == 2 && !string.IsNullOrEmpty(currentLibPath))
                        {
                            string norm = NormalizeWinPath(currentLibPath);
                            AddUnique(allLibs, norm);
                            if (currentLibHas730 && libFor730 == null)
                            {
                                libFor730 = norm;
                            }
                        }
                        if (stack.Count > 0) stack.RemoveAt(stack.Count - 1);
                        pendingKey = null;
                    }
                }
                else
                {
                    string val = tok.Value;
                    if (pendingKey == null)
                    {
                        pendingKey = val;
                    }
                    else
                    {
                        string keyLow = pendingKey.ToLowerInvariant();
                        if (stack.Count == 1 && stack[0] == "libraryfolders" && IsAllDigits(pendingKey) && !string.IsNullOrEmpty(val))
                        {
                            AddUnique(allLibs, NormalizeWinPath(val));
                        }
                        else if (stack.Count == 2 && keyLow == "path")
                        {
                            currentLibPath = val;
                        }
                        else if (stack.Count == 3 && stack[stack.Count - 1] == "apps" && pendingKey == "730")
                        {
                            currentLibHas730 = true;
                        }
                        pendingKey = null;
                    }
                }
            }
        }

        private static string ReadAppManifestInstallDir(string acfPath)
        {
            if (!File.Exists(acfPath)) return null;
            try
            {
                string text = File.ReadAllText(acfPath, new UTF8Encoding(false, false));
                Match m = InstallDirRe.Match(text);
                if (m.Success) return m.Groups[1].Value.Trim();
            }
            catch
            {
            }
            return null;
        }

        private static List<string> GetSteamRoots()
        {
            List<string> steamRoots = new List<string>();
            string hkcu = ReadRegValue(Registry.CurrentUser, @"Software\Valve\Steam", "SteamPath");
            if (hkcu != null) AddUnique(steamRoots, NormalizeWinPath(hkcu));
            string hklm = ReadRegValue(Registry.LocalMachine, @"SOFTWARE\WOW6432Node\Valve\Steam", "InstallPath");
            if (hklm != null) AddUnique(steamRoots, NormalizeWinPath(hklm));
            return steamRoots;
        }

        private static void ParseLocalConfig730(string vdfPath, out bool found730, out string launchOptions, out long lastPlayed)
        {
            found730 = false;
            launchOptions = "";
            lastPlayed = 0;
            if (!File.Exists(vdfPath)) return;

            string text;
            try
            {
                using (FileStream fs = new FileStream(vdfPath, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete))
                using (StreamReader sr = new StreamReader(fs, new UTF8Encoding(false, false), false))
                {
                    text = sr.ReadToEnd();
                }
            }
            catch
            {
                return;
            }

            List<string> stack = new List<string>();
            string pendingKey = null;

            List<VdfToken> tokens = TokenizeVdf(text);
            for (int i = 0; i < tokens.Count; i++)
            {
                VdfToken tok = tokens[i];
                if (tok.IsBrace)
                {
                    string brace = tok.Value;
                    if (brace == "{")
                    {
                        string sec = (pendingKey ?? "").ToLowerInvariant();
                        stack.Add(sec);
                        pendingKey = null;
                        if (stack.Count >= 2 && stack[stack.Count - 1] == "730" && stack[stack.Count - 2] == "apps")
                        {
                            found730 = true;
                        }
                    }
                    else if (brace == "}")
                    {
                        if (stack.Count > 0) stack.RemoveAt(stack.Count - 1);
                        pendingKey = null;
                    }
                }
                else
                {
                    string val = tok.Value;
                    if (pendingKey == null)
                    {
                        pendingKey = val;
                    }
                    else
                    {
                        if (stack.Count >= 2 && stack[stack.Count - 1] == "730" && stack[stack.Count - 2] == "apps")
                        {
                            if (string.Equals(pendingKey, "LaunchOptions", StringComparison.OrdinalIgnoreCase))
                            {
                                launchOptions = val;
                            }
                            else if (string.Equals(pendingKey, "LastPlayed", StringComparison.OrdinalIgnoreCase))
                            {
                                long lp;
                                if (long.TryParse(val, NumberStyles.Integer, CultureInfo.InvariantCulture, out lp))
                                {
                                    lastPlayed = lp;
                                }
                            }
                        }
                        pendingKey = null;
                    }
                }
            }
        }

        public static LogDiagnostics InspectSteamLaunchOptions()
        {
            LogDiagnostics diag = new LogDiagnostics();
            diag.steam_launch_options = "";
            diag.steam_config_path = "";

            List<string> roots = GetSteamRoots();
            bool hasBest = false;
            bool bestCondebug = false;
            long bestLastPlayed = -1;

            for (int r = 0; r < roots.Count; r++)
            {
                string userData = Path.Combine(roots[r], "userdata");
                if (!Directory.Exists(userData)) continue;
                string[] userDirs;
                try
                {
                    userDirs = Directory.GetDirectories(userData);
                }
                catch
                {
                    continue;
                }

                for (int i = 0; i < userDirs.Length; i++)
                {
                    string vdfPath = Path.Combine(userDirs[i], "config", "localconfig.vdf");
                    if (!File.Exists(vdfPath)) continue;

                    bool found730;
                    string opts;
                    long lastPlayed;
                    ParseLocalConfig730(vdfPath, out found730, out opts, out lastPlayed);
                    if (!found730) continue;

                    bool hasCd = !string.IsNullOrEmpty(opts) && CondebugOptRe.IsMatch(opts);
                    bool take = !hasBest
                        || lastPlayed > bestLastPlayed
                        || (lastPlayed == bestLastPlayed && hasCd && !bestCondebug);

                    if (take)
                    {
                        hasBest = true;
                        bestCondebug = hasCd;
                        bestLastPlayed = lastPlayed;
                        diag.steam_config_found = true;
                        diag.steam_config_path = vdfPath;
                        diag.steam_launch_options = opts ?? "";
                        diag.has_condebug = hasCd;
                        diag.has_append = !string.IsNullOrEmpty(opts) && AppendOptRe.IsMatch(opts);
                    }
                }
            }

            return diag;
        }

        private static void DiscoverViaRegistry(out List<string> candidates, out string primaryHit)
        {
            candidates = new List<string>();
            primaryHit = null;

            List<string> steamRoots = GetSteamRoots();

            for (int r = 0; r < steamRoots.Count; r++)
            {
                string root = steamRoots[r];
                string vdf = Path.Combine(root, "steamapps", "libraryfolders.vdf");
                string lib730;
                List<string> allLibs;
                ParseLibraryFolders(vdf, out lib730, out allLibs);

                List<string> ordered = new List<string>();
                if (lib730 != null) AddUnique(ordered, lib730);
                for (int i = 0; i < allLibs.Count; i++) AddUnique(ordered, allLibs[i]);
                AddUnique(ordered, root);

                for (int i = 0; i < ordered.Count; i++)
                {
                    string lib = ordered[i];
                    string acf = Path.Combine(lib, "steamapps", "appmanifest_730.acf");
                    string installDir = ReadAppManifestInstallDir(acf);
                    string csgoDir = !string.IsNullOrEmpty(installDir)
                        ? Path.Combine(lib, "steamapps", "common", installDir, "game", "csgo")
                        : Path.Combine(lib, CsgoSubPath);

                    if (Directory.Exists(csgoDir))
                    {
                        AddUnique(candidates, csgoDir);
                        if (primaryHit == null && !string.IsNullOrEmpty(installDir))
                        {
                            primaryHit = csgoDir;
                        }
                    }
                }
            }
        }

        private static List<string> DiscoverViaAppData()
        {
            List<string> candidates = new List<string>();
            string appdata = Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData);
            if (string.IsNullOrEmpty(appdata)) return candidates;

            string[] roots = new string[]
            {
                Path.Combine(appdata, "perfectworldarena"),
                Path.Combine(appdata, "Wmpvp")
            };

            int scanned = 0;
            UTF8Encoding utf8 = new UTF8Encoding(false, false);

            for (int ri = 0; ri < roots.Length; ri++)
            {
                string root = roots[ri];
                if (!Directory.Exists(root)) continue;

                List<string> filesToScan = new List<string>();
                try
                {
                    string[] topFiles = Directory.GetFiles(root);
                    for (int i = 0; i < topFiles.Length && filesToScan.Count < AppDataMaxFiles; i++)
                    {
                        if (AppDataExts.Contains(Path.GetExtension(topFiles[i])))
                            filesToScan.Add(topFiles[i]);
                    }
                    string[] subDirs = Directory.GetDirectories(root);
                    for (int di = 0; di < subDirs.Length && filesToScan.Count < AppDataMaxFiles; di++)
                    {
                        try
                        {
                            string[] subFiles = Directory.GetFiles(subDirs[di]);
                            for (int i = 0; i < subFiles.Length && filesToScan.Count < AppDataMaxFiles; i++)
                            {
                                if (AppDataExts.Contains(Path.GetExtension(subFiles[i])))
                                    filesToScan.Add(subFiles[i]);
                            }
                        }
                        catch
                        {
                        }
                    }
                }
                catch
                {
                }

                for (int i = 0; i < filesToScan.Count && scanned < AppDataMaxFiles; i++)
                {
                    string fp = filesToScan[i];
                    try
                    {
                        FileInfo fi = new FileInfo(fp);
                        if (fi.Length > AppDataMaxBytes) continue;
                        string content = File.ReadAllText(fp, utf8);
                        scanned++;
                        MatchCollection mc = CsgoPathRe.Matches(content);
                        for (int m = 0; m < mc.Count; m++)
                        {
                            string basePath = NormalizeWinPath(mc[m].Groups[1].Value);
                            string csgoDir = Path.Combine(basePath, "game", "csgo");
                            if (Directory.Exists(csgoDir)) AddUnique(candidates, csgoDir);
                        }
                    }
                    catch
                    {
                    }
                }
            }
            return candidates;
        }

        private static List<string> DiscoverViaFixedDrives()
        {
            List<string> candidates = new List<string>();
            string[] relRoots = new string[]
            {
                Path.Combine("SteamLibrary", CsgoSubPath),
                Path.Combine("Steam", CsgoSubPath),
                Path.Combine(Path.Combine("Program Files (x86)", "Steam"), CsgoSubPath),
                Path.Combine(Path.Combine("Program Files", "Steam"), CsgoSubPath)
            };

            DriveInfo[] drives;
            try
            {
                drives = DriveInfo.GetDrives();
            }
            catch
            {
                return candidates;
            }

            for (int di = 0; di < drives.Length; di++)
            {
                try
                {
                    if (drives[di].DriveType != DriveType.Fixed) continue;
                    string root = drives[di].RootDirectory.FullName;
                    for (int ri = 0; ri < relRoots.Length; ri++)
                    {
                        string csgoDir = Path.Combine(root, relRoots[ri]);
                        if (Directory.Exists(csgoDir)) AddUnique(candidates, csgoDir);
                    }
                }
                catch
                {
                }
            }
            return candidates;
        }

        private static string PickBest(List<string> candidates, out int bestCount)
        {
            string best = candidates[0];
            bestCount = ListSupportedLogs(best).Count;
            for (int i = 1; i < candidates.Count; i++)
            {
                int cnt = ListSupportedLogs(candidates[i]).Count;
                if (cnt > bestCount)
                {
                    bestCount = cnt;
                    best = candidates[i];
                }
            }
            return best;
        }

        public static DiscoverResult DiscoverCsgoLogDir()
        {
            List<string> all = new List<string>();

            List<string> regCandidates;
            string regPrimary;
            DiscoverViaRegistry(out regCandidates, out regPrimary);
            for (int i = 0; i < regCandidates.Count; i++) AddUnique(all, regCandidates[i]);

            if (!string.IsNullOrEmpty(regPrimary))
            {
                return new DiscoverResult
                {
                    path = regPrimary,
                    source = "registry+vdf+acf",
                    candidates = all,
                    log_count = ListSupportedLogs(regPrimary).Count
                };
            }
            if (regCandidates.Count > 0)
            {
                int cnt;
                string best = PickBest(regCandidates, out cnt);
                return new DiscoverResult
                {
                    path = best,
                    source = "registry+vdf+acf",
                    candidates = all,
                    log_count = cnt
                };
            }

            List<string> appData = DiscoverViaAppData();
            for (int i = 0; i < appData.Count; i++) AddUnique(all, appData[i]);
            if (appData.Count > 0)
            {
                int cnt;
                string best = PickBest(appData, out cnt);
                return new DiscoverResult
                {
                    path = best,
                    source = "pwa_appdata",
                    candidates = all,
                    log_count = cnt
                };
            }

            List<string> drives = DiscoverViaFixedDrives();
            for (int i = 0; i < drives.Count; i++) AddUnique(all, drives[i]);
            if (drives.Count > 0)
            {
                int cnt;
                string best = PickBest(drives, out cnt);
                return new DiscoverResult
                {
                    path = best,
                    source = "fixed_drive_scan",
                    candidates = all,
                    log_count = cnt
                };
            }

            return new DiscoverResult
            {
                path = null,
                source = "not_found",
                candidates = new List<string>(),
                log_count = 0
            };
        }

        public static ValidateResult ValidateLogDir(string rawPath)
        {
            string cleaned = (rawPath ?? "").Trim().Trim('"', '\'').Trim();
            if (cleaned.Length == 0)
            {
                return new ValidateResult { valid = false, path = "", log_count = 0, steam_ids = new List<string>(), error = "路径不能为空" };
            }

            bool isFile = File.Exists(cleaned);
            bool isDir = Directory.Exists(cleaned);
            if (!isFile && !isDir)
            {
                return new ValidateResult { valid = false, path = cleaned, log_count = 0, steam_ids = new List<string>(), error = "路径不存在: " + cleaned };
            }

            if (isFile && !IsSupportedLogFile(cleaned))
            {
                return new ValidateResult { valid = false, path = cleaned, log_count = 0, steam_ids = new List<string>(), error = "仅支持 pwa_*.log 或 console.log 日志文件" };
            }

            string target = isFile ? Path.GetDirectoryName(cleaned) : cleaned;
            if (string.IsNullOrEmpty(target) || !Directory.Exists(target))
            {
                return new ValidateResult { valid = false, path = target ?? "", log_count = 0, steam_ids = new List<string>(), error = "目标路径不是有效目录" };
            }

            List<string> logs = ListSupportedLogs(target);
            List<string> steamIds = ExtractSteamIds(logs);
            if (logs.Count == 0 && !LooksLikeCsgoDir(target))
            {
                return new ValidateResult { valid = false, path = target, log_count = 0, steam_ids = steamIds, error = "该目录下未找到 CS2 日志文件（pwa_*.log 或 console.log），也不是有效的 game\\csgo 目录" };
            }

            return new ValidateResult { valid = true, path = target, log_count = logs.Count, steam_ids = steamIds, error = null };
        }
    }

    public static class LogParser
    {
        private static readonly CultureInfo Inv = CultureInfo.InvariantCulture;
        private static readonly UTF8Encoding Utf8Safe = new UTF8Encoding(false, false);

        private static readonly Regex FilenameRe = new Regex(@"^pwa_(\d+)_(\d{4})(\d{2})(\d{2})\.log$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
        private static readonly Regex SteamAuthRe = new Regex(@"\[SteamNetSockets\]\s+AuthStatus\s+\(steamid:(\d+)\):", RegexOptions.Compiled);

        public static bool IsIndividualSteamId(string sid)
        {
            if (string.IsNullOrEmpty(sid) || sid.Length != 17) return false;
            ulong val;
            if (!ulong.TryParse(sid, NumberStyles.None, Inv, out val)) return false;
            ulong universe = (val >> 56) & 0xFFUL;
            ulong accountType = (val >> 52) & 0xFUL;
            return universe == 1UL && accountType == 1UL;
        }
        private static readonly Regex TsRe = new Regex(@"^(\d{2})/(\d{2}) (\d{2}):(\d{2}):(\d{2})\s+(.*)$", RegexOptions.Compiled);
        private static readonly Regex RenderDevRe = new Regex(@"\[RenderSystem\] Creating (?:render )?device for graphics adapter \d+ '([^']+)' \[[^\]]+\]:\s*([\d.]+)", RegexOptions.Compiled);
        private static readonly Regex SwapchainRe = new Regex(@"Successfully created dx11 swap chain \[([^\]]+)\]", RegexOptions.Compiled);
        private static readonly Regex PagefileRe = new Regex(@"Pagefile: estimated .*? (\d+)mb pagefile free", RegexOptions.IgnoreCase | RegexOptions.Compiled);
        private static readonly Regex RtRe = new Regex(@"\[RenderPipelineCsgo\] RT (\d+)x(\d+) .*?(\d+xMSAA)", RegexOptions.Compiled);
        private static readonly Regex MapRe = new Regex(@"\[Client\] Map: ""([^""]+)""", RegexOptions.Compiled);
        private static readonly Regex RemoteConnectRe = new Regex(@"Remote Connect \((\d+\.\d+\.\d+\.\d+:\d+)\)", RegexOptions.Compiled);
        private static readonly Regex NetSummaryRe = new Regex(@"\[Networking\] Summary of connection \[[^\]]*@(\d+\.\d+\.\d+\.\d+:\d+)", RegexOptions.Compiled);
        private static readonly Regex NetRecvRe = new Regex(@"^Recv\s*:\s*([\d,]+)\s*pkts", RegexOptions.Compiled);
        private static readonly Regex NetDroppedRe = new Regex(@"^Dropped\s*:\s*[\d,]+\s*pkts\s*([\d.]+)%", RegexOptions.Compiled);
        private static readonly Regex NetOooRe = new Regex(@"^OutOfOrder\s*:\s*[\d,]+\s*pkts\s*([\d.]+)%", RegexOptions.Compiled);
        private static readonly Regex NetDupRe = new Regex(@"^Duplicate\s*:\s*[\d,]+\s*pkts\s*([\d.]+)%", RegexOptions.Compiled);
        private static readonly Regex VProfSummaryRe = new Regex(@"\[VProf\] Summary of (\d+) frames and (\d+) 1-second intervals\.\s*\((\d+) frames excluded", RegexOptions.Compiled);
        private static readonly Regex VProfFpsRe = new Regex(@"\[VProf\] FPS:\s*Avg=([\d.]+),\s*P1=([\d.]+)", RegexOptions.Compiled);
        private static readonly Regex VProfRowRe = new Regex(@"^\[VProf\]\s+([A-Za-z0-9_ ]+?)\s+([\d.]+)\s+([\d.]+)\s+(\d+)\s+([\d.]+)\s+([\d.]+)\s+([\d.]+)\s+([\d.]+)\s+(\d+)\s+([\d.]+)\s+([\d.]+)\s*$", RegexOptions.Compiled);
        private static readonly Regex TagPrefixRe = new Regex(@"^\[[^\]]+\]\s*", RegexOptions.Compiled);
        private static readonly Regex MultiSpaceRe = new Regex(@"\s+", RegexOptions.Compiled);

        private static string StripPrefix(string rawLine)
        {
            string line = rawLine.TrimStart('\uFEFF').TrimEnd('\r', '\n');
            Match m = TsRe.Match(line);
            return m.Success ? m.Groups[6].Value : line;
        }

        private static string ResolveTimestamp(int mm, int dd, int hh, int mi, int ss, DateTime baseDate, bool preferPast)
        {
            DateTime bestDate = baseDate;
            if (preferPast)
            {
                bool resolved = false;
                try
                {
                    DateTime cand = new DateTime(baseDate.Year, mm, dd);
                    if ((cand - baseDate).Days > 2)
                    {
                        bestDate = new DateTime(baseDate.Year - 1, mm, dd);
                    }
                    else
                    {
                        bestDate = cand;
                    }
                    resolved = true;
                }
                catch
                {
                }
                if (!resolved)
                {
                    int bestDiff = -1;
                    DateTime upper = baseDate.AddDays(2);
                    for (int y = baseDate.Year; y >= baseDate.Year - 4; y--)
                    {
                        try
                        {
                            DateTime cand = new DateTime(y, mm, dd);
                            if (cand > upper) continue;
                            int diff = Math.Abs((cand - baseDate).Days);
                            if (bestDiff < 0 || diff < bestDiff)
                            {
                                bestDiff = diff;
                                bestDate = cand;
                            }
                        }
                        catch
                        {
                        }
                    }
                }
                return string.Format(Inv, "{0:yyyy-MM-dd} {1:D2}:{2:D2}:{3:D2}", bestDate, hh, mi, ss);
            }

            int bestDiffNorm = -1;
            int[] years = new int[] { baseDate.Year - 1, baseDate.Year, baseDate.Year + 1 };
            for (int i = 0; i < years.Length; i++)
            {
                try
                {
                    DateTime cand = new DateTime(years[i], mm, dd);
                    int diff = Math.Abs((cand - baseDate).Days);
                    if (bestDiffNorm < 0 || diff < bestDiffNorm)
                    {
                        bestDiffNorm = diff;
                        bestDate = cand;
                    }
                }
                catch
                {
                }
            }
            return string.Format(Inv, "{0:yyyy-MM-dd} {1:D2}:{2:D2}:{3:D2}", bestDate, hh, mi, ss);
        }

        private static string[] SplitTokens(string line)
        {
            string stripped = TagPrefixRe.Replace(StripPrefix(line), "");
            return stripped.Split((char[])null, StringSplitOptions.RemoveEmptyEntries);
        }

        private static Dictionary<string, int> ParseKvDistribution(string headerLine, string valueLine, string unit)
        {
            string[] keys = SplitTokens(headerLine);
            string[] vals = SplitTokens(valueLine);
            Dictionary<string, int> res = new Dictionary<string, int>(StringComparer.Ordinal);
            int n = Math.Min(keys.Length, vals.Length);
            for (int i = 0; i < n; i++)
            {
                string cleaned = vals[i].Replace(unit, "").Trim();
                int v;
                if (int.TryParse(cleaned, NumberStyles.Integer, Inv, out v))
                {
                    res[keys[i]] = v;
                }
            }
            return res;
        }

        private static Dictionary<string, double> ParseHistogramPcts(string headerLine, string pctLine)
        {
            string[] keys = SplitTokens(headerLine);
            string[] vals = SplitTokens(pctLine);
            Dictionary<string, double> res = new Dictionary<string, double>(StringComparer.Ordinal);
            int n = Math.Min(keys.Length, vals.Length);
            for (int i = 0; i < n; i++)
            {
                string cleaned = vals[i].Replace("%", "").Trim();
                double v;
                if (double.TryParse(cleaned, NumberStyles.Float, Inv, out v))
                {
                    res[keys[i]] = v;
                }
            }
            return res;
        }

        private static int? TryGetInt(Dictionary<string, int> d, string key)
        {
            int v;
            return d.TryGetValue(key, out v) ? (int?)v : null;
        }

        private static double? TryGetDouble(Dictionary<string, double> d, string key)
        {
            double v;
            return d.TryGetValue(key, out v) ? (double?)v : null;
        }

        private static bool TryParseInt(string s, out int value)
        {
            return int.TryParse(s, NumberStyles.Integer, Inv, out value);
        }

        private static bool TryParseDouble(string s, out double value)
        {
            return double.TryParse(s, NumberStyles.Float, Inv, out value);
        }

        private sealed class LookaheadLineReader : IDisposable
        {
            private readonly StreamReader _sr;
            private readonly List<string> _buf = new List<string>(8);
            private bool _eof;

            public LookaheadLineReader(string filepath, Encoding encoding)
            {
                FileStream fs = new FileStream(filepath, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete);
                _sr = new StreamReader(fs, encoding, false);
            }

            public string Peek(int offset)
            {
                while (_buf.Count <= offset && !_eof)
                {
                    string ln = _sr.ReadLine();
                    if (ln == null) _eof = true;
                    else _buf.Add(ln);
                }
                return offset < _buf.Count ? _buf[offset] : null;
            }

            public string ReadLine()
            {
                if (_buf.Count > 0)
                {
                    string first = _buf[0];
                    _buf.RemoveAt(0);
                    return first;
                }
                if (_eof) return null;
                string ln = _sr.ReadLine();
                if (ln == null) _eof = true;
                return ln;
            }

            public void Dispose()
            {
                _sr.Dispose();
            }
        }

        private struct ParsedMatchEntry
        {
            public MatchRecord Record;
            public bool HasTs;
            public int Month;
            public int Day;
            public int Hour;
            public int Minute;
            public int Second;
        }

        private static NetInfo ParseNetworkingBlock(LookaheadLineReader reader, string firstLine)
        {
            NetInfo net = new NetInfo();
            string firstBody = StripPrefix(firstLine);
            Match mIp = NetSummaryRe.Match(firstBody);
            if (mIp.Success) net.server_ip = mIp.Groups[1].Value;
            if (firstBody.IndexOf("SDR", StringComparison.Ordinal) >= 0) net.is_sdr = true;

            string section = null;
            bool inRouterSection = false;
            string sdrDataCenter = null;
            const string prefix = "[Networking]";

            while (true)
            {
                string nextLine = reader.Peek(0);
                if (nextLine == null) break;
                string body = StripPrefix(nextLine);
                if (!body.StartsWith(prefix, StringComparison.Ordinal)) break;
                reader.ReadLine();

                string payload = body.Substring(prefix.Length).Trim();
                if (payload.Length == 0) continue;

                if (payload.StartsWith("End-to-end connection:", StringComparison.Ordinal))
                {
                    inRouterSection = false;
                    section = null;
                    continue;
                }
                if (payload.StartsWith("Remote host is in data center", StringComparison.Ordinal))
                {
                    Match mDc = Regex.Match(payload, @"'([^']+)'");
                    if (mDc.Success)
                    {
                        sdrDataCenter = mDc.Groups[1].Value.Trim().ToLowerInvariant();
                        net.sdr_dc = sdrDataCenter;
                        net.is_sdr = true;
                    }
                    continue;
                }
                if (payload.StartsWith("Primary router:", StringComparison.Ordinal)
                    || payload.StartsWith("Backup router:", StringComparison.Ordinal))
                {
                    if (payload.StartsWith("Primary router:", StringComparison.Ordinal) && string.IsNullOrEmpty(net.server_ip))
                    {
                        Match mRouterIp = Regex.Match(payload, @"\((\d+\.\d+\.\d+\.\d+:\d+)\)");
                        if (mRouterIp.Success) net.server_ip = mRouterIp.Groups[1].Value;
                    }
                    inRouterSection = true;
                    section = null;
                    continue;
                }
                if (inRouterSection) continue;

                if (payload.StartsWith("Lifetime stats received from remote host", StringComparison.Ordinal))
                {
                    section = "ul";
                    continue;
                }
                if (payload.StartsWith("No lifetime stats received from remote host", StringComparison.Ordinal))
                {
                    section = null;
                    continue;
                }
                if (payload.StartsWith("Rate stats received from remote host", StringComparison.Ordinal))
                {
                    section = null;
                    continue;
                }
                if (payload.StartsWith("Lifetime stats:", StringComparison.Ordinal))
                {
                    section = "dl";
                    continue;
                }

                if (section == "dl" || section == "ul")
                {
                    if (payload.StartsWith("Recv", StringComparison.Ordinal))
                    {
                        Match m = NetRecvRe.Match(payload);
                        int pkts;
                        if (m.Success && TryParseInt(m.Groups[1].Value.Replace(",", ""), out pkts))
                        {
                            if (section == "dl") net.dl_pkts_recv = pkts;
                            else net.ul_pkts_recv = pkts;
                        }
                    }
                    else if (payload.StartsWith("Dropped", StringComparison.Ordinal))
                    {
                        Match m = NetDroppedRe.Match(payload);
                        double val;
                        if (m.Success && TryParseDouble(m.Groups[1].Value, out val))
                        {
                            if (section == "dl") net.dl_drop_pct = val;
                            else net.ul_drop_pct = val;
                        }
                    }
                    else if (payload.StartsWith("OutOfOrder", StringComparison.Ordinal))
                    {
                        Match m = NetOooRe.Match(payload);
                        double val;
                        if (m.Success && TryParseDouble(m.Groups[1].Value, out val))
                        {
                            if (section == "dl") net.dl_ooo_pct = val;
                            else net.ul_ooo_pct = val;
                        }
                    }
                    else if (payload.StartsWith("Duplicate", StringComparison.Ordinal) && section == "dl")
                    {
                        Match m = NetDupRe.Match(payload);
                        double val;
                        if (m.Success && TryParseDouble(m.Groups[1].Value, out val))
                        {
                            net.dl_dup_pct = val;
                        }
                    }
                    else if (payload.StartsWith("Ping histogram:", StringComparison.Ordinal) && section == "dl")
                    {
                        string hLine = reader.Peek(0);
                        string pLine = reader.Peek(2);
                        if (hLine != null && pLine != null)
                        {
                            net.ping_hist = ParseHistogramPcts(hLine, pLine);
                            reader.ReadLine();
                            reader.ReadLine();
                            reader.ReadLine();
                        }
                    }
                    else if (payload.StartsWith("Ping distribution:", StringComparison.Ordinal) && section == "dl")
                    {
                        string hLine = reader.Peek(0);
                        string vLine = reader.Peek(1);
                        if (hLine != null && vLine != null)
                        {
                            Dictionary<string, int> dist = ParseKvDistribution(hLine, vLine, "ms");
                            net.ping_p5 = TryGetInt(dist, "5th");
                            net.ping_p50 = TryGetInt(dist, "50th");
                            net.ping_p75 = TryGetInt(dist, "75th");
                            net.ping_p95 = TryGetInt(dist, "95th");
                            net.ping_p98 = TryGetInt(dist, "98th");
                            reader.ReadLine();
                            reader.ReadLine();
                        }
                    }
                    else if (payload.StartsWith("Connection quality distribution:", StringComparison.Ordinal) && section == "dl")
                    {
                        string hLine = reader.Peek(0);
                        string vLine = reader.Peek(1);
                        if (hLine != null && vLine != null)
                        {
                            Dictionary<string, int> dist = ParseKvDistribution(hLine, vLine, "%");
                            net.quality_p50 = TryGetInt(dist, "50th");
                            net.quality_p25 = TryGetInt(dist, "25th");
                            net.quality_p5 = TryGetInt(dist, "5th");
                            reader.ReadLine();
                            reader.ReadLine();
                        }
                    }
                    else if (payload.StartsWith("Latency variance histogram:", StringComparison.Ordinal))
                    {
                        string hLine = reader.Peek(0);
                        string pLine = reader.Peek(2);
                        if (hLine != null && pLine != null)
                        {
                            Dictionary<string, double> hist = ParseHistogramPcts(hLine, pLine);
                            if (section == "dl")
                            {
                                net.dl_jitter_hist = hist;
                                net.dl_jitter_lt1_pct = TryGetDouble(hist, "<1");
                            }
                            else
                            {
                                net.ul_jitter_hist = hist;
                                net.ul_jitter_lt1_pct = TryGetDouble(hist, "<1");
                            }
                            reader.ReadLine();
                            reader.ReadLine();
                            reader.ReadLine();
                        }
                    }
                }
            }

            if (string.IsNullOrEmpty(net.server_ip) && !string.IsNullOrEmpty(sdrDataCenter))
            {
                net.server_ip = "SDR:" + sdrDataCenter;
            }
            return net;
        }

        private static VProfInfo ParseVProfBlock(LookaheadLineReader reader, string firstLine, DateTime baseDate, bool preferPast)
        {
            string rawFirst = firstLine.TrimStart('\uFEFF').TrimEnd('\r', '\n');
            Match mTs = TsRe.Match(rawFirst);
            string endedAt = baseDate.ToString("yyyy-MM-dd", Inv) + " 00:00:00";
            string body = rawFirst;
            bool hasTs = false;
            int mm = 0, dd = 0, hh = 0, mi = 0, ss = 0;

            if (mTs.Success)
            {
                body = mTs.Groups[6].Value;
                if (TryParseInt(mTs.Groups[1].Value, out mm) &&
                    TryParseInt(mTs.Groups[2].Value, out dd) &&
                    TryParseInt(mTs.Groups[3].Value, out hh) &&
                    TryParseInt(mTs.Groups[4].Value, out mi) &&
                    TryParseInt(mTs.Groups[5].Value, out ss))
                {
                    hasTs = true;
                    endedAt = ResolveTimestamp(mm, dd, hh, mi, ss, baseDate, preferPast);
                }
            }

            Match mSum = VProfSummaryRe.Match(body);
            if (!mSum.Success) return null;

            int totalFrames, validSec, excludedFrames;
            if (!TryParseInt(mSum.Groups[1].Value, out totalFrames) ||
                !TryParseInt(mSum.Groups[2].Value, out validSec) ||
                !TryParseInt(mSum.Groups[3].Value, out excludedFrames))
            {
                return null;
            }

            double? avgFps = null;
            double? p1Fps = null;
            List<VProfDetail> details = new List<VProfDetail>();
            const string prefix = "[VProf]";

            while (true)
            {
                string nextLine = reader.Peek(0);
                if (nextLine == null) break;
                string lineBody = StripPrefix(nextLine);
                if (!lineBody.StartsWith(prefix, StringComparison.Ordinal)) break;
                reader.ReadLine();

                if (!avgFps.HasValue)
                {
                    Match mFps = VProfFpsRe.Match(lineBody);
                    if (mFps.Success)
                    {
                        double af, pf;
                        if (TryParseDouble(mFps.Groups[1].Value, out af) &&
                            TryParseDouble(mFps.Groups[2].Value, out pf))
                        {
                            avgFps = af;
                            p1Fps = pf;
                        }
                        continue;
                    }
                }

                Match mRow = VProfRowRe.Match(lineBody);
                if (mRow.Success)
                {
                    double avgMs, p99Ms, max1s50, max1s95;
                    int activeN;
                    if (TryParseDouble(mRow.Groups[2].Value, out avgMs) &&
                        TryParseDouble(mRow.Groups[3].Value, out p99Ms) &&
                        TryParseInt(mRow.Groups[4].Value, out activeN) &&
                        TryParseDouble(mRow.Groups[7].Value, out max1s50) &&
                        TryParseDouble(mRow.Groups[8].Value, out max1s95))
                    {
                        VProfDetail d = new VProfDetail();
                        d.metric_name = mRow.Groups[1].Value.Trim();
                        d.avg_ms = avgMs;
                        d.p99_ms = p99Ms;
                        d.active_n = activeN;
                        d.max1s_p50_ms = max1s50;
                        d.max1s_p95_ms = max1s95;
                        details.Add(d);
                    }
                    continue;
                }

                string payload = lineBody.Substring(prefix.Length).Trim();
                if (payload.Length == 0 && details.Count > 0)
                {
                    break;
                }
            }

            if (!avgFps.HasValue || !p1Fps.HasValue) return null;

            VProfInfo info = new VProfInfo();
            info.ended_at = endedAt;
            info.has_ts = hasTs;
            info.ts_mm = mm;
            info.ts_dd = dd;
            info.ts_hh = hh;
            info.ts_mi = mi;
            info.ts_ss = ss;
            info.total_frames = totalFrames;
            info.valid_sec = validSec;
            info.excluded_frames = excludedFrames;
            info.avg_fps = avgFps.Value;
            info.p1_fps = p1Fps.Value;
            info.vprof_details = details;
            return info;
        }

        public static string ComputeMatchUid(string endedAt, int totalFrames, double avgFps)
        {
            string uidRaw = string.Format(Inv, "{0}|{1}|{2:F2}", endedAt ?? "", totalFrames, avgFps);
            return ComputeSha1Hex(uidRaw);
        }

        private static string ComputeSha1Hex(string raw)
        {
            using (SHA1 sha1 = SHA1.Create())
            {
                byte[] hash = sha1.ComputeHash(Encoding.UTF8.GetBytes(raw));
                StringBuilder sb = new StringBuilder(hash.Length * 2);
                for (int i = 0; i < hash.Length; i++)
                {
                    sb.Append(hash[i].ToString("x2", Inv));
                }
                return sb.ToString();
            }
        }

        private static MatchRecord FinalizeMatch(
            string filename,
            string steamId,
            LaunchInfo launch,
            string mapName,
            string serverIp,
            VProfInfo vprof,
            NetInfo net)
        {
            NetInfo netData = net ?? new NetInfo();
            string resolvedIp = !string.IsNullOrEmpty(serverIp) ? serverIp : netData.server_ip;

            VProfDetail frameRow = null;
            VProfDetail presentRow = null;
            for (int i = 0; i < vprof.vprof_details.Count; i++)
            {
                VProfDetail r = vprof.vprof_details[i];
                if (r.metric_name == "FrameTotal") frameRow = r;
                else if (r.metric_name == "Present_RenderDevice") presentRow = r;
            }

            double? frameAvgMs = frameRow != null ? (double?)frameRow.avg_ms : null;
            double? frameP99Ms = frameRow != null ? (double?)frameRow.p99_ms : null;
            double? frame1s50Ms = frameRow != null ? (double?)frameRow.max1s_p50_ms : null;
            double? frame1s95Ms = frameRow != null ? (double?)frameRow.max1s_p95_ms : null;

            double? presentAvgMs = presentRow != null ? (double?)presentRow.avg_ms : null;
            double? present1s50Ms = presentRow != null ? (double?)presentRow.max1s_p50_ms : null;
            double? present1s95Ms = presentRow != null ? (double?)presentRow.max1s_p95_ms : null;

            double? p01FpsEst = (frame1s50Ms.HasValue && frame1s50Ms.Value > 0)
                ? (double?)Math.Round(1000.0 / frame1s50Ms.Value, 1, MidpointRounding.ToEven)
                : null;
            double? spikeP95Fps = (frame1s95Ms.HasValue && frame1s95Ms.Value > 0)
                ? (double?)Math.Round(1000.0 / frame1s95Ms.Value, 1, MidpointRounding.ToEven)
                : null;

            int validSec = vprof.valid_sec;
            int totalFrames = vprof.total_frames;
            double avgFps = vprof.avg_fps;
            double p1Fps = vprof.p1_fps;

            int isNoise = (validSec < 60 || totalFrames < 5000) ? 1 : 0;
            bool isOnline = !string.IsNullOrEmpty(resolvedIp) || netData.ping_p50.HasValue;
            string modeTag;
            if (!isOnline) modeTag = "offline";
            else if (validSec >= 600) modeTag = "match_online";
            else modeTag = "short_online";

            double? dlDrop = netData.dl_drop_pct;
            double? ulDrop = netData.ul_drop_pct;
            double? dlOoo = netData.dl_ooo_pct;
            double? dlJitterLt1 = netData.dl_jitter_lt1_pct;

            List<string> anomalies = new List<string>();
            if (present1s50Ms.HasValue && present1s50Ms.Value >= 1.2)
            {
                anomalies.Add(string.Format(Inv, "显卡提交偏高 ({0:F2} ms)", present1s50Ms.Value));
            }
            if (p01FpsEst.HasValue && (p1Fps - p01FpsEst.Value) >= 80.0)
            {
                int roundedGap = (int)Math.Round(p1Fps - p01FpsEst.Value, 0, MidpointRounding.ToEven);
                anomalies.Add(string.Format(Inv, "0.1% Low 落差大 (-{0})", roundedGap));
            }
            if (dlDrop.HasValue && dlDrop.Value >= 0.5)
            {
                anomalies.Add(string.Format(Inv, "下行丢包 {0:F2}%", dlDrop.Value));
            }
            if (ulDrop.HasValue && ulDrop.Value >= 0.5)
            {
                anomalies.Add(string.Format(Inv, "上行丢包 {0:F2}%", ulDrop.Value));
            }
            if (dlOoo.HasValue && dlOoo.Value >= 2.0)
            {
                anomalies.Add(string.Format(Inv, "下行乱序 {0:F2}%", dlOoo.Value));
            }
            if (dlJitterLt1.HasValue && dlJitterLt1.Value < 95.0)
            {
                anomalies.Add(string.Format(Inv, "网络抖动偏大 (<1ms 仅 {0:F1}%)", dlJitterLt1.Value));
            }

            string healthStatus;
            if ((present1s50Ms ?? 0.0) >= 1.5
                || (p01FpsEst.HasValue && (p1Fps - p01FpsEst.Value) >= 100.0)
                || (dlDrop ?? 0.0) >= 1.0
                || (ulDrop ?? 0.0) >= 1.0)
            {
                healthStatus = "bad";
            }
            else if (anomalies.Count > 0)
            {
                healthStatus = "warn";
            }
            else
            {
                healthStatus = "ok";
            }

            string matchUid = ComputeMatchUid(vprof.ended_at, totalFrames, avgFps);

            Dictionary<string, Dictionary<string, double>> netHist = new Dictionary<string, Dictionary<string, double>>();
            if (netData.dl_jitter_hist != null) netHist["dl_jitter"] = netData.dl_jitter_hist;
            if (netData.ul_jitter_hist != null) netHist["ul_jitter"] = netData.ul_jitter_hist;
            if (netData.ping_hist != null) netHist["ping"] = netData.ping_hist;

            string sdrDc = !string.IsNullOrEmpty(netData.sdr_dc) ? netData.sdr_dc.Trim().ToLowerInvariant() : null;
            if (string.IsNullOrEmpty(sdrDc) && !string.IsNullOrEmpty(resolvedIp) && resolvedIp.StartsWith("SDR:", StringComparison.OrdinalIgnoreCase))
            {
                sdrDc = resolvedIp.Substring(4).Trim().ToLowerInvariant();
            }
            string sourceTag;
            if (netData.is_sdr || !string.IsNullOrEmpty(sdrDc) || (!string.IsNullOrEmpty(resolvedIp) && resolvedIp.StartsWith("SDR:", StringComparison.OrdinalIgnoreCase)))
            {
                sourceTag = "sdr";
            }
            else if (LogDiscover.IsPwaLogFile(filename))
            {
                sourceTag = "pwa";
            }
            else
            {
                sourceTag = "console";
            }

            MatchRecord m = new MatchRecord();
            m.match_uid = matchUid;
            m.filename = filename;
            m.steam_id = steamId;
            m.ended_at = vprof.ended_at;
            m.map_name = mapName;
            m.server_ip = resolvedIp;
            m.mode_tag = modeTag;
            m.source_tag = sourceTag;
            m.sdr_dc = sdrDc;
            m.total_frames = totalFrames;
            m.valid_sec = validSec;
            m.excluded_frames = vprof.excluded_frames;
            m.avg_fps = avgFps;
            m.p1_fps = p1Fps;
            m.p01_fps_est = p01FpsEst;
            m.spike_p95_fps = spikeP95Fps;
            m.frame_avg_ms = frameAvgMs;
            m.frame_p99_ms = frameP99Ms;
            m.frame_1s50_ms = frame1s50Ms;
            m.frame_1s95_ms = frame1s95Ms;
            m.present_avg_ms = presentAvgMs;
            m.present_1s50_ms = present1s50Ms;
            m.present_1s95_ms = present1s95Ms;
            m.dl_drop_pct = dlDrop;
            m.dl_ooo_pct = dlOoo;
            m.dl_dup_pct = netData.dl_dup_pct;
            m.dl_pkts_recv = netData.dl_pkts_recv;
            m.ul_drop_pct = ulDrop;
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
            m.dl_jitter_lt1_pct = dlJitterLt1;
            m.ul_jitter_lt1_pct = netData.ul_jitter_lt1_pct;
            m.is_noise = isNoise;
            m.health_status = healthStatus;
            m.anomalies = anomalies;
            m.net_hist = netHist;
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

        private static void AddParsedEntry(List<ParsedMatchEntry> entries, MatchRecord rec, VProfInfo vprof)
        {
            ParsedMatchEntry entry = new ParsedMatchEntry();
            entry.Record = rec;
            if (vprof != null && vprof.has_ts)
            {
                entry.HasTs = true;
                entry.Month = vprof.ts_mm;
                entry.Day = vprof.ts_dd;
                entry.Hour = vprof.ts_hh;
                entry.Minute = vprof.ts_mi;
                entry.Second = vprof.ts_ss;
            }
            entries.Add(entry);
        }

        private static void FlushPending(ref PendingMatch pending, string filename, string fallbackSteamId, List<ParsedMatchEntry> entries)
        {
            if (pending != null)
            {
                string sid = !string.IsNullOrEmpty(pending.steam_id) ? pending.steam_id : fallbackSteamId;
                MatchRecord rec = FinalizeMatch(filename, sid, pending.launch, pending.map_name, pending.server_ip, pending.vprof, null);
                AddParsedEntry(entries, rec, pending.vprof);
                pending = null;
            }
        }

        private static void ResolveMonotonicYears(List<ParsedMatchEntry> entries, DateTime lastWriteDate)
        {
            if (entries == null || entries.Count == 0) return;
            DateTime anchor = lastWriteDate.Date;
            for (int i = entries.Count - 1; i >= 0; i--)
            {
                ParsedMatchEntry e = entries[i];
                if (!e.HasTs) continue;

                int year = anchor.Year;
                DateTime resolved = anchor;
                bool ok = false;
                for (int back = 0; back < 8; back++)
                {
                    int candYear = year - back;
                    if (candYear < 1) break;
                    DateTime cand;
                    try
                    {
                        cand = new DateTime(candYear, e.Month, e.Day);
                    }
                    catch
                    {
                        continue;
                    }
                    if ((cand - anchor).Days > 2)
                    {
                        continue;
                    }
                    resolved = cand;
                    ok = true;
                    break;
                }

                if (ok)
                {
                    anchor = resolved;
                    string newEndedAt = string.Format(Inv, "{0:yyyy-MM-dd} {1:D2}:{2:D2}:{3:D2}", resolved, e.Hour, e.Minute, e.Second);
                    e.Record.ended_at = newEndedAt;
                    e.Record.match_uid = ComputeMatchUid(newEndedAt, e.Record.total_frames, e.Record.avg_fps);
                }
            }
        }

        public static List<MatchRecord> ParseLogFile(string filepath)
        {
            string filename = Path.GetFileName(filepath);
            bool isPwaLog = false;
            string fileSteamId = "";
            DateTime baseDate = DateTime.Today;
            Match mFile = FilenameRe.Match(filename);
            if (mFile.Success)
            {
                int fy, fm, fd;
                if (TryParseInt(mFile.Groups[2].Value, out fy) &&
                    TryParseInt(mFile.Groups[3].Value, out fm) &&
                    TryParseInt(mFile.Groups[4].Value, out fd))
                {
                    try
                    {
                        baseDate = new DateTime(fy, fm, fd);
                        isPwaLog = true;
                        fileSteamId = mFile.Groups[1].Value;
                    }
                    catch
                    {
                        baseDate = DateTime.Today;
                    }
                }
            }
            if (!isPwaLog)
            {
                try
                {
                    baseDate = File.GetLastWriteTime(filepath).Date;
                }
                catch
                {
                    baseDate = DateTime.Today;
                }
            }

            LaunchInfo launch = new LaunchInfo();
            string currentSteamId = isPwaLog ? fileSteamId : "";
            string currentMap = null;
            string currentServerIp = null;
            string pendingRemoteIp = null;
            bool expectCmdline = false;

            NetInfo pendingNet = null;
            PendingMatch pendingMatch = null;
            List<ParsedMatchEntry> entries = new List<ParsedMatchEntry>();

            const string cmdPrefix = "[CommandLine]";

            using (LookaheadLineReader reader = new LookaheadLineReader(filepath, Utf8Safe))
            {
                string rawLine;
                while ((rawLine = reader.ReadLine()) != null)
                {
                    string body = StripPrefix(rawLine);

                    if (expectCmdline)
                    {
                        expectCmdline = false;
                        if (body.StartsWith(cmdPrefix, StringComparison.Ordinal))
                        {
                            launch.cmdline = body.Substring(cmdPrefix.Length).Trim();
                            continue;
                        }
                    }

                    if (!isPwaLog && body.IndexOf("AuthStatus (steamid:", StringComparison.Ordinal) >= 0)
                    {
                        Match mAuth = SteamAuthRe.Match(body);
                        if (mAuth.Success && IsIndividualSteamId(mAuth.Groups[1].Value))
                        {
                            currentSteamId = mAuth.Groups[1].Value;
                            if (pendingMatch != null && string.IsNullOrEmpty(pendingMatch.steam_id))
                            {
                                pendingMatch.steam_id = currentSteamId;
                            }
                        }
                    }

                    if (body.IndexOf("ShutdownSource2Logging", StringComparison.Ordinal) >= 0)
                    {
                        FlushPending(ref pendingMatch, filename, currentSteamId, entries);
                        launch = new LaunchInfo();
                        if (!isPwaLog) currentSteamId = "";
                        currentMap = null;
                        currentServerIp = null;
                        pendingRemoteIp = null;
                        pendingNet = null;
                        continue;
                    }

                    if (body.IndexOf("[RenderSystem] Creating ", StringComparison.Ordinal) >= 0 &&
                        body.IndexOf("graphics adapter", StringComparison.Ordinal) >= 0)
                    {
                        Match mDev = RenderDevRe.Match(body);
                        if (mDev.Success)
                        {
                            FlushPending(ref pendingMatch, filename, currentSteamId, entries);
                            launch = new LaunchInfo();
                            launch.gpu_name = mDev.Groups[1].Value.Trim();
                            launch.driver_ver = mDev.Groups[2].Value.Trim();
                            if (!isPwaLog) currentSteamId = "";
                            currentMap = null;
                            currentServerIp = null;
                            pendingRemoteIp = null;
                            pendingNet = null;
                            continue;
                        }
                    }

                    if (body.IndexOf("Successfully created dx11 swap chain", StringComparison.Ordinal) >= 0)
                    {
                        Match mSc = SwapchainRe.Match(body);
                        if (mSc.Success)
                        {
                            launch.swapchain_mode = MultiSpaceRe.Replace(mSc.Groups[1].Value, " ").Trim();
                            continue;
                        }
                    }

                    if (body.IndexOf("pagefile free", StringComparison.OrdinalIgnoreCase) >= 0)
                    {
                        Match mPf = PagefileRe.Match(body);
                        int pfMb;
                        if (mPf.Success && TryParseInt(mPf.Groups[1].Value, out pfMb))
                        {
                            launch.pagefile_free_mb = pfMb;
                            continue;
                        }
                    }

                    if (body.IndexOf("[CommandLine] command line arguments:", StringComparison.Ordinal) >= 0)
                    {
                        expectCmdline = true;
                        continue;
                    }

                    if (!launch.res_w.HasValue &&
                        body.IndexOf("[RenderPipelineCsgo] RT ", StringComparison.Ordinal) >= 0 &&
                        body.IndexOf("MSAA", StringComparison.Ordinal) >= 0)
                    {
                        Match mRt = RtRe.Match(body);
                        int rw, rh;
                        if (mRt.Success && TryParseInt(mRt.Groups[1].Value, out rw) && TryParseInt(mRt.Groups[2].Value, out rh))
                        {
                            launch.res_w = rw;
                            launch.res_h = rh;
                            launch.msaa = mRt.Groups[3].Value;
                            continue;
                        }
                    }

                    if (body.IndexOf("Remote Connect (", StringComparison.Ordinal) >= 0)
                    {
                        Match mRc = RemoteConnectRe.Match(body);
                        if (mRc.Success)
                        {
                            FlushPending(ref pendingMatch, filename, currentSteamId, entries);
                            pendingRemoteIp = mRc.Groups[1].Value;
                            currentServerIp = mRc.Groups[1].Value;
                            pendingNet = null;
                            continue;
                        }
                    }

                    if (body.IndexOf("[Client] Map: \"", StringComparison.Ordinal) >= 0)
                    {
                        Match mMap = MapRe.Match(body);
                        if (mMap.Success)
                        {
                            string mapVal = mMap.Groups[1].Value.Trim();
                            if (mapVal.Length > 0 && mapVal != "<empty>")
                            {
                                FlushPending(ref pendingMatch, filename, currentSteamId, entries);
                                currentMap = mapVal;
                                if (pendingRemoteIp != null)
                                {
                                    currentServerIp = pendingRemoteIp;
                                    pendingRemoteIp = null;
                                }
                                else
                                {
                                    currentServerIp = null;
                                }
                                pendingNet = null;
                            }
                            else if (mapVal == "<empty>")
                            {
                                FlushPending(ref pendingMatch, filename, currentSteamId, entries);
                                currentMap = null;
                                currentServerIp = null;
                                pendingNet = null;
                            }
                            continue;
                        }
                    }

                    if (body.IndexOf("[Networking] Summary of connection", StringComparison.Ordinal) >= 0)
                    {
                        NetInfo netData = ParseNetworkingBlock(reader, rawLine);
                        if (pendingMatch != null)
                        {
                            string sid = !string.IsNullOrEmpty(pendingMatch.steam_id) ? pendingMatch.steam_id : currentSteamId;
                            MatchRecord rec = FinalizeMatch(filename, sid, pendingMatch.launch, pendingMatch.map_name, pendingMatch.server_ip, pendingMatch.vprof, netData);
                            AddParsedEntry(entries, rec, pendingMatch.vprof);
                            pendingMatch = null;
                            pendingNet = null;
                            currentServerIp = null;
                        }
                        else
                        {
                            pendingNet = netData;
                        }
                        continue;
                    }

                    if (body.IndexOf("[VProf] Summary of ", StringComparison.Ordinal) >= 0)
                    {
                        VProfInfo vprof = ParseVProfBlock(reader, rawLine, baseDate, !isPwaLog);
                        if (vprof != null)
                        {
                            FlushPending(ref pendingMatch, filename, currentSteamId, entries);
                            LaunchInfo snap = launch.Clone();
                            if (pendingNet != null)
                            {
                                MatchRecord rec = FinalizeMatch(filename, currentSteamId, snap, currentMap, currentServerIp, vprof, pendingNet);
                                AddParsedEntry(entries, rec, vprof);
                                pendingNet = null;
                                currentServerIp = null;
                            }
                            else
                            {
                                pendingMatch = new PendingMatch
                                {
                                    steam_id = currentSteamId,
                                    launch = snap,
                                    map_name = currentMap,
                                    server_ip = currentServerIp,
                                    vprof = vprof
                                };
                            }
                        }
                        continue;
                    }
                }
            }

            FlushPending(ref pendingMatch, filename, currentSteamId, entries);

            if (!isPwaLog)
            {
                ResolveMonotonicYears(entries, baseDate);
            }

            List<MatchRecord> matches = new List<MatchRecord>(entries.Count);
            for (int i = 0; i < entries.Count; i++)
            {
                matches.Add(entries[i].Record);
            }
            return matches;
        }
    }

    public class StatsStore
    {
        private static readonly CultureInfo Inv = CultureInfo.InvariantCulture;
        private readonly string _statePath;
        private readonly string _settingsPath;
        private readonly object _lock = new object();
        private PersistedState _state;
        private Dictionary<string, string> _settings = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        private bool _migratedOnLoad = false;
        private bool _stateReadLocked = false;
        private readonly Dictionary<string, MatchRecord> _matchesByUid = new Dictionary<string, MatchRecord>(StringComparer.Ordinal);
        private readonly Dictionary<int, MatchRecord> _matchesById = new Dictionary<int, MatchRecord>();

        public string LastSaveError { get; private set; }
        public string SettingsPath { get { return _settingsPath; } }

        public StatsStore(string statePath)
        {
            _statePath = statePath;
            string dir = Path.GetDirectoryName(statePath);
            _settingsPath = string.IsNullOrEmpty(dir) ? "settings.json" : Path.Combine(dir, "settings.json");
            Load();
        }

        private static JavaScriptSerializer CreateSerializer()
        {
            JavaScriptSerializer ser = new JavaScriptSerializer();
            ser.MaxJsonLength = int.MaxValue;
            ser.RecursionLimit = 100;
            return ser;
        }

        public static bool AtomicWriteUtf8(string targetPath, string content, out string error)
        {
            error = null;
            string tmpPath = targetPath + "." + Process.GetCurrentProcess().Id.ToString(Inv) + "." + Guid.NewGuid().ToString("N") + ".tmp";
            try
            {
                string dir = Path.GetDirectoryName(targetPath);
                if (!string.IsNullOrEmpty(dir) && !Directory.Exists(dir)) Directory.CreateDirectory(dir);

                byte[] bytes = new UTF8Encoding(false).GetBytes(content ?? "");
                using (FileStream fs = new FileStream(tmpPath, FileMode.Create, FileAccess.Write, FileShare.None, 8192, FileOptions.WriteThrough))
                {
                    fs.Write(bytes, 0, bytes.Length);
                    fs.Flush(true);
                }

                if (File.Exists(targetPath))
                {
                    string bakPath = targetPath + ".bak";
                    try
                    {
                        File.Replace(tmpPath, targetPath, bakPath, true);
                    }
                    catch (Exception replaceEx)
                    {
                        if (replaceEx is IOException || replaceEx is PlatformNotSupportedException || replaceEx is UnauthorizedAccessException)
                        {
                            try
                            {
                                System.Threading.Thread.Sleep(50);
                                File.Replace(tmpPath, targetPath, bakPath, true);
                            }
                            catch
                            {
                                try
                                {
                                    File.Copy(targetPath, bakPath, true);
                                }
                                catch
                                {
                                }
                                File.Copy(tmpPath, targetPath, true);
                                File.Delete(tmpPath);
                            }
                        }
                        else
                        {
                            throw;
                        }
                    }
                }
                else
                {
                    File.Move(tmpPath, targetPath);
                }
                return true;
            }
            catch (Exception ex)
            {
                error = ex.Message;
                try
                {
                    if (File.Exists(tmpPath)) File.Delete(tmpPath);
                }
                catch
                {
                }
                return false;
            }
        }

        private static T TryDeserializeFile<T>(string path, out bool isIoLock) where T : class
        {
            isIoLock = false;
            string json;
            try
            {
                json = File.ReadAllText(path, Encoding.UTF8);
            }
            catch (IOException)
            {
                isIoLock = true;
                return null;
            }
            catch (UnauthorizedAccessException)
            {
                isIoLock = true;
                return null;
            }
            return CreateSerializer().Deserialize<T>(json);
        }

        private static void QuarantineCorruptFile(string path)
        {
            try
            {
                string stamp = DateTime.Now.ToString("yyyyMMddHHmmss", Inv);
                string corruptPath = path + ".corrupt." + stamp;
                if (File.Exists(corruptPath))
                {
                    corruptPath = path + ".corrupt." + stamp + "." + Guid.NewGuid().ToString("N").Substring(0, 6);
                }
                File.Move(path, corruptPath);
            }
            catch
            {
                try
                {
                    string stamp = DateTime.Now.ToString("yyyyMMddHHmmss", Inv);
                    File.Copy(path, path + ".corrupt." + stamp, true);
                }
                catch
                {
                }
            }
        }

        private void LoadSettingsLocked()
        {
            _settings = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
            if (!File.Exists(_settingsPath)) return;

            bool isIoLock;
            try
            {
                Dictionary<string, string> loaded = TryDeserializeFile<Dictionary<string, string>>(_settingsPath, out isIoLock);
                if (isIoLock) return;
                if (loaded != null)
                {
                    _settings = new Dictionary<string, string>(loaded, StringComparer.OrdinalIgnoreCase);
                    return;
                }
            }
            catch
            {
                QuarantineCorruptFile(_settingsPath);
            }

            string bakPath = _settingsPath + ".bak";
            if (File.Exists(bakPath))
            {
                try
                {
                    Dictionary<string, string> bakLoaded = TryDeserializeFile<Dictionary<string, string>>(bakPath, out isIoLock);
                    if (!isIoLock && bakLoaded != null)
                    {
                        _settings = new Dictionary<string, string>(bakLoaded, StringComparer.OrdinalIgnoreCase);
                    }
                }
                catch
                {
                }
            }
        }

        private void NormalizeLoadedState()
        {
            if (_state == null) _state = new PersistedState();
            if (_state.settings == null) _state.settings = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
            else _state.settings = new Dictionary<string, string>(_state.settings, StringComparer.OrdinalIgnoreCase);
            if (_state.milestones == null) _state.milestones = new List<Milestone>();
            if (_state.files == null) _state.files = new Dictionary<string, CachedLogFile>(StringComparer.OrdinalIgnoreCase);
            else _state.files = new Dictionary<string, CachedLogFile>(_state.files, StringComparer.OrdinalIgnoreCase);
            if (_state.next_milestone_id <= 0) _state.next_milestone_id = 1;
            if (_state.next_match_id <= 0) _state.next_match_id = 1;
        }

        private void Load()
        {
            lock (_lock)
            {
                _state = new PersistedState();
                _stateReadLocked = false;
                LoadSettingsLocked();

                if (File.Exists(_statePath))
                {
                    bool isIoLock = false;
                    bool loadedOk = false;
                    try
                    {
                        PersistedState loaded = TryDeserializeFile<PersistedState>(_statePath, out isIoLock);
                        if (isIoLock)
                        {
                            _stateReadLocked = true;
                            LastSaveError = "state.json 读取时被占用";
                        }
                        else if (loaded != null)
                        {
                            _state = loaded;
                            loadedOk = true;
                        }
                        else
                        {
                            QuarantineCorruptFile(_statePath);
                        }
                    }
                    catch
                    {
                        QuarantineCorruptFile(_statePath);
                    }

                    if (!loadedOk && !isIoLock)
                    {
                        string bakPath = _statePath + ".bak";
                        if (File.Exists(bakPath))
                        {
                            bool bakLock;
                            try
                            {
                                PersistedState bakLoaded = TryDeserializeFile<PersistedState>(bakPath, out bakLock);
                                if (!bakLock && bakLoaded != null)
                                {
                                    _state = bakLoaded;
                                    loadedOk = true;
                                }
                            }
                            catch
                            {
                            }
                        }
                        if (!loadedOk)
                        {
                            _state = new PersistedState();
                        }
                    }
                }

                NormalizeLoadedState();

                // Auto-migrate legacy settings from state.json into lightweight settings.json.
                if (_state.settings.Count > 0)
                {
                    bool migratedAny = false;
                    foreach (KeyValuePair<string, string> kv in _state.settings)
                    {
                        if (!_settings.ContainsKey(kv.Key))
                        {
                            _settings[kv.Key] = kv.Value;
                            migratedAny = true;
                        }
                    }
                    if (migratedAny)
                    {
                        SaveSettingsLocked();
                    }
                    _state.settings.Clear();
                    _migratedOnLoad = true;
                }

                RebuildIndex();
            }
        }

        private bool SaveSettingsLocked()
        {
            string err;
            string json = CreateSerializer().Serialize(_settings);
            bool ok = AtomicWriteUtf8(_settingsPath, json, out err);
            if (!ok) LastSaveError = err;
            return ok;
        }

        private bool SaveLocked()
        {
            if (_stateReadLocked)
            {
                LastSaveError = "state.json 读取时被占用，已阻止覆盖写入";
                return false;
            }
            string err;
            string json = CreateSerializer().Serialize(_state);
            bool ok = AtomicWriteUtf8(_statePath, json, out err);
            LastSaveError = ok ? null : err;
            return ok;
        }

        private void RebuildIndex()
        {
            _matchesByUid.Clear();
            _matchesById.Clear();

            int maxId = 0;
            // Process pwa_*.log before console.log so filename-derived SteamID wins on duplicates.
            List<CachedLogFile> ordered = _state.files.Values
                .OrderBy(f => LogDiscover.IsPwaLogFile(f.filename ?? "") ? 0 : 1)
                .ThenBy(f => f.filename ?? "", StringComparer.OrdinalIgnoreCase)
                .ToList();

            for (int fi = 0; fi < ordered.Count; fi++)
            {
                CachedLogFile cf = ordered[fi];
                if (cf.matches == null) continue;
                for (int mi = 0; mi < cf.matches.Count; mi++)
                {
                    MatchRecord m = cf.matches[mi];
                    if (m == null) continue;
                    if (!string.IsNullOrEmpty(m.ended_at))
                    {
                        string canonUid = LogParser.ComputeMatchUid(m.ended_at, m.total_frames, m.avg_fps);
                        if (!string.Equals(m.match_uid, canonUid, StringComparison.Ordinal))
                        {
                            m.match_uid = canonUid;
                            _migratedOnLoad = true;
                        }
                    }
                    if (string.IsNullOrEmpty(m.match_uid)) continue;
                    if (m.anomalies == null) m.anomalies = new List<string>();
                    if (m.net_hist == null) m.net_hist = new Dictionary<string, Dictionary<string, double>>();
                    if (m.vprof_details == null) m.vprof_details = new List<VProfDetail>();
                    if (string.IsNullOrEmpty(m.sdr_dc) && !string.IsNullOrEmpty(m.server_ip) && m.server_ip.StartsWith("SDR:", StringComparison.OrdinalIgnoreCase))
                    {
                        m.sdr_dc = m.server_ip.Substring(4).Trim().ToLowerInvariant();
                    }
                    if (string.IsNullOrEmpty(m.source_tag))
                    {
                        if (!string.IsNullOrEmpty(m.server_ip) && m.server_ip.StartsWith("SDR:", StringComparison.OrdinalIgnoreCase))
                        {
                            m.source_tag = "sdr";
                        }
                        else if (!string.IsNullOrEmpty(m.filename) && m.filename.StartsWith("pwa_", StringComparison.OrdinalIgnoreCase))
                        {
                            m.source_tag = "pwa";
                        }
                        else
                        {
                            m.source_tag = "console";
                        }
                    }

                    MatchRecord existing;
                    if (_matchesByUid.TryGetValue(m.match_uid, out existing))
                    {
                        m.id = existing.id;
                        if (m.id > maxId) maxId = m.id;
                        if (string.IsNullOrEmpty(existing.steam_id) && !string.IsNullOrEmpty(m.steam_id))
                        {
                            _matchesByUid[m.match_uid] = m;
                            _matchesById[m.id] = m;
                        }
                    }
                    else
                    {
                        if (m.id <= 0 || _matchesById.ContainsKey(m.id))
                        {
                            m.id = _state.next_match_id++;
                        }
                        if (m.id > maxId) maxId = m.id;
                        _matchesByUid[m.match_uid] = m;
                        _matchesById[m.id] = m;
                    }
                }
            }
            if (_state.next_match_id <= maxId) _state.next_match_id = maxId + 1;

            int maxMsId = 0;
            for (int i = 0; i < _state.milestones.Count; i++)
            {
                if (_state.milestones[i].id > maxMsId) maxMsId = _state.milestones[i].id;
            }
            if (_state.next_milestone_id <= maxMsId) _state.next_milestone_id = maxMsId + 1;
        }

        private static string NowStr()
        {
            return DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss", Inv);
        }

        public string GetSetting(string key, string defaultValue)
        {
            lock (_lock)
            {
                string val;
                return _settings.TryGetValue(key, out val) ? val : defaultValue;
            }
        }

        public void SetSetting(string key, string value)
        {
            lock (_lock)
            {
                _settings[key] = value;
                SaveSettingsLocked();
            }
        }

        public bool TrySetSetting(string key, string value, out string error)
        {
            lock (_lock)
            {
                _settings[key] = value;
                bool ok = SaveSettingsLocked();
                error = ok ? null : LastSaveError;
                return ok;
            }
        }

        public bool UpdateFileStatPreserveMatches(string path)
        {
            if (string.IsNullOrEmpty(path) || !File.Exists(path)) return false;
            lock (_lock)
            {
                try
                {
                    FileInfo fi = new FileInfo(path);
                    CachedLogFile prev;
                    if (_state.files.TryGetValue(path, out prev))
                    {
                        prev.file_size = fi.Length;
                        prev.mtime_utc_ticks = fi.LastWriteTimeUtc.Ticks;
                        prev.parsed_at = NowStr();
                        return SaveLocked();
                    }
                    return true;
                }
                catch (Exception ex)
                {
                    LastSaveError = ex.Message;
                    return false;
                }
            }
        }

        public SyncSummary SyncLogDir(string logDir, bool force)
        {
            Stopwatch sw = Stopwatch.StartNew();
            List<string> paths = LogDiscover.ListSupportedLogs(logDir);
            paths.Sort(delegate(string a, string b)
            {
                int pa = LogDiscover.IsPwaLogFile(a) ? 0 : 1;
                int pb = LogDiscover.IsPwaLogFile(b) ? 0 : 1;
                if (pa != pb) return pa.CompareTo(pb);
                return string.Compare(Path.GetFileName(a), Path.GetFileName(b), StringComparison.OrdinalIgnoreCase);
            });

            int filesTotal = paths.Count;
            int filesParsed = 0;
            int filesFailed = 0;
            int matchesAdded = 0;
            bool changed = _migratedOnLoad;
            _migratedOnLoad = false;

            lock (_lock)
            {
                string nowStr = NowStr();
                HashSet<string> existingUids = new HashSet<string>(_matchesByUid.Keys, StringComparer.Ordinal);

                for (int i = 0; i < paths.Count; i++)
                {
                    string path = paths[i];
                    string name = Path.GetFileName(path);
                    long fsize;
                    long mtimeTicks;
                    try
                    {
                        FileInfo fi = new FileInfo(path);
                        fsize = fi.Length;
                        mtimeTicks = fi.LastWriteTimeUtc.Ticks;
                    }
                    catch
                    {
                        filesFailed++;
                        continue;
                    }

                    CachedLogFile prev;
                    bool hasPrev = _state.files.TryGetValue(path, out prev);
                    if (!force && hasPrev &&
                        prev.file_size == fsize && prev.mtime_utc_ticks == mtimeTicks)
                    {
                        continue;
                    }

                    List<MatchRecord> parsed;
                    try
                    {
                        parsed = LogParser.ParseLogFile(path);
                    }
                    catch
                    {
                        filesFailed++;
                        continue;
                    }

                    filesParsed++;
                    changed = true;

                    // Merge newly parsed matches with previously cached matches for archive preservation.
                    List<MatchRecord> merged = new List<MatchRecord>();
                    Dictionary<string, int> mergedIdx = new Dictionary<string, int>(StringComparer.Ordinal);
                    if (hasPrev && prev.matches != null)
                    {
                        for (int pi = 0; pi < prev.matches.Count; pi++)
                        {
                            MatchRecord pm = prev.matches[pi];
                            if (pm == null || string.IsNullOrEmpty(pm.match_uid)) continue;
                            if (!string.IsNullOrEmpty(pm.steam_id) && !LogParser.IsIndividualSteamId(pm.steam_id))
                            {
                                pm.steam_id = "";
                            }
                            if (!mergedIdx.ContainsKey(pm.match_uid))
                            {
                                mergedIdx[pm.match_uid] = merged.Count;
                                merged.Add(pm);
                            }
                        }
                    }

                    for (int mi = 0; mi < parsed.Count; mi++)
                    {
                        MatchRecord m = parsed[mi];
                        MatchRecord existingGlobal;
                        if (_matchesByUid.TryGetValue(m.match_uid, out existingGlobal))
                        {
                            m.id = existingGlobal.id;
                        }
                        else if (!existingUids.Contains(m.match_uid))
                        {
                            m.id = _state.next_match_id++;
                            matchesAdded++;
                            existingUids.Add(m.match_uid);
                        }

                        int slot;
                        if (mergedIdx.TryGetValue(m.match_uid, out slot))
                        {
                            merged[slot] = m;
                        }
                        else
                        {
                            mergedIdx[m.match_uid] = merged.Count;
                            merged.Add(m);
                        }
                    }

                    _state.files[path] = new CachedLogFile
                    {
                        path = path,
                        filename = name,
                        file_size = fsize,
                        mtime_utc_ticks = mtimeTicks,
                        parsed_at = nowStr,
                        matches = merged
                    };

                    // Keep _matchesByUid current for subsequent files in the same sync pass.
                    for (int mi = 0; mi < merged.Count; mi++)
                    {
                        MatchRecord m = merged[mi];
                        if (!_matchesByUid.ContainsKey(m.match_uid))
                        {
                            _matchesByUid[m.match_uid] = m;
                            _matchesById[m.id] = m;
                        }
                    }
                }

                string prevLogDir;
                if (!_settings.TryGetValue("log_dir", out prevLogDir) ||
                    !string.Equals(prevLogDir, logDir, StringComparison.OrdinalIgnoreCase))
                {
                    _settings["log_dir"] = logDir;
                    SaveSettingsLocked();
                }

                bool saveOk = !_stateReadLocked;
                if (changed)
                {
                    RebuildIndex();
                    saveOk = SaveLocked();
                }

                sw.Stop();
                return new SyncSummary
                {
                    files_total = filesTotal,
                    files_parsed = filesParsed,
                    files_failed = filesFailed,
                    matches_added = matchesAdded,
                    matches_total = _matchesByUid.Count,
                    save_ok = saveOk,
                    elapsed_ms = (int)sw.ElapsedMilliseconds
                };
            }
        }

        public StoreMeta GetMeta()
        {
            lock (_lock)
            {
                HashSet<string> steamIds = new HashSet<string>(StringComparer.Ordinal);
                HashSet<string> maps = new HashSet<string>(StringComparer.Ordinal);
                int total = 0;
                int valid = 0;
                string dateMin = null;
                string dateMax = null;

                foreach (MatchRecord m in _matchesByUid.Values)
                {
                    total++;
                    if (m.is_noise == 0) valid++;
                    if (!string.IsNullOrEmpty(m.steam_id)) steamIds.Add(m.steam_id);
                    if (!string.IsNullOrEmpty(m.map_name)) maps.Add(m.map_name);
                    if (!string.IsNullOrEmpty(m.ended_at))
                    {
                        if (dateMin == null || string.Compare(m.ended_at, dateMin, StringComparison.Ordinal) < 0) dateMin = m.ended_at;
                        if (dateMax == null || string.Compare(m.ended_at, dateMax, StringComparison.Ordinal) > 0) dateMax = m.ended_at;
                    }
                }

                List<string> sIds = steamIds.ToList();
                sIds.Sort(StringComparer.Ordinal);
                List<string> mapList = maps.ToList();
                mapList.Sort(StringComparer.Ordinal);

                string logDir;
                _settings.TryGetValue("log_dir", out logDir);

                return new StoreMeta
                {
                    steam_ids = sIds,
                    maps = mapList,
                    total_matches = total,
                    valid_matches = valid,
                    date_min = dateMin,
                    date_max = dateMax,
                    log_dir = logDir,
                    log_files_count = _state.files.Count
                };
            }
        }

        private static bool MatchesFilter(MatchRecord m, string steamId, string mapName, string mode, bool hideNoise, string cutoff, bool anomalyOnly)
        {
            if (!string.IsNullOrEmpty(steamId) && m.steam_id != steamId) return false;
            if (!string.IsNullOrEmpty(mapName) && m.map_name != mapName) return false;
            if (mode == "online")
            {
                if (m.mode_tag != "match_online" && m.mode_tag != "short_online") return false;
            }
            else if (!string.IsNullOrEmpty(mode))
            {
                if (m.mode_tag != mode) return false;
            }
            if (hideNoise && m.is_noise != 0) return false;
            if (cutoff != null && string.Compare(m.ended_at ?? "", cutoff, StringComparison.Ordinal) < 0) return false;
            if (anomalyOnly && m.health_status != "warn" && m.health_status != "bad") return false;
            return true;
        }

        private static string ComputeCutoff(int? days)
        {
            if (days.HasValue && days.Value > 0)
            {
                return DateTime.Now.AddDays(-days.Value).ToString("yyyy-MM-dd HH:mm:ss", Inv);
            }
            return null;
        }

        public List<MatchRecord> ListMatches(
            string steamId, string mapName, string mode, bool hideNoise, int? days, bool anomalyOnly, int limit, int offset)
        {
            string cutoff = ComputeCutoff(days);
            lock (_lock)
            {
                List<MatchRecord> filtered = new List<MatchRecord>();
                foreach (MatchRecord m in _matchesByUid.Values)
                {
                    if (MatchesFilter(m, steamId, mapName, mode, hideNoise, cutoff, anomalyOnly))
                    {
                        filtered.Add(m);
                    }
                }
                filtered.Sort(delegate(MatchRecord a, MatchRecord b)
                {
                    int c = string.Compare(b.ended_at ?? "", a.ended_at ?? "", StringComparison.Ordinal);
                    if (c != 0) return c;
                    return b.id.CompareTo(a.id);
                });

                if (offset < 0) offset = 0;
                if (limit < 0) limit = 0;
                int count = Math.Min(Math.Max(0, filtered.Count - offset), limit);
                List<MatchRecord> outList = new List<MatchRecord>(count);
                for (int i = offset; i < offset + count; i++)
                {
                    outList.Add(filtered[i]);
                }
                return outList;
            }
        }

        public MatchRecord GetMatchDetail(int matchId)
        {
            lock (_lock)
            {
                MatchRecord m;
                return _matchesById.TryGetValue(matchId, out m) ? m : null;
            }
        }

        public List<MatchRecord> GetTrends(string steamId, string mapName, string mode, bool hideNoise, int? days)
        {
            string cutoff = ComputeCutoff(days);
            lock (_lock)
            {
                List<MatchRecord> filtered = new List<MatchRecord>();
                foreach (MatchRecord m in _matchesByUid.Values)
                {
                    if (MatchesFilter(m, steamId, mapName, mode, hideNoise, cutoff, false))
                    {
                        filtered.Add(m);
                    }
                }
                filtered.Sort(delegate(MatchRecord a, MatchRecord b)
                {
                    int c = string.Compare(a.ended_at ?? "", b.ended_at ?? "", StringComparison.Ordinal);
                    if (c != 0) return c;
                    return a.id.CompareTo(b.id);
                });
                return filtered;
            }
        }

        private static bool ModeMatches(MatchRecord m, string mode)
        {
            if (string.IsNullOrEmpty(mode)) return true;
            if (mode == "online")
            {
                return m.mode_tag == "match_online" || m.mode_tag == "short_online";
            }
            return m.mode_tag == mode;
        }

        public FilterFacets GetFilterFacets(string steamId, string mapName, string mode, bool hideNoise, int? days, bool anomalyOnly)
        {
            string curCutoff = ComputeCutoff(days);
            string cut7 = ComputeCutoff(7);
            string cut30 = ComputeCutoff(30);
            string cut90 = ComputeCutoff(90);

            lock (_lock)
            {
                int totalCount = 0;
                Dictionary<string, int> mapCounts = new Dictionary<string, int>(StringComparer.Ordinal);
                int modeAll = 0, modeOnline = 0, modeMatch = 0, modeShort = 0, modeOffline = 0;
                int day7 = 0, day30 = 0, day90 = 0, dayAll = 0;

                foreach (MatchRecord m in _matchesByUid.Values)
                {
                    if (!string.IsNullOrEmpty(steamId) && m.steam_id != steamId) continue;
                    if (hideNoise && m.is_noise != 0) continue;
                    if (anomalyOnly && m.health_status != "warn" && m.health_status != "bad") continue;

                    string ended = m.ended_at ?? "";
                    bool okMap = string.IsNullOrEmpty(mapName) || m.map_name == mapName;
                    bool okMode = ModeMatches(m, mode);
                    bool okDays = curCutoff == null || string.Compare(ended, curCutoff, StringComparison.Ordinal) >= 0;

                    if (okMap && okMode && okDays) totalCount++;

                    if (okMode && okDays)
                    {
                        string mp = m.map_name;
                        if (!string.IsNullOrEmpty(mp) && mp != "<empty>")
                        {
                            int cnt;
                            mapCounts[mp] = mapCounts.TryGetValue(mp, out cnt) ? (cnt + 1) : 1;
                        }
                    }

                    if (okMap && okDays)
                    {
                        modeAll++;
                        if (m.mode_tag == "match_online")
                        {
                            modeOnline++;
                            modeMatch++;
                        }
                        else if (m.mode_tag == "short_online")
                        {
                            modeOnline++;
                            modeShort++;
                        }
                        else if (m.mode_tag == "offline")
                        {
                            modeOffline++;
                        }
                    }

                    if (okMap && okMode)
                    {
                        dayAll++;
                        if (string.Compare(ended, cut90, StringComparison.Ordinal) >= 0) day90++;
                        if (string.Compare(ended, cut30, StringComparison.Ordinal) >= 0) day30++;
                        if (string.Compare(ended, cut7, StringComparison.Ordinal) >= 0) day7++;
                    }
                }

                List<FacetCount> maps = new List<FacetCount>(mapCounts.Count);
                foreach (KeyValuePair<string, int> kv in mapCounts)
                {
                    maps.Add(new FacetCount { value = kv.Key, count = kv.Value });
                }
                maps.Sort(delegate(FacetCount a, FacetCount b)
                {
                    int c = b.count.CompareTo(a.count);
                    if (c != 0) return c;
                    return string.Compare(a.value, b.value, StringComparison.Ordinal);
                });

                List<FacetCount> modes = new List<FacetCount>(5);
                modes.Add(new FacetCount { value = "", count = modeAll });
                modes.Add(new FacetCount { value = "online", count = modeOnline });
                modes.Add(new FacetCount { value = "match_online", count = modeMatch });
                modes.Add(new FacetCount { value = "short_online", count = modeShort });
                modes.Add(new FacetCount { value = "offline", count = modeOffline });

                List<FacetCount> dayList = new List<FacetCount>(4);
                dayList.Add(new FacetCount { value = "7", count = day7 });
                dayList.Add(new FacetCount { value = "30", count = day30 });
                dayList.Add(new FacetCount { value = "90", count = day90 });
                dayList.Add(new FacetCount { value = "", count = dayAll });

                return new FilterFacets
                {
                    total_count = totalCount,
                    maps = maps,
                    modes = modes,
                    days = dayList
                };
            }
        }

        private static double? AvgDouble(List<double> vals, int digits)
        {
            if (vals.Count == 0) return null;
            double sum = 0.0;
            for (int i = 0; i < vals.Count; i++) sum += vals[i];
            return Math.Round(sum / vals.Count, digits, MidpointRounding.AwayFromZero);
        }

        public List<ServerStatRow> GetServerStats(string steamId, int? days)
        {
            string cutoff = ComputeCutoff(days);
            lock (_lock)
            {
                Dictionary<string, List<MatchRecord>> groups = new Dictionary<string, List<MatchRecord>>(StringComparer.Ordinal);
                foreach (MatchRecord m in _matchesByUid.Values)
                {
                    if (string.IsNullOrEmpty(m.server_ip) || m.is_noise != 0) continue;
                    if (!string.IsNullOrEmpty(steamId) && m.steam_id != steamId) continue;
                    if (cutoff != null && string.Compare(m.ended_at ?? "", cutoff, StringComparison.Ordinal) < 0) continue;

                    string host;
                    if (m.server_ip.StartsWith("SDR:", StringComparison.OrdinalIgnoreCase))
                    {
                        host = m.server_ip;
                    }
                    else
                    {
                        int colon = m.server_ip.IndexOf(':');
                        host = colon >= 0 ? m.server_ip.Substring(0, colon) : m.server_ip;
                    }
                    List<MatchRecord> list;
                    if (!groups.TryGetValue(host, out list))
                    {
                        list = new List<MatchRecord>();
                        groups[host] = list;
                    }
                    list.Add(m);
                }

                List<ServerStatRow> rows = new List<ServerStatRow>();
                foreach (KeyValuePair<string, List<MatchRecord>> kv in groups)
                {
                    List<MatchRecord> list = kv.Value;
                    List<double> p50 = new List<double>();
                    List<double> p95 = new List<double>();
                    List<double> dlDrop = new List<double>();
                    List<double> ulDrop = new List<double>();
                    List<double> dlOoo = new List<double>();
                    List<double> jit = new List<double>();
                    List<double> qual = new List<double>();
                    string lastPlayed = null;
                    string sdrDc = "";

                    for (int i = 0; i < list.Count; i++)
                    {
                        MatchRecord m = list[i];
                        if (string.IsNullOrEmpty(sdrDc) && !string.IsNullOrEmpty(m.sdr_dc))
                        {
                            sdrDc = m.sdr_dc.Trim().ToLowerInvariant();
                        }
                        if (m.ping_p50.HasValue) p50.Add(m.ping_p50.Value);
                        if (m.ping_p95.HasValue) p95.Add(m.ping_p95.Value);
                        if (m.dl_drop_pct.HasValue) dlDrop.Add(m.dl_drop_pct.Value);
                        if (m.ul_drop_pct.HasValue) ulDrop.Add(m.ul_drop_pct.Value);
                        if (m.dl_ooo_pct.HasValue) dlOoo.Add(m.dl_ooo_pct.Value);
                        if (m.dl_jitter_lt1_pct.HasValue) jit.Add(m.dl_jitter_lt1_pct.Value);
                        if (m.quality_p50.HasValue) qual.Add(m.quality_p50.Value);
                        if (!string.IsNullOrEmpty(m.ended_at) &&
                            (lastPlayed == null || string.Compare(m.ended_at, lastPlayed, StringComparison.Ordinal) > 0))
                        {
                            lastPlayed = m.ended_at;
                        }
                    }

                    if (string.IsNullOrEmpty(sdrDc) && kv.Key.StartsWith("SDR:", StringComparison.OrdinalIgnoreCase))
                    {
                        sdrDc = kv.Key.Substring(4).Trim().ToLowerInvariant();
                    }

                    rows.Add(new ServerStatRow
                    {
                        server_ip = kv.Key,
                        sdr_dc = sdrDc,
                        region_label = MatchPresentation.SdrRegionLabel(sdrDc),
                        matches = list.Count,
                        avg_ping_p50 = AvgDouble(p50, 1),
                        avg_ping_p95 = AvgDouble(p95, 1),
                        avg_dl_drop = AvgDouble(dlDrop, 2),
                        avg_ul_drop = AvgDouble(ulDrop, 2),
                        avg_dl_ooo = AvgDouble(dlOoo, 2),
                        avg_jitter_lt1 = AvgDouble(jit, 1),
                        avg_quality_p50 = AvgDouble(qual, 1),
                        last_played_at = lastPlayed
                    });
                }

                rows.Sort(delegate(ServerStatRow a, ServerStatRow b)
                {
                    if (b.matches != a.matches) return b.matches.CompareTo(a.matches);
                    if (!a.avg_ping_p50.HasValue && !b.avg_ping_p50.HasValue) return 0;
                    if (!a.avg_ping_p50.HasValue) return -1;
                    if (!b.avg_ping_p50.HasValue) return 1;
                    return a.avg_ping_p50.Value.CompareTo(b.avg_ping_p50.Value);
                });

                if (rows.Count > 50) rows.RemoveRange(50, rows.Count - 50);
                return rows;
            }
        }

        public static string NormalizeMilestoneTime(string s)
        {
            string val = (s ?? "").Trim();
            if (val.Length == 10) return val + " 00:00:00";
            if (val.Length == 16) return val + ":00";
            return val;
        }

        private static string NormalizeBound(string value, bool isEnd)
        {
            string val = (value ?? "").Trim();
            if (val.Length == 10)
            {
                return val + (isEnd ? " 23:59:59" : " 00:00:00");
            }
            if (val.Length == 16)
            {
                return val + (isEnd ? ":59" : ":00");
            }
            return val;
        }

        private static AbStatPair CalcStats(List<double> nums)
        {
            if (nums.Count == 0)
            {
                return new AbStatPair { avg = null, median = null };
            }
            double sum = 0.0;
            for (int i = 0; i < nums.Count; i++) sum += nums[i];
            nums.Sort();
            int mid = nums.Count / 2;
            double median = (nums.Count % 2 == 1) ? nums[mid] : (nums[mid - 1] + nums[mid]) / 2.0;
            return new AbStatPair
            {
                avg = Math.Round(sum / nums.Count, 2, MidpointRounding.ToEven),
                median = Math.Round(median, 2, MidpointRounding.ToEven)
            };
        }

        private AbPeriod QueryPeriod(string start, string end, string mapName, string steamId, string mode, bool endExclusive)
        {
            string normStart = NormalizeBound(start, false);
            string normEnd = endExclusive ? NormalizeMilestoneTime(end) : NormalizeBound(end, true);

            List<double> avgFps = new List<double>();
            List<double> p1Fps = new List<double>();
            List<double> p01Fps = new List<double>();
            List<double> presMs = new List<double>();
            List<double> ping50 = new List<double>();
            int count = 0;

            foreach (MatchRecord m in _matchesByUid.Values)
            {
                if (m.is_noise != 0) continue;
                string ea = NormalizeMilestoneTime(m.ended_at ?? "");
                if (string.Compare(ea, normStart, StringComparison.Ordinal) < 0) continue;
                if (endExclusive)
                {
                    if (string.Compare(ea, normEnd, StringComparison.Ordinal) >= 0) continue;
                }
                else
                {
                    if (string.Compare(ea, normEnd, StringComparison.Ordinal) > 0) continue;
                }
                if (!string.IsNullOrEmpty(mapName) && m.map_name != mapName) continue;
                if (!string.IsNullOrEmpty(steamId) && m.steam_id != steamId) continue;
                if (mode == "online")
                {
                    if (m.mode_tag != "match_online" && m.mode_tag != "short_online") continue;
                }
                else if (!string.IsNullOrEmpty(mode))
                {
                    if (m.mode_tag != mode) continue;
                }

                count++;
                avgFps.Add(m.avg_fps);
                p1Fps.Add(m.p1_fps);
                if (m.p01_fps_est.HasValue) p01Fps.Add(m.p01_fps_est.Value);
                if (m.present_1s50_ms.HasValue) presMs.Add(m.present_1s50_ms.Value);
                if (m.ping_p50.HasValue) ping50.Add(m.ping_p50.Value);
            }

            return new AbPeriod
            {
                start = start,
                end = end,
                count = count,
                avg_fps = CalcStats(avgFps),
                p1_fps = CalcStats(p1Fps),
                p01_fps_est = CalcStats(p01Fps),
                present_1s50_ms = CalcStats(presMs),
                ping_p50 = CalcStats(ping50)
            };
        }

        private static AbStatPair CalcDelta(AbStatPair b, AbStatPair a)
        {
            return new AbStatPair
            {
                avg = (b.avg.HasValue && a.avg.HasValue) ? (double?)Math.Round(a.avg.Value - b.avg.Value, 2, MidpointRounding.ToEven) : null,
                median = (b.median.HasValue && a.median.HasValue) ? (double?)Math.Round(a.median.Value - b.median.Value, 2, MidpointRounding.ToEven) : null
            };
        }

        public AbCompareResult GetAbCompare(
            string beforeStart, string beforeEnd, string afterStart, string afterEnd,
            string mapName, string steamId, string mode)
        {
            return GetAbCompare(beforeStart, beforeEnd, afterStart, afterEnd, mapName, steamId, mode, false);
        }

        public AbCompareResult GetAbCompare(
            string beforeStart, string beforeEnd, string afterStart, string afterEnd,
            string mapName, string steamId, string mode, bool beforeEndExclusive)
        {
            lock (_lock)
            {
                AbPeriod before = QueryPeriod(beforeStart, beforeEnd, mapName, steamId, mode, beforeEndExclusive);
                AbPeriod after = QueryPeriod(afterStart, afterEnd, mapName, steamId, mode, false);
                Dictionary<string, AbStatPair> delta = new Dictionary<string, AbStatPair>(StringComparer.Ordinal);
                delta["avg_fps"] = CalcDelta(before.avg_fps, after.avg_fps);
                delta["p1_fps"] = CalcDelta(before.p1_fps, after.p1_fps);
                delta["p01_fps_est"] = CalcDelta(before.p01_fps_est, after.p01_fps_est);
                delta["present_1s50_ms"] = CalcDelta(before.present_1s50_ms, after.present_1s50_ms);
                delta["ping_p50"] = CalcDelta(before.ping_p50, after.ping_p50);
                return new AbCompareResult
                {
                    before = before,
                    after = after,
                    delta = delta
                };
            }
        }

        public List<Milestone> ListMilestones()
        {
            lock (_lock)
            {
                return _state.milestones
                    .OrderByDescending(x => NormalizeMilestoneTime(x.event_date), StringComparer.Ordinal)
                    .ThenByDescending(x => x.id)
                    .ToList();
            }
        }

        public Milestone AddMilestone(string eventDate, string title, string category, string note)
        {
            return AddMilestone(eventDate, title, category, note, null);
        }

        public Milestone AddMilestone(string eventDate, string title, string category, string note, HardwareSnapshot snapshot)
        {
            lock (_lock)
            {
                Milestone ms = new Milestone
                {
                    id = _state.next_milestone_id++,
                    event_date = (eventDate ?? "").Trim(),
                    title = (title ?? "").Trim(),
                    category = (category ?? "").Trim(),
                    note = (note ?? "").Trim(),
                    created_at = NowStr(),
                    hw_snapshot = snapshot
                };
                _state.milestones.Add(ms);
                SaveLocked();
                return ms;
            }
        }

        public Milestone UpdateMilestone(int id, string eventDate, string title, string category, string note)
        {
            lock (_lock)
            {
                Milestone ms = _state.milestones.FirstOrDefault(x => x.id == id);
                if (ms == null) return null;
                ms.event_date = (eventDate ?? "").Trim();
                ms.title = (title ?? "").Trim();
                ms.category = (category ?? "").Trim();
                ms.note = (note ?? "").Trim();
                SaveLocked();
                return ms;
            }
        }

        public bool DeleteMilestone(int id)
        {
            lock (_lock)
            {
                int idx = _state.milestones.FindIndex(x => x.id == id);
                if (idx < 0) return false;
                _state.milestones.RemoveAt(idx);
                SaveLocked();
                return true;
            }
        }
    }

    public class HardwareInfo
    {
        public string cpu_full { get; set; }
        public string cpu_short { get; set; }
        public string gpu_name { get; set; }
        public string gpu_short { get; set; }
        public string board_vendor { get; set; }
        public string board_product { get; set; }
        public string board_short { get; set; }
        public string board_summary { get; set; }
        public string bios_version { get; set; }
        public string bios_date { get; set; }
        public string bios_summary { get; set; }
        public int os_build_num { get; set; }
        public int os_ubr { get; set; }
        public string os_display_ver { get; set; }
        public string os_build { get; set; }
        public string os_short { get; set; }
        public string os_full { get; set; }
        public int ram_total_gb { get; set; }
        public int ram_sticks { get; set; }
        public string ram_type { get; set; }
        public int ram_speed_mts { get; set; }
        public string ram_part { get; set; }
        public string ram_full { get; set; }
        public string ram_short { get; set; }
        public string monitor_model { get; set; }
        public int monitor_w { get; set; }
        public int monitor_h { get; set; }
        public int monitor_hz { get; set; }
        public string monitor_full { get; set; }
        public string monitor_short { get; set; }
        public double read_ms { get; set; }

        public string BuildSignatureLine()
        {
            List<string> parts = new List<string>();
            if (!string.IsNullOrEmpty(cpu_short))
            {
                string c = cpu_short;
                if (c.StartsWith("AMD ", StringComparison.OrdinalIgnoreCase))
                {
                    c = c.Substring(4).Trim();
                }
                else
                {
                    Match mGen = Regex.Match(c, @"^\d+(?:st|nd|rd|th)\s+Gen\s+Intel\(R\)\s+Core\(TM\)\s+(.*)$", RegexOptions.IgnoreCase);
                    if (mGen.Success)
                    {
                        c = "Intel Core " + mGen.Groups[1].Value.Trim();
                    }
                    else if (c.StartsWith("Intel(R) Core(TM) ", StringComparison.OrdinalIgnoreCase))
                    {
                        c = "Intel Core " + c.Substring(18).Trim();
                    }
                    else if (c.StartsWith("Intel Core ", StringComparison.OrdinalIgnoreCase))
                    {
                        c = "Intel Core " + c.Substring(11).Trim();
                    }
                    else if (c.StartsWith("Intel ", StringComparison.OrdinalIgnoreCase))
                    {
                        c = c.Trim();
                    }
                }
                if (!string.IsNullOrEmpty(c)) parts.Add(c);
            }
            if (!string.IsNullOrEmpty(ram_short)) parts.Add(ram_short);
            if (!string.IsNullOrEmpty(monitor_short)) parts.Add(monitor_short);
            if (!string.IsNullOrEmpty(os_short)) parts.Add(os_short);
            return string.Join(" · ", parts.ToArray());
        }
    }

    public class HardwareFingerprint
    {
        public string cpu { get; set; }
        public string gpu { get; set; }
        public string bios { get; set; }
        public string ram { get; set; }
        public string os { get; set; }
    }

    public class HardwareChange
    {
        public string summary { get; set; }
        public List<string> diffs { get; set; }
        public string suggested_title { get; set; }
        public string suggested_category { get; set; }
        public string suggested_note { get; set; }
        public string new_fp_json { get; set; }

        public HardwareChange()
        {
            diffs = new List<string>();
        }
    }

    public static class SystemHardwareReader
    {
        private const uint RSMB_SIGNATURE = 0x52534D42;
        private const int ENUM_CURRENT_SETTINGS = -1;
        private const int DISPLAY_DEVICE_ATTACHED_TO_DESKTOP = 0x1;
        private const int DISPLAY_DEVICE_PRIMARY_DEVICE = 0x4;

        private static readonly CultureInfo Inv = CultureInfo.InvariantCulture;
        private static readonly Regex SpaceCollapseRe = new Regex(@"\s+", RegexOptions.Compiled);
        private static readonly Regex CpuTrimTailRe = new Regex(@"\s+(?:\d+-Core\s+Processor|CPU\s+@\s+.*|with\s+Radeon.*|APU\s+.*)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);

        [DllImport("kernel32.dll", SetLastError = true)]
        private static extern uint GetSystemFirmwareTable(uint firmwareTableProviderSignature, uint firmwareTableID, IntPtr pFirmwareTableBuffer, uint bufferSize);

        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Auto)]
        private struct MEMORYSTATUSEX
        {
            public uint dwLength;
            public uint dwMemoryLoad;
            public ulong ullTotalPhys;
            public ulong ullAvailPhys;
            public ulong ullTotalPageFile;
            public ulong ullAvailPageFile;
            public ulong ullTotalVirtual;
            public ulong ullAvailVirtual;
            public ulong ullAvailExtendedVirtual;
        }

        [DllImport("kernel32.dll", CharSet = CharSet.Auto, SetLastError = true)]
        [return: MarshalAs(UnmanagedType.Bool)]
        private static extern bool GlobalMemoryStatusEx(ref MEMORYSTATUSEX lpBuffer);

        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
        private struct DISPLAY_DEVICE
        {
            public int cb;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)]
            public string DeviceName;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 128)]
            public string DeviceString;
            public int StateFlags;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 128)]
            public string DeviceID;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 128)]
            public string DeviceKey;
        }

        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
        private struct DEVMODE
        {
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)]
            public string dmDeviceName;
            public short dmSpecVersion;
            public short dmDriverVersion;
            public short dmSize;
            public short dmDriverExtra;
            public int dmFields;
            public int dmPositionX;
            public int dmPositionY;
            public int dmDisplayOrientation;
            public int dmDisplayFixedOutput;
            public short dmColor;
            public short dmDuplex;
            public short dmYResolution;
            public short dmTTOption;
            public short dmCollate;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)]
            public string dmFormName;
            public short dmLogPixels;
            public int dmBitsPerPel;
            public int dmPelsWidth;
            public int dmPelsHeight;
            public int dmDisplayFlags;
            public int dmDisplayFrequency;
            public int dmICMMethod;
            public int dmICMIntent;
            public int dmMediaType;
            public int dmDitherType;
            public int dmReserved1;
            public int dmReserved2;
            public int dmPanningWidth;
            public int dmPanningHeight;
        }

        [DllImport("user32.dll", CharSet = CharSet.Unicode)]
        private static extern bool EnumDisplayDevices(string lpDevice, uint iDevNum, ref DISPLAY_DEVICE lpDisplayDevice, uint dwFlags);

        [DllImport("user32.dll", CharSet = CharSet.Unicode)]
        private static extern bool EnumDisplaySettingsEx(string lpszDeviceName, int iModeNum, ref DEVMODE lpDevMode, int dwFlags);

        private static string ReadRegString(RegistryKey root, string subkey, string name)
        {
            try
            {
                using (RegistryKey key = root.OpenSubKey(subkey))
                {
                    if (key == null) return "";
                    object val = key.GetValue(name);
                    if (val == null) return "";
                    return val.ToString().Trim();
                }
            }
            catch
            {
                return "";
            }
        }

        private static int ReadRegInt(RegistryKey root, string subkey, string name)
        {
            try
            {
                using (RegistryKey key = root.OpenSubKey(subkey))
                {
                    if (key == null) return 0;
                    object val = key.GetValue(name);
                    if (val == null) return 0;
                    if (val is int) return (int)val;
                    int parsed;
                    if (int.TryParse(val.ToString().Trim(), NumberStyles.Integer, Inv, out parsed)) return parsed;
                    return 0;
                }
            }
            catch
            {
                return 0;
            }
        }

        public static HardwareInfo ReadOnce()
        {
            Stopwatch sw = Stopwatch.StartNew();
            HardwareInfo hw = new HardwareInfo();
            ReadCpu(hw);
            ReadBoardAndBios(hw);
            ReadOs(hw);
            ReadMemorySmbios(hw);
            ReadPrimaryMonitorAndGpu(hw);
            sw.Stop();
            hw.read_ms = Math.Round(sw.Elapsed.TotalMilliseconds, 2, MidpointRounding.AwayFromZero);
            return hw;
        }

        public static HardwareFingerprint BuildFingerprint(HardwareInfo hw)
        {
            HardwareFingerprint fp = new HardwareFingerprint();
            if (hw == null) return fp;
            fp.cpu = (hw.cpu_short ?? "").Trim();
            fp.gpu = (hw.gpu_short ?? hw.gpu_name ?? "").Trim();
            fp.bios = (hw.bios_version ?? "").Trim();
            fp.ram = (hw.ram_short ?? "").Trim();
            fp.os = (hw.os_build ?? "").Trim();
            return fp;
        }

        private static void ReadCpu(HardwareInfo hw)
        {
            try
            {
                string raw = ReadRegString(Registry.LocalMachine, @"HARDWARE\DESCRIPTION\System\CentralProcessor\0", "ProcessorNameString");
                raw = SpaceCollapseRe.Replace(raw, " ").Trim();
                hw.cpu_full = raw;
                string shortName = CpuTrimTailRe.Replace(raw, "").Trim();
                shortName = SpaceCollapseRe.Replace(shortName, " ").Trim();
                hw.cpu_short = string.IsNullOrEmpty(shortName) ? raw : shortName;
            }
            catch
            {
                hw.cpu_full = "";
                hw.cpu_short = "";
            }
        }

        private static string ShortenVendor(string vendor)
        {
            if (string.IsNullOrEmpty(vendor)) return "";
            if (vendor.IndexOf("Micro-Star International", StringComparison.OrdinalIgnoreCase) >= 0) return "MSI";
            if (vendor.IndexOf("ASUSTeK COMPUTER", StringComparison.OrdinalIgnoreCase) >= 0) return "ASUS";
            if (vendor.IndexOf("Gigabyte Technology", StringComparison.OrdinalIgnoreCase) >= 0) return "Gigabyte";
            if (vendor.IndexOf("ASRock", StringComparison.OrdinalIgnoreCase) >= 0) return "ASRock";
            if (vendor.IndexOf("Colorful", StringComparison.OrdinalIgnoreCase) >= 0) return "Colorful";
            if (vendor.IndexOf("Hewlett-Packard", StringComparison.OrdinalIgnoreCase) >= 0) return "HP";
            if (vendor.IndexOf("Dell Inc.", StringComparison.OrdinalIgnoreCase) >= 0) return "Dell";
            if (vendor.IndexOf("LENOVO", StringComparison.OrdinalIgnoreCase) >= 0) return "Lenovo";
            return vendor.Trim();
        }

        private static void ReadBoardAndBios(HardwareInfo hw)
        {
            const string biosKey = @"HARDWARE\DESCRIPTION\System\BIOS";
            try
            {
                string rawVendor = ReadRegString(Registry.LocalMachine, biosKey, "BaseBoardManufacturer");
                string product = ReadRegString(Registry.LocalMachine, biosKey, "BaseBoardProduct");
                string biosVer = ReadRegString(Registry.LocalMachine, biosKey, "BIOSVersion");
                string biosDate = ReadRegString(Registry.LocalMachine, biosKey, "BIOSReleaseDate");

                string vendor = ShortenVendor(rawVendor);
                hw.board_vendor = vendor;
                hw.board_product = product;
                hw.bios_version = biosVer;
                hw.bios_date = biosDate;

                string fullBoard = "";
                if (!string.IsNullOrEmpty(vendor) && !string.IsNullOrEmpty(product))
                {
                    if (product.StartsWith(vendor, StringComparison.OrdinalIgnoreCase)) fullBoard = product;
                    else fullBoard = vendor + " " + product;
                }
                else
                {
                    fullBoard = !string.IsNullOrEmpty(product) ? product : vendor;
                }
                hw.board_summary = fullBoard;

                string boardShort = fullBoard;
                int parenIdx = boardShort.LastIndexOf(" (", StringComparison.Ordinal);
                if (parenIdx > 0 && boardShort.EndsWith(")", StringComparison.Ordinal))
                {
                    boardShort = boardShort.Substring(0, parenIdx).Trim();
                }
                hw.board_short = boardShort;

                if (!string.IsNullOrEmpty(biosVer) && !string.IsNullOrEmpty(biosDate))
                    hw.bios_summary = biosVer + " (" + biosDate + ")";
                else
                    hw.bios_summary = !string.IsNullOrEmpty(biosVer) ? biosVer : biosDate;
            }
            catch
            {
                hw.board_summary = "";
                hw.board_short = "";
                hw.bios_summary = "";
            }
        }

        private static void ReadOs(HardwareInfo hw)
        {
            const string cvKey = @"SOFTWARE\Microsoft\Windows NT\CurrentVersion";
            try
            {
                int build = ReadRegInt(Registry.LocalMachine, cvKey, "CurrentBuild");
                if (build <= 0) build = ReadRegInt(Registry.LocalMachine, cvKey, "CurrentBuildNumber");
                int ubr = ReadRegInt(Registry.LocalMachine, cvKey, "UBR");
                string displayVer = ReadRegString(Registry.LocalMachine, cvKey, "DisplayVersion");
                if (string.IsNullOrEmpty(displayVer)) displayVer = ReadRegString(Registry.LocalMachine, cvKey, "ReleaseId");

                hw.os_build_num = build;
                hw.os_ubr = ubr;
                hw.os_display_ver = displayVer;
                hw.os_build = ubr > 0
                    ? (build.ToString(Inv) + "." + ubr.ToString(Inv))
                    : (build > 0 ? build.ToString(Inv) : "");

                string osName = build >= 22000 ? "Windows 11" : "Windows 10";
                string osShortName = build >= 22000 ? "Win11" : "Win10";

                hw.os_short = !string.IsNullOrEmpty(displayVer) ? (osShortName + " " + displayVer) : osShortName;

                string full = !string.IsNullOrEmpty(displayVer) ? (osName + " " + displayVer) : osName;
                if (!string.IsNullOrEmpty(hw.os_build)) full += " (" + hw.os_build + ")";
                hw.os_full = full;
            }
            catch
            {
                hw.os_build = "";
                hw.os_short = "";
                hw.os_full = "";
            }
        }

        private static string GetSmbiosString(List<string> strings, int index1Based)
        {
            if (index1Based <= 0 || strings == null || index1Based > strings.Count) return "";
            return (strings[index1Based - 1] ?? "").Trim();
        }

        public static string MapMemoryType(byte code)
        {
            switch (code)
            {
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

        public static uint SanitizeSmbiosSpeed(uint raw)
        {
            if (raw == 0 || raw == 0xFFFF || raw == 0xFFFFFFFF) return 0;
            return raw;
        }

        private static void ReadMemoryGlobalFallback(HardwareInfo hw)
        {
            try
            {
                MEMORYSTATUSEX ms = new MEMORYSTATUSEX();
                ms.dwLength = (uint)Marshal.SizeOf(typeof(MEMORYSTATUSEX));
                if (GlobalMemoryStatusEx(ref ms) && ms.ullTotalPhys > 0)
                {
                    int totalGb = (int)Math.Round(ms.ullTotalPhys / (1024.0 * 1024.0 * 1024.0), 0, MidpointRounding.AwayFromZero);
                    if (totalGb > 0)
                    {
                        hw.ram_total_gb = totalGb;
                        hw.ram_full = totalGb.ToString(Inv) + " GB";
                        hw.ram_short = totalGb.ToString(Inv) + "GB";
                    }
                }
            }
            catch
            {
            }
        }

        private static void ReadMemorySmbios(HardwareInfo hw)
        {
            IntPtr ptr = IntPtr.Zero;
            try
            {
                uint size = GetSystemFirmwareTable(RSMB_SIGNATURE, 0, IntPtr.Zero, 0);
                if (size < 8 || size > 4 * 1024 * 1024) return;

                ptr = Marshal.AllocHGlobal((int)size);
                uint written = GetSystemFirmwareTable(RSMB_SIGNATURE, 0, ptr, size);
                if (written < 8) return;

                byte[] buf = new byte[written];
                Marshal.Copy(ptr, buf, 0, (int)written);

                uint tableLen = BitConverter.ToUInt32(buf, 4);
                int endPos = (int)Math.Min((long)buf.Length, 8L + (long)tableLen);

                double totalMb = 0.0;
                int sticks = 0;
                List<int> stickGbs = new List<int>();
                string memType = "";
                uint effSpeed = 0;
                List<string> parts = new List<string>();
                HashSet<string> partSeen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);

                int pos = 8;
                while (pos + 4 <= endPos)
                {
                    byte type = buf[pos];
                    int len = buf[pos + 1];
                    if (len < 4 || pos + len > endPos) break;

                    int strStart = pos + len;
                    List<string> strings = null;
                    if (type == 17) strings = new List<string>();

                    int scan = strStart;
                    if (scan + 1 < endPos && buf[scan] == 0 && buf[scan + 1] == 0)
                    {
                        scan += 2;
                    }
                    else
                    {
                        while (scan < endPos)
                        {
                            int sBegin = scan;
                            while (scan < endPos && buf[scan] != 0) scan++;
                            if (strings != null && scan > sBegin)
                            {
                                strings.Add(Encoding.ASCII.GetString(buf, sBegin, scan - sBegin));
                            }
                            else if (strings != null)
                            {
                                strings.Add("");
                            }
                            scan++;
                            if (scan < endPos && buf[scan] == 0)
                            {
                                scan++;
                                break;
                            }
                        }
                    }

                    if (type == 17 && len >= 0x17)
                    {
                        ushort sizeRaw = BitConverter.ToUInt16(buf, pos + 0x0C);
                        if (sizeRaw != 0 && sizeRaw != 0xFFFF)
                        {
                            double mb = 0.0;
                            if (sizeRaw == 0x7FFF && len >= 0x20)
                            {
                                mb = (double)(BitConverter.ToUInt32(buf, pos + 0x1C) & 0x7FFFFFFFU);
                            }
                            else if ((sizeRaw & 0x8000) != 0)
                            {
                                mb = (sizeRaw & 0x7FFF) / 1024.0;
                            }
                            else
                            {
                                mb = (double)sizeRaw;
                            }

                            if (mb > 0.0)
                            {
                                sticks++;
                                totalMb += mb;
                                int sGb = (int)Math.Round(mb / 1024.0, 0, MidpointRounding.AwayFromZero);
                                stickGbs.Add(sGb);

                                if (string.IsNullOrEmpty(memType))
                                {
                                    memType = MapMemoryType(buf[pos + 0x12]);
                                }

                                uint rated = SanitizeSmbiosSpeed(BitConverter.ToUInt16(buf, pos + 0x15));
                                if (rated == 0 && BitConverter.ToUInt16(buf, pos + 0x15) == 0xFFFF && len >= 0x58)
                                {
                                    rated = SanitizeSmbiosSpeed(BitConverter.ToUInt32(buf, pos + 0x54));
                                }
                                uint cfg = 0;
                                if (len >= 0x22)
                                {
                                    ushort cfg16 = BitConverter.ToUInt16(buf, pos + 0x20);
                                    cfg = SanitizeSmbiosSpeed(cfg16);
                                    if (cfg == 0 && cfg16 == 0xFFFF && len >= 0x5C)
                                    {
                                        cfg = SanitizeSmbiosSpeed(BitConverter.ToUInt32(buf, pos + 0x58));
                                    }
                                }
                                uint curSpeed = cfg > 0 ? cfg : rated;
                                if (curSpeed > 0 && effSpeed == 0) effSpeed = curSpeed;

                                if (len > 0x1A)
                                {
                                    string pn = GetSmbiosString(strings, buf[pos + 0x1A]);
                                    if (!string.IsNullOrEmpty(pn) &&
                                        !string.Equals(pn, "Unknown", StringComparison.OrdinalIgnoreCase) &&
                                        !string.Equals(pn, "Not Specified", StringComparison.OrdinalIgnoreCase) &&
                                        !string.Equals(pn, "None", StringComparison.OrdinalIgnoreCase) &&
                                        partSeen.Add(pn))
                                    {
                                        parts.Add(pn);
                                    }
                                }
                            }
                        }
                    }

                    pos = scan;
                }

                if (sticks > 0 && totalMb > 0)
                {
                    int totalGb = (int)Math.Round(totalMb / 1024.0, 0, MidpointRounding.AwayFromZero);
                    hw.ram_total_gb = totalGb;
                    hw.ram_sticks = sticks;
                    hw.ram_type = memType;
                    hw.ram_speed_mts = (int)effSpeed;
                    hw.ram_part = string.Join(" / ", parts.ToArray());

                    string full = totalGb.ToString(Inv) + " GB";
                    if (sticks > 1)
                    {
                        bool uniform = true;
                        for (int i = 1; i < stickGbs.Count; i++)
                        {
                            if (stickGbs[i] != stickGbs[0]) { uniform = false; break; }
                        }
                        if (uniform && stickGbs[0] > 0)
                        {
                            full += string.Format(Inv, " ({0}×{1} GB)", sticks, stickGbs[0]);
                        }
                    }
                    if (!string.IsNullOrEmpty(memType)) full += " " + memType;
                    if (effSpeed > 0) full += " · " + effSpeed.ToString(Inv) + " MT/s";
                    hw.ram_full = full;

                    string sh = totalGb.ToString(Inv) + "GB";
                    if (!string.IsNullOrEmpty(memType)) sh += " " + memType;
                    if (effSpeed > 0) sh += " " + effSpeed.ToString(Inv);
                    hw.ram_short = sh;
                }
            }
            catch
            {
            }
            finally
            {
                if (ptr != IntPtr.Zero) Marshal.FreeHGlobal(ptr);
            }

            if (hw.ram_total_gb <= 0)
            {
                ReadMemoryGlobalFallback(hw);
            }
        }

        private static string ParseMonitorNameFromEdid(byte[] edid)
        {
            if (edid == null || edid.Length < 126) return "";
            int[] offsets = new int[] { 54, 72, 90, 108 };
            for (int i = 0; i < offsets.Length; i++)
            {
                int off = offsets[i];
                if (off + 18 > edid.Length) continue;
                if (edid[off] == 0x00 && edid[off + 1] == 0x00 && edid[off + 2] == 0x00 &&
                    edid[off + 3] == 0xFC && edid[off + 4] == 0x00)
                {
                    int end = off + 18;
                    int sStart = off + 5;
                    int sLen = 0;
                    while (sStart + sLen < end)
                    {
                        byte b = edid[sStart + sLen];
                        if (b == 0x0A || b == 0x00) break;
                        sLen++;
                    }
                    if (sLen > 0)
                    {
                        return Encoding.ASCII.GetString(edid, sStart, sLen).Trim();
                    }
                }
            }
            return "";
        }

        private static string LookupMonitorModelByHwId(string hwId)
        {
            if (string.IsNullOrEmpty(hwId)) return "";
            try
            {
                using (RegistryKey baseKey = Registry.LocalMachine.OpenSubKey(@"SYSTEM\CurrentControlSet\Enum\DISPLAY\" + hwId))
                {
                    if (baseKey == null) return "";
                    string[] subNames = baseKey.GetSubKeyNames();
                    for (int i = 0; i < subNames.Length; i++)
                    {
                        using (RegistryKey dp = baseKey.OpenSubKey(subNames[i] + @"\Device Parameters"))
                        {
                            if (dp == null) continue;
                            byte[] edid = dp.GetValue("EDID") as byte[];
                            if (edid == null || edid.Length < 126) continue;
                            string model = ParseMonitorNameFromEdid(edid);
                            if (!string.IsNullOrEmpty(model)) return model;
                        }
                    }
                }
            }
            catch
            {
            }
            return "";
        }

        private static bool IsVirtualGpuName(string name)
        {
            if (string.IsNullOrEmpty(name)) return true;
            return name.IndexOf("GameViewer", StringComparison.OrdinalIgnoreCase) >= 0
                || name.IndexOf("Microsoft Basic", StringComparison.OrdinalIgnoreCase) >= 0
                || name.IndexOf("Microsoft Remote", StringComparison.OrdinalIgnoreCase) >= 0
                || name.IndexOf("Parsec", StringComparison.OrdinalIgnoreCase) >= 0
                || name.IndexOf("Virtual", StringComparison.OrdinalIgnoreCase) >= 0
                || name.IndexOf("IDD", StringComparison.OrdinalIgnoreCase) >= 0;
        }

        private static bool IsDiscreteGpuName(string name)
        {
            if (string.IsNullOrEmpty(name)) return false;
            return name.IndexOf("NVIDIA", StringComparison.OrdinalIgnoreCase) >= 0
                || name.IndexOf("GeForce", StringComparison.OrdinalIgnoreCase) >= 0
                || name.IndexOf("RTX", StringComparison.OrdinalIgnoreCase) >= 0
                || name.IndexOf("GTX", StringComparison.OrdinalIgnoreCase) >= 0
                || name.IndexOf("Radeon RX", StringComparison.OrdinalIgnoreCase) >= 0
                || name.IndexOf("Intel Arc", StringComparison.OrdinalIgnoreCase) >= 0;
        }

        private static void ReadPrimaryMonitorAndGpu(HardwareInfo hw)
        {
            try
            {
                string primaryAdapter = null;
                string primaryGpu = "";
                string firstAttached = null;
                string chosenDiscrete = "";
                string chosenPhysical = "";
                bool chosenDiscreteIsPrimary = false;
                bool chosenPhysicalIsPrimary = false;
                int devSize = Marshal.SizeOf(typeof(DISPLAY_DEVICE));

                for (uint i = 0; i < 32; i++)
                {
                    DISPLAY_DEVICE dd = new DISPLAY_DEVICE();
                    dd.cb = devSize;
                    if (!EnumDisplayDevices(null, i, ref dd, 0)) break;
                    bool isAttached = (dd.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP) != 0;
                    if (!isAttached) continue;

                    bool isPrimary = (dd.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE) != 0;
                    string gName = (dd.DeviceString ?? "").Trim();

                    if (isPrimary)
                    {
                        primaryAdapter = dd.DeviceName;
                        primaryGpu = gName;
                    }
                    if (firstAttached == null)
                    {
                        firstAttached = dd.DeviceName;
                    }

                    if (!IsVirtualGpuName(gName))
                    {
                        if (IsDiscreteGpuName(gName))
                        {
                            if (string.IsNullOrEmpty(chosenDiscrete) || (isPrimary && !chosenDiscreteIsPrimary))
                            {
                                chosenDiscrete = gName;
                                chosenDiscreteIsPrimary = isPrimary;
                            }
                        }
                        if (string.IsNullOrEmpty(chosenPhysical) || (isPrimary && !chosenPhysicalIsPrimary))
                        {
                            chosenPhysical = gName;
                            chosenPhysicalIsPrimary = isPrimary;
                        }
                    }
                }
                if (string.IsNullOrEmpty(primaryAdapter)) primaryAdapter = firstAttached;

                string gpuClean = "";
                if (!string.IsNullOrEmpty(chosenDiscrete)) gpuClean = chosenDiscrete;
                else if (!string.IsNullOrEmpty(chosenPhysical)) gpuClean = chosenPhysical;
                else if (!string.IsNullOrEmpty(primaryGpu) && !IsVirtualGpuName(primaryGpu)) gpuClean = primaryGpu;

                hw.gpu_name = gpuClean;
                hw.gpu_short = hw.gpu_name;

                DEVMODE dm = new DEVMODE();
                dm.dmSize = (short)Marshal.SizeOf(typeof(DEVMODE));
                bool gotMode = EnumDisplaySettingsEx(primaryAdapter, ENUM_CURRENT_SETTINGS, ref dm, 0);
                if (!gotMode && !string.IsNullOrEmpty(primaryAdapter))
                {
                    gotMode = EnumDisplaySettingsEx(null, ENUM_CURRENT_SETTINGS, ref dm, 0);
                }

                if (gotMode)
                {
                    hw.monitor_w = dm.dmPelsWidth;
                    hw.monitor_h = dm.dmPelsHeight;
                    hw.monitor_hz = dm.dmDisplayFrequency;
                }

                string hwId = "";
                if (!string.IsNullOrEmpty(primaryAdapter))
                {
                    for (uint j = 0; j < 16; j++)
                    {
                        DISPLAY_DEVICE mon = new DISPLAY_DEVICE();
                        mon.cb = devSize;
                        if (!EnumDisplayDevices(primaryAdapter, j, ref mon, 0)) break;
                        if ((mon.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP) == 0) continue;
                        string devId = mon.DeviceID ?? "";
                        if (!string.IsNullOrEmpty(devId))
                        {
                            string[] segs = devId.Split(new char[] { '\\', '#' }, StringSplitOptions.RemoveEmptyEntries);
                            if (segs.Length >= 2)
                            {
                                string candidate = segs[1];
                                string model = LookupMonitorModelByHwId(candidate);
                                if (!string.IsNullOrEmpty(model))
                                {
                                    hw.monitor_model = model;
                                    hwId = candidate;
                                    break;
                                }
                                if (string.IsNullOrEmpty(hwId)) hwId = candidate;
                            }
                        }
                    }
                }

                string resFull = (hw.monitor_w > 0 && hw.monitor_h > 0)
                    ? string.Format(Inv, "{0}×{1}", hw.monitor_w, hw.monitor_h)
                    : "";
                string modeFull = resFull;
                if (hw.monitor_hz > 0)
                {
                    modeFull = string.IsNullOrEmpty(modeFull)
                        ? (hw.monitor_hz.ToString(Inv) + " Hz")
                        : (modeFull + " @ " + hw.monitor_hz.ToString(Inv) + " Hz");
                }

                if (!string.IsNullOrEmpty(hw.monitor_model) && !string.IsNullOrEmpty(modeFull))
                    hw.monitor_full = hw.monitor_model + " · " + modeFull;
                else
                    hw.monitor_full = !string.IsNullOrEmpty(hw.monitor_model) ? hw.monitor_model : modeFull;

                string resShort = resFull;
                if (hw.monitor_w == 1920 && hw.monitor_h == 1080) resShort = "1080p";
                else if (hw.monitor_w == 2560 && hw.monitor_h == 1440) resShort = "2K";
                else if (hw.monitor_w == 3840 && hw.monitor_h == 2160) resShort = "4K";

                List<string> sp = new List<string>();
                if (!string.IsNullOrEmpty(hw.monitor_model)) sp.Add(hw.monitor_model);
                if (!string.IsNullOrEmpty(resShort)) sp.Add(resShort);
                if (hw.monitor_hz > 0) sp.Add(hw.monitor_hz.ToString(Inv) + "Hz");
                hw.monitor_short = string.Join(" ", sp.ToArray());
            }
            catch
            {
            }
        }
    }

    public class AppCore
    {
        public readonly StatsStore Store;
        private readonly object _lock = new object();

        public string LogDir;
        public string LogSource = "unconfigured";
        public SyncSummary LastSync = new SyncSummary();
        public HardwareInfo Hardware;
        public HardwareChange PendingHardwareChange;

        public AppCore(string statePath)
            : this(statePath, false)
        {
        }

        public AppCore(string statePath, bool deferInitialSync)
        {
            Store = new StatsStore(statePath);
            Hardware = SystemHardwareReader.ReadOnce();
            InitHardwareFingerprint();
            InitLogDir(deferInitialSync);
        }

        private void InitHardwareFingerprint()
        {
            try
            {
                JavaScriptSerializer ser = new JavaScriptSerializer();
                HardwareFingerprint cur = SystemHardwareReader.BuildFingerprint(Hardware);
                string curJson = ser.Serialize(cur);

                string prevJson = Store.GetSetting("last_hw_fp", null);
                if (string.IsNullOrEmpty(prevJson))
                {
                    Store.SetSetting("last_hw_fp", curJson);
                    PendingHardwareChange = null;
                    return;
                }

                HardwareFingerprint prev = ser.Deserialize<HardwareFingerprint>(prevJson);
                if (prev == null)
                {
                    Store.SetSetting("last_hw_fp", curJson);
                    PendingHardwareChange = null;
                    return;
                }

                List<string> diffs = new List<string>();
                bool hwChanged = false;
                bool osChanged = false;
                string singleTitle = null;

                string pCpu = (prev.cpu ?? "").Trim();
                string cCpu = (cur.cpu ?? "").Trim();
                if (!string.Equals(pCpu, cCpu, StringComparison.OrdinalIgnoreCase) && !string.IsNullOrEmpty(cCpu))
                {
                    diffs.Add("CPU: " + (string.IsNullOrEmpty(pCpu) ? "未知" : pCpu) + " → " + cCpu);
                    hwChanged = true;
                    singleTitle = "更换 CPU";
                }

                string pGpu = (prev.gpu ?? "").Trim();
                string cGpu = (cur.gpu ?? "").Trim();
                if (!string.IsNullOrEmpty(pGpu) && !string.Equals(pGpu, cGpu, StringComparison.OrdinalIgnoreCase) && !string.IsNullOrEmpty(cGpu))
                {
                    diffs.Add("显卡: " + pGpu + " → " + cGpu);
                    hwChanged = true;
                    singleTitle = "更换显卡";
                }

                string pRam = (prev.ram ?? "").Trim();
                string cRam = (cur.ram ?? "").Trim();
                if (!string.Equals(pRam, cRam, StringComparison.OrdinalIgnoreCase) && !string.IsNullOrEmpty(cRam))
                {
                    diffs.Add("内存: " + (string.IsNullOrEmpty(pRam) ? "未知" : pRam) + " → " + cRam);
                    hwChanged = true;
                    singleTitle = "调整内存配置";
                }

                string pBios = (prev.bios ?? "").Trim();
                string cBios = (cur.bios ?? "").Trim();
                if (!string.Equals(pBios, cBios, StringComparison.OrdinalIgnoreCase) && !string.IsNullOrEmpty(cBios))
                {
                    diffs.Add("BIOS: " + (string.IsNullOrEmpty(pBios) ? "未知" : pBios) + " → " + cBios);
                    hwChanged = true;
                    singleTitle = "BIOS 更新至 " + cBios;
                }

                string pOs = (prev.os ?? "").Trim();
                string cOs = (cur.os ?? "").Trim();
                if (!string.Equals(pOs, cOs, StringComparison.OrdinalIgnoreCase) && !string.IsNullOrEmpty(cOs))
                {
                    diffs.Add("系统: " + (string.IsNullOrEmpty(pOs) ? "未知" : pOs) + " → " + cOs);
                    osChanged = true;
                    singleTitle = "系统更新至 " + cOs;
                }

                if (diffs.Count == 0)
                {
                    if (string.IsNullOrEmpty(pGpu) && !string.IsNullOrEmpty(cGpu))
                    {
                        Store.SetSetting("last_hw_fp", curJson);
                    }
                    PendingHardwareChange = null;
                    return;
                }

                HardwareChange ch = new HardwareChange();
                ch.diffs = diffs;
                ch.summary = string.Join("；", diffs.ToArray());
                ch.suggested_category = hwChanged ? "硬件" : (osChanged ? "系统" : "其他");
                ch.suggested_title = (diffs.Count == 1 && !string.IsNullOrEmpty(singleTitle)) ? singleTitle : "主机配置变更";
                ch.suggested_note = "自动检测：" + ch.summary;
                ch.new_fp_json = curJson;
                PendingHardwareChange = ch;
            }
            catch
            {
                PendingHardwareChange = null;
            }
        }

        public Milestone AcceptHardwareChangeAsMilestone()
        {
            lock (_lock)
            {
                if (PendingHardwareChange == null) return null;
                HardwareChange ch = PendingHardwareChange;
                string ts = DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss", CultureInfo.InvariantCulture);
                Milestone ms = Store.AddMilestone(ts, ch.suggested_title, ch.suggested_category, ch.suggested_note, HardwareSnapshot.FromHardware(Hardware));
                if (!string.IsNullOrEmpty(ch.new_fp_json))
                {
                    Store.SetSetting("last_hw_fp", ch.new_fp_json);
                }
                PendingHardwareChange = null;
                return ms;
            }
        }

        public void DismissHardwareChange()
        {
            lock (_lock)
            {
                if (PendingHardwareChange == null) return;
                if (!string.IsNullOrEmpty(PendingHardwareChange.new_fp_json))
                {
                    Store.SetSetting("last_hw_fp", PendingHardwareChange.new_fp_json);
                }
                PendingHardwareChange = null;
            }
        }

        private void InitLogDir(bool deferInitialSync)
        {
            string saved = Store.GetSetting("log_dir", null);
            string savedSource = Store.GetSetting("log_source", "saved");
            if (!string.IsNullOrEmpty(saved))
            {
                ValidateResult v = LogDiscover.ValidateLogDir(saved);
                if (v.valid)
                {
                    LogDir = v.path;
                    LogSource = string.IsNullOrEmpty(savedSource) ? "saved" : savedSource;
                    if (!deferInitialSync) Sync(false);
                    return;
                }
            }

            DiscoverResult found = LogDiscover.DiscoverCsgoLogDir();
            if (!string.IsNullOrEmpty(found.path))
            {
                LogDir = found.path;
                LogSource = string.IsNullOrEmpty(found.source) ? "auto" : found.source;
                Store.SetSetting("log_dir", LogDir);
                Store.SetSetting("log_source", LogSource);
                if (!deferInitialSync) Sync(false);
            }
        }

        public SyncSummary Sync(bool force)
        {
            lock (_lock)
            {
                if (string.IsNullOrEmpty(LogDir))
                {
                    LastSync = new SyncSummary();
                    return LastSync;
                }
                bool needMigrate = !string.Equals(Store.GetSetting("schema_version", ""), "3", StringComparison.Ordinal);
                LastSync = Store.SyncLogDir(LogDir, force || needMigrate);
                if (needMigrate && LastSync.save_ok && LastSync.files_failed == 0)
                {
                    Store.SetSetting("schema_version", "3");
                }
                return LastSync;
            }
        }

        public bool SetLogDir(string rawPath, bool auto, out string error)
        {
            lock (_lock)
            {
                error = null;
                if (auto || string.IsNullOrEmpty(rawPath))
                {
                    DiscoverResult found = LogDiscover.DiscoverCsgoLogDir();
                    if (string.IsNullOrEmpty(found.path))
                    {
                        error = "未自动检测到 CS2 日志目录，请手动输入或浏览选择目录路径。";
                        return false;
                    }
                    LogDir = found.path;
                    LogSource = string.IsNullOrEmpty(found.source) ? "auto" : found.source;
                }
                else
                {
                    ValidateResult v = LogDiscover.ValidateLogDir(rawPath);
                    if (!v.valid)
                    {
                        error = string.IsNullOrEmpty(v.error) ? "目录无效或不存在。" : v.error;
                        return false;
                    }
                    LogDir = v.path;
                    LogSource = "manual";
                }

                Store.SetSetting("log_dir", LogDir);
                Store.SetSetting("log_source", LogSource);
                LastSync = Store.SyncLogDir(LogDir, false);
                return true;
            }
        }

        public LogDiagnostics GetLogDiagnostics()
        {
            LogDiagnostics diag = LogDiscover.InspectSteamLaunchOptions();
            string dir;
            lock (_lock)
            {
                dir = LogDir;
            }
            if (!string.IsNullOrEmpty(dir) && Directory.Exists(dir))
            {
                diag.pwa_log_count = LogDiscover.ListPwaLogs(dir).Count;
                string consolePath = Path.Combine(dir, "console.log");
                if (File.Exists(consolePath))
                {
                    try
                    {
                        FileInfo fi = new FileInfo(consolePath);
                        diag.has_console_log = true;
                        diag.console_log_path = consolePath;
                        diag.console_log_size_bytes = fi.Length;
                        diag.console_log_size_mb = Math.Round(fi.Length / (1024.0 * 1024.0), 2, MidpointRounding.AwayFromZero);
                    }
                    catch
                    {
                    }
                }
            }
            return diag;
        }

        public bool ClearConsoleLog(out string error)
        {
            lock (_lock)
            {
                error = null;
                if (string.IsNullOrEmpty(LogDir) || !Directory.Exists(LogDir))
                {
                    error = "当前未配置有效的 CS2 日志目录。";
                    return false;
                }
                string consolePath = Path.Combine(LogDir, "console.log");
                if (!File.Exists(consolePath))
                {
                    error = "未找到 console.log 文件。";
                    return false;
                }

                // Archive all matches safely into state.json before truncating.
                Sync(false);
                if (LastSync.files_failed > 0 || !LastSync.save_ok)
                {
                    error = "归档同步未完成，已取消清空以防丢失记录";
                    return false;
                }

                try
                {
                    using (FileStream fs = new FileStream(consolePath, FileMode.Open, FileAccess.ReadWrite, FileShare.None))
                    {
                        fs.SetLength(0);
                        fs.Flush(true);
                    }
                }
                catch (IOException)
                {
                    error = "CS2 正在运行并占用 console.log，请先关闭游戏再清空";
                    return false;
                }
                catch (UnauthorizedAccessException)
                {
                    error = "没有权限清理 console.log，请检查文件只读属性或权限。";
                    return false;
                }
                catch (Exception ex)
                {
                    error = "清理 console.log 失败：" + ex.Message;
                    return false;
                }

                Store.UpdateFileStatPreserveMatches(consolePath);
                return true;
            }
        }
    }

    public static class MatchPresentation
    {
        private static readonly CultureInfo Inv = CultureInfo.InvariantCulture;

        private static readonly Dictionary<string, string> MapNames = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase)
        {
            // 服役与经典竞技图
            { "de_dust2", "炙热沙城 II" },
            { "de_mirage", "荒漠迷城" },
            { "de_inferno", "炼狱小镇" },
            { "de_ancient", "远古遗迹" },
            { "de_ancient_night", "远古遗迹（夜）" },
            { "de_anubis", "阿努比斯" },
            { "de_nuke", "核子危机" },
            { "de_overpass", "死亡游乐园" },
            { "de_vertigo", "殒命大厦" },
            { "de_train", "列车停放站" },
            { "de_cache", "死城之谜" },
            { "de_cbble", "古堡激战" },
            { "de_canals", "运河水城" },
            { "de_tuscan", "托斯卡纳" },
            { "de_dust", "炙热沙城" },
            { "de_shortdust", "沙城激突" },
            { "de_shortnuke", "核子危机" },
            { "de_shorttrain", "短途列车" },
            { "de_lake", "湖畔激战" },
            { "de_bank", "金库危机" },
            { "de_safehouse", "安全处所" },
            { "de_stmarc", "圣马克镇" },
            { "de_sugarcane", "蔗糖工厂" },
            // 人质图
            { "cs_office", "办公室" },
            { "cs_italy", "意大利小镇" },
            { "cs_agency", "办公大楼" },
            { "cs_assault", "仓库突击" },
            { "cs_militia", "佣兵训练营" },
            { "cs_alpine", "阿尔卑斯" },
            { "cs_shelter", "动物收容所" },
            // 军备竞赛
            { "ar_baggage", "行李仓库" },
            { "ar_shoots", "山林小寨" },
            { "ar_shoots_night", "山林夜寨" },
            { "ar_pool_day", "泳池派对" },
            { "ar_monastery", "寒霜寺院" },
            { "ar_dizzy", "眩晕大厦" },
            { "ar_lunacy", "月之海" },
            // CS2 社区轮换与搭档图
            { "de_thera", "假日锡拉" },
            { "de_mills", "风情磨坊" },
            { "de_assembly", "装配车间" },
            { "de_memento", "婚礼会馆" },
            { "de_basalt", "冰火岛" },
            { "de_edin", "爱丁堡" },
            { "de_palais", "大皇宫" },
            { "de_whistle", "火车博物馆" },
            { "de_jura", "侏罗" },
            { "de_grail", "圣杯" },
            { "de_brewery", "酿酒厂" },
            { "de_dogtown", "多格镇" },
            { "de_palacio", "佩纳宫" },
            { "de_golden", "黄金之岛" },
            { "de_rooftop", "巅峰对决" },
            { "de_warden", "恶魔岛" },
            { "de_stronghold", "钢铁要塞" },
            { "de_poseidon", "波塞冬" },
            { "de_sanctum", "圣堂" },
            { "de_boulder", "岩峰修道院" },
            { "de_fachwerk", "木筋屋小镇" },
            { "de_debris", "残翼小镇" },
            { "de_eldorado", "黄金之城" },
            // 完美单挑与常见练枪图
            { "pwa_dust2_duels", "沙二单挑" },
            { "aim_map", "Aim 单挑" },
            { "aim_map2_go_pwa", "Aim 单挑" },
            { "aim_redline_fp", "红线单挑" },
            { "am_warehouse2_pwa", "仓库单挑" },
            { "aim_botz", "Aim Botz 练枪" },
            { "cs2_aim", "CS2 练枪" }
        };

        private static readonly Dictionary<string, string> ModeLabels = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase)
        {
            { "match_online", "联机长局" },
            { "short_online", "联机短局" },
            { "offline", "离线" }
        };

        private static readonly Dictionary<string, string> SourceLabels = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase)
        {
            { "registry+vdf+acf", "Steam 注册表自动定位" },
            { "registry+vdf", "Steam 库配置自动定位" },
            { "pwa_appdata", "完美平台配置定位" },
            { "pwa_config", "完美平台配置定位" },
            { "fixed_drive_scan", "磁盘常见路径自动定位" },
            { "drive_scan", "磁盘常见路径自动定位" },
            { "manual", "手动指定" },
            { "saved", "已保存路径" }
        };

        public static readonly Dictionary<string, string> VprofZhMap = new Dictionary<string, string>(StringComparer.Ordinal)
        {
            { "FrameTotal", "单帧总耗时" },
            { "Client Rendering", "画面渲染" },
            { "Frame Boundary", "帧同步等待" },
            { "Present_RenderDevice", "显卡提交画面" },
            { "Client Simulation", "游戏逻辑计算" },
            { "ClientSimulateFrame", "单帧逻辑" },
            { "PanoramaUI", "界面绘制" },
            { "HUD", "战局信息栏" },
            { "Prediction", "动作预测" },
            { "ClientSimulateTick", "Tick 计算" },
            { "SoundOperators", "音频处理" },
            { "FileSystem", "磁盘读取" }
        };

        public static readonly string[] VprofOrder = new string[]
        {
            "FrameTotal",
            "Client Rendering",
            "Frame Boundary",
            "Present_RenderDevice",
            "Client Simulation",
            "ClientSimulateFrame",
            "PanoramaUI",
            "HUD",
            "Prediction",
            "ClientSimulateTick",
            "SoundOperators",
            "FileSystem"
        };

        private static readonly Dictionary<string, string> SdrRegionMap = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase)
        {
            { "tgd", "广州" },
            { "can", "广州" },
            { "pwg", "广州" },
            { "sha", "上海" },
            { "pws", "上海" },
            { "tsn", "天津" },
            { "pwj", "天津" },
            { "pww", "武汉" },
            { "pwz", "浙江" },
            { "pwu", "华北" },
            { "hkg", "香港" },
            { "sgp", "新加坡" },
            { "tyo", "东京" },
            { "sel", "首尔" },
            { "fra", "法兰克福" },
            { "sto", "斯德哥尔摩" },
            { "vie", "维也纳" },
            { "iad", "弗吉尼亚" },
            { "lax", "洛杉矶" }
        };

        public static string SdrRegionLabel(string dc)
        {
            if (string.IsNullOrEmpty(dc)) return "";
            string key = dc.Trim();
            if (key.StartsWith("SDR:", StringComparison.OrdinalIgnoreCase))
            {
                key = key.Substring(4).Trim();
            }
            string lbl;
            return SdrRegionMap.TryGetValue(key, out lbl) ? lbl : "";
        }

        public static string MapZh(string code)
        {
            if (string.IsNullOrEmpty(code)) return "未知地图";
            string zh;
            return MapNames.TryGetValue(code, out zh) ? zh : code;
        }

        public static string ModeLabel(string mode)
        {
            if (string.IsNullOrEmpty(mode)) return "";
            string lbl;
            return ModeLabels.TryGetValue(mode, out lbl) ? lbl : mode;
        }

        public static string FormatModeWithSource(MatchRecord m)
        {
            if (m == null) return "";
            if (string.Equals(m.mode_tag, "offline", StringComparison.OrdinalIgnoreCase)) return "离线";
            bool isShort = string.Equals(m.mode_tag, "short_online", StringComparison.OrdinalIgnoreCase);
            string src = (m.source_tag ?? "").Trim().ToLowerInvariant();
            if (src == "sdr") return isShort ? "官匹短局" : "官匹长局";
            if (src == "pwa") return isShort ? "完美短局" : "完美长局";
            if (src == "console") return isShort ? "通用短局" : "通用长局";
            return ModeLabel(m.mode_tag);
        }

        public static string BuildShortTextSummary(MatchRecord m, HardwareInfo hw)
        {
            if (m == null) return "";
            List<string> headParts = new List<string>();
            headParts.Add(MapZh(m.map_name));
            if (!string.IsNullOrEmpty(m.ended_at))
            {
                headParts.Add(FmtShortTime(m.ended_at));
            }
            headParts.Add(FmtDur(m.valid_sec));
            string modeTxt = FormatModeWithSource(m);
            if (!string.IsNullOrEmpty(modeTxt)) headParts.Add(modeTxt);

            string fpsLine = string.Format(Inv, "帧数：平均 {0} / 1% Low {1} / 0.1% Low {2}",
                FmtNum(m.avg_fps, 0), FmtNum(m.p1_fps, 0), FmtNum(m.p01_fps_est, 0));
            if (m.p1_fps > 0 && m.p01_fps_est.HasValue)
            {
                int gap = (int)Math.Round(m.p1_fps - m.p01_fps_est.Value, 0, MidpointRounding.AwayFromZero);
                fpsLine += gap > 0
                    ? ("（落差 -" + gap.ToString(Inv) + "）")
                    : ("（+" + Math.Abs(gap).ToString(Inv) + "）");
            }

            StatusInfo st = GetShortStatus(m);
            string netLine;
            if (m.ping_p50.HasValue)
            {
                netLine = string.Format(Inv, "网络：延迟 {0} ms / 下载丢包 {1}% / 上传丢包 {2}% · 状态：{3}",
                    m.ping_p50.Value, FmtNum(m.dl_drop_pct, 2), FmtNum(m.ul_drop_pct, 2), st.Text);
            }
            else
            {
                netLine = (string.Equals(m.mode_tag, "offline", StringComparison.OrdinalIgnoreCase) ? "网络：离线" : "网络：无记录")
                    + " · 状态：" + st.Text;
            }

            List<string> lines = new List<string>();
            lines.Add(string.Join(" · ", headParts.ToArray()));
            lines.Add(fpsLine);
            lines.Add(netLine);
            if (hw != null && IsRecentMatch(m))
            {
                string sig = hw.BuildSignatureLine();
                if (!string.IsNullOrEmpty(sig)) lines.Add("主机：" + sig);
            }
            return string.Join("\r\n", lines.ToArray());
        }

        public static string SourceLabel(string source)
        {
            if (string.IsNullOrEmpty(source)) return "-";
            string lbl;
            return SourceLabels.TryGetValue(source, out lbl) ? lbl : source;
        }

        public static string VprofZh(string name)
        {
            if (string.IsNullOrEmpty(name)) return "";
            string zh;
            return VprofZhMap.TryGetValue(name, out zh) ? zh : name;
        }

        public static string FmtDur(int sec)
        {
            int m = sec / 60;
            int s = sec % 60;
            if (m <= 0) return string.Format(Inv, "{0}秒", s);
            return string.Format(Inv, "{0}分{1:D2}秒", m, s);
        }

        public static string FmtNum(double? v, int digits)
        {
            if (!v.HasValue || double.IsNaN(v.Value) || double.IsInfinity(v.Value)) return "-";
            return v.Value.ToString("F" + digits.ToString(Inv), Inv);
        }

        public static string FmtNumInt(int? v)
        {
            if (!v.HasValue) return "-";
            return v.Value.ToString(Inv);
        }

        public static string FmtShortTime(string iso)
        {
            if (string.IsNullOrEmpty(iso)) return "-";
            return iso.Length >= 16 ? iso.Substring(5, 11) : iso;
        }

        public static string FmtMilestoneTime(string s)
        {
            string norm = StatsStore.NormalizeMilestoneTime(s);
            if (string.IsNullOrEmpty(norm)) return "-";
            if (norm.Length >= 19 && norm.Substring(17, 2) != "00")
            {
                return norm.Substring(0, 19);
            }
            if (norm.Length >= 16)
            {
                return norm.Substring(0, 16);
            }
            return norm;
        }

        public static string FmtDisplayModeSimple(string mode)
        {
            if (string.IsNullOrEmpty(mode)) return "-";
            if (mode.IndexOf("FlipDiscard", StringComparison.Ordinal) >= 0) return "窗口翻转";
            if (mode.IndexOf("Discard", StringComparison.Ordinal) >= 0) return "独占全屏";
            return mode;
        }

        public static string FmtDisplayModeRaw(string mode)
        {
            if (string.IsNullOrEmpty(mode)) return "-";
            if (mode.IndexOf("FlipDiscard", StringComparison.Ordinal) >= 0) return "窗口翻转 (" + mode + ")";
            if (mode.IndexOf("Discard", StringComparison.Ordinal) >= 0) return "独占全屏 (" + mode + ")";
            return mode;
        }

        public static StatusInfo GetShortStatus(MatchRecord m)
        {
            StatusInfo info = new StatusInfo();
            if (m == null)
            {
                info.Text = "-";
                info.Level = "ok";
                return info;
            }

            List<string> tags = info.All;
            double? pres = m.present_1s50_ms;
            int gap = (m.p1_fps > 0 && m.p01_fps_est.HasValue) ? (int)Math.Round(m.p1_fps - m.p01_fps_est.Value, 0, MidpointRounding.AwayFromZero) : 0;
            double dlDrop = m.dl_drop_pct ?? 0.0;
            double ulDrop = m.ul_drop_pct ?? 0.0;
            double dlOoo = m.dl_ooo_pct ?? 0.0;
            double? jit = m.dl_jitter_lt1_pct;

            if (pres.HasValue && pres.Value >= 1.2) tags.Add("画面提交慢");
            if (gap >= 80) tags.Add("低帧卡顿");
            if (ulDrop >= 0.5 && dlDrop >= 0.5) tags.Add("双向丢包");
            else if (ulDrop >= 0.5) tags.Add("上传丢包");
            else if (dlDrop >= 0.5) tags.Add("下载丢包");
            if (dlOoo >= 2.0) tags.Add("网络乱序");
            if (jit.HasValue && jit.Value < 95.0) tags.Add("网络抖动");

            if (tags.Count == 0)
            {
                info.Text = "正常";
                info.Level = "ok";
                return info;
            }

            bool isBad = (pres.HasValue && pres.Value >= 1.5)
                || gap >= 100
                || ulDrop >= 1.0
                || dlDrop >= 1.0;

            if (tags.Count > 2)
            {
                info.Text = tags[0] + " · " + tags[1] + " +" + (tags.Count - 2).ToString(Inv);
            }
            else
            {
                info.Text = string.Join(" · ", tags.ToArray());
            }
            info.Level = isBad ? "bad" : "warn";
            return info;
        }

        public static string GetPlainAlertLine(MatchRecord m)
        {
            if (m == null) return "";
            List<string> parts = new List<string>();
            double? pres = m.present_1s50_ms;
            int gap = (m.p1_fps > 0 && m.p01_fps_est.HasValue) ? (int)Math.Round(m.p1_fps - m.p01_fps_est.Value, 0, MidpointRounding.AwayFromZero) : 0;
            double dlDrop = m.dl_drop_pct ?? 0.0;
            double ulDrop = m.ul_drop_pct ?? 0.0;
            double dlOoo = m.dl_ooo_pct ?? 0.0;
            double? jit = m.dl_jitter_lt1_pct;

            if (pres.HasValue && pres.Value >= 1.2)
            {
                parts.Add(string.Format(Inv, "显卡提交画面偏慢 ({0:F2} ms，常见原因为后台监控或悬浮窗干扰)", pres.Value));
            }
            else if (gap >= 80)
            {
                parts.Add(string.Format(Inv, "0.1% Low 明显偏低（较 1% Low 落差 {0} 帧）", gap));
            }
            if (ulDrop >= 0.5) parts.Add(string.Format(Inv, "上传丢包 {0:F2}%", ulDrop));
            if (dlDrop >= 0.5) parts.Add(string.Format(Inv, "下载丢包 {0:F2}%", dlDrop));
            if (dlOoo >= 2.0) parts.Add(string.Format(Inv, "网络乱序 {0:F2}%", dlOoo));
            if (jit.HasValue && jit.Value < 95.0) parts.Add(string.Format(Inv, "网络抖动偏大（1ms 内仅 {0:F1}%）", jit.Value));

            return string.Join("；", parts.ToArray());
        }

        public static string BuildAiPrompt(MatchRecord m)
        {
            return BuildAiPrompt(m, null);
        }

        public static string BuildAiPrompt(MatchRecord m, HardwareInfo hw)
        {
            if (m == null) return "";
            int? gap = (m.p1_fps > 0 && m.p01_fps_est.HasValue)
                ? (int?)Math.Round(m.p1_fps - m.p01_fps_est.Value, 0, MidpointRounding.AwayFromZero)
                : null;
            double? pres = m.present_1s50_ms;
            double dlDrop = m.dl_drop_pct ?? 0.0;
            double ulDrop = m.ul_drop_pct ?? 0.0;
            double dlOoo = m.dl_ooo_pct ?? 0.0;
            double? jit = m.dl_jitter_lt1_pct;

            List<string> issues = new List<string>();
            List<string> checks = new List<string>();

            if (pres.HasValue && pres.Value >= 1.2)
            {
                issues.Add(string.Format(Inv, "显卡画面提交耗时偏高（Present_RenderDevice 1s max P50 = {0:F2} ms，正常应 < 1.0 ms）", pres.Value));
                checks.Add("1. 优先排查是否存在每秒 1 次轮询硬件传感器的后台程序（如游戏加加 HwMonitor64.exe、MSI Afterburner/RTSS 传感器监控、AIDA64、主板 RGB 控制软件等）在抢占显卡驱动锁或 SMBus。");
                checks.Add("2. 检查游戏内悬浮窗/录屏覆盖层（AMD DVR、GeForce Overlay、Steam/完美悬浮窗、Discord Overlay）以及显卡驱动版本和全屏优化/MPO 状态。");
                checks.Add("3. 如你在我本机有命令权限，请做 100ms 间隔进程突发采样或短暂关闭疑似监控进程，再对比下一局日志的 Present_RenderDevice 1s max P50 验证是否降回 1.0 ms 以内。");
            }

            if (gap.HasValue && gap.Value >= 80 && !(pres.HasValue && pres.Value >= 1.2))
            {
                issues.Add(string.Format(Inv, "0.1% Low 明显低于 1% Low（1% Low {0} vs 0.1% Low {1}，落差 {2} 帧）",
                    FmtNum(m.p1_fps, 0), FmtNum(m.p01_fps_est, 0), gap.Value));
                checks.Add("1. 对照下方 VProf 子系统拆解表，定位哪一项的 1s max P50 / P95 异常抬高（渲染、游戏逻辑、UI 还是磁盘读取）。");
                checks.Add("2. 检查后台周期性进程抢占、CPU 电源计划/核心调度、显卡着色器缓存、虚拟内存或磁盘占用尖峰。");
            }

            if (ulDrop >= 0.5)
            {
                issues.Add(string.Format(Inv, "上传方向（本机→服务器）丢包 {0:F2}%", ulDrop));
                checks.Add("1. 上传丢包通常来自本机宽带上行或本地网卡/路由器侧：检查是否有后台上传占用（云盘同步、P2P/BT、视频上传）、Wi-Fi 干扰或路由器上行拥塞（Bufferbloat）。");
                checks.Add("2. 检查网卡节能（EEE）、流控（Flow Control）、中断节流及加速器/代理的上行链路。");
            }

            if (dlDrop >= 0.5 || dlOoo >= 2.0 || (jit.HasValue && jit.Value < 95.0))
            {
                List<string> netDesc = new List<string>();
                if (dlDrop >= 0.5) netDesc.Add(string.Format(Inv, "下载丢包 {0:F2}%", dlDrop));
                if (dlOoo >= 2.0) netDesc.Add(string.Format(Inv, "下载乱序 {0:F2}%", dlOoo));
                if (jit.HasValue && jit.Value < 95.0) netDesc.Add(string.Format(Inv, "<1ms 抖动占比仅 {0:F1}%", jit.Value));
                issues.Add("下载/线路网络异常（" + string.Join("，", netDesc.ToArray()) + "）");
                checks.Add(string.Format(Inv, "1. 检查本机到服务器 {0} 的路由跳数、延迟抖动和丢包（可用 ping / pathping / mtr 实测）。",
                    string.IsNullOrEmpty(m.server_ip) ? "(见下方)" : m.server_ip));
                checks.Add("2. 排查是否使用 Wi-Fi、双网卡/虚拟网卡冲突、加速器节点拥堵或运营商跨网路由乱序。");
            }

            if (issues.Count == 0)
            {
                issues.Add("本局帧数与网络指标整体正常，帮我复核是否还有进一步降低延迟或提升稳定性的空间。");
                checks.Add("请先基于下方实测数据确认无瓶颈，再给少量有实测依据的检查项，不要推荐玄学优化或盲目修改游戏画质。");
            }

            StringBuilder vprofSb = new StringBuilder();
            List<VProfDetail> vlist = m.vprof_details != null
                ? m.vprof_details.OrderByDescending(v => v.avg_ms).ThenBy(v => v.metric_name ?? "", StringComparer.Ordinal).ToList()
                : new List<VProfDetail>();
            for (int i = 0; i < vlist.Count; i++)
            {
                VProfDetail r = vlist[i];
                if (i > 0) vprofSb.Append("\n");
                vprofSb.Append(string.Format(Inv, "| {0} ({1}) | {2} | {3} | {4} | {5} |",
                    r.metric_name,
                    VprofZh(r.metric_name),
                    FmtNum(r.avg_ms, 2),
                    FmtNum(r.p99_ms, 2),
                    FmtNum(r.max1s_p50_ms, 2),
                    FmtNum(r.max1s_p95_ms, 2)));
            }

            string resStr = (m.res_w.HasValue && m.res_h.HasValue)
                ? string.Format(Inv, "{0}x{1} {2}", m.res_w.Value, m.res_h.Value, m.msaa ?? "")
                : "-";
            string gapDesc = gap.HasValue
                ? ("，较 1% Low 差 " + (gap.Value > 0 ? "-" + gap.Value.ToString(Inv) : "+" + Math.Abs(gap.Value).ToString(Inv)) + " 帧")
                : "";
            string modeLbl = ModeLabel(m.mode_tag);

            List<string> lines = new List<string>();
            string srcTag = (m.source_tag ?? "").Trim().ToLowerInvariant();
            string srcDesc = srcTag == "pwa"
                ? "CS2（完美世界竞技平台）"
                : srcTag == "sdr"
                    ? "CS2（官方匹配 / SDR）"
                    : "CS2";
            lines.Add("请帮我分析这局 " + srcDesc + " 的性能与网络日志数据，直接定位最可能的原因并给出可验证的排查步骤（不要给空泛建议，不要盲目建议重装系统或修改我游戏内分辨率/画质设置）。");
            lines.Add("");
            lines.Add("## 本局发现的问题");
            for (int i = 0; i < issues.Count; i++) lines.Add("- " + issues[i]);
            lines.Add("");
            lines.Add("## 对局与环境信息");
            lines.Add(string.Format(Inv, "- 时间：{0} | 地图：{1} ({2}) | 时长：{3} ({4})",
                string.IsNullOrEmpty(m.ended_at) ? "-" : m.ended_at,
                MapZh(m.map_name),
                string.IsNullOrEmpty(m.map_name) ? "-" : m.map_name,
                FmtDur(m.valid_sec),
                string.IsNullOrEmpty(modeLbl) ? "-" : modeLbl));
            lines.Add(string.Format(Inv, "- 有效帧数：{0}（排除菜单/加载帧 {1}）", m.total_frames, m.excluded_frames));
            lines.Add(string.Format(Inv, "- 显卡与驱动：{0} / {1}",
                string.IsNullOrEmpty(m.gpu_name) ? "-" : m.gpu_name,
                string.IsNullOrEmpty(m.driver_ver) ? "-" : m.driver_ver));
            lines.Add("- 分辨率与抗锯齿：" + resStr);
            lines.Add("- DX11 显示交换链：" + (string.IsNullOrEmpty(m.swapchain_mode) ? "-" : m.swapchain_mode));
            lines.Add("- 启动时可用虚拟内存：" + (m.pagefile_free_mb.HasValue ? (m.pagefile_free_mb.Value.ToString(Inv) + " MB") : "-"));
            lines.Add("- 启动项：" + (string.IsNullOrEmpty(m.cmdline) ? "-" : m.cmdline));
            if (hw != null)
            {
                lines.Add("");
                lines.Add("## 当前主机配置（供参考，非历史局快照）");
                if (!string.IsNullOrEmpty(hw.cpu_full) || !string.IsNullOrEmpty(hw.cpu_short))
                    lines.Add("- 处理器：" + (!string.IsNullOrEmpty(hw.cpu_full) ? hw.cpu_full : hw.cpu_short));
                if (!string.IsNullOrEmpty(hw.gpu_name))
                    lines.Add("- 显卡：" + hw.gpu_name);
                if (!string.IsNullOrEmpty(hw.board_summary) || !string.IsNullOrEmpty(hw.bios_summary))
                    lines.Add(string.Format(Inv, "- 主板与 BIOS：{0} / BIOS {1}",
                        string.IsNullOrEmpty(hw.board_summary) ? "-" : hw.board_summary,
                        string.IsNullOrEmpty(hw.bios_summary) ? "-" : hw.bios_summary));
                if (!string.IsNullOrEmpty(hw.ram_full))
                {
                    string memLine = "- 内存：" + hw.ram_full;
                    if (!string.IsNullOrEmpty(hw.ram_part)) memLine += "（模组 " + hw.ram_part + "）";
                    lines.Add(memLine);
                }
                if (!string.IsNullOrEmpty(hw.os_full))
                    lines.Add("- 操作系统：" + hw.os_full);
                if (!string.IsNullOrEmpty(hw.monitor_full))
                    lines.Add("- 主显示器：" + hw.monitor_full);
            }
            lines.Add("");
            lines.Add("## 核心帧数指标");
            lines.Add(string.Format(Inv, "- 平均帧 (Avg FPS)：{0}（平均帧时间 {1} ms）", FmtNum(m.avg_fps, 1), FmtNum(m.frame_avg_ms, 2)));
            lines.Add(string.Format(Inv, "- 1% Low (P1 FPS)：{0}（P99 帧时间 {1} ms）", FmtNum(m.p1_fps, 1), FmtNum(m.frame_p99_ms, 2)));
            lines.Add(string.Format(Inv, "- 0.1% Low（按日志 1s max P50 换算）：{0}（{1} ms{2}）",
                FmtNum(m.p01_fps_est, 1), FmtNum(m.frame_1s50_ms, 2), gapDesc));
            lines.Add(string.Format(Inv, "- 偶发卡顿低帧（按日志 1s max P95 换算）：{0}（{1} ms）",
                FmtNum(m.spike_p95_fps, 1), FmtNum(m.frame_1s95_ms, 2)));
            lines.Add("");
            lines.Add("## VProf 子系统耗时拆解 (ms)");
            lines.Add("| 子系统 | Avg | P99 | 1s max P50 | 1s max P95 |");
            lines.Add("| :--- | ---: | ---: | ---: | ---: |");
            lines.Add(vprofSb.Length > 0 ? vprofSb.ToString() : "| 无数据 | - | - | - | - |");
            lines.Add("");
            lines.Add("## 双向网络统计");
            lines.Add("- 对局服务器：" + (string.IsNullOrEmpty(m.server_ip) ? "离线/无" : m.server_ip));
            lines.Add(string.Format(Inv, "- 延迟分布：P50 {0} ms / P95 {1} ms / P98 {2} ms",
                FmtNumInt(m.ping_p50), FmtNumInt(m.ping_p95), FmtNumInt(m.ping_p98)));
            lines.Add(string.Format(Inv, "- 下载（服务器→本机）：丢包 {0}% | 乱序 {1}% | <1ms 抖动占比 {2}%",
                FmtNum(m.dl_drop_pct, 2), FmtNum(m.dl_ooo_pct, 2), FmtNum(m.dl_jitter_lt1_pct, 1)));
            lines.Add(string.Format(Inv, "- 上传（本机→服务器）：丢包 {0}% | 乱序 {1}% | <1ms 抖动占比 {2}%",
                FmtNum(m.ul_drop_pct, 2), FmtNum(m.ul_ooo_pct, 2), FmtNum(m.ul_jitter_lt1_pct, 1)));
            lines.Add(string.Format(Inv, "- 连接质量 P50 / P5：{0}% / {1}%", FmtNumInt(m.quality_p50), FmtNumInt(m.quality_p5)));
            lines.Add("");
            lines.Add("## 建议优先核查方向");
            for (int i = 0; i < checks.Count; i++) lines.Add(checks[i]);

            return string.Join("\n", lines.ToArray());
        }

        private static FontFamily ResolveCardFontFamily()
        {
            string[] preferred = new string[] { "Microsoft YaHei", "Microsoft YaHei UI", "Segoe UI" };
            using (InstalledFontCollection fc = new InstalledFontCollection())
            {
                FontFamily[] families = fc.Families;
                for (int p = 0; p < preferred.Length; p++)
                {
                    for (int i = 0; i < families.Length; i++)
                    {
                        if (string.Equals(families[i].Name, preferred[p], StringComparison.OrdinalIgnoreCase))
                        {
                            return new FontFamily(preferred[p]);
                        }
                    }
                }
            }
            return FontFamily.GenericSansSerif;
        }

        public static void ExportMatchPng(MatchRecord m, string outputPath)
        {
            ExportMatchPng(m, outputPath, false, null);
        }

        public static void ExportMatchPng(MatchRecord m, string outputPath, bool isLight)
        {
            ExportMatchPng(m, outputPath, isLight, null);
        }

        public static bool IsRecentMatch(MatchRecord m)
        {
            if (m == null || string.IsNullOrEmpty(m.ended_at)) return false;
            DateTime ended;
            if (!DateTime.TryParseExact(m.ended_at, "yyyy-MM-dd HH:mm:ss", Inv, DateTimeStyles.None, out ended) &&
                !DateTime.TryParse(m.ended_at, Inv, DateTimeStyles.None, out ended))
            {
                return false;
            }
            double days = (DateTime.Now - ended).TotalDays;
            return days <= 7.0 && days >= -2.0;
        }

        private static GraphicsPath CreateRoundedRectPath(float x, float y, float w, float h, float r)
        {
            GraphicsPath path = new GraphicsPath();
            float d = r * 2f;
            if (d > w) d = w;
            if (d > h) d = h;
            if (d <= 0.1f)
            {
                path.AddRectangle(new RectangleF(x, y, w, h));
                return path;
            }
            path.AddArc(x, y, d, d, 180f, 90f);
            path.AddArc(x + w - d, y, d, d, 270f, 90f);
            path.AddArc(x + w - d, y + h - d, d, d, 0f, 90f);
            path.AddArc(x, y + h - d, d, d, 90f, 90f);
            path.CloseFigure();
            return path;
        }

        private static void DrawCardLogo(Graphics g, float x, float y, float size)
        {
            using (GraphicsPath sq = CreateRoundedRectPath(x, y, size, size, size * 0.22f))
            using (Brush bg = new SolidBrush(Color.FromArgb(14, 18, 26)))
            using (Pen rim = new Pen(Color.FromArgb(46, 58, 76), 1f))
            {
                g.FillPath(bg, sq);
                g.DrawPath(rim, sq);
            }
            float bw = size * 0.16f;
            float gap = size * 0.09f;
            float totalW = bw * 3f + gap * 2f;
            float x0 = x + (size - totalW) * 0.5f;
            float bottom = y + size * 0.77f;
            float br = Math.Max(1f, size * 0.04f);

            using (Brush b1 = new SolidBrush(Color.FromArgb(52, 211, 153)))
            using (Brush b2 = new SolidBrush(Color.FromArgb(88, 166, 255)))
            using (Brush b3 = new SolidBrush(Color.FromArgb(229, 169, 60)))
            using (Brush bLine = new SolidBrush(Color.FromArgb(72, 86, 108)))
            {
                using (GraphicsPath p1 = CreateRoundedRectPath(x0, bottom - size * 0.26f, bw, size * 0.26f, br)) g.FillPath(b1, p1);
                using (GraphicsPath p2 = CreateRoundedRectPath(x0 + bw + gap, bottom - size * 0.40f, bw, size * 0.40f, br)) g.FillPath(b2, p2);
                using (GraphicsPath p3 = CreateRoundedRectPath(x0 + (bw + gap) * 2f, bottom - size * 0.54f, bw, size * 0.54f, br)) g.FillPath(b3, p3);
                g.FillRectangle(bLine, x0 - 1f, bottom + size * 0.05f, totalW + 2f, Math.Max(1.2f, size * 0.04f));
            }
        }

        public static void ExportMatchPng(MatchRecord m, string outputPath, bool isLight, HardwareInfo hw)
        {
            if (m == null) throw new ArgumentNullException("m");
            bool showHost = (hw != null && IsRecentMatch(m));
            const int w = 1240;
            int h = showHost ? 700 : 520;
            const float scale = 2.0f;

            using (Bitmap bmp = new Bitmap((int)(w * scale), (int)(h * scale), PixelFormat.Format32bppArgb))
            {
                bmp.SetResolution(96f * scale, 96f * scale);
                using (Graphics g = Graphics.FromImage(bmp))
                {
                    g.SmoothingMode = SmoothingMode.AntiAlias;
                    g.InterpolationMode = InterpolationMode.HighQualityBicubic;
                    g.PixelOffsetMode = PixelOffsetMode.HighQuality;
                    g.TextRenderingHint = TextRenderingHint.AntiAliasGridFit;
                    g.ScaleTransform(scale, scale);

                    Color bg = isLight ? Color.FromArgb(244, 246, 249) : Color.FromArgb(12, 15, 20);
                    Color surface = isLight ? Color.FromArgb(255, 255, 255) : Color.FromArgb(19, 23, 32);
                    Color borderOuter = isLight ? Color.FromArgb(214, 221, 232) : Color.FromArgb(34, 42, 56);
                    Color borderInner = isLight ? Color.FromArgb(226, 232, 240) : Color.FromArgb(30, 37, 50);
                    Color textPrimary = isLight ? Color.FromArgb(17, 24, 39) : Color.FromArgb(236, 239, 244);
                    Color textSec = isLight ? Color.FromArgb(75, 85, 99) : Color.FromArgb(154, 165, 184);
                    Color textMuted = isLight ? Color.FromArgb(107, 114, 128) : Color.FromArgb(124, 136, 156);
                    Color accent = isLight ? Color.FromArgb(179, 107, 0) : Color.FromArgb(229, 169, 60);
                    Color blue = isLight ? Color.FromArgb(29, 111, 226) : Color.FromArgb(88, 166, 255);
                    Color ok = isLight ? Color.FromArgb(13, 148, 98) : Color.FromArgb(52, 211, 153);
                    Color warn = isLight ? Color.FromArgb(184, 107, 0) : Color.FromArgb(245, 158, 11);
                    Color bad = isLight ? Color.FromArgb(220, 38, 38) : Color.FromArgb(248, 113, 113);

                    g.Clear(bg);
                    using (GraphicsPath outerPath = CreateRoundedRectPath(20.5f, 20.5f, w - 41f, h - 41f, 10f))
                    {
                        if (isLight)
                        {
                            using (Brush bOuterFill = new SolidBrush(Color.FromArgb(248, 250, 252)))
                            {
                                g.FillPath(bOuterFill, outerPath);
                            }
                        }
                        using (Pen pOuter = new Pen(borderOuter, 1f))
                        {
                            g.DrawPath(pOuter, outerPath);
                        }
                    }

                    const float margin = 56f;
                    const float contentW = w - margin * 2f; // 1128px

                    using (FontFamily ff = ResolveCardFontFamily())
                    using (Font fBrand = new Font(ff, 14f, System.Drawing.FontStyle.Bold, GraphicsUnit.Pixel))
                    using (Font fTitle = new Font(ff, 34f, System.Drawing.FontStyle.Bold, GraphicsUnit.Pixel))
                    using (Font fMapCode = new Font(ff, 15f, System.Drawing.FontStyle.Regular, GraphicsUnit.Pixel))
                    using (Font fSub = new Font(ff, 15f, System.Drawing.FontStyle.Regular, GraphicsUnit.Pixel))
                    using (Font fLabel = new Font(ff, 14f, System.Drawing.FontStyle.Regular, GraphicsUnit.Pixel))
                    using (Font fSecHead = new Font(ff, 14f, System.Drawing.FontStyle.Bold, GraphicsUnit.Pixel))
                    using (Font fKpi = new Font(ff, 52f, System.Drawing.FontStyle.Bold, GraphicsUnit.Pixel))
                    using (Font fVal = new Font(ff, 15f, System.Drawing.FontStyle.Regular, GraphicsUnit.Pixel))
                    using (Font fSmall = new Font(ff, 13f, System.Drawing.FontStyle.Regular, GraphicsUnit.Pixel))
                    using (Font fStatus = new Font(ff, 15f, System.Drawing.FontStyle.Bold, GraphicsUnit.Pixel))
                    using (Brush bSurface = new SolidBrush(surface))
                    using (Brush bAccent = new SolidBrush(accent))
                    using (Brush bPrimary = new SolidBrush(textPrimary))
                    using (Brush bSec = new SolidBrush(textSec))
                    using (Brush bMuted = new SolidBrush(textMuted))
                    using (Brush bBlue = new SolidBrush(blue))
                    using (Brush bOk = new SolidBrush(ok))
                    using (Brush bWarn = new SolidBrush(warn))
                    using (Brush bBad = new SolidBrush(bad))
                    using (Pen pDivider = new Pen(borderInner, 1f))
                    using (Pen pCardBorder = new Pen(borderOuter, 1f))
                    using (StringFormat sf = new StringFormat(StringFormat.GenericTypographic))
                    using (StringFormat sfClip = new StringFormat(StringFormat.GenericTypographic))
                    using (StringFormat sfRight = new StringFormat(StringFormat.GenericTypographic))
                    {
                        sf.FormatFlags |= StringFormatFlags.NoWrap;
                        sfClip.FormatFlags |= StringFormatFlags.NoWrap;
                        sfClip.Trimming = StringTrimming.EllipsisCharacter;
                        sfRight.FormatFlags |= StringFormatFlags.NoWrap;
                        sfRight.Alignment = StringAlignment.Far;
                        sfRight.Trimming = StringTrimming.EllipsisCharacter;

                        // Zone 1: Header
                        DrawCardLogo(g, margin, 48f, 22f);
                        g.DrawString("CS2LOG", fBrand, bAccent, margin + 30f, 51f, sf);

                        string mapTitle = MapZh(m.map_name);
                        g.DrawString(mapTitle, fTitle, bPrimary, margin, 80f, sf);
                        if (!string.IsNullOrEmpty(m.map_name) && m.map_name != mapTitle)
                        {
                            SizeF titleSize = g.MeasureString(mapTitle, fTitle, 600, sf);
                            g.DrawString(m.map_name, fMapCode, bMuted, margin + titleSize.Width + 12f, 96f, sf);
                        }

                        List<string> subParts = new List<string>();
                        if (!string.IsNullOrEmpty(m.ended_at)) subParts.Add(m.ended_at.Length >= 16 ? m.ended_at.Substring(0, 16) : m.ended_at);
                        subParts.Add(FmtDur(m.valid_sec));
                        string ml = FormatModeWithSource(m);
                        if (!string.IsNullOrEmpty(ml)) subParts.Add(ml);
                        g.DrawString(string.Join("  ·  ", subParts.ToArray()), fSub, bSec, margin, 126f, sf);

                        // Top-right match status
                        StatusInfo st = GetShortStatus(m);
                        string statusLine;
                        Brush statusBrush;
                        if (st.Level != "ok")
                        {
                            statusLine = "状态：" + string.Join(" · ", st.All.Count > 0 ? st.All.ToArray() : new string[] { st.Text });
                            statusBrush = st.Level == "bad" ? bBad : bWarn;
                        }
                        else
                        {
                            statusLine = "状态：正常";
                            statusBrush = bOk;
                        }
                        g.DrawString(statusLine, fStatus, statusBrush, new RectangleF(margin + 460f, 92f, contentW - 460f, 26f), sfRight);

                        // Zone 2: 4-Column KPI Surface Panel
                        float kpiY = 166f;
                        float kpiH = 152f;
                        using (GraphicsPath kpiPath = CreateRoundedRectPath(margin, kpiY, contentW, kpiH, 8f))
                        {
                            g.FillPath(bSurface, kpiPath);
                            g.DrawPath(pCardBorder, kpiPath);
                        }

                        int? gapVal = (m.p1_fps > 0 && m.p01_fps_est.HasValue)
                            ? (int?)Math.Round(m.p1_fps - m.p01_fps_est.Value, 0, MidpointRounding.AwayFromZero)
                            : null;
                        double maxDrop = Math.Max(m.dl_drop_pct ?? 0.0, m.ul_drop_pct ?? 0.0);

                        string[] kLabels = new string[] { "平均帧", "1% Low", "0.1% Low", "延迟 / 丢包" };
                        string[] kVals = new string[]
                        {
                            FmtNum(m.avg_fps, 0),
                            FmtNum(m.p1_fps, 0),
                            FmtNum(m.p01_fps_est, 0),
                            m.ping_p50.HasValue ? (m.ping_p50.Value.ToString(Inv) + " ms") : "离线"
                        };
                        string[] kSubs = new string[]
                        {
                            m.frame_avg_ms.HasValue ? ("帧时间 " + FmtNum(m.frame_avg_ms, 2) + " ms") : "",
                            m.frame_p99_ms.HasValue ? ("慢帧线 " + FmtNum(m.frame_p99_ms, 2) + " ms") : "",
                            gapVal.HasValue ? (gapVal.Value > 0 ? ("较 1% Low 低 " + gapVal.Value.ToString(Inv)) : ("较 1% Low 高 " + Math.Abs(gapVal.Value).ToString(Inv))) : "",
                            m.ping_p50.HasValue ? string.Format(Inv, "丢包 {0:F2}% · 稳定率 {1}%", maxDrop, FmtNum(m.dl_jitter_lt1_pct, 1)) : "本地对局"
                        };
                        Brush[] kBrushes = new Brush[]
                        {
                            bPrimary,
                            bBlue,
                            (gapVal.HasValue && gapVal.Value >= 100) ? bBad : (gapVal.HasValue && gapVal.Value >= 80) ? bWarn : bOk,
                            bPrimary
                        };

                        float col4W = contentW / 4f; // 282px
                        for (int idx = 0; idx < 4; idx++)
                        {
                            float cx = margin + idx * col4W;
                            if (idx > 0)
                            {
                                g.DrawLine(pDivider, cx, kpiY + 18f, cx, kpiY + kpiH - 18f);
                            }
                            float tx = cx + 24f;
                            float tw = col4W - 36f;
                            g.DrawString(kLabels[idx], fLabel, bSec, new RectangleF(tx, kpiY + 22f, tw, 22f), sfClip);
                            g.DrawString(kVals[idx], fKpi, kBrushes[idx], new RectangleF(tx, kpiY + 46f, tw, 62f), sfClip);
                            g.DrawString(kSubs[idx], fSmall, bMuted, new RectangleF(tx, kpiY + 114f, tw, 22f), sfClip);
                        }

                        // Zone 3: 3-Column Match Details Row (exact 3-col grid)
                        float col3Gap = 24f;
                        float col3W = (contentW - col3Gap * 2f) / 3f; // 360px
                        float z3Y = 344f;

                        string resText = (m.res_w.HasValue && m.res_h.HasValue)
                            ? string.Format(Inv, "{0}×{1} {2}", m.res_w.Value, m.res_h.Value, m.msaa ?? "").Trim()
                            : "-";
                        string screenSummary = resText + " · " + FmtDisplayModeSimple(m.swapchain_mode);
                        string netDetail = m.ping_p50.HasValue
                            ? string.Format(Inv, "通常 {0} / 峰值 {1} ms · 上传丢包 {2:F2}%",
                                m.ping_p50.Value,
                                m.ping_p98.HasValue ? m.ping_p98.Value : (m.ping_p95.HasValue ? m.ping_p95.Value : m.ping_p50.Value),
                                m.ul_drop_pct ?? 0.0)
                            : "无联机网络记录";
                        string presDrv = string.Format(Inv, "{0} ms · 驱动 {1}",
                            m.present_1s50_ms.HasValue ? FmtNum(m.present_1s50_ms, 2) : "-",
                            string.IsNullOrEmpty(m.driver_ver) ? "-" : m.driver_ver);

                        string[] z3Keys;
                        string[] z3Vals;
                        if (showHost)
                        {
                            z3Keys = new string[] { "画面", "网络详情", "显卡提交 / 驱动" };
                            z3Vals = new string[] { screenSummary, netDetail, presDrv };
                        }
                        else
                        {
                            z3Keys = new string[] { "本局显卡", "画面", "网络与提交" };
                            z3Vals = new string[]
                            {
                                (string.IsNullOrEmpty(m.gpu_name) ? "-" : m.gpu_name) + (string.IsNullOrEmpty(m.driver_ver) ? "" : (" · " + m.driver_ver)),
                                screenSummary,
                                "显卡提交 " + (m.present_1s50_ms.HasValue ? (FmtNum(m.present_1s50_ms, 2) + " ms") : "-") + (m.ping_p50.HasValue ? string.Format(Inv, " · 上传丢包 {0:F2}%", m.ul_drop_pct ?? 0.0) : "")
                            };
                        }

                        for (int c = 0; c < 3; c++)
                        {
                            float cx = margin + c * (col3W + col3Gap);
                            g.DrawString(z3Keys[c], fSmall, bMuted, new RectangleF(cx, z3Y, col3W, 20f), sfClip);
                            g.DrawString(z3Vals[c], fVal, bPrimary, new RectangleF(cx, z3Y + 24f, col3W, 24f), sfClip);
                        }

                        // Zone 4: 3x2 Current Host Grid (only for recent matches)
                        if (showHost)
                        {
                            float z4Top = 420f;
                            g.DrawLine(pDivider, margin, z4Top, w - margin, z4Top);

                            g.DrawString("当前主机", fSecHead, bSec, margin, z4Top + 18f, sf);
                            g.DrawString("仅表示本机当前配置（非历史局快照）", fSmall, bMuted, new RectangleF(margin + 200f, z4Top + 19f, contentW - 200f, 20f), sfRight);

                            string gpuNow = !string.IsNullOrEmpty(hw.gpu_name) ? hw.gpu_name : (string.IsNullOrEmpty(m.gpu_name) ? "-" : m.gpu_name);
                            string boardVal = !string.IsNullOrEmpty(hw.board_short) ? hw.board_short : (string.IsNullOrEmpty(hw.board_summary) ? "-" : hw.board_summary);
                            if (!string.IsNullOrEmpty(hw.bios_version))
                            {
                                boardVal = boardVal + " · BIOS " + hw.bios_version;
                            }

                            string[] hKeys = new string[] { "处理器", "显卡", "内存", "主板", "系统", "显示器" };
                            string[] hVals = new string[]
                            {
                                string.IsNullOrEmpty(hw.cpu_short) ? "-" : hw.cpu_short,
                                gpuNow,
                                string.IsNullOrEmpty(hw.ram_full) ? "-" : hw.ram_full,
                                boardVal,
                                string.IsNullOrEmpty(hw.os_full) ? "-" : hw.os_full,
                                string.IsNullOrEmpty(hw.monitor_full) ? "-" : hw.monitor_full
                            };

                            for (int i = 0; i < 6; i++)
                            {
                                int row = i / 3;
                                int col = i % 3;
                                float cx = margin + col * (col3W + col3Gap);
                                float cy = z4Top + 52f + row * 68f;
                                g.DrawString(hKeys[i], fSmall, bMuted, new RectangleF(cx, cy, col3W, 20f), sfClip);
                                g.DrawString(hVals[i], fVal, bPrimary, new RectangleF(cx, cy + 22f, col3W, 24f), sfClip);
                            }
                        }

                        // Footer
                        float footLineY = h - 72f;
                        g.DrawLine(pDivider, margin, footLineY, w - margin, footLineY);

                        string leftFoot = string.Format(Inv, "偶发卡顿低帧 {0} FPS ({1} ms)  ·  有效帧 {2:N0}",
                            FmtNum(m.spike_p95_fps, 0),
                            FmtNum(m.frame_1s95_ms, 2),
                            m.total_frames);
                        g.DrawString(leftFoot, fSmall, bMuted, new RectangleF(margin, footLineY + 18f, contentW - 240f, 22f), sfClip);
                        g.DrawString("CS2Log · 本地日志零侵入统计", fSmall, bMuted, new RectangleF(margin + contentW - 260f, footLineY + 18f, 260f, 22f), sfRight);
                    }
                }

                string dir = Path.GetDirectoryName(outputPath);
                if (!string.IsNullOrEmpty(dir) && !Directory.Exists(dir)) Directory.CreateDirectory(dir);
                bmp.Save(outputPath, ImageFormat.Png);
            }
        }
    }
}
