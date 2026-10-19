#!/usr/bin/env bash
# VolanteClone - deploy the Windows VST3 bundle from WSL2.
#
# Default (no UAC):  C:\Users\<user>\AppData\Local\Programs\Common\VST3\VolanteClone.vst3
# --system (UAC):    C:\Program Files\Common Files\VST3\VolanteClone.vst3
#
# Usage:
#   ./src/scripts/deploy_vst3.sh [--system] [--source <path/to/VolanteClone.vst3>]
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
SOURCE_DEFAULT="$ROOT/build_win/VolanteClone_artefacts/Release/VST3/VolanteClone.vst3"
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
    echo "Build it first: cmake --build build_win --target VolanteClone_VST3 -j 4" >&2
    exit 3
fi

WIN_USER="${WIN_USER:-maxik}"
USER_VST3="/mnt/c/Users/$WIN_USER/AppData/Local/Programs/Common/VST3"
USER_DEST="$USER_VST3/VolanteClone.vst3"
SYSTEM_VST3="/mnt/c/Program Files/Common Files/VST3"
SYSTEM_DEST="$SYSTEM_VST3/VolanteClone.vst3"

echo "Source: $SOURCE"

if [ "$SYSTEM" -eq 0 ]; then
    mkdir -p "$USER_VST3"
    if [ -e "$USER_DEST" ]; then
        rm -rf -- "$USER_DEST"
    fi
    cp -a "$SOURCE" "$USER_DEST"

    if [ -d "$USER_DEST" ]; then
        echo "Deployed (per-user, no UAC):"
        echo "  $USER_DEST"
        echo "Add this folder as a custom VST3 folder in Ableton if it is not scanned automatically:"
        echo "  C:\\Users\\maxik\\AppData\\Local\\Programs\\Common\\VST3"
        exit 0
    fi

    echo "Deployment failed: $USER_DEST" >&2
    exit 4
fi

# --system: stage on a Windows-visible path, then elevate xcopy via UAC.
STAGE_WIN_DIR="/mnt/c/Users/Public/VolanteClone_deploy"
STAGE="$STAGE_WIN_DIR/VolanteClone.vst3"
mkdir -p "$STAGE_WIN_DIR"
if [ -e "$STAGE" ]; then
    rm -rf -- "$STAGE"
fi
cp -a "$SOURCE" "$STAGE"

echo "Requesting UAC elevation for C:\\Program Files\\Common Files\\VST3 ..."
powershell.exe -NoProfile -Command "Start-Process cmd -ArgumentList '/c xcopy \"C:\\Users\\Public\\VolanteClone_deploy\\VolanteClone.vst3\" \"C:\\Program Files\\Common Files\\VST3\\VolanteClone.vst3\" /E /I /Y' -Verb RunAs -Wait"

if [ -d "$SYSTEM_DEST" ]; then
    echo "Deployed (system-wide): $SYSTEM_DEST"
    echo "If Ableton still shows an old build, rescan the VST3 folder or restart Ableton."
else
    echo "System deployment not confirmed. The UAC prompt may have been cancelled." >&2
    echo "Staged bundle: $STAGE" >&2
    exit 5
fi
