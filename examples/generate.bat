@echo off
setlocal EnableExtensions DisableDelayedExpansion
set "input=%~dp0models\lowblock"
if not "%~1"=="" set "input=%~f1"
if not exist "%~dp0modelgen.exe" (
  echo Missing modelgen.exe. Run build-model.cmd first.
  goto failed
)
if not exist "%input%\2D_model.txt" (
  echo Expected a folder with 2D_model.txt and f.poly in "%input%".
  goto failed
)
for %%I in ("%input%") do set "name=%%~nxI"
:choose
set "dest=%~dp0generated\%name%_%RANDOM%_%RANDOM%"
if exist "%dest%" goto choose
"%~dp0modelgen.exe" "%input%" "%dest%" || goto failed
echo Generated inputs in "%dest%"
echo No solver started. Drag this new folder onto run.bat to choose an action.
if not defined TS2D_NO_PAUSE pause
exit /b 0
:failed
if not defined TS2D_NO_PAUSE pause
exit /b 1
