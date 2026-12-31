@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0"
rc /nologo /fo "%TEMP%\HawxPrepare.res" HawxPrepare.rc || exit /b 1
cl /nologo /O2 /MT /EHsc /std:c++17 /DUNICODE /D_UNICODE HawxPrepare.cpp "%TEMP%\HawxPrepare.res" /Fo"%TEMP%\HawxPrepare.obj" /Fe"..\package\hawx_prepare.exe" user32.lib /link /SUBSYSTEM:CONSOLE /MANIFEST:EMBED /MANIFESTUAC:level='asInvoker' || exit /b 1
