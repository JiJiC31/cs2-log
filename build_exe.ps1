$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
Push-Location $root
try {
    $fx = 'C:\Windows\Microsoft.NET\Framework64\v4.0.30319'
    $csc = Join-Path $fx 'csc.exe'
    $wpf = Join-Path $fx 'WPF'
    if (-not (Test-Path $csc)) {
        throw "Compiler not found: $csc"
    }
    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    & $csc /target:winexe /platform:x64 /optimize+ /nologo /codepage:65001 /out:PWAStats.exe `
        "/win32icon:native\app.ico" `
        "/win32manifest:native\app.manifest" `
        "/resource:native\app.ico,app.ico" `
        "/r:$(Join-Path $wpf 'PresentationCore.dll')" `
        "/r:$(Join-Path $wpf 'PresentationFramework.dll')" `
        "/r:$(Join-Path $wpf 'WindowsBase.dll')" `
        /r:System.Xaml.dll `
        /r:System.Drawing.dll `
        /r:System.Windows.Forms.dll `
        /r:System.Web.Extensions.dll `
        native\AssemblyInfo.cs `
        native\Core.cs `
        native\NativeUi.cs
    $sw.Stop()
    if ($LASTEXITCODE -ne 0) {
        throw "csc.exe failed with exit code $LASTEXITCODE"
    }
    $info = Get-Item (Join-Path $root 'PWAStats.exe')
    $kb = [Math]::Round($info.Length / 1024.0, 2)
    Write-Host ("Built PWAStats.exe: {0} bytes ({1} KB) in {2} ms" -f $info.Length, $kb, $sw.ElapsedMilliseconds)
}
finally {
    Pop-Location
}
