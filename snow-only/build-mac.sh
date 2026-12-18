#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
app="dist/snow/SnowDay Snow.app"
contents="$app/Contents"
mkdir -p "$contents/MacOS" "$contents/Resources"
plutil -lint snow-only/Info.plist
cp snow-only/Info.plist "$contents/Info.plist"
cp LICENSE "$contents/Resources/"
sips -s format icns assets/snow.ico --out "$contents/Resources/SnowDay.icns" >/dev/null
clang++ -std=c++17 -fobjc-arc -O3 -Wall -Wextra -mmacosx-version-min=13.0 \
    -arch arm64 -arch x86_64 -DSNOWDAY_SNOW_ONLY snow-only/mac.mm mac/Scene.mm \
    -framework AppKit -framework QuartzCore -framework ServiceManagement -o "$contents/MacOS/SnowDaySnow"
lipo "$contents/MacOS/SnowDaySnow" -verify_arch arm64 x86_64
codesign --force --sign - --timestamp=none "$app"
codesign --verify --deep --strict "$app"
ditto -c -k --keepParent --norsrc "$app" dist/snow/SnowDaySnow-macOS.zip
shasum -a 256 dist/snow/SnowDaySnow-macOS.zip
