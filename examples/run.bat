@echo off
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0" || exit /b 1
set "bin=%CD%"
set "model=lowblock"
if not "%~1"=="" set "model=%~n1"
if not exist "%model%.poly" goto missing
if not exist "mesh.exe" goto missing
if not exist "triangle.exe" goto missing
if not exist "iag.exe" goto missing
:choose
set "job=run_%RANDOM%_%RANDOM%"
if exist "%job%" goto choose
mkdir "%job%" || goto failed
for %%F in ("%model%.poly" "model_attribute.poly" "model_refinement.poly" "frequency.txt" "inversion_settings.txt") do (
  copy /b "%%~F" "%job%\" >nul || goto failed
)
if exist "observed_data.txt" copy /b "observed_data.txt" "%job%\" >nul || goto failed
cd "%job%" || goto failed
echo Working directory: "%CD%"
>model.in <nul set /p "=%model%"
>>model.in echo.
"%bin%\mesh.exe" <model.in || goto failed
"%bin%\iag.exe" || goto failed
echo Finished. Results: "%CD%\output\RMS.txt"
if not exist "%bin%\plot.exe" goto plotfailed
"%bin%\plot.exe" || goto plotfailed
echo Open preview: "%CD%\plots\index.html"
if "%~1"=="" pause
exit /b 0
:plotfailed
echo Inversion succeeded. Preview unavailable. Build plot.exe and run plot.bat on "%CD%".
if "%~1"=="" pause
exit /b 0
:missing
echo Missing model or executable in "%CD%".
:failed
echo Failed. Check messages and files in "%CD%".
if "%~1"=="" pause
exit /b 1
