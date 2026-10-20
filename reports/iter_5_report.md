# Iteration 5 — VolanteClone v1.0 Release Report

**Status:** COMPLETE — Advanced Drawer, Spotlight, Neural DSP Top-Bar, smoothed switch sprites, 56 px pedal air, optical SPACING alignment, `P_OUTPUT` with `-0.1 dBFS` master ceiling, six factory presets, Linux/Windows release builds. Per-user Windows deploy is verified; the system-wide copy is blocked while Ableton has the old DLL loaded.

**Validation:** `validate_iter_5.py` — **65/65 PASS**. 28/28 Advanced Drawer parameters demonstrably change the audio. 0 NaN / 0 Inf / 0 clipped samples.

---

## 1. Executive Summary

1. **Advanced Drawer v1.0** added: four tabs (`DRIVE & FAT`, `TAPE & WOW`, `HEAD MATRIX`, `SPACE & TIME`), 180 ms cubic-eased slide at 60 Hz, top edge exactly at `y = 358` under the black pedal plate.
2. **Contextual Spotlight** added: the pedal is dimmed with a `rgba(10,12,14,0.52)` mask and light windows/rings highlight the active controls. The connector lasso from the drawer to the controls is disabled (`drawAdvancedLasso = false`) and left in the code as a parked idea.
3. **Top-Bar redesigned** in three airy clusters: logo + Undo/Redo; A/B + 150 px preset browser + Save + morphing pedal/circuit icon; MIX + OUTPUT + Distressor IN/OUT + `⋮`.
4. **`P_OUTPUT` added** (`-24…+12 dB`) after MIX, followed by a smooth `-0.1 dBFS` master ceiling. The internal loop `EnergyGuard` keeps its `+6 dBFS` emergency ceiling.
5. **Geometry fixed:** `SPACING` moved to the fitted dotted-circle X (`903.7877`, ΔX `-4.3668 px`), the four left knobs moved by the same ΔX, the right quartet was made an exact rectangle congruent to the left quartet, and the pedal air increased from 28 to **56 source px**. Knobs are `R=60`.
6. **Switch sprites polished:** `GaussianBlur(0.85)`, highlights above 240 compressed toward 225, and `SpriteMipCache` levels `64/96/128/160 px` for TYPE/SPEED.
7. **Help Mode moved to `⋮`**, with 14.5 px bold / 13 px body / 12 px hotkey cards, 8 px rounded corners and transparent outside corners. The old `?`, `TAPE` and status text are gone. Advanced category typography was enlarged and checked for collisions.
8. **Six factory presets** rebuilt around the v1.0 feature set. Preset names are centred in the browser.
9. **Signal preview** added to every Advanced tab: a 30 Hz mini oscilloscope shows the synthetic response of the visible knobs.
10. **Showroom background:** default surround is `#E3DAC9`; seven candidate backgrounds were rendered at 2× for selection.
11. **Release builds:** Linux VST3/Standalone and Windows VST3/Standalone, `moduleinfo.json`, verified per-user Windows deploy. System deploy is guarded against a running Ableton and will be rerun after closing Live.

---

## 2. Architecture & Technical Decisions

### 2.1 Advanced Drawer

`AdvancedDrawerComponent` is a self-animating component:

- fixed height `279 px` (`637 - 358`);
- Y position animates from `637` (closed) to `358` (open);
- 60 Hz timer, `180 ms` cubic easing `1 - (1-t)^3`;
- background `rgba(22,25,29,0.92)`, top line `#3A4048` 1.5 px;
- four vertically stacked tabs at x=8, width 142; content page at x=165, 690×245.

Controls:

- `ModernKnobComponent`: dark glass vector body, rim, glowing `#88F050` value arc, name above, exact value below.
- `SegmentedControl`: three-segment horizontal strip attached with `juce::ParameterAttachment`.
- All controls are APVTS-attached; no custom parameter plumbing.

Tab contents:

| Tab | Controls |
|---|---|
| DRIVE & FAT | SAT TOPOLOGY, ASYMMETRY, PRE-TIGHT CUT, SUB WEIGHT, LADDER CUTOFF |
| TAPE & WOW | WOW DEPTH, WOW RATE, FLUTTER, CRINKLE & DROPS, STEREO AZIMUTH |
| HEAD MATRIX | 4 × (GAIN, PAN, OFFSET) |
| SPACE & TIME | SPACE ALGORITHM, SMEAR DIFFUSION, DUCKING, WARP DEPTH, WARP SPEED |

### 2.2 Spotlight

`PedalCanvas` owns the overlay:

- `setAdvancedHighlight(ids, strength, origin)` computes the target rectangles from `layout.json` and the current crop transform;
- draw order: dark even-odd mask with rounded holes and green glow rings; the connector line is guarded by `constexpr bool drawAdvancedLasso = false`;
- a 60 Hz internal timer interpolates `spotlightAlpha` toward the selected tab target;
- tab groups match the specification exactly:
  - Drive & Fat → Rec Level + Type;
  - Tape & Wow → Mechanics, Low Cut, Wear, Speed;
  - Head Matrix → 8 head buttons + Spacing;
  - Space & Time → Spring, Repeats, Time + Warp icon.

### 2.3 Signal preview

`WaveformPreviewComponent` sits at the bottom of every Advanced page (`690×46`, 30 Hz). It reads only APVTS raw values and draws an input reference plus green L/R output traces:

- **Drive & Fat:** saturation drive, asymmetry bias, pre-tight bass trim, sub bump and ladder low-pass;
- **Tape & Wow:** wow/flutter phase modulation, crinkle noise and azimuth L/R offset;
- **Head Matrix:** four delayed sines with per-head gain, pan and offset;
- **Space & Time:** Warm Cloud / Smear / Sub-Shimmer structure plus ducking and warp modulation.

No audio-thread work, no allocation and no mutexes are involved.

### 2.4 Top-Bar

Three fixed clusters inside 870 px:

- **Left:** logo 12..106, Undo 124, Redo 156 (18 px after logo, 4 px between buttons).
- **Center:** A 246, Copy 272, B 302; preset browser 343..569 (`<`, 150 px combo, `>`, 8 px, Save); Advanced icon 587..621.
- **Right:** MIX 662, OUTPUT 696, IN/OUT meter 730..800, Settings 812..842.

The green underline is drawn at the measured `VOLANTE` glyph box: **71 px**, exactly matching the rendered word.

The Advanced button morphs `pedal_icon.png → pedal_icon_adv.png` over 180 ms with a scale crossfade and lime glow.

### 2.5 Output stage

Signal order:

```
mix -> P_OUTPUT gain (smoothed 30 ms) -> -0.1 dBFS soft limiter -> output meter -> DAW
```

Limiter:

```
knee = 0.80
ceiling = 0.9885531  (-0.1 dBFS)
y = knee + (ceiling-knee) * tanh((|x|-knee)/(ceiling-knee))
```

The knee is derivative-continuous at `0.80`, so normal audio is untouched and only peaks above `0.80` are bent. Peak output is exactly `-0.100 dBFS`.

### 2.6 Geometry and sprites

`calibrate_v3_layout.py` now:

- fits the small dotted circle around SPACING with deterministic RANSAC;
- fits the optical centre `(903.7877, 536.0117)`;
- applies `ΔX = -4.3668 px` to SPACING and to `P_REC_LVL`, `P_LOW_CUT`, `P_MECH`, `P_WEAR`;
- sets `crop_margin = 56 px`.

`prepare_switch_sprites.py` now applies a 0.85 px Gaussian blur and matte highlight compression. `SpriteMipCache` maintains switch levels at 64/96/128/160 px, so `ToggleComponent::paint` never samples the 768 px source.

### 2.7 Help Mode

- Removed from the Top-Bar; `⋮ → Help Mode (Tooltips)` toggles it.
- Tooltip bounds are custom-sized, with wrapping calculated from the actual 14.5/13/12 px fonts.
- `TooltipWindow` background is transparent and the window itself is non-opaque, so the 8 px rounded card has genuinely transparent corners.
- Pedal and drawer controls have physically descriptive min→max explanations and modifier hints.

---

## 3. Inspection & Metrics

### 3.1 Parameter integrity

`validate_iter_5.py` renders white noise twice per parameter (min vs max) and measures the waveform difference relative to the reference.

- **28/28 parameters pass** (`difference_rms > 5e-6`, relative level > −32 dB).
- Weakest controls are still clearly alive:
  - `ADV_PRE_TIGHT`: −18.39 dB;
  - `ADV_POST_BUMP`: −17.79 dB;
  - `ADV_CRINKLE`: −11.17 dB;
  - `ADV_AZIMUTH`: −6.48 dB;
  - `ADV_DUCKING`: −4.35 dB.
- Strongest: topology `+9.38 dB`, output `+25.46 dB`, mix/space/warp controls all well above threshold.

### 3.2 Master limiter

| Test | Result |
|---|---|
| `P_OUTPUT = +12 dB`, dense feedback, 4 heads | peak `0.988553` (`-0.100 dBFS`) |
| Clipped samples | `0` |
| NaN / Inf | `0 / 0` |

### 3.3 Geometry

| Metric | Result |
|---|---|
| Dotted-circle fit centre | `(903.7877, 536.0117)` |
| SPACING optical X error | **`0.00 px`** |
| SPACING ΔX | `-4.3668 px` |
| Right quartet | exact rectangle congruent to left quartet (`177.6394 × 175.5535 px`) |
| Knob radius | `60.0 px` uniform |
| Source air around body | `56 px` |
| Design air (870×589 canvas) | left/right `47.34 px`, top/bottom `38.22 px` |
| Fixed window | `870×637`, no `setResizeLimits` |

### 3.4 UI screenshot metrics

| Metric | Result |
|---|---|
| Green VOLANTE underline | `71 px`; rendered text `71 px`; right edges match |
| Drawer green pixels | tab 1 `12014`, tab 2 `8472`, tab 3 `10604`, tab 4 `12810` |
| Highlight-ring green pixels above drawer | `5342 / 8895 / 8826 / 8062` |
| Drawer content std | `25.6…31.4` |
| Tab images pairwise difference | min `>1.5` mean abs |
| 150 % snapshot | `1305×956` |
| Help card corner | outside card colour; empty card interior equals `#181c21` |
| Advanced signal preview | std `25.6 / 28.4 / 29.8 / 30.5`, green px `174 / 1212 / 1514 / 2002`, all tabs distinct |
| Showroom backgrounds | 7 × `1740×1274`; max channel error `0.0`; default `#E3DAC9` |
| Switch max RGB | `≤240` after matte pass |
| Mip cache levels | knob `128/160/192/256`; switch `64/96/128/160` |

### 3.5 Presets

Factory bank: `Warm Tape`, `Moog Fat Drum`, `Thall Tight Studio`, `Golden Cloud`, `Dark Sub-Shimmer`, `Whammy Time Warp`, plus `Init`.

Each uses the new space modes, saturation parameters, tape physics, warp and output trim.

### 3.6 Artifacts

- `reports/iter_5_plots/visual_summary_collage.png` (`1300×6326`);
- `reports/iter_5_plots/parameter_matrix.png`;
- `reports/iter_5_plots/dead_control_audit.png`;
- `reports/iter_5_plots/ui_5_default.png`;
- `reports/iter_5_plots/ui_5_advanced_1…4.png`;
- `reports/iter_5_plots/ui_5_help.png`;
- `reports/iter_5_plots/background_options_collage.png`;
- `reports/iter_5_plots/ui_5_bg_*.png` (7 × 2× showroom renders);
- `reports/iter_5_plots/ui_5_validation.json`;
- `data/iteration_5/validation/` renders.

### 3.7 Build / deploy

| Artifact | Result |
|---|---|
| Linux VST3 | 17 MB, md5 `f3a7190e18d847ed9aca531f9fb4447e` |
| Linux Standalone | 17 MB |
| Windows VST3 | 21 MB, md5 `64df5d0584836685652e78913113cc0f` |
| Windows Standalone | 21 MB |
| moduleinfo | VST 3.7 manifest generated |
| Per-user deploy | `C:\Users\maxik\AppData\Local\Programs\Common\VST3\VolanteClone.vst3` — **64df5d05…**, verified |
| System deploy | `C:\Program Files\Common\VST3\VolanteClone.vst3` — currently **6f076deb…** (old); Ableton Live 11 is holding the DLL |

### 3.8 Windows checksum and deployment state

Windows build md5: **`64df5d0584836685652e78913113cc0f`**

- per-user copy: **`64df5d0584836685652e78913113cc0f`** — deployed and verified;
- system copy: **`6f076deb6d3b6e4524ddd9834c19e3f5`** — old build, still loaded by Ableton Live 11 (`Ableton Live 11 Suite`, PID 27796);
- Windows locks the loaded DLL, so the elevated replace returned *Access denied*.

`deploy_vst3.sh` was hardened: it now refuses `--system` while Ableton is running, removes the old bundle instead of using `xcopy /Y`, and verifies the destination MD5 after UAC. Close Ableton, then rerun:

```bash
./src/scripts/deploy_vst3.sh --system
```

The expected result is `Deployed and verified (system-wide)` with md5 `64df5d0584836685652e78913113cc0f`.

---

## 4. Problems & Edge Cases

1. **Drawer top edge.** The original 362 px guess was 4 px above the true black-plate bottom. The transform was recomputed from `crop_margin = 56`; the final `y = 358` lands directly below the plate.
2. **Lasso parked.** The connector line was visually interesting but the request was to disable it for now. It remains behind `drawAdvancedLasso = false`; the spotlight windows and rings stay active. The overlay still lives in `PedalCanvas::paintOverChildren`, above the pedal and below the drawer.
3. **Spotlight holes.** Overlapping rounded holes in a non-zero-winding path would create filled islands. The mask uses `setUsingNonZeroWinding(false)` (even-odd), so every control window remains transparent.
4. **Tooltip corners.** `TooltipWindow` is opaque by default, which painted a rectangular background behind the rounded card. It is now non-opaque and its background colour is transparent; the custom 8 px path is the only visible surface.
5. **Control legend.** The old 13 px meter label truncated `OUT` to `OU`; the label width is now 21 px and the component is 70 px wide (21 + 6×7 + 1).
6. **Optical SPACING vs rectangle.** The silver mount and the dotted circle differ by 4.37 px in X and 2.13 px in Y. SPACING follows the dotted X and is placed on the shared bottom row; the right quartet is then made exactly congruent to the left quartet (`177.6394 × 175.5535 px`) so REPEATS sits directly above SPACING and ECHO/SPRING share the second vertical.
7. **Advanced icon.** The source artwork is 1254×1254 with huge transparent margins. It is now alpha-cropped, fitted into a 64 px cache and only then drawn into the 40×32 button, eliminating the “half-eaten pixels” result.
8. **Switch sharpness.** The 768 px photographic sprites were visibly harsher than the mip-cached knobs. Blur 0.85 + highlight compression + 64…160 px cached levels solved the mismatch without changing the lever geometry.
9. **Old regression suite.** `validate_iter_3.py` still passes all DSP checks; its two failures are obsolete pre-v1.0 knob-radius/placement assertions tied to the old 28 px crop (`knob_radius_uniform_58`, `uniform_knob_radius`). They are superseded by `validate_iter_5.py` layout checks.
10. **Tape visualiser.** Removed from the Top-Bar as requested; the class remains compiled for a future docked drawer and is recorded in the TODO backlog.
11. **System deploy held by a live host.** Ableton had the old system DLL loaded and Windows refused replacement. The deploy script previously reported success by checking only that the directory existed. It now verifies MD5 and refuses to start while `Ableton Live*` is running.

---

## 5. Readiness & Next Steps

- `TODO.md` Iteration 5 is fully closed.
- `README.md` documents the v1.0 Top-Bar, Advanced Drawer, P_OUTPUT, limiter, geometry and presets.
- Release commits: `cea20d3 fix(iter-5): align knob grids, matte icon, signal previews and showroom backgrounds`; `1a10d42 fix(deploy): refuse system deploy while Ableton holds the VST3 and verify md5` (HEAD).
- Untracked local leftovers intentionally not committed: `.ignore`, `reports/iter_2E_handoff.md`.

**Open product questions:**

1. Should the pedal/circuit Advanced icon also expose a right-click menu with “open on last tab”?
2. Should the 6 factory presets be duplicated into the user preset directory on first launch, or remain read-only built-ins?
3. Should the TapeVisualizer return as a docked fourth layer under the Advanced Drawer, or as a separate pop-out window in v1.1?
