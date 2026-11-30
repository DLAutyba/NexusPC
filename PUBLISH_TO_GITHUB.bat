@echo off
setlocal
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0PUBLISH_TO_GITHUB.ps1"
if errorlevel 1 (
  echo.
  echo Publishing failed. Read the message above.
  pause
  exit /b 1
)
echo.
pause
