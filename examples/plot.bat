@echo off
setlocal EnableExtensions DisableDelayedExpansion
if "%~1"=="" (
  echo Drag a run directory onto plot.bat, or run plot.bat "path to run directory".
  pause
  exit /b 1
)
if not exist "%~dp0plot.exe" (
  echo Missing plot.exe. Build the CMake target plot first.
  pause
  exit /b 1
)
"%~dp0plot.exe" "%~f1" || (
  echo Failed to generate preview. Check the input directory and RMS.txt.
  pause
  exit /b 1
)
echo Open preview: "%~f1\plots\index.html"
