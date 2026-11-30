#!/usr/bin/env bash
# Build the Windows x64 release artifacts: NSIS installer, portable ZIP, SHA256.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
VERSION="1.2.1"
DIST="$ROOT/dist"
VST3="$ROOT/build_win/VOLANO_artefacts/Release/VST3/VOLANO.vst3"
EXE="$ROOT/build_win/VOLANO_artefacts/Release/Standalone/VOLANO.exe"
SETUP="$DIST/VOLANO_v${VERSION}_Windows_x64_Setup.exe"
ZIP="$DIST/VOLANO_v${VERSION}_Windows_x64_Portable.zip"

for f in "$VST3/Contents/x86_64-win/VOLANO.vst3" "$EXE"; do
    [ -f "$f" ] || { echo "Missing build artifact: $f" >&2; exit 2; }
done

mkdir -p "$DIST"

echo "== NSIS installer =="
( cd "$ROOT/installer" && makensis volano_installer.nsi )

echo "== Portable ZIP =="
stage="$(mktemp -d /tmp/opencode/volano_portable.XXXXXX)"
pkg="$stage/VOLANO_v${VERSION}_Windows_x64_Portable"
mkdir -p "$pkg"
cp -a "$VST3" "$pkg/VOLANO.vst3"
cp -a "$EXE" "$pkg/VOLANO.exe"
cp -a "$ROOT/LICENSE" "$pkg/LICENSE"
cp -a "$ROOT/assets/volano.ico" "$pkg/VOLANO.ico"
cat > "$pkg/INSTALL.txt" <<'TXT'
VOLANO 1.2.1 — Windows x64 portable
===================================

VST3 plug-in
  Copy the whole VOLANO.vst3 folder to:
    C:\Program Files\Common Files\VST3\
  Then rescan plug-ins in your DAW. Ableton Live shows it as:
    VST3 -> FEDOROV -> VOLANO

Standalone
  Run VOLANO.exe directly. No installation is required.
  VOLANO.ico is included if you want a custom shortcut icon.

Remove the old bundle
  If you used a pre-1.2 build, delete:
    C:\Program Files\Common Files\VST3\VolanteClone.vst3

License: GNU GPL v3.0 (see LICENSE).
TXT
( cd "$stage" && zip -r -q "$ZIP" "VOLANO_v${VERSION}_Windows_x64_Portable" )

echo "== SHA256 =="
( cd "$DIST" && sha256sum "$(basename "$SETUP")" "$(basename "$ZIP")" > SHA256SUMS.txt )

ls -lh "$SETUP" "$ZIP" "$DIST/SHA256SUMS.txt"
cat "$DIST/SHA256SUMS.txt"
