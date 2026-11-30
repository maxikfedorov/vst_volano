#!/usr/bin/env bash
# VOLANO - deploy the Windows VST3 bundle from WSL2.
#
# Default (no UAC):  C:\Users\<user>\AppData\Local\Programs\Common\VST3\VOLANO.vst3
# --system (UAC):    C:\Program Files\Common Files\VST3\VOLANO.vst3
#
# Usage:
#   ./src/scripts/deploy_vst3.sh [--system] [--source <path/to/VOLANO.vst3>]
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
SOURCE_DEFAULT="$ROOT/build_win/VOLANO_artefacts/Release/VST3/VOLANO.vst3"
SOURCE="$SOURCE_DEFAULT"
SYSTEM=0

while [ $# -gt 0 ]; do
    case "$1" in
        --system) SYSTEM=1 ;;
        --source) SOURCE="${2:?--source needs a path}"; shift ;;
        -h|--help)
            sed -n '2,12p' "$0"
            exit 0 ;;
        *) echo "Unknown argument: $1" >&2; exit 2 ;;
    esac
    shift
done

if [ ! -d "$SOURCE" ]; then
    echo "VST3 bundle not found: $SOURCE" >&2
    echo "Build it first: cmake --build build_win --target VOLANO_VST3 -j 4" >&2
    exit 3
fi

# Optional VST3 3.7 moduleinfo.json. The helper is a Windows .exe, so it runs
# under Wine. Failure is non-fatal: the plugin bundle is valid without it.
generate_moduleinfo() {
    local bundle="$1"
    local helper="$ROOT/build_win/juce_vst3_helper.exe"
    local output="$bundle/Contents/Resources/moduleinfo.json"

    if [ "${VOLANTE_SKIP_MODULEINFO:-0}" = "1" ]; then
        echo "moduleinfo: skipped by VOLANTE_SKIP_MODULEINFO=1"
        return 0
    fi
    if [ -s "$output" ]; then
        echo "moduleinfo: already present"
        return 0
    fi
    if [ ! -f "$helper" ]; then
        echo "moduleinfo: helper not built (optional, continuing)"
        return 0
    fi
    if ! command -v wine >/dev/null 2>&1; then
        echo "moduleinfo: wine not available (optional, continuing)"
        return 0
    fi

    mkdir -p "$bundle/Contents/Resources"

    local win_bundle win_output
    if [[ "$bundle" == /mnt/* ]]; then
        win_bundle="$(wslpath -w "$bundle")"
        win_output="$(wslpath -w "$output")"
    else
        win_bundle="Z:$(printf '%s' "$bundle" | sed 's#/#\\#g')"
        win_output="Z:$(printf '%s' "$output" | sed 's#/#\\#g')"
    fi

    if WINEDEBUG=-all wine "$helper" -create -version 1.2.1 \
            -path "$win_bundle" -output "$win_output" >/dev/null 2>&1 \
       && [ -s "$output" ]; then
        echo "moduleinfo: generated (VST 3.7 manifest)"
    else
        rm -f "$output"
        echo "moduleinfo: generation failed (optional, continuing)" >&2
    fi
}

generate_moduleinfo "$SOURCE"

if [ -z "${WIN_USER:-}" ]; then
    WIN_USER="$(powershell.exe -NoProfile -Command '$env:USERNAME' 2>/dev/null | tr -d '\r\n')"
fi
if [ -z "$WIN_USER" ]; then
    echo "Cannot detect the Windows user name. Set WIN_USER=<name>." >&2
    exit 2
fi
USER_VST3="/mnt/c/Users/$WIN_USER/AppData/Local/Programs/Common/VST3"
USER_DEST="$USER_VST3/VOLANO.vst3"
SYSTEM_VST3="/mnt/c/Program Files/Common Files/VST3"
SYSTEM_DEST="$SYSTEM_VST3/VOLANO.vst3"

echo "Source: $SOURCE"

if [ "$SYSTEM" -eq 0 ]; then
    mkdir -p "$USER_VST3"
    if [ -e "$USER_DEST" ]; then
        rm -rf -- "$USER_DEST"
    fi
    # Remove the obsolete v1.x bundle so DAWs cannot list a duplicate plug-in.
    rm -rf -- "$USER_VST3/VolanteClone.vst3"
    cp -a "$SOURCE" "$USER_DEST"

    if [ -d "$USER_DEST" ]; then
        echo "Deployed (per-user, no UAC):"
        echo "  $USER_DEST"
        echo "Add this folder as a custom VST3 folder in Ableton if it is not scanned automatically:"
        echo "  C:\\Users\\$WIN_USER\\AppData\\Local\\Programs\\Common\\VST3"
        exit 0
    fi

    echo "Deployment failed: $USER_DEST" >&2
    exit 4
fi

# --system: stage on a Windows-visible path, then elevate a replace+verify
# PowerShell script via UAC. xcopy /Y can silently leave a read-only old binary
# in Program Files, which makes Ableton keep loading the previous build.
if powershell.exe -NoProfile -Command "if (Get-Process | Where-Object { \$_.ProcessName -like 'Ableton Live*' }) { exit 0 } else { exit 1 }"; then
    echo "Ableton Live is running and has the VST3 loaded." >&2
    echo "Close Ableton (save your project), then run this command again." >&2
    exit 7
fi

STAGE_WIN_DIR="/mnt/c/Users/Public/VOLANO_deploy"
STAGE="$STAGE_WIN_DIR/VOLANO.vst3"
STATUS_FILE="$STAGE_WIN_DIR/deploy_status.txt"
PS1="$STAGE_WIN_DIR/deploy_system.ps1"
mkdir -p "$STAGE_WIN_DIR"
if [ -e "$STAGE" ]; then
    rm -rf -- "$STAGE"
fi
cp -a "$SOURCE" "$STAGE"
rm -f "$STATUS_FILE"

cat > "$PS1" <<'PS1'
$ErrorActionPreference = 'Stop'
$src = 'C:\Users\Public\VOLANO_deploy\VOLANO.vst3'
$dst = 'C:\Program Files\Common Files\VST3\VOLANO.vst3'
$status = 'C:\Users\Public\VOLANO_deploy\deploy_status.txt'
try {
    $old = 'C:\Program Files\Common Files\VST3\VolanteClone.vst3'
    if (Test-Path -LiteralPath $old) {
        Remove-Item -LiteralPath $old -Recurse -Force
    }
    if (Test-Path -LiteralPath $dst) {
        Remove-Item -LiteralPath $dst -Recurse -Force
    }
    Copy-Item -LiteralPath $src -Destination $dst -Recurse -Force
    $exe = Join-Path $dst 'Contents\x86_64-win\VOLANO.vst3'
    if (-not (Test-Path -LiteralPath $exe)) { throw 'Copied bundle has no x86_64-win binary' }
    (Get-Item -LiteralPath $exe).LastWriteTimeUtc.ToString('o') | Set-Content -LiteralPath $status -Encoding ascii
    'OK' | Add-Content -LiteralPath $status -Encoding ascii
} catch {
    'FAIL: ' + $_.Exception.Message | Set-Content -LiteralPath $status -Encoding ascii
    exit 1
}
PS1

echo "Requesting UAC elevation for C:\\Program Files\\Common Files\\VST3 ..."
echo "Close Ableton first if Windows reports that the plug-in file is in use."
powershell.exe -NoProfile -Command "Start-Process powershell -Verb RunAs -Wait -ArgumentList '-NoProfile','-ExecutionPolicy','Bypass','-File','C:\Users\Public\VOLANO_deploy\deploy_system.ps1'"

if [ ! -f "$STATUS_FILE" ] || ! grep -q 'OK' "$STATUS_FILE"; then
    echo "System deployment failed or UAC was cancelled." >&2
    [ -f "$STATUS_FILE" ] && cat "$STATUS_FILE" >&2
    echo "Staged bundle: $STAGE" >&2
    exit 5
fi

SOURCE_MD5="$(md5sum "$SOURCE/Contents/x86_64-win/VOLANO.vst3" | awk '{print $1}')"
DEST_MD5="$(md5sum "$SYSTEM_DEST/Contents/x86_64-win/VOLANO.vst3" 2>/dev/null | awk '{print $1}')"

if [ -z "$DEST_MD5" ] || [ "$SOURCE_MD5" != "$DEST_MD5" ]; then
    echo "System deployment verification FAILED." >&2
    echo "  source md5: ${SOURCE_MD5:-missing}" >&2
    echo "  system md5: ${DEST_MD5:-missing}" >&2
    exit 6
fi

echo "Deployed and verified (system-wide): $SYSTEM_DEST"
echo "  md5: $DEST_MD5"
echo "If Ableton still shows an old build, close it and rescan the VST3 folder."
