@echo off
setlocal
cd /d "%~dp0"
set "PATH=%CD%\.tools\mingw64\bin;%CD%\.tools\cmake\cmake\data\bin;%CD%\.tools\ninja\ninja-1.11.1.4.data\scripts;%PATH%"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ %* || exit /b 1
cmake --build build --parallel 4 || exit /b 1
ctest --test-dir build --output-on-failure || exit /b 1
