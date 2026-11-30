# Changelog — VOLANO (by FEDOROV)

## v1.2.1 — Iteration 7 “REPEATS release” (2026-11-30)

### Fixed — REPEATS at high REC LEVEL
- The feedback signal is no longer re-saturated inside the non-linear record
  shaper. Saturation stays on the input/first pass, and feedback is injected
  **after** the shaper with a fixed **0.96 loop gain**.
- 65 % repeats now decays at **0.624** per pass in Studio, Drum and Tape at
  both REC 5 and REC 8 (measured; previous builds collapsed to 0.05–0.4).
- 95 % repeats gives a **12-repeat audible tail** with a 0.912 median ratio.
- 115 % repeats enters a bounded warm self-oscillation: peak **−0.1 dBFS**,
  0 NaN/Inf, 0 clipped samples over 15 s.
- Four active feedback heads are normalized with `1 / sqrt(N)`; the 4-head
  torture render peaks at −0.169 dBFS with no runaway.
- Tape/Drum bias is now a fixed field offset instead of being multiplied by
  drive, restoring small-signal sensitivity at high REC LEVEL.
- Exact silence is preserved: `REC LEVEL 0 → 10 → 0`, Repeats 90 %, Mix 100 %,
  Output +12 dB → peak `null` (digital zero, < −120 dBFS).

### UI
- Dirty-preset `*` moved 14 px left, away from the ComboBox chevron.

### Branding
- Added a full icon/installer pack generated from `assets/pedal_icon.png`:
  multi-size `volano.ico`, 512 px master, NSIS header/welcome bitmaps,
  cinematic README hero/detail and a 1280×640 social preview.
- NSIS installer now uses the custom icon for installer/uninstaller and both
  MUI header/welcome images; Standalone builds with `ICON_BIG/ICON_SMALL`.
- Added `cmake/wsl-bin/attrib` no-op shim for the JUCE VST3 icon post-build on WSL.
- Added numeric visual audit (`audit_visual_assets.py`, 15/15 PASS).

### Release engineering
- Version **1.2.1** in CMake, About, installer and deploy script.
- NSIS Modern UI 2 installer for Windows x64 with VST3 + Standalone
  components and a registered uninstaller.
- Portable ZIP with VST3 bundle, Standalone and `INSTALL.txt`.
- `dist/SHA256SUMS.txt`, `LICENSE` (GPLv3), English GitHub README and
  `docs/ARCHITECTURE.md`.
- Published GitHub Release: https://github.com/maxikfedorov/vst_volano/releases/tag/v1.2.1
- Validation: `validate_iter_7.py` **8/8 PASS**, `validate_iter_6.py`
  **18/18 PASS**.


## v1.2.0 — Iteration 6 “VOLANO” (2026-11-30)

### Rebrand
- Product is now **VOLANO by FEDOROV** (`VOLANO.vst3`, `VOLANO.exe`, `PLUGIN_CODE Vlno`).
- New Top-Bar wordmark `FEDOROV / VOLANO`; underline width measured from the
  rendered word instead of a hard-coded 71 px.
- About card: **VOLANO v1.2 (by FEDOROV)**; preset folder moved to
  `Documents/FEDOROV/VOLANO/Presets/` and auto-created.
- `deploy_vst3.sh` deploys `VOLANO.vst3` and removes the obsolete
  `VolanteClone.vst3` from the per-user (and system) VST3 folder.

### New artwork and layout
- `pedal_bg_v4.png` (1536×1024) calibrated with OpenCV-style masks: 11 silver
  rings, 11 green lenses/LEDs, 3 footswitches and the dotted SPACING circle.
  `layout.json` regenerated; rows/columns snapped exactly, 56 px air preserved.
- `ppong.png` alpha-cropped/normalised to `assets/ppong_icon.png` and embedded.
- **Sky-blue palette:** the v4 display accent was measured at `#8CBCEC`; all
  pale-green UI accents were replaced with `#89BCE6` / `#5FA9E6` / `#CFE8FB`.
  Ping-Pong `L-R-L-R` is now sky blue instead of lime.

### UI
- Advanced Drawer reduced to three tabs; HEAD MATRIX page removed (APVTS head
  parameters remain for preset/engine compatibility).
- New tri-state Ping-Pong button right of the TIME note: Off (28 %), R-L-R-L
  (white), L-R-L-R (sky blue). Pan changes are smoothed over 20 ms.
- Preset arrows moved 4 px out; dirty-preset `*` indicator.
- Four engineering plots are now three (one per remaining tab).

### DSP / performance
- `fastTanh` [7/6] Padé + `fastLangevin` (max error 7.2e-5); stereo ladder
  processed through `juce::dsp::SIMDRegister<float>` (SSE2-safe, no AVX flags).
- Zero-Idle Hibernation: below −110 dBFS for 2 s the engine skips oversampling,
  saturation, delay and space and outputs digital silence; first sample above
  −100 dBFS wakes it with no extra latency.
- Release strip enabled in CMake for the Windows VST3/Standalone.
- Measured RTF on a 5 s riff: 4x **0.070** (Iteration 3: 0.104), 8x **0.116**
  (0.191); idle RTF **0.014** vs active **0.071** (≈5.1× speed-up).

### Validation
- `validate_iter_6.py` — **18/18 PASS**: Ping-Pong L/R direction, clickless
  switching, hibernation/wake, fast-math accuracy, 5 sample rates × 5 block
  sizes + fuzz (33 cases, 0 NaN/Inf, peak ≤ 0 dBFS), UI/rebrand checks.
- Collage `reports/iter_6_plots/visual_summary_collage.png`.

## v1.1.1 — Post-release polish (2026-10-20)

- Removed duplicated `Y`/axis captions from all four Advanced Drawer plots and
  stretched each graph over the full 72 px miniature down to the drawer edge.
- Removed the `OFF / HALF / FULL + FB` controls from HEAD MATRIX; head state is
  read directly from the pedal buttons again.
- Added `P_WARP_MODE` (`Smooth LFO / Snap Back / Random Snap`). Snap modes make
  a sudden delay-time jump followed by a smooth exponential return; Random Snap
  randomizes direction and occasionally skips grid steps.
- Enlarged the About / Credits typography (21 px title, 13.5 px subtitle,
  14 px body, 12 px build plate) and the card itself.
- Added `P_WARP_SYNC_DIV`: with the TIME note icon active, Snap Back / Random
  Snap jumps follow the host beat grid (PPQ-aligned); the WARP SPEED knob becomes
  WARP DIV and shows note values. Jump depth is 2–32 % of the current delay time,
  capped at 180 ms.
- Fixed mojibake in UI strings: em dash, `×` and `µs` are now built with
  `juce::String::fromUTF8` instead of raw high-byte `const char*` literals.
- Validation `validate_iter_5b.py`: **33/33 PASS**. Windows binaries archived in
  `backups/v1.1.1/`.

## v1.1.0 — Iteration 5B “Golden Master” (2026-10-20)

### Fixed
- **Critical DSP:** complete silence during fast `REC LEVEL` movement on a zero
  input. Every saturation topology now subtracts the exact zero-point value
  `f(0, G, bias)` computed at the current instantaneous drive/bias, and a
  zero-signal bias gate fades the magnetic/diode bias out below −75 dBFS.
  Verified with `0 → 10 → 0` sweeps at Repeats 90 %, Mix 100 %, Output +12 dB:
  peak **< −120 dBFS** on Tape JA, Moog Fat and Thall Tight.
- **Spotlight:** round knobs/toggles now use circular halos (`addEllipse`,
  R = 63 source px) instead of rectangles that crossed the printed labels.
  Only the unified 4×2 head-button block uses a rounded rectangle.

### Added
- Four real engineering plots in the Advanced Drawer (68 px tall, 40 FPS,
  translucent blueprint grid, X/Y captions):
  running shaped sine vs dotted reference, tape wow/flutter/dropouts/azimuth,
  four-head gain/pan/offset time diagram with echo decay, and a smeared echo
  cloud with dark sub-shimmer, ducking threshold and time warp.
- `AboutOverlayComponent`: clickable `FEDOROV / VOLANTE` logo opens a centred
  Credits / Manifesto card; closes by `[ × ]`, outside click or `Esc`.
- Compact `OFF / HALF / FULL + FB` head-state controls above each HEAD MATRIX
  column, synchronised with the pedal head buttons.
- Hover `PointingHandCursor` and hover feedback for all interactive Top-Bar,
  drawer, logo, Warp/Note and head controls.
- Double-click reset to the parameter default on every rotary knob (pedal,
  Top-Bar MIX/OUT and Advanced Drawer).

### Removed
- `F12 Debug Layout Mode`, the `Edit Layout (F12)` menu item, the layout debug
  overlay/drag/wheel code, layout save/clipboard helpers and the obsolete
  `SYS_UI_DEBUG` parameter. `layout.json` coordinates are now final.

### Release
- Windows VST3 x64 + Standalone and native Linux CLI/snapshot builds.
- `validate_iter_5b.py`: **28/28 PASS**, collage
  `reports/iter_5b_plots/visual_summary_collage.png`, report
  `reports/iter_5b_report.md`. Git tag `v1.1.0`; binaries archived in
  `backups/v1.1.0/`.

## v1.0.0 — Iteration 5 “Ableton Live release candidate” (2026-10-20)

- Advanced Drawer with four tabs, contextual spotlight, 28 advanced parameters,
  six factory presets, master limiter, new neural Top-Bar, 56 px pedal air,
  optical SPACING alignment, tape/switch mip caches.
- Validation: `validate_iter_5.py` — 65/65 PASS.
- Git tag `v1.0.0`; source + Windows binaries archived in
  `backups/v1.0.0/` (local backup, not committed to git).

## Earlier iterations

See `reports/iter_1A_report.md` … `reports/iter_5_report.md` and the `TODO.md`
iteration tracker. Binary/source snapshots are kept under `backups/<version>/`;
releases are additionally identified by git tags `v1.0.0`, `v1.1.0`.
