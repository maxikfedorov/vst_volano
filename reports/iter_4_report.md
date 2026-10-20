# Iteration 4 — Space Engine, Tape Physics & Loop Safety

**Status:** COMPLETE — loop-safe saturation, clickless topology switching, Timeline Smear / Dark Sub-Shimmer, tape splice/dropouts/azimuth, HiDPI mip cache, Distressor meters and tape visualiser.  
**Validation:** `validate_iter_4.py` — **18/18 PASS**; Iteration 3 regression — **43/43 PASS**.  
**Artifacts:** Linux VST3 + Standalone, Windows VST3 + Standalone, deployed to the per-user VST3 folder.

---

## 1. Executive Summary

1. **Устранён feedback-взрыв.** Положительный makeup полностью вынесен из петли. Внутри петли остаётся строго диссипативный каскад `loopNorm + tanh`; после точки съёма feedback применяется wet-makeup. Добавлен `EnergyGuard` (10 ms RMS, потолок `+6 dBFS`, NaN/Inf/denormal flush) и финальный выходной soft-ceiling.
2. **Щелчки при смене `P_TYPE` устранены.** Каждая топология получила собственные фильтры, DC blocker, ladder и Jiles-Atherton-состояние. Новая топология прогревается 20 ms, затем 20 ms линейного кроссфейда. `P_REC_LVL` сглаживается по сэмплам за 30 ms.
3. **Space Engine расширен.** `ADV_SPACE_MODE` теперь реально переключает три режима: *Warm Cloud*, *Timeline Smear* (4 коротких all-pass + микро-LFO) и *Dark Sub-Shimmer* (dual-head pitch shifter на −1 октаву).
4. **Физика ленты.** Добавлены стерео-азимут `0…45 µs` с HF-шелфом, периодический `Splice` (2–5 ms провал + чирп) и пуассоновские `Dropouts` (15–35 ms, −2…−8 dB, сначала срез верхов `16 → 3 kHz`).
5. **HiDPI/UI.** `SpriteMipCache` прогрессивно готовит `128/160/192/256 px` копии спрайта; контактная тень по умолчанию выключена; тумблеры используют два ассета, `Up` — отражённый `down`; окно жёстко фиксировано `870 × 637`.
6. **Новая индикация.** В Top-Bar добавлены два Distressor-style LED-ряда `IN`/`OUT` (6 LED, 30 Hz, atomics). Кнопка `TAPE` открывает визуализатор с четырьмя головками, их уровнями, Wow/Flutter-волной и маркером склейки.
7. **Сборка/деплой.** Linux VST3/Standalone и Windows VST3/Standalone пересобраны; Windows-деплой совпал по checksum.

---

## 2. Architecture & Technical Decisions

### 2.1. Loop-safe gain staging

Feedback path:

```
input -> record sum -> saturation (dissipative) -> loop filters -> EnergyGuard
      -> delay ring -> head taps -> feedback gain -> record sum
```

Wet tap is taken from the head sum and is **not** part of the feedback path:

```
wetOut = delayTap * wetMakeup
```

Inside the saturation slot:

```
gainBound = max(1, drive * 1.25 * midGain * bumpGain * ladderDc)
loopNorm  = 1 / gainBound
internal  = loopNorm * tanh(y_raw * oldMakeup / dcCeiling)
wetMakeup = density / loopNorm
```

`oldMakeup` is an attenuation (`≤ 1`), not a positive boost. The small-signal loop gain is therefore bounded below unity even with open filters and high Rec Level. The `drive^-0.08` density law is preserved for the wet tap only.

`EnergyGuard` (new `src/dsp/EnergyGuard.h/.cpp`):

- one-pole RMS window 10 ms;
- above 0 dBFS RMS applies `sqrt(1/rms)` gain reduction;
- hard soft ceiling at `+6 dBFS` (`1.9952623`);
- replaces NaN/Inf by silence and flushes denormals.

A final `+6 dBFS` soft ceiling in `VolanteEngine::process` catches a hot wet-makeup event. Normal musical peaks below 1.0 are untouched.

### 2.2. Clickless TopologySwitcher

`SaturationModule` now contains two independent `TopologySlot` objects. Each slot owns:

- pre-HPF, mid-push, post-bump, Studio crossover filters;
- per-channel DC blocker, ladder state, compressor envelope, JA magnetisation;
- coefficient caches and `loopNorm` / `wetMakeup`.

On `P_TYPE` change:

1. the idle slot is reset and assigned the new type;
2. both slots process live audio; the old slot is audible for **20 ms** warm-up;
3. a **20 ms linear crossfade** `y = (1−t)·ya + t·yb` follows (deliberately not equal-power, to avoid +3 dB on correlated signals);
4. the new slot becomes active.

Each slot has its own 10 Hz DC blocker before the crossfade. A silent-operating-point DC prime (`primeSlotDc`) removes the first-sample step that a biased Tape/Studio shaper would otherwise produce.

`P_REC_LVL` is smoothed per oversampled sample over 30 ms; drive/bias are linearly interpolated across the block to avoid zipper sidebands.

### 2.3. Space engine

`SpaceModule` implements three branches:

**Mode 0 — Warm Cloud.** Original 4 serial Schroeder all-passes into a cross-feedback stereo pair with a 3.5 kHz damping one-pole.

**Mode 1 — Timeline Smear.**

- 4 very short, mutually prime all-passes per channel: L `1.7 / 3.1 / 5.2 / 8.5 ms`, R `2.1 / 3.7 / 6.2 / 10.3 ms`;
- `g = ±0.45…0.62`;
- micro-LFO `±0.15 ms` at 0.23 Hz (L) / 0.37 Hz (R);
- no long cross-feedback delay: the mode diffuses transients instead of building a reverb tail.

**Mode 2 — Dark Sub-Shimmer.**

- dual-head time-domain pitch shifter, ratio `r = 0.5`;
- grain 72 ms, heads offset by 0.5 cycle;
- 3rd-order Hermite interpolation and complementary Hann windows (`w0 + w1 = 1`);
- input HPF 100 Hz + LPF 3.5 kHz, output LPF 2.5 kHz;
- sub tail mixed to the delay output and, at a low `0.08` coefficient, into the delay feedback through a dedicated buffer.

### 2.4. Tape physics

`TapeModulation` now also owns:

- **Splice:** virtual-loop phase (4 delay periods, floor 1.5 s); 2–5 ms raised-cosine level dip plus a tiny delay chirp fed to the read heads.
- **Dropouts:** Poisson events at ≈0.12/s; 15–35 ms, −2…−8 dB; the first part of the event cuts highs from 16 kHz to 3 kHz via a one-pole in `MultiHeadDelayLine`.

`MultiHeadDelayLine` adds:

- `ADV_AZIMUTH` → fractional R-channel delay up to 45 µs, plus a one-pole HF shelf from 16 kHz to 7 kHz;
- per-head peak atomics for the visualiser;
- splice visual atomic.

### 2.5. UI / HiDPI

- `SpriteMipCache` (singleton, message thread) progressively halves `knob_clean.png` into `128/160/192/256 px` levels with high-quality resampling. `KnobComponent::paint` picks the smallest level ≥ physical size, so paint never resamples 1024 px.
- Contact shadow is **OFF by default** (`contactShadowVisible = false`).
- `ToggleComponent` uses only `switch_down_clean.png` and `switch_mid_clean.png`; `Up` is the down sprite mirrored vertically around the nut centre.
- Editor window: `setConstrainer(nullptr)`, `setResizable(false, false)`, `setSize(870, 637)`. Scale changes only through Settings → Window Scale.
- `LevelMeterComponent`: two rows of 6 lenses (4.5 px, step 7 px), thresholds `−24 / −12 / −6 / −2 / 0 / +3 dBFS`, soft lens glow.
- `TapeVisualizerComponent`: 30 FPS timer only while visible; head x = real delay, pin height/brightness = head level, line wobble = Wow/Flutter, splice marker from the transport.
- Audio→GUI metering uses `std::atomic<float>` only; no mutex and no allocation in `processBlock`.

---

## 3. Inspection & Metrics

### 3.1. Feedback safety

| Test | Result |
|---|---|
| Impulse, `Repeats=110 %`, `Rec=10`, Studio | peak `−3.79 dBFS` (`0.64633` linear), 0 NaN/Inf |
| … Drum | peak `−3.79 dBFS`, 0 NaN/Inf |
| … Tape | peak `−3.79 dBFS`, 0 NaN/Inf |
| Rec/topology sweep (`2→10`, Studio→Drum→Tape) | final ceiling exactly `+6.00 dBFS`, 0 NaN/Inf |
| Tail after 2 s | `−240 dBFS` (numerical silence) |

The old scenario reached `+143 dBFS`; no run now exceeds the `+6 dBFS` emergency ceiling.

### 3.2. Clickless switching

Silence render, `Rec=8`, `Repeats=60`, spring 4, topology changes at 0.5/1.0/1.5/2.0 s:

- output peak: `−240 dBFS`;
- max sample-to-sample delta: `−240 dBFS`.

The render is bit-exact silence across all four switches.

### 3.3. Space modes

| Metric | Warm Cloud | Timeline Smear | Dark Sub-Shimmer |
|---|---|---|---|
| 30–120 ms impulse tail | `−56.45 dBFS` | `−43.92 dBFS` | — |
| 150–400 ms tail | `−51.07 dBFS` | `−106.56 dBFS` | — |
| 500 Hz / 1 kHz with 1 kHz input | `−44.65 dB` | — | **`+6.49 dB`** |

Smear early-tail gain: **+12.5 dB**, late tail **55 dB lower** than Warm Cloud. Sub-Shimmer improves the 500 Hz ratio by **51.1 dB** and puts the octave-down component above the fundamental.

### 3.4. Tape physics

| Metric | Result |
|---|---|
| Azimuth 0 → 10, HF energy > 12 kHz (R channel) | ratio `0.717` (`14.30 → 10.26`) |
| Splice/dropout envelope dip (1 kHz, Mechanics 10) | `−1.63 dB` |
| Stereo azimuth fractional delay | `0…45 µs` design range |

### 3.5. UI metrics

| Metric | Result |
|---|---|
| Default window | `870 × 637` |
| Shadow ON/OFF local difference | mean abs `1.035` |
| Meter region | max `245`, std `30.45` |
| Visualiser region | max `255`, std `18.73` |
| Up vs flipped Down | diff `8.7`; Up vs Mid `21.1` (sprite asymmetry only) |
| Mip cache levels | `128 / 160 / 192 / 256 px` |
| Runtime resize calls | `setResizable(false)`, no `setResizeLimits` |

### 3.6. Iteration 3 regression

`validate_iter_3.py` still passes **43/43**:

- Zero-Fizz improvement: `56.2…61.7 dB @ 100 Hz`, `13.3…24.4 dB @ 1 kHz`;
- Drum `2f/3f = 69.9/60.2 dB`, Tape `65.2/55.2 dB` (even-harmonic character preserved);
- hysteresis area `0.0190` (Rec 2) / `0.0014` (Rec 7), zero split `0.0445`, linear `0.0`;
- loudness `Rec 3 → 10`: `+2.50 dB`.

### 3.7. Artifacts

Plots:

- `reports/iter_4_plots/visual_summary_collage.png` (`1300×3134`);
- `topology_switch_click.png`;
- `space_modes.png`;
- `sub_shimmer.png`;
- `feedback_stability.png`;
- `ui_4_validation.json`.

Snapshots:

- `ui_4_default.png`, `ui_4_tape_visualizer.png`, `ui_4_switch_up/mid/down.png`.

Renders:

- `data/iteration_4/validation/iter4_stability_*.wav`;
- `iter4_rec_sweep.wav`, `iter4_clicks.wav`;
- `iter4_smear_*.wav`, `iter4_sub_*.wav`, `iter4_azimuth_*.wav`, `iter4_splice_dropouts.wav`.

### 3.8. Build / deploy

| Artifact | Result |
|---|---|
| Linux VST3 | `build_linux/.../VolanteClone.vst3` (16 MB), md5 `6671a469fa09025c0ebdbd77a80e1ab6` |
| Linux Standalone | `build_linux/.../Standalone/VolanteClone` |
| Windows VST3 | `build_win/.../VolanteClone.vst3` (21 MB), md5 `082fdca416fc9b76f6cf6e977fc781f9` |
| Windows Standalone | `VolanteClone.exe` (20 MB) |
| Deploy | `C:\Users\maxik\AppData\Local\Programs\Common\VST3\VolanteClone.vst3`; checksum matched |
| `moduleinfo.json` | generated (VST 3.7 manifest) |

---

## 4. Problems & Edge Cases

1. **Transition restarted every block.** The first implementation called `startTransition()` on every process block while the active slot was still old, resetting the incoming slot and never completing the crossfade. All three types ended up sounding like Studio, with only the wet makeup differing. Fixed by starting a transition only when the incoming slot is absent or already has a different type.
2. **Old makeup placement.** Removing positive makeup from the loop initially changed the saturation density and loudness law. The final structure keeps the old **attenuation** (`oldMakeup ≤ 1`) inside the slot, applies the loop-normalisation, and moves only the positive `1/loopNorm` to the wet tap. Density was retuned to preserve `+2.5 dB` from Rec 3 → 10.
3. **Wet-makeup runaway.** Even with a bounded internal loop, the output-only makeup could lift a hot internal signal to `+30 dBFS` during a Rec/topology sweep. A final `+6 dBFS` soft ceiling was added; the sweep now stops at exactly `+6.00 dBFS`.
4. **DC step on topology change.** Tape/Studio shapers produce a DC offset at zero input. `primeSlotDc` initialises the new slot's DC-blocker history at the silent operating point, so the first warmed sample is already zero. Click test measures `−240 dBFS`.
5. **Sprite asymmetry.** The prepared `switch_down_clean.png` is not a perfect mirror of the photographic `up` position. The requested implementation (Up = vertically flipped down) is in place; pixel diff `8.7` versus `21.1` for a different position is expected artwork asymmetry.
6. **Mipmap target sizes.** At 100 % the logical knob is ≈85 px; the smallest cache level is 128 px, so the final draw ratio is ≈1.5:1. At 150 % it is essentially 1:1. Adding a 96 px level would tighten 100 % slightly but is not necessary at the measured quality.
7. **Splice/dropout audibility.** The splice is intentionally subtle (2–5 ms, −0.5…−1.7 dB in the 2 ms envelope); the report metric uses the envelope dip rather than a click measurement.

---

## 5. Readiness & Next Steps

- `TODO.md` Iteration 4 marked complete; Iteration 5 items remain.
- `README.md` updated with the new DSP/UI architecture and validation numbers.
- Git commit: `feat(iter-4): loop-safe saturation, clickless topology switching, space engine and meters` (HEAD).
- Untracked local leftovers intentionally not committed: `.ignore`, `reports/iter_2E_handoff.md`.

**Questions for the Architect:**

1. `EnergyGuard` ceiling `+6 dBFS` is deliberately generous; should the final wet ceiling instead be `0 dBFS` with a true limiter, or is float headroom preferred?
2. Dark Sub-Shimmer feedback coefficient is `0.08`. Should it be exposed as an Advanced parameter (`ADV_SUB_FB`) or kept internal?
3. Distressor meter thresholds are fixed. Should they follow the `Echo Level`/`Rec Level` gain staging or remain absolute dBFS?
4. The `TAPE` visualiser currently opens as an overlay below the Top-Bar. Should it become a docked bottom drawer in Iteration 5?
