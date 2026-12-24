@echo off
setlocal
cd /d "%~dp0"
if not defined TS2D_TOOLS set "TS2D_TOOLS=%CD%\.tools"
if not defined TS2D_QT set "TS2D_QT=%TS2D_TOOLS%\6.8.3\mingw_64"
if not exist "%TS2D_QT%\lib\cmake\Qt6\Qt6Config.cmake" (
  echo Set TS2D_QT to the Qt 6 MinGW x64 installation directory.
  exit /b 1
)
if not defined TS2D_QT_MINGW set "TS2D_QT_MINGW=%TS2D_TOOLS%\Tools\mingw1310_64"
if not exist "%TS2D_QT_MINGW%\bin\g++.exe" (
  echo Set TS2D_QT_MINGW to the matching Qt MinGW directory.
  exit /b 1
)
set "PATH=%TS2D_QT_MINGW%\bin;%TS2D_TOOLS%\cmake\cmake\data\bin;%TS2D_TOOLS%\ninja\ninja-1.11.1.4.data\scripts;%TS2D_QT%\bin;%PATH%"
for %%A in (modelgen mesh triangle forward iag plot) do if not exist "examples\%%A.exe" (
  echo Missing %%A.exe. Run build.cmd first.
  exit /b 1
)
cmake -S desktop -B build-desktop -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_CXX_COMPILER=%TS2D_QT_MINGW%\bin\g++.exe" "-DCMAKE_PREFIX_PATH=%TS2D_QT%" || exit /b 1
cmake --build build-desktop --parallel 3 %* || exit /b 1
echo Ready: "%CD%\out\desktop\TS2DInver.exe"
