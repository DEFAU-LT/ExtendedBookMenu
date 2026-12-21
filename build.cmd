@echo off
rem Double-click to build (release). Usage: build.cmd [debug] [-Clean]
set PRESET=%1
if "%PRESET%"=="" set PRESET=release
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\build.ps1" -Preset %PRESET% %2
pause
