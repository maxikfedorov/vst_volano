# Changelog — VolanteClone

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
