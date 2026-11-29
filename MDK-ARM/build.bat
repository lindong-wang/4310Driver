@echo off
rem ============================================================
rem  Build the Keil project from command line (no GUI needed)
rem  Output: MDK-ARM\4310Driver\4310Driver.hex
rem ============================================================
setlocal
set "UV4=D:\keil5\UV4\UV4.exe"
if not exist "%UV4%" set "UV4=C:\Keil_v5\UV4\UV4.exe"
if not exist "%UV4%" set "UV4=C:\Keil\UV4\UV4.exe"
if not exist "%UV4%" (
  echo [ERROR] UV4.exe not found. Open the project in Keil uVision and press F7.
  pause
  exit /b 1
)
"%UV4%" -b "%~dp04310Driver.uvprojx" -j0 -o "%~dp0build.log"
echo.
type "%~dp0build.log"
echo.
if errorlevel 1 (
  echo [BUILD FAILED]
) else (
  echo [BUILD OK]  %~dp04310Driver\4310Driver.hex
)
pause
