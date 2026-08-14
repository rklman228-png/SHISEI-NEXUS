#!/usr/bin/env bash
set -euo pipefail

[ "$#" -eq 3 ] || { echo "usage: package_ipa.sh base.ipa tweak.dylib output.ipa" >&2; exit 2; }
BASE_IPA="$1"
DYLIB="$2"
OUT="$3"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

unzip -q "$BASE_IPA" -d "$WORK/ipa"
APP="$(find "$WORK/ipa/Payload" -maxdepth 1 -type d -name '*.app' | head -n 1)"
[ -n "$APP" ] || { echo "No Payload/*.app" >&2; exit 1; }
EXEC_NAME="$(/usr/libexec/PlistBuddy -c 'Print :CFBundleExecutable' "$APP/Info.plist")"
EXEC="$APP/$EXEC_NAME"
[ -f "$EXEC" ] || { echo "App executable not found" >&2; exit 1; }

mkdir -p "$APP/Frameworks"
cp "$DYLIB" "$APP/Frameworks/SO2ESP.dylib"
chmod 755 "$APP/Frameworks/SO2ESP.dylib"

"${INSERT_DYLIB_BIN:-insert_dylib}" --inplace --strip-codesig --all-yes '@executable_path/Frameworks/SO2ESP.dylib' "$EXEC"
find "$APP" -name '_CodeSignature' -type d -prune -exec rm -rf {} + || true
rm -f "$APP/embedded.mobileprovision" || true

(
  cd "$WORK/ipa"
  zip -qry "$OUT" Payload
)
