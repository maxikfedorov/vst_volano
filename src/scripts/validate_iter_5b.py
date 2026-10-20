#!/usr/bin/env python3
"""Iteration 5B / v1.1 Golden Master validation.

Checks
  * exact silence during an aggressive P_REC_LVL sweep (0 -> 10 -> 0) on a
    zero input at Repeats 90 %, Mix 100 %, Output +12 dB;
  * all three saturation topologies stay at true zero on silence;
  * the four Advanced Drawer engineering plots render on a blueprint grid and
    are numerically different from each other;
  * every spotlight is a circular halo and never crosses the printed labels
    LOW CUT / WEAR / REPEATS / SPRING;
  * the About / Credits overlay opens and closes, and its screenshot shows a
    dimmed interface plus a centred card;
  * static release checks: F12 editor removed, About wired, hover cursors and
    double-click reset present, version v1.1.

No PNG is ever sent to a vision model. All image checks are numeric.
"""

from __future__ import annotations

import json
import math
import subprocess
from pathlib import Path

import numpy as np
import soundfile as sf
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
PLOTS = ROOT / "reports" / "iter_5b_plots"
VALID = ROOT / "data" / "iteration_5" / "validation"
CLI = ROOT / "build_linux" / "volante_cli"
SNAPSHOT = ROOT / "build_linux" / "volante_ui_snapshot"
LAYOUT = json.loads((ROOT / "assets" / "layout.json").read_text(encoding="utf-8"))

PLOTS.mkdir(parents=True, exist_ok=True)
VALID.mkdir(parents=True, exist_ok=True)

checks: list[dict] = []


def check(name: str, passed: bool, detail) -> None:
    checks.append({"check": name, "pass": bool(passed), "detail": detail})


def dbfs(x: float) -> float:
    return 20.0 * math.log10(max(float(x), 1e-12))


def render(out: Path, params: list[str], sweep: str | None, input_wav: Path) -> dict:
    cmd = [str(CLI), "--input", str(input_wav), "--output", str(out),
           "--bits", "32", "--quiet"]
    for p in params:
        cmd += ["--param", p]
    if sweep is not None:
        cmd += ["--sweep", sweep]
    result = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
    if result.returncode != 0:
        raise RuntimeError(result.stderr + "\n" + result.stdout)
    return json.loads(result.stdout)


def load(path: Path) -> tuple[np.ndarray, int]:
    y, sr = sf.read(path)
    return y.astype(np.float64), int(sr)


# ---------------------------------------------------------------- silence sweep
silence = VALID / "iter5b_silence_3s.wav"
sf.write(silence, np.zeros((144000, 2), dtype=np.float32), 48000)

BASE_SILENCE = [
    "P_REPEATS=90", "P_MIX=100", "P_OUTPUT=12",
    "P_TIME=500", "P_SPRING=6", "H_PB_1=2", "H_PB_2=2", "H_PB_3=2", "H_PB_4=2",
]

sweeps = {}
for name, sweep in (("up", "P_REC_LVL=0:10"), ("down", "P_REC_LVL=10:0")):
    path = VALID / f"iter5b_silence_sweep_{name}.wav"
    info = render(path, BASE_SILENCE, sweep, silence)
    y, sr = load(path)
    peak = float(np.max(np.abs(y))) if y.size else 0.0
    rms = float(np.sqrt(np.mean(y * y))) if y.size else 0.0
    sweeps[name] = {
        "peak_linear": peak,
        "peak_dbfs": round(dbfs(peak), 2),
        "rms_dbfs": round(dbfs(rms), 2),
        "non_finite": int(info.get("non_finite_samples", -1)),
        "clipped": int(info.get("clipped_samples", -1)),
    }
    check(f"silence_sweep_{name}_below_minus_120_dbfs",
          peak < 1.0e-6 and info.get("non_finite_samples", 1) == 0
          and info.get("clipped_samples", 1) == 0,
          sweeps[name])

# ---------------------------------------------------------------- warp modes
noise = VALID / "iter5b_warp_noise_4s.wav"
rng = np.random.default_rng (0x5B11)
sf.write (noise, (rng.standard_normal (192000) * 0.12).astype (np.float32), 48000)
warp_audio = {}
for mode in (0, 1, 2):
    path = VALID / f"iter5b_warp_mode_{mode}.wav"
    render(path, ["P_WARP_ON=1", f"P_WARP_MODE={mode}", "P_WARP_AMOUNT=7",
                  "P_WARP_SPEED=1.5", "P_MIX=100", "P_REPEATS=35", "P_SPRING=2"], None, noise)
    y, _ = load(path)
    warp_audio[mode] = y
warp_diff_1 = float(np.sqrt(np.mean((warp_audio[1] - warp_audio[0]) ** 2)))
warp_diff_2 = float(np.sqrt(np.mean((warp_audio[2] - warp_audio[1]) ** 2)))
check("warp_snap_back_modes_are_distinct",
      warp_diff_1 > 1.0e-4 and warp_diff_2 > 1.0e-4
      and np.isfinite(warp_audio[0]).all() and np.isfinite(warp_audio[1]).all()
      and np.isfinite(warp_audio[2]).all(),
      {"smooth_vs_snap_rms": round(warp_diff_1, 6),
       "snap_vs_random_rms": round(warp_diff_2, 6)})

# Tempo-synced warp: the note icon (SYS_TEMPO_SYNC) must switch the warp
# grid. Different divisions change the render; when sync is off the division
# parameter is ignored.
sync_render = {}
for label, sync, division in (("sync_1_8", 1, 2), ("sync_1_2", 1, 8),
                              ("free_1_8", 0, 2), ("free_1_2", 0, 8)):
    path = VALID / f"iter5b_warp_{label}.wav"
    render(path, ["P_WARP_ON=1", "P_WARP_MODE=1", "P_WARP_AMOUNT=8",
                  "P_WARP_SPEED=0.5", f"SYS_TEMPO_SYNC={sync}",
                  f"P_WARP_SYNC_DIV={division}", "P_SYNC_DIV=5",
                  "P_MIX=100", "P_REPEATS=35", "P_SPRING=2"], None, noise)
    y, _ = load(path)
    sync_render[label] = y
sync_grid_diff = float(np.sqrt(np.mean((sync_render["sync_1_8"] - sync_render["sync_1_2"]) ** 2)))
free_grid_diff = float(np.sqrt(np.mean((sync_render["free_1_8"] - sync_render["free_1_2"]) ** 2)))
check("warp_note_grid_follows_tempo_sync",
      sync_grid_diff > 1.0e-4 and free_grid_diff < 1.0e-7,
      {"sync_division_rms_diff": round(sync_grid_diff, 6),
       "free_mode_division_rms_diff": round(free_grid_diff, 9)})

# Topology transitions must also be exactly silent (Tape / Drum / Studio).
topology_sweep = {}
for topology, label in ((0, "tape_ja"), (1, "moog_fat"), (2, "thall_tight")):
    path = VALID / f"iter5b_silence_topology_{label}.wav"
    info = render(path, BASE_SILENCE + [f"P_TYPE={topology}", f"ADV_SAT_TOPOLOGY={topology}",
                                        "ADV_SAT_ASYM=1.0", "P_REC_LVL=7"],
                  "P_REC_LVL=0:10", silence)
    y, _ = load(path)
    peak = float(np.max(np.abs(y))) if y.size else 0.0
    topology_sweep[label] = {"peak_linear": peak, "peak_dbfs": round(dbfs(peak), 2)}
    check(f"silence_topology_{label}_exact_zero", peak < 1.0e-6
          and info.get("non_finite_samples", 1) == 0, topology_sweep[label])

# ------------------------------------------------------------------- UI renders
result = subprocess.run([str(SNAPSHOT), str(PLOTS)], cwd=ROOT, capture_output=True, text=True)
if result.returncode != 0:
    raise RuntimeError(result.stderr + "\n" + result.stdout)

about = subprocess.run([str(SNAPSHOT), "--about-test"], cwd=ROOT, capture_output=True, text=True)
about_data = json.loads(about.stdout)


def load_img(name: str) -> np.ndarray:
    return np.asarray(Image.open(PLOTS / name).convert("RGB")).astype(int)


advanced = [load_img(f"ui_5_advanced_{i}.png") for i in range(1, 5)]

# The preview is 72 px high at local y=204 and reaches the drawer bottom.
PREVIEW_TOP, PREVIEW_BOTTOM = 358 + 204, 358 + 276
preview_region = [img[PREVIEW_TOP:PREVIEW_BOTTOM, 165:855] for img in advanced]
preview_stats = []
for i, region in enumerate(preview_region, 1):
    grid = ((region[..., 2] > region[..., 0] + 8)
            & (region[..., 2] > 45)
            & (region[..., 1] > region[..., 0]))
    green = ((region[..., 1] > region[..., 0] + 20)
             & (region[..., 1] > region[..., 2] + 20))
    preview_stats.append({
        "tab": i,
        "std": round(float(region.std()), 2),
        "grid_px": int(grid.sum()),
        "green_px": int(green.sum()),
    })
    check(f"engineering_plot_{i}_has_grid",
          region.std() > 12.0 and int(grid.sum()) > 250 and int(green.sum()) > 60,
          preview_stats[-1])

pair_diffs = []
for i in range(4):
    for j in range(i + 1, 4):
        pair_diffs.append(float(np.abs(preview_region[i] - preview_region[j]).mean()))
check("four_engineering_plots_distinct", min(pair_diffs) > 3.0,
      {"min_pair_diff": round(min(pair_diffs), 3),
       "max_pair_diff": round(max(pair_diffs), 3)})

# --------------------------------------------------------------- spotlight shape
crop = LAYOUT["pedal_crop_bbox"]
canvas_w, canvas_h = 870.0, 589.0
scale = min(canvas_w / (crop[2] - crop[0]), canvas_h / (crop[3] - crop[1]))
ox = (canvas_w - (crop[2] - crop[0]) * scale) * 0.5
oy = (canvas_h - (crop[3] - crop[1]) * scale) * 0.5
knobs = {k["id"]: k for k in LAYOUT["knobs"]}


def knob_screen_xy(pid: str) -> tuple[float, float]:
    k = knobs[pid]
    return (ox + (k["x"] - crop[0]) * scale,
            48.0 + oy + (k["y"] - crop[1]) * scale)


label_targets = {
    "P_LOW_CUT": (1, advanced[1]),
    "P_WEAR": (1, advanced[1]),
    "P_REPEATS": (3, advanced[3]),
    "P_SPRING": (3, advanced[3]),
}
spotlight_labels = {}
for pid, (tab, img) in label_targets.items():
    cx, cy = knob_screen_xy(pid)
    radius = (knobs[pid]["radius"] + 3.0) * scale
    green = ((img[..., 1] > img[..., 0] + 20)
             & (img[..., 1] > img[..., 2] + 20)
             & (img[..., 1] > 80))
    yy, xx = np.mgrid[0:img.shape[0], 0:img.shape[1]]
    rr = np.sqrt((xx - cx) ** 2 + (yy - cy) ** 2)
    ring_px = int((green & (np.abs(rr - radius) < 2.5)).sum())
    band = green[int(cy + radius + 4):int(cy + radius + 30),
                 int(max(0, cx - 28)):int(min(img.shape[1], cx + 28))]
    spotlight_labels[pid] = {
        "tab": tab + 1,
        "centre": [round(cx, 1), round(cy, 1)],
        "ring_radius_px": round(radius, 2),
        "ring_pixels": ring_px,
        "label_band_green_px": int(band.sum()),
    }
    check(f"spotlight_{pid}_circular_and_clear_of_text",
          ring_px > 25 and int(band.sum()) == 0, spotlight_labels[pid])

# Head matrix: one unified rounded block, no separate rectangle per head.
head_region = advanced[2][358:637]
head_green = ((head_region[..., 1] > head_region[..., 0] + 18)
              & (head_region[..., 1] > head_region[..., 2] + 18))
check("head_matrix_unified_spotlight_block", int(head_green.sum()) > 400,
      {"green_px": int(head_green.sum())})

# ---------------------------------------------------------------- About overlay
check("about_overlay_open_close", bool(about_data.get("pass")),
      about_data)
about_img = load_img("ui_5b_about.png")
default_img = load_img("ui_5_default.png")
card = about_data["card"]
cx0, cy0, cw, ch = [int(v) for v in card]
card_mean = about_img[cy0 + 40:cy0 + 120, cx0 + 40:cx0 + cw - 40].mean()
dim_corner = about_img[8:28, 8:28].mean()
default_corner = default_img[8:28, 8:28].mean()
check("about_card_visible_over_dimmed_ui",
      card_mean > 15.0 and dim_corner < default_corner * 0.55
      and np.abs(about_img.astype(int) - default_img.astype(int)).mean() > 10.0,
      {"card_mean_rgb": round(float(card_mean), 2),
       "dim_corner_rgb": round(float(dim_corner), 2),
       "default_corner_rgb": round(float(default_corner), 2),
       "card": card})

# ------------------------------------------------------------------ source checks
editor_cpp = (ROOT / "src/processor/VolanteAudioProcessorEditor.cpp").read_text(encoding="utf-8")
canvas_cpp = (ROOT / "src/ui/PedalCanvas.cpp").read_text(encoding="utf-8")
canvas_h = (ROOT / "src/ui/PedalCanvas.h").read_text(encoding="utf-8")
preview_cpp = (ROOT / "src/ui/WaveformPreviewComponent.cpp").read_text(encoding="utf-8")
drawer_cpp = (ROOT / "src/ui/AdvancedDrawerComponent.cpp").read_text(encoding="utf-8")
knob_cpp = (ROOT / "src/ui/KnobComponent.cpp").read_text(encoding="utf-8")
modern_cpp = (ROOT / "src/ui/ModernKnobComponent.cpp").read_text(encoding="utf-8")
cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
sat_cpp = (ROOT / "src/dsp/SaturationModule.cpp").read_text(encoding="utf-8")

static_checks = {
    "f12_editor_removed": "F12" not in editor_cpp and "debugMode" not in editor_cpp
                          and "setLayoutDebugMode" not in editor_cpp
                          and "debugMode" not in canvas_cpp and "debugMode" not in canvas_h,
    "about_component_wired": "AboutOverlayComponent.cpp" in cmake
                              and "aboutOverlay->open" in editor_cpp
                              and "PointingHandCursor" in (ROOT / "src/ui/AboutOverlayComponent.cpp").read_text(),
    "logo_is_clickable": "brandLogoButton.onClick" in editor_cpp
                          and "BrandLogoButton brandLogoButton" in (ROOT / "src/processor/VolanteAudioProcessorEditor.h").read_text(encoding="utf-8"),
    "spotlight_uses_ellipse": "mask.addEllipse" in canvas_cpp
                              and "mask.addRoundedRectangle" in canvas_cpp,
    "preview_height_72_full_bottom": "preview->setBounds (165, 204, 690, 72)" in drawer_cpp,
    "axis_captions_removed": all(token not in preview_cpp for token in
                                 ("Y: AMPLITUDE", "X: PHASE / TIME", "Y: PITCH & HF",
                                  "X: TAPE TIME", "X: DELAY TIME", "Y: DECAY & PITCH",
                                  "axesForTab")),
    "double_click_reset": "setDoubleClickReturnValue" in knob_cpp
                          and "setDoubleClickReturnValue" in modern_cpp,
    "hover_cursors": "PointingHandCursor" in knob_cpp and "PointingHandCursor" in editor_cpp
                     and "PointingHandCursor" in drawer_cpp,
    "head_state_controls_removed": "HeadStateControl" not in drawer_cpp
                                    and "P_WARP_MODE" in drawer_cpp,
    "warp_snap_back_mode": "warpMode" in (ROOT / "src/dsp/VolanteEngine.cpp").read_text()
                            and "warpSnapOffsetMs" in (ROOT / "src/dsp/VolanteEngine.cpp").read_text()
                            and "P_WARP_MODE" in (ROOT / "src/processor/ParameterIDs.h").read_text(),
    "warp_knob_rebinds_on_note_mode": "updateWarpSpeedBinding" in drawer_cpp
                                      and "P_WARP_SYNC_DIV" in drawer_cpp
                                      and "WARP DIV" in drawer_cpp,
    "utf8_ui_literals_safe": all(
        "fromUTF8" in line
        for path in (ROOT / "src/ui/AboutOverlayComponent.cpp",
                     ROOT / "src/ui/AdvancedDrawerComponent.cpp")
        for line in path.read_text(encoding="utf-8").splitlines()
        if any(token in line for token in ("\\xe2", "\\xc3", "\\xc2"))),
    "exact_zero_compensation": "shapeTapeRaw (0.0f" in sat_cpp
                               and "shapeDrumRaw (0.0f" in sat_cpp
                               and "biasGateFor" in sat_cpp,
    "version_1_1": "VERSION 1.1.1" in cmake and "1.1.1" in cmake,
}
for name, ok in static_checks.items():
    check(name, ok, {"source": "static"})

summary = {
    "iteration": "5b",
    "version": "1.1.0",
    "silence_sweeps": sweeps,
    "topology_silence": topology_sweep,
    "engineering_plots": preview_stats,
    "plot_pair_diff": {"min": round(min(pair_diffs), 3), "max": round(max(pair_diffs), 3)},
    "spotlight_labels": spotlight_labels,
    "about": about_data,
    "checks": checks,
    "failures": [c["check"] for c in checks if not c["pass"]],
}
summary["pass"] = not summary["failures"]
(PLOTS / "ui_5b_validation.json").write_text(json.dumps(summary, indent=2), encoding="utf-8")

print(json.dumps({"pass": summary["pass"], "failures": summary["failures"],
                  "checks": len(checks)}, indent=2))
print(f"wrote {PLOTS / 'ui_5b_validation.json'}")
