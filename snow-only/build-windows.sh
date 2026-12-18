#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/standalone dist/snow
zig="${ZIG:-zig}"
"${ZIG_RC:-$zig}" rc /fo build/standalone/snow.res snow-only/snow.rc
"$zig" c++ -target x86_64-windows-gnu -std=c++17 -O2 -g0 -s -fno-exceptions -fno-rtti \
    -Wall -Wextra -DUNICODE -D_UNICODE -DNOMINMAX -municode -Wl,--subsystem,windows \
    snow-only/windows.cpp build/standalone/snow.res -lgdi32 -lshell32 -lole32 -luuid -lwtsapi32 \
    -o dist/snow/SnowDaySnow.exe
zip -q -j dist/snow/SnowDaySnow-Windows-x64.zip dist/snow/SnowDaySnow.exe LICENSE
shasum -a 256 dist/snow/SnowDaySnow.exe dist/snow/SnowDaySnow-Windows-x64.zip
