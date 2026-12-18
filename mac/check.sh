#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
clang++ -std=c++17 -O2 tests/rotation.cpp -o build/rotation-check
build/rotation-check
clang++ -std=c++17 -O2 tests/check.cpp -o build/check
build/check
clang++ -std=c++17 -fobjc-arc -O3 -Wall -Wextra -mmacosx-version-min=13.0 \
    tests/mac.mm mac/Scene.mm -framework AppKit -framework AVFoundation \
    -framework QuartzCore -framework ServiceManagement -o build/mac-check
build/mac-check
clang++ -std=c++17 -fobjc-arc -O2 -Wall -Wextra -mmacosx-version-min=13.0 -DSNOWDAY_SNOW_ONLY \
    tests/snow-only-mac.mm mac/Scene.mm -framework AppKit -framework QuartzCore \
    -framework ServiceManagement -o build/snow-only-check
build/snow-only-check
codesign --verify --deep --strict dist/SnowDay.app
lipo dist/SnowDay.app/Contents/MacOS/SnowDay -verify_arch arm64 x86_64
unzip -tq dist/SnowDay-macOS.zip
