#!/usr/bin/env bash
# Gathers Nice Rack into one NiceRack.app that runs without Homebrew, for trying a build on a Mac.
# Run after building with Homebrew's Qt:
#   packaging/macos/bundle.sh build dist/NiceRack.app
# The app is signed only ad hoc, not by a registered developer, so the first time it is opened
# macOS blocks it: System Settings > Privacy & Security > Open Anyway (or run
# xattr -dr com.apple.quarantine NiceRack.app). Right-click Open no longer gets past it on recent macOS.
# Releases are then signed with a Developer ID by sign.sh and notarized by Apple (see macos.yml).
set -euo pipefail
build=${1:?build folder}
app=${2:?output .app}
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
# macOS takes only numbers here (0.9.0); the full version (0.9.0-beta.1) is in About and the zip's name.
version=$("$root/packaging/version.sh" --numeric)

rm -rf "$app"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
# The window starts the engine from its own folder, so all three programs sit side by side.
cp "$build"/bin/nicerack "$build"/bin/kiwi-rack-engine "$build"/bin/kiwi-rack-demo-radios "$app/Contents/MacOS/"

cat > "$app/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>CFBundleName</key><string>Nice Rack</string>
  <key>CFBundleDisplayName</key><string>Nice Rack</string>
  <key>CFBundleIdentifier</key><string>io.github.n9bc.nicerack</string>
  <key>CFBundleExecutable</key><string>nicerack</string>
  <key>CFBundleIconFile</key><string>nicerack</string>
  <key>CFBundlePackageType</key><string>APPL</string>
  <key>CFBundleShortVersionString</key><string>$version</string>
  <key>CFBundleVersion</key><string>$version</string>
  <key>LSMinimumSystemVersion</key><string>13.0</string>
  <key>NSHighResolutionCapable</key><true/>
  <key>NSMicrophoneUsageDescription</key><string>Nice Rack listens to your radio's receive audio for the Hearing test.</string>
</dict>
</plist>
PLIST

deploy=$(command -v macdeployqt || echo "$(brew --prefix qt)/bin/macdeployqt")
"$deploy" "$app" -qmldir="$root/frontend/qml" \
    -executable="$app/Contents/MacOS/kiwi-rack-engine" \
    -executable="$app/Contents/MacOS/kiwi-rack-demo-radios"

cp "$root/README.md" "$root/LICENSE" "$here/nicerack.icns" "$app/Contents/Resources/"
cp "$root/third_party/wdsp/COPYING" "$app/Contents/Resources/WDSP-COPYING.txt"
# macdeployqt rewrites the programs, which breaks their signatures; Apple silicon runs nothing unsigned.
codesign --force --deep --sign - "$app"
echo "Bundled into $app: $(du -sh "$app" | cut -f1)"
