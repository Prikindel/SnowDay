@echo off
setlocal
cd /d "%~dp0"
if /I "%VSCMD_ARG_TGT_ARCH%"=="x64" goto build
set "VSROOT="
for /f "usebackq tokens=*" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%I"
if not defined VSROOT (
    echo Visual Studio C++ x64 build tools were not found. 1>&2
    exit /b 1
)
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" || exit /b 1
:build
if not exist dist mkdir dist
rc /nologo /fo dist\snowday.res snowday.rc || exit /b 1
cl /nologo /c /O2 /MT /utf-8 /TC /Fodist\audio.obj third_party\miniaudio\audio.c || exit /b 1
cl /nologo /Ithird_party\miniaudio /std:c++17 /EHsc /O2 /MT /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX /Fodist\main.obj /Fedist\SnowDay.exe src\main.cpp dist\audio.obj dist\snowday.res /link /SUBSYSTEM:WINDOWS /MANIFEST:NO user32.lib gdi32.lib shell32.lib ole32.lib uuid.lib winmm.lib comctl32.lib wtsapi32.lib || exit /b 1
