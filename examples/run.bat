@echo off
setlocal EnableExtensions DisableDelayedExpansion
set "bin=%~dp0"
set "inputs=%~f1"
set "action=%~2"
set "model=2D_model"
set "stem=2D_model"
set "explicitModel="
set "interactive="
set "oldcp="
set "rc=1"
if not "%~3"=="" goto usage
if "%~1"=="" set "inputs=%bin%models\lowblock"
if not defined action for %%A in (--generate-only --mesh-only --forward-only --invert) do if /i "%~1"=="%%A" (
  set "inputs=%bin%models\lowblock"
  set "action=%%A"
)
if not exist "%inputs%" goto missing
if /i not "%~x1"==".poly" goto directory
set "inputs=%~dp1."
set "model=%~n1"
set "explicitModel=1"
goto select
:directory
if not exist "%inputs%\2D_model.poly" if exist "%inputs%\lowblock.poly" set "model=lowblock"
:select
cd /d "%bin%" || exit /b 1
if defined action goto dispatch
set "interactive=1"
for /f "tokens=2 delims=:" %%P in ('chcp') do set "oldcp=%%P"
chcp 65001 >nul
echo.
echo   TS2DInver  /  MT + RMT
echo   "%inputs%"
echo.
rem Display the UTF-8 labels as data, even if cmd started with a DBCS code page.
findstr /b /l /c:"  [" "%~f0" || goto failed
echo.
choice /c 12340 /n /m "[1/2/3/4/0]  "
if errorlevel 6 goto failed
if errorlevel 5 goto success
if errorlevel 4 (
  set "action=--invert"
) else if errorlevel 3 (
  set "action=--forward-only"
) else if errorlevel 2 (
  set "action=--mesh-only"
) else if errorlevel 1 (
  set "action=--generate-only"
) else goto success
:dispatch
if /i "%action%"=="--generate-only" goto generate
if /i "%action%"=="--mesh-only" goto mesh
if /i "%action%"=="--forward-only" goto forward
if /i not "%action%"=="--invert" goto usage
if not exist "iag.exe" goto missing
goto mesh

:generate
if not exist "%inputs%\2D_model.txt" (
  echo Generation requires a parameter folder containing 2D_model.txt and f.poly.
  goto failed
)
setlocal
set "TS2D_NO_PAUSE=1"
call "%bin%generate.bat" "%inputs%"
if errorlevel 1 (
  endlocal
  goto failed
)
endlocal
goto success

:forward
if not exist "forward.exe" goto missing
if defined explicitModel goto mesh
if not exist "%inputs%\forward.node" if not exist "%inputs%\forward.ele" goto mesh
if not exist "%inputs%\forward.node" goto missing
if not exist "%inputs%\forward.ele" goto missing
call :newjob || goto failed
mkdir "%job%" || goto failed
echo Using existing forward mesh.
for %%F in (forward.node forward.ele model_attribute.poly frequency.txt inversion_settings.txt) do (
  copy /b "%inputs%\%%F" "%job%\" >nul || goto failed
)
cd /d "%job%" || goto failed
goto solve

:mesh
if not exist "mesh.exe" goto missing
if not exist "triangle.exe" goto missing
call :newjob || goto failed
if exist "%inputs%\%model%.poly" goto copycase
if not exist "%inputs%\2D_model.txt" goto missing
if not exist "modelgen.exe" goto missing
set "options=--simulation"
if /i "%action%"=="--invert" set "options="
"%bin%modelgen.exe" %options% "%inputs%" "%job%" || goto failed
goto triangulate

:copycase
mkdir "%job%" || goto failed
if /i "%model%"=="lowblock" set "stem=lowblock"
copy /b "%inputs%\%model%.poly" "%job%\%stem%.poly" >nul || goto failed
for %%F in (model_attribute.poly model_refinement.poly frequency.txt inversion_settings.txt) do (
  copy /b "%inputs%\%%F" "%job%\" >nul || goto failed
)
if /i "%action%"=="--invert" if exist "%inputs%\observed_data.txt" (
  copy /b "%inputs%\observed_data.txt" "%job%\" >nul || goto failed
)

:triangulate
cd /d "%job%" || goto failed
>model.in echo %stem%
"%bin%mesh.exe" <model.in || goto failed
if /i "%action%"=="--mesh-only" (
  echo Mesh complete. No solver started.
  goto success
)
if /i "%action%"=="--forward-only" goto solve
if /i not "%action%"=="--invert" goto failed
"%bin%iag.exe" || goto failed
echo Inversion results: "%CD%\output\RMS.txt"
if not exist "%bin%plot.exe" goto plotfailed
"%bin%plot.exe" || goto plotfailed
echo Open preview: "%CD%\plots\index.html"
goto success

:plotfailed
echo Inversion succeeded. Preview unavailable. Build plot.exe and run plot.bat on "%CD%".
goto success

:solve
"%bin%forward.exe" || goto failed
echo Forward results: "%CD%\output\forward.csv"
echo Observation file: "%CD%\output\observed_data.txt"
goto success

:newjob
set "job=%bin%run_%RANDOM%_%RANDOM%"
if exist "%job%" goto newjob
echo Working directory: "%job%"
exit /b 0

:missing
echo Check input in "%inputs%" and executables in "%bin%". Run build.cmd for forward or inversion.
goto failed
:usage
echo Usage: run.bat [input_folder or model.poly] [--generate-only ^| --mesh-only ^| --forward-only ^| --invert]
:failed
echo Operation failed.
goto finish
:success
set "rc=0"
:finish
if defined interactive if not defined TS2D_NO_PAUSE pause
if defined oldcp chcp %oldcp% >nul
exit /b %rc%

  [1] 仅生成模型文件
  [2] 仅剖分网格
  [3] 独立正演
  [4] 完整反演
  [0] 退出
