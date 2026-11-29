@echo off
rem ============================================================
rem  Flash the board through ST-Link (Keil UV4 -f)
rem  Requires: ST-Link connected to the target, target powered
rem ============================================================
setlocal
set "UV4=D:\keil5\UV4\UV4.exe"
if not exist "%UV4%" set "UV4=C:\Keil_v5\UV4\UV4.exe"
if not exist "%UV4%" set "UV4=C:\Keil\UV4\UV4.exe"
if not exist "%UV4%" (
  echo [ERROR] UV4.exe not found. Open the project in Keil uVision and press F8.
  pause
  exit /b 1
)
"%UV4%" -f "%~dp04310Driver.uvprojx" -j0 -o "%~dp0flash.log"
echo.
type "%~dp0flash.log"
echo.
if errorlevel 1 (
  echo [FLASH FAILED] check ST-Link / power / target
) else (
  echo [FLASH OK]
)
pause
