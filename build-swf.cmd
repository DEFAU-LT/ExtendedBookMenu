@echo off
rem Double-click: builds Interface\ExtendedBookMenu\ExtendedBookMenu.swf (MTASC). Log: build-swf.log
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0swf\build-swf.ps1" %*
pause
