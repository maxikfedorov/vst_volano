#!/usr/bin/env python3
"""Iteration 5 release validation.

Covers:
  * every Advanced Drawer parameter changes the audio in a differential render;
  * the new -0.1 dBFS master limiter;
  * optical layout / 56 px air / dotted SPACING alignment;
  * Top-Bar redesign, sprite mip cache, switch smoothing and drawer screenshots.

No PNG is ever sent to a vision model. All image checks are numeric.
"""

from __future__ import annotations

import json
import math
import re
import subprocess
from pathlib import Path

import numpy as np
import soundfile as sf
from PIL import Image

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

ROOT = Path(__file__).resolve().parents[2]
PLOTS = ROOT / "reports" / "iter_5_plots"
DATA = ROOT / "data" / "iteration_5"
VALID = DATA / "validation"
CLI = ROOT / "build_linux" / "volante_cli"
LAYOUT = json.loads((ROOT / "assets" / "layout.json").read_text(encoding="utf-8"))
CALIB = json.loads((ROOT / "reports" / "iter_2E_plots" / "v3_calibration.json").read_text(encoding="utf-8"))

PLOTS.mkdir(parents=True, exist_ok=True)
VALID.mkdir(parents=True, exist_ok=True)

checks: list[dict] = []


def check(name: str, passed: bool, detail) -> None:
    checks.append({"check": name, "pass": bool(passed), "detail": detail})


def render(out: Path, params: list[str], input_wav: Path | None = None) -> dict:
    cmd = [str(CLI), "--input", str(input_wav or (ROOT / "data/test_inputs/sine_1khz.wav")),
           "--output", str(out), "--bits", "32", "--quiet"]
    for p in params:
        cmd += ["--param", p]
    result = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
    if result.returncode != 0:
        raise RuntimeError(result.stderr + "\n" + result.stdout)
    return json.loads(result.stdout)


def load(path: Path) -> tuple[np.ndarray, int]:
    y, sr = sf.read(path)
    return y.astype(np.float64), int(sr)


def dbfs(x: float) -> float:
    return 20.0 * math.log10(max(float(x), 1e-12))


# ---------------------------------------------------------------- parameter matrix
noise = VALID / "iter5_white_noise_1s.wav"
rng = np.random.default_rng(0x505)
sf.write(noise, (rng.standard_normal(48000) * 0.15).astype(np.float32), 48000)

BASE = [
    "P_TYPE=1", "P_REC_LVL=6", "P_MECH=6", "P_WEAR=3", "P_LOW_CUT=1",
    "P_TIME=350", "P_SPACING=1", "P_REPEATS=40", "P_SPRING=7",
    "P_MIX=100", "P_ECHO_LVL=0", "P_OUTPUT=0", "P_WARP_ON=1",
    "P_WARP_AMOUNT=5", "P_WARP_SPEED=0.3",
    "H_PB_1=2", "H_PB_2=2", "H_PB_3=2", "H_PB_4=2",
    "ADV_SPACE_MODE=1", "ADV_SMEAR=5", "ADV_DUCKING=2",
]

PARAMS = [
    ("ADV_SAT_TOPOLOGY", 0.0, 2.0),
    ("ADV_SAT_ASYM", 0.0, 1.0),
    ("ADV_PRE_TIGHT", 20.0, 300.0),
    ("ADV_POST_BUMP", 0.0, 12.0),
    ("ADV_FIZZ_TAME", 3000.0, 16000.0),
    ("ADV_WOW_DEPTH", 0.0, 10.0),
    ("ADV_WOW_RATE", 0.2, 2.0),
    ("ADV_FLUTTER_DEPTH", 0.0, 10.0),
    ("ADV_CRINKLE", 0.0, 10.0),
    ("ADV_AZIMUTH", 0.0, 10.0),
    ("ADV_H1_GAIN", -24.0, 6.0), ("ADV_H2_GAIN", -24.0, 6.0),
    ("ADV_H3_GAIN", -24.0, 6.0), ("ADV_H4_GAIN", -24.0, 6.0),
    ("ADV_H1_OFFSET", -25.0, 25.0), ("ADV_H2_OFFSET", -25.0, 25.0),
    ("ADV_H3_OFFSET", -25.0, 25.0), ("ADV_H4_OFFSET", -25.0, 25.0),
    ("H_PAN_1", -1.0, 1.0), ("H_PAN_2", -1.0, 1.0),
    ("H_PAN_3", -1.0, 1.0), ("H_PAN_4", -1.0, 1.0),
    ("ADV_SPACE_MODE", 0.0, 2.0), ("ADV_SMEAR", 0.0, 10.0),
    ("ADV_DUCKING", 0.0, 10.0), ("P_WARP_AMOUNT", 0.0, 10.0),
    ("P_WARP_SPEED", 0.05, 2.0), ("P_OUTPUT", -24.0, 12.0),
]

responses = {}
for i, (pid, lo, hi) in enumerate(PARAMS):
    a_path = VALID / f"iter5_param_{i:02d}_min.wav"
    b_path = VALID / f"iter5_param_{i:02d}_max.wav"
    render(a_path, BASE + [f"{pid}={lo}"], noise)
    render(b_path, BASE + [f"{pid}={hi}"], noise)
    a, _ = load(a_path)
    b, _ = load(b_path)
    diff_rms = float(np.sqrt(np.mean((a - b) ** 2)))
    ref_rms = float(np.sqrt(np.mean(a ** 2)))
    rel_db = dbfs(diff_rms / max(ref_rms, 1e-12))
    responses[pid] = {
        "min": lo, "max": hi,
        "difference_rms": round(diff_rms, 8),
        "difference_rel_db": round(rel_db, 2),
    }
    check(f"param_changes_audio_{pid}",
          diff_rms > 5.0e-6 and rel_db > -32.0,
          responses[pid])

# ------------------------------------------------------------- master limiter
limited_path = VALID / "iter5_limiter.wav"
info = render(limited_path, [
    "P_TYPE=1", "P_REC_LVL=7", "P_REPEATS=80", "P_TIME=300",
    "P_MIX=100", "P_ECHO_LVL=0", "P_SPRING=3", "P_OUTPUT=12",
    "H_PB_1=2", "H_PB_2=2", "H_PB_3=2", "H_PB_4=2",
], ROOT / "data/test_inputs/sine_1khz.wav")
y, sr = load(limited_path)
lim_peak = float(np.max(np.abs(y)))
check("master_limiter_minus_0_1_dbfs",
      lim_peak <= 0.9886 and info.get("clipped_samples", 0) == 0 and info.get("non_finite_samples", 0) == 0,
      {"peak_linear": round(lim_peak, 6), "peak_dbfs": round(dbfs(lim_peak), 3),
       "clipped_samples": info.get("clipped_samples", -1)})

# ------------------------------------------------------------------- layout audit
kk = {k["id"]: k for k in LAYOUT["knobs"]}
dotted = CALIB["spacing_dotted_center"]
spacing = kk["P_SPACING"]
spacing_x_err = abs(spacing["x"] - dotted["cx"])
check("spacing_optical_center_x",
      spacing_x_err < 0.2 and abs(CALIB["spacing_shift_dx"] + 4.37) < 0.3,
      {"spacing_xy": [spacing["x"], spacing["y"]],
       "dotted_xy": [dotted["cx"], dotted["cy"]],
       "x_error_px": round(spacing_x_err, 4),
       "shift_dx": CALIB["spacing_shift_dx"]})

# Right quartet must be exactly congruent to the left quartet: same column
# pitch, same row height, REPEATS directly above SPACING and ECHO/SPRING on
# the second vertical.
left_dx = kk["P_MECH"]["x"] - kk["P_REC_LVL"]["x"]
left_dy = kk["P_LOW_CUT"]["y"] - kk["P_REC_LVL"]["y"]
right_top_dx = kk["P_ECHO_LVL"]["x"] - kk["P_REPEATS"]["x"]
right_bottom_dx = kk["P_SPRING"]["x"] - kk["P_SPACING"]["x"]
right_left_dy = kk["P_SPACING"]["y"] - kk["P_REPEATS"]["y"]
right_right_dy = kk["P_SPRING"]["y"] - kk["P_ECHO_LVL"]["y"]
rect_err = max(abs(left_dx - right_top_dx), abs(left_dx - right_bottom_dx),
               abs(left_dy - right_left_dy), abs(left_dy - right_right_dy),
               abs(kk["P_REPEATS"]["x"] - kk["P_SPACING"]["x"]),
               abs(kk["P_ECHO_LVL"]["x"] - kk["P_SPRING"]["x"]),
               abs(kk["P_REPEATS"]["y"] - kk["P_ECHO_LVL"]["y"]),
               abs(kk["P_SPACING"]["y"] - kk["P_SPRING"]["y"]))
check("right_quartet_congruent_rectangle", rect_err < 0.02,
      {"left_dx": round(left_dx, 4), "left_dy": round(left_dy, 4),
       "right_top_dx": round(right_top_dx, 4), "right_bottom_dx": round(right_bottom_dx, 4),
       "right_left_dy": round(right_left_dy, 4), "right_right_dy": round(right_right_dy, 4),
       "max_error_px": round(rect_err, 5)})

knob_radii = sorted({round(k["radius"], 3) for k in LAYOUT["knobs"]})
check("knob_radius_60", knob_radii == [60.0], {"radii": knob_radii})

left_ids = ["P_REC_LVL", "P_LOW_CUT", "P_MECH", "P_WEAR"]
# The original paired columns before the optical nudge.
left_expected = {
    "P_REC_LVL": 165.9695, "P_LOW_CUT": 165.9695,
    "P_MECH": 343.6089, "P_WEAR": 343.6089,
}
left_err = max(abs(kk[i]["x"] - (left_expected[i] + CALIB["spacing_shift_dx"]))
               for i in left_ids)
check("left_knobs_shifted_with_spacing", left_err < 0.01,
      {"max_error_px": round(left_err, 4), "dx": CALIB["spacing_shift_dx"]})

body = LAYOUT["pedal_body_bbox"]
crop = LAYOUT["pedal_crop_bbox"]
canvas_w, canvas_h = 870.0, 589.0
scale = min(canvas_w / (crop[2] - crop[0]), canvas_h / (crop[3] - crop[1]))
ox = (canvas_w - (crop[2] - crop[0]) * scale) * 0.5
oy = (canvas_h - (crop[3] - crop[1]) * scale) * 0.5
air = {
    "left": ox + (body[0] - crop[0]) * scale,
    "right": ox + (crop[2] - body[2]) * scale,
    "top": oy + (body[1] - crop[1]) * scale,
    "bottom": oy + (crop[3] - body[3]) * scale,
}
check("pedal_air_56px_source",
      LAYOUT["crop_margin"] == 56.0 and all(v >= 36.5 for v in air.values()),
      {"crop_margin": LAYOUT["crop_margin"], "design_air_px": {k: round(v, 2) for k, v in air.items()}})

# ---------------------------------------------------------------- source checks
editor_cpp = (ROOT / "src/processor/VolanteAudioProcessorEditor.cpp").read_text(encoding="utf-8")
editor_h = (ROOT / "src/processor/VolanteAudioProcessorEditor.h").read_text(encoding="utf-8")
knob_h = (ROOT / "src/ui/KnobComponent.h").read_text(encoding="utf-8")
toggle_cpp = (ROOT / "src/ui/ToggleComponent.cpp").read_text(encoding="utf-8")
cache_h = (ROOT / "src/ui/SpriteMipCache.h").read_text(encoding="utf-8")
meter_cpp = (ROOT / "src/ui/LevelMeterComponent.cpp").read_text(encoding="utf-8")
laf_cpp = (ROOT / "src/ui/PedalLookAndFeel.cpp").read_text(encoding="utf-8")
cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
param_cpp = (ROOT / "src/processor/ParameterLayout.cpp").read_text(encoding="utf-8")

static_checks = {
    "output_parameter": "P_OUTPUT" in (ROOT / "src/processor/ParameterIDs.h").read_text() and "P_OUTPUT" in param_cpp,
    "fixed_window": "setResizable (false, false)" in editor_cpp and "setConstrainer (nullptr)" in editor_cpp
                    and "setResizeLimits" not in editor_cpp,
    "shadow_default_off": "contactShadowVisible = false" in knob_h,
    "tape_and_help_removed": "TapeVisualizerComponent>" not in editor_cpp
                              and "helpButton" not in editor_cpp and "tapeButton" not in editor_cpp
                              and "advancedButton" not in editor_cpp,
    "help_in_settings": '"Help Mode (Tooltips)"' in editor_cpp and "result == 22" in editor_cpp,
    "status_hidden": "statusLabel.setVisible (false)" in editor_cpp,
    "meter_out_label_width": "removeFromLeft (21.0f)" in meter_cpp,
    "switch_mip_sizes": all(str(s) in cache_h for s in (64, 96, 128, 160)),
    "switch_uses_mip": "getSwitchImageForSize" in toggle_cpp,
    "drawer_sources": all(f in cmake for f in (
        "AdvancedDrawerComponent.cpp", "ModernKnobComponent.cpp",
        "SegmentedControl.cpp", "PedalIconButton.cpp")),
    "icon_assets_embedded": "pedal_icon.png" in cmake and "pedal_icon_adv.png" in cmake,
    "tooltip_typography": "14.5f" in laf_cpp and "13.0f" in laf_cpp and "12.0f" in laf_cpp,
    "preset_centered": "presetBox.setJustificationType (juce::Justification::centred)" in editor_cpp,
    "output_label_out": 'outputLabel.setText ("OUT"' in editor_cpp,
    "lasso_connector_parked": "drawAdvancedLasso = false" in (ROOT / "src/ui/PedalCanvas.cpp").read_text(),
    "icon_cropped_cache": "makeCachedIcon" in (ROOT / "src/ui/PedalIconButton.cpp").read_text(),
    "advanced_fonts_larger": "10.5f" in (ROOT / "src/ui/ModernKnobComponent.cpp").read_text()
                              and "11.0f" in (ROOT / "src/ui/ModernKnobComponent.cpp").read_text()
                              and "9.5f" in (ROOT / "src/ui/SegmentedControl.cpp").read_text(),
    "six_factory_presets": all(name in editor_cpp for name in (
        "Warm Tape", "Moog Fat Drum", "Thall Tight Studio",
        "Golden Cloud", "Dark Sub-Shimmer", "Whammy Time Warp")),
}
for name, ok in static_checks.items():
    check(name, ok, {"source": "static"})


def load_img(name: str) -> np.ndarray:
    return np.asarray(Image.open(PLOTS / name).convert("RGB")).astype(int)


default = load_img("ui_5_default.png")
adv = [load_img(f"ui_5_advanced_{i}.png") for i in range(1, 5)]
help_img = load_img("ui_5_help.png")
scale150 = load_img("ui_5_scale_150.png")

# Green accent line under VOLANTE must match the rendered word width.
line_mask = ((default[44:47, :120, 1] > default[44:47, :120, 0] + 20)
             & (default[44:47, :120, 1] > default[44:47, :120, 2] + 20)
             & (default[44:47, :120, 1] > 80))
text_mask = ((default[25:43, :120, 1] > default[25:43, :120, 0] + 20)
             & (default[25:43, :120, 1] > default[25:43, :120, 2] + 20)
             & (default[25:43, :120, 1] > 80))
ly, lx = np.where(line_mask)
ty, tx = np.where(text_mask)
line_w = int(lx.max() - lx.min() + 1) if len(lx) else 0
text_w = int(tx.max() - tx.min() + 1) if len(tx) else 0
check("volante_underline_width",
      line_w > 0 and abs(line_w - text_w) <= 3 and abs(int(lx.max()) - int(tx.max())) <= 3,
      {"line_width": line_w, "text_width": text_w,
       "line_right": int(lx.max()), "text_right": int(tx.max())})

# Advanced drawer: top edge at 358, four visibly different tabs, lasso/spotlight.
line_pixels = adv[0][358, [40, 200, 435, 700, 830]]
check("drawer_top_edge_y358",
      all(abs(int(px[0]) - 58) <= 3 and abs(int(px[1]) - 64) <= 3 and abs(int(px[2]) - 72) <= 3
          for px in line_pixels),
      {"row": 358, "samples": line_pixels.tolist()})

drawer_green = []
for i, img in enumerate(adv, 1):
    region = img[362:637]
    green = int(((region[..., 1] > region[..., 0] + 20)
                 & (region[..., 1] > region[..., 2] + 20)).sum())
    upper_green = int(((img[60:360, :, 1] > img[60:360, :, 0] + 20)
                       & (img[60:360, :, 1] > img[60:360, :, 2] + 20)).sum())
    drawer_green.append({"tab": i, "drawer_green_px": green, "lasso_green_px": upper_green,
                         "drawer_std": round(float(region.std()), 2)})
    check(f"advanced_tab_{i}_visible",
          green > 1500 and upper_green > 800 and region.std() > 15,
          drawer_green[-1])

# The four tab contents must differ from each other.
pair_diffs = []
for i in range(4):
    for j in range(i + 1, 4):
        d = float(np.abs(adv[i][365:630] - adv[j][365:630]).mean())
        pair_diffs.append(d)
check("advanced_tabs_distinct", min(pair_diffs) > 1.5,
      {"min_mean_abs_diff": round(min(pair_diffs), 3),
       "max_mean_abs_diff": round(max(pair_diffs), 3)})

# Rounded help card: corner is not card colour, centre is; large typography.
card_colour = np.array([24, 28, 33])
corner = help_img[121:125, 151:155].reshape(-1, 3).mean(axis=0)
centre = help_img[138:142, 250:254].reshape(-1, 3).mean(axis=0)
check("help_card_rounded_corners",
      np.linalg.norm(corner - card_colour) > 12 and np.linalg.norm(centre - card_colour) < 25,
      {"corner_rgb": [round(float(v), 1) for v in corner],
       "centre_rgb": [round(float(v), 1) for v in centre]})

check("hidpi_scale_reference", scale150.shape == (956, 1305, 3),
      {"shape": list(scale150.shape)})

# Animated signal miniatures must be present and visibly tab-specific.
preview_region = [img[214:260, 165:855] for img in adv]
preview_std = [round(float(p.std()), 2) for p in preview_region]
preview_green = [int(((p[..., 1] > p[..., 0] + 20) & (p[..., 1] > p[..., 2] + 20)).sum())
                 for p in preview_region]
preview_diffs = []
for i in range(4):
    for j in range(i + 1, 4):
        preview_diffs.append(float(np.abs(preview_region[i] - preview_region[j]).mean()))
check("advanced_signal_preview",
      min(preview_std) > 8.0 and min(preview_green) > 80 and min(preview_diffs) > 0.8,
      {"std": preview_std, "green_px": preview_green,
       "min_pair_diff": round(min(preview_diffs), 3)})

# 2x showroom renders on the seven requested colours.
BG_FILES = {
    "6595B8": np.array([101, 149, 184]),
    "B86765": np.array([184, 103, 101]),
    "EFF6EC": np.array([239, 246, 236]),
    "E3DAC9": np.array([227, 218, 201]),
    "F7F1DE": np.array([247, 241, 222]),
    "8BA7A1": np.array([139, 167, 161]),
    "6593A4": np.array([101, 147, 164]),
}
bg_errors = {}
for hex_name, expected in BG_FILES.items():
    path = PLOTS / f"ui_5_bg_{hex_name.lower()}.png"
    if not path.exists():
        bg_errors[hex_name] = 999.0
        continue
    arr = np.asarray(Image.open(path).convert("RGB"))
    sample = arr[120:124, 20:24].reshape(-1, 3).mean(axis=0)
    bg_errors[hex_name] = round(float(np.max(np.abs(sample - expected))), 2)
check("showroom_backgrounds_7_colors",
      all(err < 3.0 for err in bg_errors.values()),
      {"max_channel_error": bg_errors,
       "shape": list(np.asarray(Image.open(PLOTS / "ui_5_bg_6595b8.png").convert("RGB")).shape)})

# Switch sprite smoothing: no pixel above 240 after the matte highlight pass.
for name in ("switch_down_clean.png", "switch_mid_clean.png"):
    arr = np.asarray(Image.open(ROOT / "assets" / name).convert("RGBA"))[..., :3]
    check(f"smooth_switch_{name}", int(arr.max()) <= 240,
          {"max_rgb": int(arr.max()), "mean_rgb": round(float(arr.mean()), 2)})

# ------------------------------------------------------------------- plots
fig, ax = plt.subplots(figsize=(12, 7.2), dpi=150)
names = [p[0] for p in PARAMS]
vals = [responses[n]["difference_rel_db"] for n in names]
colours = ["#a9e36b" if v > -12 else "#ffb020" if v > -25 else "#5a7a8c" for v in vals]
ax.barh(names[::-1], vals[::-1], color=colours[::-1])
ax.axvline(-32.0, color="#ff6b6b", ls="--", lw=0.9)
ax.set_xlabel("waveform difference relative to reference (dB)")
ax.set_title("Advanced Drawer parameter matrix: every control changes the audio", fontsize=10)
ax.grid(axis="x", alpha=0.25)
fig.tight_layout()
fig.savefig(PLOTS / "parameter_matrix.png")
plt.close(fig)

fig, ax = plt.subplots(figsize=(9, 3.8), dpi=150)
xx = np.arange(28)
ax.plot(xx, vals, marker="o", color="#a9e36b", lw=1.2)
ax.axhline(-32.0, color="#ff6b6b", ls="--", lw=0.9)
ax.set_xticks(xx[::2], [names[i] for i in range(0, 28, 2)], rotation=70, ha="right", fontsize=7)
ax.set_ylabel("relative difference (dB)")
ax.set_title("Dead-control audit (28 parameters, min vs max)", fontsize=10)
ax.grid(alpha=0.22)
fig.tight_layout()
fig.savefig(PLOTS / "dead_control_audit.png")
plt.close(fig)

summary = {
    "iteration": 5,
    "design_size": [870, 637],
    "parameter_responses": responses,
    "limiter": {"peak_linear": round(lim_peak, 6), "peak_dbfs": round(dbfs(lim_peak), 3)},
    "layout": {
        "spacing_xy": [spacing["x"], spacing["y"]],
        "dotted_xy": [dotted["cx"], dotted["cy"]],
        "spacing_x_error_px": round(spacing_x_err, 4),
        "crop_margin": LAYOUT["crop_margin"],
        "design_air_px": {k: round(v, 2) for k, v in air.items()},
    },
    "drawer": drawer_green,
    "ui": {
        "volante_line_width": line_w,
        "volante_text_width": text_w,
        "help_corner_rgb": [round(float(v), 1) for v in corner],
        "scale_150_shape": list(scale150.shape),
    },
    "checks": checks,
    "failures": [c["check"] for c in checks if not c["pass"]],
}
summary["pass"] = not summary["failures"]
(PLOTS / "ui_5_validation.json").write_text(json.dumps(summary, indent=2), encoding="utf-8")

print(json.dumps({"pass": summary["pass"], "failures": summary["failures"],
                  "checks": len(checks)}, indent=2))
print(f"wrote {PLOTS / 'ui_5_validation.json'}")
