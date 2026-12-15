@echo off
setlocal
cd /d "%~dp0"
if not exist "fbneo-hyper-alpha.exe" (
  echo Missing fbneo-hyper-alpha.exe. Extract the complete emulator ZIP first.
  pause
  exit /b 1
)
for %%F in (hsfan.zip hsfana01.zip hsfana02.zip hsfana03.zip hsfana04.zip hsfana05.zip) do (
  if not exist "roms\%%F" (
    echo Missing roms\%%F
    echo Put all six game ZIPs in the roms folder without extracting them.
    pause
    exit /b 1
  )
)
echo Starting Hyper Street Fighter Alpha with gamepads...
echo Startup details are being saved to Hyper_Alpha.log.
"fbneo-hyper-alpha.exe" -joy -windowscale 2 hsfan > "Hyper_Alpha.log" 2>&1
set "HYPER_EXIT=%ERRORLEVEL%"
if not "%HYPER_EXIT%"=="0" (
  echo.
  type "Hyper_Alpha.log"
  echo.
  echo The emulator stopped with exit code %HYPER_EXIT%.
  echo Please send Hyper_Alpha.log from this folder.
  pause
)
exit /b %HYPER_EXIT%
