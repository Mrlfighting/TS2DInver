@echo off
setlocal EnableExtensions DisableDelayedExpansion
set "caseDir=%~f1"
cd /d "%~dp0" || exit /b 1
set "bin=%CD%"
set "inputs=%bin%"
set "model=lowblock"
if not "%~1"=="" set "model=%~n1"
if defined caseDir if exist "%caseDir%\." (
  set "inputs=%caseDir%"
  set "model=2D_model"
)
if not exist "%inputs%\%model%.poly" goto missing
if not exist "mesh.exe" goto missing
if not exist "triangle.exe" goto missing
if not "%~2"=="" if /i not "%~2"=="--mesh-only" goto failed
if "%~2"=="" if not exist "iag.exe" goto missing
:choose
set "job=run_%RANDOM%_%RANDOM%"
if exist "%job%" goto choose
mkdir "%job%" || goto failed
for %%F in ("%model%.poly" "model_attribute.poly" "model_refinement.poly" "frequency.txt" "inversion_settings.txt") do (
  copy /b "%inputs%\%%~F" "%job%\" >nul || goto failed
)
if exist "%inputs%\observed_data.txt" copy /b "%inputs%\observed_data.txt" "%job%\" >nul || goto failed
cd "%job%" || goto failed
echo Working directory: "%CD%"
>model.in <nul set /p "=%model%"
>>model.in echo.
"%bin%\mesh.exe" <model.in || goto failed
if /i "%~2"=="--mesh-only" (
  echo Mesh complete. No inversion started.
  exit /b 0
)
"%bin%\iag.exe" || goto failed
echo Finished. Results: "%CD%\output\RMS.txt"
if "%~1"=="" pause
exit /b 0
:missing
echo Check model in "%inputs%" and executables in "%bin%".
:failed
echo Failed. Check messages and files in "%CD%".
if "%~1"=="" pause
exit /b 1
