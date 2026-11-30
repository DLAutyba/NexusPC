@echo off
setlocal
cd /d "%~dp0"
echo ============================================
echo NexusPC ZCode 1.6.1 - build and install
echo ============================================
echo This builds the production version, not the test-only build.
call "%~dp0build.bat" auto
if errorlevel 1 (
  echo.
  echo BUILD FAILED. Review the error above. No installer was launched.
  pause
  exit /b 1
)
echo.
if exist "%~dp0dist\NexusPCControl_Setup.exe" (
  echo Launching the Inno Setup installer...
  start "NexusPC Setup" "%~dp0dist\NexusPCControl_Setup.exe"
  exit /b 0
)
if exist "%~dp0dist\NexusPCControl.exe" (
  echo Inno Setup was not available. The standalone EXE was built.
  start "NexusPC Control" "%~dp0dist\NexusPCControl.exe"
  exit /b 0
)
echo Build completed but no expected output file was found.
pause
exit /b 2
