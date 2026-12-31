@echo off
rem Setup returns at once when this release is already built, and rebuilds after an update.
powershell.exe -NoProfile -STA -ExecutionPolicy Bypass -File "%~dp0tools\Setup.ps1" -PromptForBuildTools %*
if errorlevel 1 ( pause & exit /b 1 )
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\Play.ps1"
if errorlevel 1 pause
