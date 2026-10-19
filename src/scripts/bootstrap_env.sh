#!/usr/bin/env bash
# VolanteClone - reproducible local environment bootstrap (WSL2).
#
# System toolchain (install once, needs sudo):
#   sudo apt-get install -y build-essential cmake ninja-build mingw-w64 pkg-config \
#     libasound2-dev libjack-jackd2-dev libfreetype6-dev libx11-dev libxcomposite-dev \
#     libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev libxrender-dev \
#     libglu1-mesa-dev libcurl4-openssl-dev libgtk-3-dev libwebkit2gtk-4.1-dev
#
# This script keeps *Python* dependencies strictly project-local (.venv) and
# checks out the pinned JUCE submodule.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT"

echo "== VolanteClone bootstrap =="

for tool in python3 cmake ninja g++ x86_64-w64-mingw32-g++ pkg-config git; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "MISSING system tool: $tool" >&2
        exit 1
    fi
    printf '%-28s %s\n' "$tool" "$(command -v "$tool")"
done

if [ ! -d .venv ]; then
    echo "-- creating project-local Python venv (.venv)"
    python3 -m venv .venv
fi
.venv/bin/python -m pip install --quiet --upgrade pip
.venv/bin/python -m pip install --quiet -r requirements.txt
.venv/bin/python - <<'PY'
import numpy, scipy, matplotlib, soundfile, PIL
print("Python deps OK:", numpy.__version__, scipy.__version__,
      matplotlib.__version__, soundfile.__version__, PIL.__version__)
PY

if [ ! -f external/JUCE/CMakeLists.txt ]; then
    echo "-- fetching JUCE submodule (8.0.15, shallow)"
    git submodule update --init --depth 1
fi
echo "JUCE: $(git -C external/JUCE describe --tags --always 2>/dev/null || echo 'not available')"
echo "== done =="
