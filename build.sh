#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p dist
zig="${ZIG:-zig}"
"${ZIG_RC:-$zig}" rc /fo dist/snowday.res snowday.rc
"$zig" c++ -target x86_64-windows-gnu -std=c++17 -O2 -g0 -s -fno-exceptions -fno-rtti \
    -Wall -Wextra -DUNICODE -D_UNICODE -DNOMINMAX -municode -Wl,--subsystem,windows \
    src/main.cpp dist/snowday.res -lgdi32 -lshell32 -lole32 -luuid -lwinmm -o dist/SnowDay.exe
