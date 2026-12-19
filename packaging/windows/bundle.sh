#!/usr/bin/env bash
# Gathers Nice Rack and everything it needs into one folder that runs on any 64-bit Windows 10/11.
# Run in an MSYS2 UCRT64 shell after building:
#   packaging/windows/bundle.sh build dist/NiceRack
set -euo pipefail
build=${1:?build folder}
out=${2:?output folder}
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)

rm -rf "$out"
mkdir -p "$out"
cp "$build"/bin/nicerack.exe "$build"/bin/kiwi-rack-engine.exe "$build"/bin/kiwi-rack-demo-radios.exe "$out"/

deploy=$(command -v windeployqt6 || command -v windeployqt-qt6 || command -v windeployqt)
"$deploy" --release --no-translations --qmldir "$root/frontend/qml" "$out/nicerack.exe"
"$deploy" --release --no-translations "$out/kiwi-rack-engine.exe" "$out/kiwi-rack-demo-radios.exe"

# MSYS2's Qt looks for its QML modules under share/qt6/qml beside the program; windeployqt puts
# them in qml/, and its plugins in folders beside the program.
cat > "$out/qt.conf" <<'CONF'
[Paths]
Prefix = .
Plugins = .
QmlImports = qml
Qml2Imports = qml
CONF

# windeployqt brings Qt itself; the MinGW runtime, FFTW and the libraries Qt was built with
# (ICU, HarfBuzz, FreeType, zstd...) come from the MSYS2 prefix. Copy every DLL any file in the
# folder needs from there, until nothing new turns up.
prefix=${MINGW_PREFIX:-/ucrt64}
while :; do
    added=0
    while read -r dll; do
        [ -e "$out/$(basename "$dll")" ] && continue
        cp "$dll" "$out/"
        added=1
    done < <(find "$out" -iname '*.dll' -o -iname '*.exe' | while read -r f; do ldd "$f" 2>/dev/null || true; done |
             awk '{print $3}' | grep -i "^$prefix/bin/" | sort -u)
    [ "$added" = 0 ] && break
done

cp "$root/README.md" "$out/README.md"
cp "$root/docs/windows.md" "$out/Nice Rack on Windows.md"
[ -f "$root/LICENSE" ] && cp "$root/LICENSE" "$out/LICENSE.txt"
cp "$root/third_party/wdsp/COPYING" "$out/WDSP-COPYING.txt"
( cd "$out" && du -sh -- * | sort -rh | head -15 )
echo "Bundled into $out: $(find "$out" -type f | wc -l) files, $(du -sh "$out" | cut -f1)"
