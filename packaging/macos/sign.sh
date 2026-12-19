#!/usr/bin/env bash
# Signs NiceRack.app with a Developer ID, with the hardened runtime and a secure timestamp, as Apple's
# notary service requires. Run after bundle.sh, on a Mac whose keychain holds the certificate:
#   packaging/macos/sign.sh dist/NiceRack.app "Developer ID Application: Your Name (TEAMID)"
# The identity can also be the certificate's SHA-1 hash, as `security find-identity -v -p codesigning`
# lists it. Release builds on GitHub run this from macos.yml; notarizing comes after it there.
set -euo pipefail
app=${1:?NiceRack.app}
identity=${2:?signing identity}
here=$(cd "$(dirname "$0")" && pwd)
entitlements="$here/entitlements.plist"

sign() { codesign --force --timestamp --options runtime --sign "$identity" "$@"; }

# Inside out: every library and plug-in first, then the Qt frameworks, then the programs, then the app.
# (codesign --deep would sign them all the same way, which Apple advises against.)
while IFS= read -r -d '' f; do
  if file -b "$f" | grep -q 'Mach-O'; then sign "$f"; fi
done < <(find "$app/Contents" -type f ! -path '*/MacOS/*' ! -path '*.framework/*' -print0)
for fw in "$app"/Contents/Frameworks/*.framework; do
  [ -e "$fw" ] && sign "$fw"
done
# The window starts the engine, and both may open the microphone, so all three get the entitlements.
sign --entitlements "$entitlements" "$app/Contents/MacOS/kiwi-rack-engine"
sign --entitlements "$entitlements" "$app/Contents/MacOS/kiwi-rack-demo-radios"
sign --entitlements "$entitlements" "$app"

codesign --verify --strict --deep --verbose=2 "$app"
echo "Signed $app as: $(codesign -dvv "$app" 2>&1 | sed -n 's/^Authority=//p' | head -1)"
