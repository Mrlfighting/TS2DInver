@echo off
setlocal
cd /d "%~dp0"
if not exist "out\desktop\TS2DInver.exe" call build-gui.cmd
if not exist "out\desktop\TS2DInver.exe" (
  echo Desktop build failed. See README.md for Qt and solver prerequisites.
  pause
  exit /b 1
)
start "" "%CD%\out\desktop\TS2DInver.exe"
