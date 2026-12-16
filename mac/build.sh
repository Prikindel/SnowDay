#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
app=dist/SnowDay.app
contents="$app/Contents"
mkdir -p "$contents/MacOS" "$contents/Resources" build
plutil -lint mac/Info.plist
cp mac/Info.plist "$contents/Info.plist"
cp assets/voice.bin LICENSE PRIVACY.md "$contents/Resources/"
sips -s format icns assets/snow.ico --out "$contents/Resources/SnowDay.icns" >/dev/null
clang++ -std=c++17 -fobjc-arc -O3 -Wall -Wextra -mmacosx-version-min=13.0 \
    -arch arm64 -arch x86_64 mac/main.mm mac/Scene.mm \
    -framework AppKit -framework AVFoundation -framework QuartzCore \
    -framework ServiceManagement -o "$contents/MacOS/SnowDay"
codesign --force --sign - --timestamp=none "$app"
codesign --verify --deep --strict "$app"
ditto -c -k --keepParent --norsrc "$app" dist/SnowDay-macOS.zip
shasum -a 256 dist/SnowDay-macOS.zip
