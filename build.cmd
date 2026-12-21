@echo off
setlocal
cd /d "%~dp0"
if not defined TS2D_TOOLS set "TS2D_TOOLS=%CD%\.tools"
if not exist "%TS2D_TOOLS%\mingw64\bin\g++.exe" if exist "%CD%\..\.tools\mingw64\bin\g++.exe" set "TS2D_TOOLS=%CD%\..\.tools"
set "PATH=%TS2D_TOOLS%\mingw64\bin;%TS2D_TOOLS%\cmake\cmake\data\bin;%TS2D_TOOLS%\ninja\ninja-1.11.1.4.data\scripts;%PATH%"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ %* || exit /b 1
cmake --build build --parallel 4 || exit /b 1
