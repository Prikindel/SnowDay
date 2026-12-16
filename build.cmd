@echo off
setlocal
cd /d "%~dp0"
if not exist dist mkdir dist
rc /nologo /fo dist\snowday.res snowday.rc || exit /b 1
cl /nologo /std:c++17 /EHsc /O2 /MT /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX /Fodist\main.obj /Fedist\SnowDay.exe src\main.cpp dist\snowday.res /link /SUBSYSTEM:WINDOWS /MANIFEST:NO user32.lib gdi32.lib shell32.lib ole32.lib uuid.lib winmm.lib || exit /b 1
