# PowerShell 7. Build MinGW, test, stage the exact binary set and verify it without the SDK on PATH.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Sdk,
    [string]$Build,
    [string]$Stage,
    [string]$Installer,
    [string]$Compiler,
    [string]$Nsis,
    [switch]$SkipInstaller
)
$ErrorActionPreference = 'Stop'
$Sdk = (Resolve-Path -LiteralPath $Sdk).Path
$Root = Split-Path -Parent $PSScriptRoot
if (!$Build) { $Build = Join-Path $Root 'build\win-preview' }
if (!$Compiler) { $Compiler = $Sdk }
if (!$Nsis) { $Nsis = Join-Path $Sdk 'nsis-3.11' }
if (!$Stage) { $Stage = Join-Path $Build ("runtime-" + [guid]::NewGuid().ToString('N')) }
if (!$Installer) { $Installer = Join-Path $Root 'release\0.1.10\双平台安装包\Windows\赛博拼豆-Windows-一键安装.exe' }
$target = [IO.Path]::GetFullPath($Stage)
if (Test-Path -LiteralPath $target) {
    $folder = Get-Item -LiteralPath $target -Force
    if (($folder.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
        @(Get-ChildItem -Force -LiteralPath $target).Count) {
        throw "Use a fresh empty staging folder. Existing files are never bundled."
    }
}
$oldPath = $env:Path
$oldQt = $env:QT_PLUGIN_PATH
$oldPlatform = $env:QT_QPA_PLATFORM
try {
    $env:Path = "$Sdk\bin;$Compiler\bin;$oldPath"
    $env:QT_PLUGIN_PATH = "$Sdk\plugins"
    & cmake --build $Build --parallel 6
    if ($LASTEXITCODE) { throw 'Build failed' }
    & ctest --test-dir $Build --output-on-failure --timeout 60 -j 4
    if ($LASTEXITCODE) { throw 'Tests failed' }
    foreach ($sub in @('platforms','imageformats','licenses')) {
        New-Item -ItemType Directory -Force -Path (Join-Path $target $sub) | Out-Null
    }
    Copy-Item -LiteralPath "$Build\BeadStudio.exe" -Destination $target
    foreach ($lib in @('Qt6Core','Qt6Gui','Qt6Widgets')) {
        Copy-Item -LiteralPath "$Sdk\bin\$lib.dll" -Destination $target
    }
    foreach ($lib in @('libstdc++-6','libwinpthread-1','libgcc_s_seh-1')) {
        Copy-Item -LiteralPath "$Compiler\bin\$lib.dll" -Destination $target
    }
    Copy-Item -LiteralPath "$Sdk\plugins\platforms\qwindows.dll" -Destination "$target\platforms"
    Copy-Item -LiteralPath "$Sdk\plugins\imageformats\qjpeg.dll" -Destination "$target\imageformats"
    Set-Content -LiteralPath "$target\qt.conf" -Value "[Paths]`nPrefix=.`nPlugins=." -Encoding ascii
    Copy-Item -LiteralPath "$PSScriptRoot\NOTICE.md" -Destination "$target\licenses"
    Copy-Item -LiteralPath "$Compiler\licenses\gcc\COPYING3" -Destination "$target\licenses\GPL-3.0.txt"
    Copy-Item -LiteralPath "$Compiler\licenses\gcc\COPYING3.LIB" -Destination "$target\licenses\LGPL-3.0.txt"
    Copy-Item -LiteralPath "$Compiler\licenses\gcc\COPYING.RUNTIME" -Destination "$target\licenses\GCC-runtime.txt"
    Copy-Item -LiteralPath "$Compiler\licenses\winpthreads\COPYING" -Destination "$target\licenses\winpthreads.txt"
    Copy-Item -LiteralPath "$Compiler\licenses\mingw-w64\COPYING.MinGW-w64-runtime.txt" -Destination "$target\licenses"
    Copy-Item -LiteralPath "$Nsis\COPYING" -Destination "$target\licenses\NSIS.txt"
    Copy-Item -LiteralPath "$Sdk\sbom\qtbase-6.12.1.cdx.json" -Destination "$target\licenses"
    $env:QT_PLUGIN_PATH = $null
    $env:QT_QPA_PLATFORM = $null
    $env:Path = "$env:windir\system32;$env:windir"
    foreach ($arg in @('--setup-check','--native-test')) {
        $p = Start-Process -FilePath "$target\BeadStudio.exe" -ArgumentList $arg -WindowStyle Hidden -PassThru -WorkingDirectory $target
        if (!$p.WaitForExit(30000)) { throw "Timed out on $arg" }
        Write-Host "$arg exit $($p.ExitCode)"
        if ($p.ExitCode -ne 0) { throw "Standalone runtime failed $arg" }
    }
} finally {
    $env:Path = $oldPath
    $env:QT_PLUGIN_PATH = $oldQt
    $env:QT_QPA_PLATFORM = $oldPlatform
}
if (!$SkipInstaller) {
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $Installer) | Out-Null
    & "$Nsis\makensis.exe" /V2 /INPUTCHARSET UTF8 "/DSOURCE=$target" "/DOUTPUT=$Installer" "$PSScriptRoot\installer.nsi"
    if ($LASTEXITCODE) { throw 'Installer packaging failed' }
    Get-FileHash -LiteralPath $Installer -Algorithm SHA256
}
