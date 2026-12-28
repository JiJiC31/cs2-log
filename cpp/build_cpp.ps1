param(
    [string]$OutExe = "",
    [string]$ToolchainBin = ""
)

$ErrorActionPreference = "Stop"
$cppRoot = Split-Path -Parent $MyInvocation.MyCommand.Path
$repoRoot = Split-Path -Parent $cppRoot
if ([string]::IsNullOrWhiteSpace($OutExe)) {
    $OutExe = Join-Path $cppRoot "CS2Log_v2.exe"
}

$sources = @(
    (Join-Path $cppRoot "src\core\json_min.cpp"),
    (Join-Path $cppRoot "src\core\log_discover.cpp"),
    (Join-Path $cppRoot "src\core\log_parser.cpp"),
    (Join-Path $cppRoot "src\core\hardware.cpp"),
    (Join-Path $cppRoot "src\core\presentation.cpp"),
    (Join-Path $cppRoot "src\core\updater.cpp"),
    (Join-Path $cppRoot "src\core\store.cpp"),
    (Join-Path $cppRoot "src\core\app_core.cpp"),
    (Join-Path $cppRoot "src\gfx\d2d_engine.cpp"),
    (Join-Path $cppRoot "src\gfx\export_png.cpp"),
    (Join-Path $cppRoot "src\ui\trend_chart.cpp"),
    (Join-Path $cppRoot "src\ui\app_window.cpp"),
    (Join-Path $cppRoot "src\ui\app_pages.cpp"),
    (Join-Path $cppRoot "src\main.cpp")
)

$rcFile = Join-Path $cppRoot "res\app.rc"
$resObj = Join-Path $env:TEMP ("cs2log_v2_res_" + $PID + ".res")

$sw = [System.Diagnostics.Stopwatch]::StartNew()

# Locate clang++ (portable LLVM-MinGW) or MSVC cl.exe
$clang = $null
if (-not [string]::IsNullOrWhiteSpace($ToolchainBin)) {
    $cand = Join-Path $ToolchainBin "clang++.exe"
    if (Test-Path $cand) { $clang = $cand }
}
if (-not $clang) {
    $cmd = Get-Command clang++ -ErrorAction SilentlyContinue
    if ($cmd) { $clang = $cmd.Source }
}
if (-not $clang) {
    $scratchTc = Get-ChildItem "C:\Users\Administrator\.gemini\antigravity\scratch\toolchains" -Directory -Filter "llvm-mingw*" -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($scratchTc) {
        $cand = Join-Path $scratchTc.FullName "bin\clang++.exe"
        if (Test-Path $cand) { $clang = $cand }
    }
}

$cl = Get-Command cl.exe -ErrorAction SilentlyContinue

if ($cl) {
    & rc.exe /nologo /fo $resObj $rcFile
    if ($LASTEXITCODE -ne 0) { throw "rc.exe failed" }
    $args = @(
        "/nologo", "/std:c++20", "/O2", "/Os", "/MT", "/EHsc", "/utf-8", "/GL",
        "/DUNICODE", "/D_UNICODE", "/DNOMINMAX", "/DWIN32_LEAN_AND_MEAN",
        "/I", (Join-Path $cppRoot "src")
    ) + $sources + @(
        $resObj,
        "/Fe:$OutExe",
        "/link", "/SUBSYSTEM:WINDOWS", "/LTCG", "/OPT:REF", "/OPT:ICF",
        "dwrite.lib", "windowscodecs.lib", "dwmapi.lib",
        "psapi.lib", "user32.lib", "gdi32.lib",
        "advapi32.lib", "ole32.lib", "uuid.lib"
    )
    & cl.exe @args
    if ($LASTEXITCODE -ne 0) { throw "cl.exe failed" }
} elseif ($clang) {
    $binDir = Split-Path -Parent $clang
    $windres = Join-Path $binDir "llvm-windres.exe"
    $resObjO = Join-Path $env:TEMP ("cs2log_v2_res_" + $PID + ".o")
    & $windres --input-format=rc --output-format=coff $rcFile $resObjO
    if ($LASTEXITCODE -ne 0) { throw "llvm-windres failed" }
    $args = @(
        "-std=c++20", "-Os", "-flto", "-municode", "-mwindows",
        "-Wall", "-Wextra", "-Wno-unused-parameter",
        "-ffunction-sections", "-fdata-sections",
        "-Wl,--gc-sections", "-static-libgcc", "-static-libstdc++", "-s",
        "-I", (Join-Path $cppRoot "src")
    ) + $sources + @(
        $resObjO, "-o", $OutExe,
        "-ldwrite", "-lwindowscodecs", "-ldwmapi",
        "-lpsapi", "-luser32", "-lgdi32",
        "-ladvapi32", "-lole32", "-luuid"
    )
    & $clang @args
    if ($LASTEXITCODE -ne 0) { throw "clang++ failed" }
    Remove-Item $resObjO -Force -ErrorAction SilentlyContinue
} else {
    throw "No C++ compiler found (need clang++ or cl.exe)"
}

Remove-Item $resObj -Force -ErrorAction SilentlyContinue
$sw.Stop()
$fi = Get-Item $OutExe
Write-Host ("Built {0}: {1} bytes ({2:F1} KB) in {3} ms" -f $fi.Name, $fi.Length, ($fi.Length / 1024.0), $sw.ElapsedMilliseconds)
