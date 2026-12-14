#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
APP_NAME="Arabizi Hotkey.app"
EXECUTABLE_NAME="ArabiziHotkey"
BUNDLE_ID="com.arabizi-mac.hotkey"

BUILD_DIR="$SCRIPT_DIR/build"
MODULE_CACHE_DIR="$BUILD_DIR/module-cache"
APP_DIR="$BUILD_DIR/$APP_NAME"
CONTENTS_DIR="$APP_DIR/Contents"
MACOS_DIR="$CONTENTS_DIR/MacOS"
PLIST_PATH="$CONTENTS_DIR/Info.plist"

SDK_PATH="/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk"
if [[ ! -d "$SDK_PATH" ]]; then
  echo "error: macOS SDK not found at $SDK_PATH" >&2
  exit 1
fi

ARCH="$(uname -m)"

rm -rf "$APP_DIR"
mkdir -p "$MACOS_DIR" "$MODULE_CACHE_DIR"

echo "Compiling $APP_NAME ($ARCH)..."
SDKROOT="$SDK_PATH" swiftc \
  -O \
  -target "${ARCH}-apple-macosx13.0" \
  -module-cache-path "$MODULE_CACHE_DIR" \
  -framework AppKit \
  -framework Carbon \
  -framework ApplicationServices \
  -o "$MACOS_DIR/$EXECUTABLE_NAME" \
  "$SCRIPT_DIR/main.swift"

cat > "$PLIST_PATH" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>CFBundleDevelopmentRegion</key>
	<string>en</string>
	<key>CFBundleDisplayName</key>
	<string>Arabizi Hotkey</string>
	<key>CFBundleExecutable</key>
	<string>${EXECUTABLE_NAME}</string>
	<key>CFBundleIdentifier</key>
	<string>${BUNDLE_ID}</string>
	<key>CFBundleInfoDictionaryVersion</key>
	<string>6.0</string>
	<key>CFBundleName</key>
	<string>Arabizi Hotkey</string>
	<key>CFBundlePackageType</key>
	<string>APPL</string>
	<key>CFBundleShortVersionString</key>
	<string>1.0</string>
	<key>CFBundleVersion</key>
	<string>1</string>
	<key>LSMinimumSystemVersion</key>
	<string>13.0</string>
	<key>LSUIElement</key>
	<true/>
	<key>NSHighResolutionCapable</key>
	<true/>
</dict>
</plist>
EOF

echo "Ad-hoc signing $APP_NAME..."
codesign --force --sign - "$APP_DIR"

echo "Built: $APP_DIR"
