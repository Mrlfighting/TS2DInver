@echo off
setlocal
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0pack-win64.ps1"
set "rc=%errorlevel%"
if not "%rc%"=="0" echo Packaging failed. Do not distribute incomplete files.
if /i not "%~1"=="--no-pause" pause
exit /b %rc%
