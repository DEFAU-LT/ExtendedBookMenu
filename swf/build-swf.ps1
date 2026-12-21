<#
.SYNOPSIS
    Builds Interface\ExtendedBookMenu\ExtendedBookMenu.swf from swf\src\ExtendedBookMenu.as with MTASC
    (the same compiler as Dynamic Book Framework's book.swf). Double-click build-swf.cmd in the repo root.
    Log: build-swf.log. The swf is made from scratch (everything is drawn in code): no base swf needed.
.PARAMETER MTASC
    Path to mtasc.exe if it is not found automatically (also looked for in ..\NewMod\swf\tools\mtasc).
#>
param([string]$MTASC)
$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
$Log = Join-Path $Root "build-swf.log"
Start-Transcript -Path $Log -Force | Out-Null
trap { Write-Host "ERROR: $_" -ForegroundColor Red; Stop-Transcript | Out-Null; exit 1 }

$SrcDir = Join-Path $Root "swf\src"
$OutDir = Join-Path $Root "dist\Interface\ExtendedBookMenu"
$Out = Join-Path $OutDir "ExtendedBookMenu.swf"

if (-not $MTASC) {
    $candidates = @(
        (Join-Path $Root "swf\tools\mtasc\mtasc.exe"),
        (Join-Path (Split-Path -Parent $Root) "NewMod\swf\tools\mtasc\mtasc.exe"),
        (Join-Path (Split-Path -Parent (Split-Path -Parent $Root)) "Tools")  # <...>\skyrim modding\Tools
    )
    foreach ($c in $candidates) {
        if (Test-Path $c -PathType Leaf) { $MTASC = $c; break }
        if (Test-Path $c -PathType Container) {
            $found = Get-ChildItem $c -Filter mtasc.exe -Recurse -Depth 2 -ErrorAction SilentlyContinue | Select-Object -First 1
            if ($found) { $MTASC = $found.FullName; break }
        }
    }
    if (-not $MTASC) {
        $cmd = Get-Command mtasc -ErrorAction SilentlyContinue
        if ($cmd) { $MTASC = $cmd.Source }
    }
}
if (-not $MTASC) { throw "mtasc.exe not found. Pass -MTASC <path>, or put it in swf\tools\mtasc\ or <skyrim modding>\Tools\." }
Write-Host "MTASC: $MTASC"

New-Item -ItemType Directory -Force $OutDir | Out-Null
if (Test-Path $Out) { Remove-Item $Out -Force }
Write-Host "`nCompiling swf\src\ExtendedBookMenu.as ..."
$ErrorActionPreference = "Continue"
# -header: a new 1920x1080 30 fps movie; -main: ExtendedBookMenu.main(this) on its first frame
& $MTASC -swf $Out -header 1920:1080:30 -main -version 8 -cp $SrcDir ExtendedBookMenu.as 2>&1 | ForEach-Object { "$_" } | Out-Host
$mtascExit = $LASTEXITCODE
$ErrorActionPreference = "Stop"
if ($mtascExit -ne 0 -or -not (Test-Path $Out)) { throw "MTASC failed (exit $mtascExit) - see the compiler message above." }
Write-Host ("Built {0} ({1} bytes)" -f $Out, (Get-Item $Out).Length) -ForegroundColor Green


if ($env:SKYRIM_MODS_FOLDER) {
    $Deploy = Join-Path $env:SKYRIM_MODS_FOLDER "ExtendedBookMenu\Interface\ExtendedBookMenu"
    New-Item -ItemType Directory -Force $Deploy | Out-Null
    Copy-Item $Out (Join-Path $Deploy "ExtendedBookMenu.swf") -Force
    Write-Host "Deployed to $Deploy\ExtendedBookMenu.swf" -ForegroundColor Green
} else {
    Write-Host "SKYRIM_MODS_FOLDER not set: copy $Out to <MO2>\mods\ExtendedBookMenu\Interface\ExtendedBookMenu\ yourself." -ForegroundColor Yellow
}
Stop-Transcript | Out-Null
