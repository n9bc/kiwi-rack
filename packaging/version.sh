#!/usr/bin/env bash
# Prints Nice Rack's version as people see it, such as 0.9.0-beta.1, from CMakeLists.txt.
#   packaging/version.sh            0.9.0-beta.1
#   packaging/version.sh --numeric  0.9.0 (for places that take only numbers, such as macOS's Info.plist)
set -euo pipefail
cmake_lists="$(cd "$(dirname "$0")/.." && pwd)/CMakeLists.txt"
numeric=$(sed -n 's/^project(KiwiRack VERSION \([0-9.]*\).*/\1/p' "$cmake_lists")
suffix=$(sed -n 's/^set(NICERACK_VERSION_SUFFIX "\(.*\)")$/\1/p' "$cmake_lists")
[ -n "$numeric" ] || { echo "version.sh: no version in $cmake_lists" >&2; exit 1; }
if [ "${1:-}" = "--numeric" ]; then echo "$numeric"; else echo "$numeric$suffix"; fi
