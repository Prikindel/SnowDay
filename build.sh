#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p dist
zig="${ZIG:-zig}"
"${ZIG_RC:-$zig}" rc /fo dist/snowday.res snowday.rc
"$zig" cc -target x86_64-windows-gnu -O2 -g0 -c third_party/miniaudio/audio.c -o dist/audio.o
"$zig" c++ -target x86_64-windows-gnu -std=c++17 -O2 -g0 -s -fno-exceptions -fno-rtti \
    -Wall -Wextra -DUNICODE -D_UNICODE -DNOMINMAX -municode -Wl,--subsystem,windows \
    -Ithird_party/miniaudio src/main.cpp dist/audio.o dist/snowday.res -lgdi32 -lshell32 -lole32 -luuid -lwinmm -lcomctl32 -lwtsapi32 -o dist/SnowDay.exe
