@echo off
if not exist "%~dp0Installed\install-ready.txt" (
  powershell.exe -NoProfile -STA -ExecutionPolicy Bypass -File "%~dp0tools\Setup.ps1" %*
  if errorlevel 1 ( pause & exit /b 1 )
)
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\Play.ps1"
if errorlevel 1 pause
