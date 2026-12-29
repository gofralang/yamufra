#!/usr/bin/env bash
# Package ./yamufra into a proper macOS .app bundle with an icon.
# Input art: assets/icon-src.png (regenerate via assets/gen_icon.py or drop
# in your own PNG — any square size works, 1024x1024 recommended).
# Output: dist/Yamufra.app (ad-hoc signed; launch with `open dist/Yamufra.app`).
set -euo pipefail

ROOT="$(cd "$(dirname "$0")" && pwd)"
APP="$ROOT/dist/Yamufra.app"
ICON_SRC="$ROOT/assets/icon-src.png"

if [ ! -f "$ICON_SRC" ]; then
    echo "bundle: missing $ICON_SRC (run: python3 assets/gen_icon.py)" >&2
    exit 1
fi

"$ROOT/build.sh"

rm -rf "$APP"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources"
cp "$ROOT/yamufra" "$APP/Contents/MacOS/Yamufra"

BUILD_VERSION="$(git -C "$ROOT" rev-parse --short HEAD 2>/dev/null || echo unknown)"

cat > "$APP/Contents/Info.plist" << PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleName</key>
    <string>Yamufra</string>
    <key>CFBundleDisplayName</key>
    <string>Yamufra</string>
    <key>CFBundleExecutable</key>
    <string>Yamufra</string>
    <key>CFBundleIdentifier</key>
    <string>local.yamufra</string>
    <key>CFBundlePackageType</key>
    <string>APPL</string>
    <key>CFBundleShortVersionString</key>
    <string>0.1.0</string>
    <key>CFBundleVersion</key>
    <string>${BUILD_VERSION}</string>
    <key>CFBundleIconFile</key>
    <string>AppIcon</string>
    <key>LSMinimumSystemVersion</key>
    <string>14.0</string>
    <key>NSHighResolutionCapable</key>
    <true/>
    <key>LSApplicationCategoryType</key>
    <string>public.app-category.music</string>
    <key>NSHumanReadableCopyright</key>
    <string>Local build of Yamufra.</string>
</dict>
</plist>
PLIST

# Build the full iconset every iconutil expects, then convert to .icns.
TMP="$(mktemp -d)"
ICONSET="$TMP/AppIcon.iconset"
mkdir -p "$ICONSET"

make_size() {
    sips -z "$2" "$2" "$ICON_SRC" --out "$ICONSET/$1" >/dev/null
}

make_size icon_16x16.png 16
make_size icon_16x16@2x.png 32
make_size icon_32x32.png 32
make_size icon_32x32@2x.png 64
make_size icon_128x128.png 128
make_size icon_128x128@2x.png 256
make_size icon_256x256.png 256
make_size icon_256x256@2x.png 512
make_size icon_512x512.png 512
make_size icon_512x512@2x.png 1024

iconutil -c icns "$ICONSET" -o "$APP/Contents/Resources/AppIcon.icns"
rm -rf "$TMP"

codesign --force --sign - "$APP"

echo "bundled: $APP (version ${BUILD_VERSION})"
echo "launch:  open dist/Yamufra.app"
