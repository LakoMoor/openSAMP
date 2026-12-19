#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
APP_DIR="/Users/lakomoor/ported/gtasa/SA-MP.app"

rm -rf "$APP_DIR"
mkdir -p "$APP_DIR/Contents/MacOS" "$APP_DIR/Contents/Resources"

swiftc -O -target arm64-apple-macos13.0 \
  "$SCRIPT_DIR/main.swift" \
  -framework Cocoa \
  -o "$APP_DIR/Contents/MacOS/SA-MP"

cat > "$APP_DIR/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>CFBundleName</key>
  <string>SA-MP 0.3.7</string>
  <key>CFBundleDisplayName</key>
  <string>SA-MP 0.3.7</string>
  <key>CFBundleIdentifier</key>
  <string>io.github.sa-modern.samp-launcher</string>
  <key>CFBundleVersion</key>
  <string>0.3.7</string>
  <key>CFBundleShortVersionString</key>
  <string>0.3.7-R5</string>
  <key>CFBundleExecutable</key>
  <string>SA-MP</string>
  <key>CFBundlePackageType</key>
  <string>APPL</string>
  <key>NSHighResolutionCapable</key>
  <true/>
</dict>
</plist>
PLIST

codesign --force --deep --sign - "$APP_DIR"
echo "Built $APP_DIR"
