# VOLANO — Progressive Multi-Head Magnetic Echo & Zero-Fizz Saturation

<img src="docs/images/volano_icon.png" width="104" align="right" alt="VOLANO icon">

**by FEDOROV Audio Labs**

[![Format](https://img.shields.io/badge/format-VST3%20%2F%20Standalone-89BCE6?style=flat-square)](https://github.com/maxikfedorov/vst_volano)
[![C++](https://img.shields.io/badge/C%2B%2B-20-89BCE6?style=flat-square)](https://isocpp.org/)
[![JUCE](https://img.shields.io/badge/JUCE-7-89BCE6?style=flat-square)](https://juce.com/)
[![Platforms](https://img.shields.io/badge/platform-Windows%20x64%20%7C%20Linux-89BCE6?style=flat-square)](https://github.com/maxikfedorov/vst_volano)
[![License](https://img.shields.io/badge/license-GPLv3-89BCE6?style=flat-square)](LICENSE)
[![Release](https://img.shields.io/badge/release-v1.2.1-89BCE6?style=flat-square)](https://github.com/maxikfedorov/vst_volano/releases/tag/v1.2.1)

VOLANO is a progressive four-head magnetic echo built around a real tape-style
record/playback loop. It combines the moving-head architecture of classic
Binson/Volante-style delays with a zero-fizz analog saturation engine, a
tempo-locked Time Warp, a diffuse space processor and a hard musical Ping-Pong.

![VOLANO cinematic hero](docs/images/volano_hero.png)

![VOLANO main view](docs/images/volano_main.png)

## Highlights

- **4-Head Magnetic Architecture** — four independent playback heads with
  Even / Triplet / Golden / Silver spacing, per-head gain, pan, offset and
  feedback routing. Head order and spacing morph smoothly without clicks.
- **Zero-Fizz Fat Saturation** — three hand-tuned topologies:
  Jiles-Atherton tape hysteresis, a 4-pole Moog-style ladder, and the tight
  Thall low-band crossover. Asymmetry, pre-tight HPF, sub-weight and ladder
  cutoff are exposed in the Advanced Drawer.
- **Expressive REPEATS at every REC LEVEL** — v1.2.1 moves the feedback
  injection after the non-linear stage and uses a calibrated **0.96 loop
  gain**. At 65 % repeats the second and third echoes decay at **0.624** per
  pass in all three topologies; 95 % gives a long dense tail and 115 % blooms
  into stable, warm self-oscillation.
- **Ping-Pong** — Off / R-L-R-L / L-R-L-R, with a 20 ms smoothed hard cross-pan
  and a dedicated sky-blue state on the pedal.
- **Time Warp** — smooth LFO, Snap Back and Random Snap, tempo-locked to the
  host PPQ grid with selectable note divisions.
- **Space Engine** — Warm Cloud diffuser, Timeline Smear and Dark
  Sub-Shimmer with ducking and smear control.
- **4x / 8x oversampling** and **Zero-Idle Hibernation** — the engine sleeps
  after 2 s below −110 dBFS and wakes on the first transient with zero extra
  latency.
- **Fast-math DSP** — Padé `tanh` / Langevin approximations and a stereo SIMD
  ladder, built for SSE2-class x86-64 CPUs (no AVX requirement).
- **Factory presets + user presets**, A/B compare, undo/redo, dirty-preset
  indicator and a full Help Mode.

![VOLANO magnetic head detail](docs/images/volano_detail.png)

![VOLANO Advanced Drawer](docs/images/volano_advanced.png)

## Install

### Windows installer

Download **[VOLANO v1.2.1 for Windows x64](https://github.com/maxikfedorov/vst_volano/releases/tag/v1.2.1)** and run the installer. The installer contains:

- **VOLANO VST3 Plugin** → `C:\Program Files\Common Files\VST3\VOLANO.vst3`
- **VOLANO Standalone App** → `C:\Program Files\FEDOROV\VOLANO\VOLANO.exe`
  with a Start-menu shortcut.

The uninstaller is registered in Windows *Apps & features*.

### Manual VST3 copy

Copy the `VOLANO.vst3` bundle to:

```text
C:\Program Files\Common Files\VST3\
```

Then rescan plug-ins in your DAW. In Ableton Live the plug-in appears as
`VST3 → FEDOROV → VOLANO`.

### Portable

Download the portable ZIP from the same release, extract it, and copy
`VOLANO.vst3` to your VST3 folder. `VOLANO.exe` runs without installation.

## Build from source

### Requirements

- CMake 3.22+
- C++20 compiler (GCC 11+ / Clang 13+ / MSVC 2022)
- JUCE 7 in `external/JUCE` (submodule)
- Windows cross-build: `mingw-w64` (`x86_64-w64-mingw32-g++`)
- Installer (optional): `nsis` / `makensis`

### Windows x64 from WSL2

```bash
cmake -S . -B build_win \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-mingw-w64-x86_64.cmake \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build_win --target VOLANO_VST3 VOLANO_Standalone -j 4
./src/scripts/deploy_vst3.sh          # per-user deploy
./src/scripts/deploy_vst3.sh --system # UAC, Program Files
```

The release targets are stripped automatically (`strip --strip-unneeded`).

### Native Linux (headless DSP + UI snapshots)

```bash
cmake -S . -B build_linux -DCMAKE_BUILD_TYPE=Release
cmake --build build_linux --target volante_cli volante_ui_snapshot sat_probe -j 4
```

`volante_cli` renders WAV files offline, `volante_ui_snapshot` produces the
documentation screenshots, and `sat_probe` measures the saturation loop gain.

### Validation

```bash
.venv/bin/python src/scripts/validate_iter_7.py
.venv/bin/python src/scripts/validate_iter_6.py
```

## Repository layout

```text
src/dsp/         DSP graph, saturation, delay line, space, energy guard
src/processor/   APVTS parameters, processor, editor
src/ui/          Pedal, drawer, plots, Ping-Pong, About overlay
src/cli/         Offline renderer, UI snapshot, saturation probe
src/scripts/     Calibration, validation, plotting, deploy, installer helpers
assets/          Pedal artwork, knob sprites, layout.json
docs/            Architecture reference and showcase images
installer/       NSIS installer script
reports/         Engineering reports and numeric validation plots
```

The full parameter registry, DSP signal flow and iteration history are in
[`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md). The repeatable release checklist
is in [`docs/RELEASE.md`](docs/RELEASE.md).

## License

VOLANO is released under the **GNU General Public License v3.0**. See
[`LICENSE`](LICENSE).

JUCE 7 is used under the GPLv3 open-source license. If you distribute a binary
build, you must provide the corresponding source code under the same license.

---

**FEDOROV Audio Labs** · 2026 · Built with C++20, JUCE 7 and a zero-tolerance
approach to digital fizz.
