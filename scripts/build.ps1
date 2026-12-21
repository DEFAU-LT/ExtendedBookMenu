<#
.SYNOPSIS
    Builds the plugin. Loads the MSVC environment itself, so it works from any PowerShell window
    (or double-click build.cmd in the repo root).
    -Preset release (default) or debug.  -Clean wipes the CMake cache first.
#>
param(
    [ValidateSet("release", "debug")] [string]$Preset = "release",
    [switch]$Clean
)
$ErrorActionPreference = "Stop"
$RepoRoot = Split-Path -Parent $PSScriptRoot
Set-Location $RepoRoot
$Log = Join-Path $RepoRoot "build.log"
"" | Set-Content $Log

# MSVC environment
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw "MSVC not found - run scripts\setup.ps1 first." }
Import-Module "$vs\Common7\Tools\Microsoft.VisualStudio.DevShell.dll"
Enter-VsDevShell -VsInstallPath $vs -SkipAutomaticLocation -DevCmdArguments "-arch=x64 -host_arch=x64" | Out-Null

# A configure run without the compiler on PATH leaves a broken cache behind - drop it.
$cache = "build\$Preset\CMakeCache.txt"
if ($Clean -or ((Test-Path $cache) -and (Select-String -Path $cache -Pattern "CMAKE_CXX_COMPILER:\w+=cl\.exe$" -Quiet))) {
    Write-Host "Resetting CMake cache for '$Preset'" -ForegroundColor Yellow
    Remove-Item $cache -Force -ErrorAction SilentlyContinue
    Remove-Item "build\$Preset\CMakeFiles" -Recurse -Force -ErrorAction SilentlyContinue
}

# PS 5.1 turns native stderr into errors when redirected; keep going and use exit codes instead.
$ErrorActionPreference = "Continue"
cmake --preset $Preset 2>&1 | Tee-Object -FilePath $Log -Append | Out-Host
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed." }
cmake --build --preset $Preset 2>&1 | Tee-Object -FilePath $Log -Append | Out-Host
if ($LASTEXITCODE -ne 0) { throw "Build failed." }

# Core unit tests (pure C++, no game needed)
$tests = "build\$Preset\EBMTests.exe"
if (Test-Path $tests) {
    & $tests 2>&1 | Tee-Object -FilePath $Log -Append | Out-Host
    if ($LASTEXITCODE -ne 0) { throw "Unit tests failed." }
}

$dll = Get-ChildItem "build\$Preset" -Filter *.dll | Select-Object -First 1
Write-Host "`nBuilt $($dll.FullName)" -ForegroundColor Green
if ($env:SKYRIM_MODS_FOLDER) { Write-Host "Copied to $env:SKYRIM_MODS_FOLDER\ExtendedBookMenu\SKSE\Plugins" -ForegroundColor Green }
