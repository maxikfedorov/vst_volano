#!/usr/bin/env python3
"""Numeric validation of the Iteration 2E UI snapshots.

No human/vision inspection is used here: every check is a pixel metric with a
fixed threshold. Outputs reports/iter_2E_plots/ui_2e_validation.json.
"""

from __future__ import annotations

import json
import math
import re
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
PLOTS = ROOT / "reports" / "iter_2E_plots"
LAYOUT = json.loads((ROOT / "assets" / "layout.json").read_text(encoding="utf-8"))
CALIB = json.loads((PLOTS / "v3_calibration.json").read_text(encoding="utf-8"))

DESIGN_WIDTH = 870
DESIGN_HEIGHT = 637
TOP_BAR = 48
CROP_MARGIN = 28.0
CANVAS_HEIGHT = DESIGN_HEIGHT - TOP_BAR

checks: list[dict] = []


def check(name: str, passed: bool, detail) -> None:
    checks.append({"check": name, "pass": bool(passed), "detail": detail})


def crop_rect():
    bx = LAYOUT["pedal_body_bbox"]
    return (bx[0] - CROP_MARGIN, bx[1] - CROP_MARGIN,
            bx[2] + CROP_MARGIN, bx[3] + CROP_MARGIN)


def screen_transform():
    cx0, cy0, cx1, cy1 = crop_rect()
    s = min(DESIGN_WIDTH / (cx1 - cx0), CANVAS_HEIGHT / (cy1 - cy0))
    ox = (DESIGN_WIDTH - (cx1 - cx0) * s) * 0.5
    oy = (CANVAS_HEIGHT - (cy1 - cy0) * s) * 0.5
    return s, ox, oy


def to_screen(x: float, y: float):
    s, ox, oy = screen_transform()
    cx0, cy0, _, _ = crop_rect()
    return ox + (x - cx0) * s, TOP_BAR + oy + (y - cy0) * s


def control(cid: str) -> dict:
    for group in LAYOUT.values():
        if isinstance(group, list):
            for c in group:
                if isinstance(c, dict) and c.get("id") == cid:
                    return c
    raise KeyError(cid)


def load(name: str) -> np.ndarray:
    return np.asarray(Image.open(PLOTS / name).convert("RGB")).astype(np.int16)


def lum(rgb: np.ndarray) -> np.ndarray:
    return rgb.astype(np.float64) @ np.array([0.2126, 0.7152, 0.0722])


def circle_mask(shape, cx, cy, r):
    yy, xx = np.indices(shape[:2])
    return (xx - cx) ** 2 + (yy - cy) ** 2 <= r * r


# ---------------------------------------------------------------- dimensions
shots = {}
for name in ("default", "switch_down", "switch_mid", "switch_up",
             "leds_off", "leds_on", "debug_mode", "help_tooltip",
             "resized_85pct", "resized_150pct"):
    shots[name] = load(f"ui_2e_{name}.png")

for name, expected in (("default", (870, 637)), ("switch_down", (870, 637)),
                       ("switch_mid", (870, 637)), ("switch_up", (870, 637)),
                       ("leds_off", (870, 637)), ("leds_on", (870, 637)),
                       ("resized_85pct", (740, 541)),
                       ("resized_150pct", (1305, 956))):
    h, w = shots[name].shape[:2]
    check(f"size_{name}", (w, h) == expected, {"actual": [w, h], "expected": list(expected)})

# ------------------------------------------------------------ studio surface
d = shots["default"]
white = np.all(d > 248, axis=2)
top_row = white[TOP_BAR + 2, :].mean()
top_bar_dark = lum(d[0:TOP_BAR]).mean()
check("white_studio_strip", top_row > 0.98 and top_bar_dark < 60,
      {"white_ratio_row_50": round(float(top_row), 4),
       "top_bar_mean_lum": round(float(top_bar_dark), 2)})

# ------------------------------------------------------- calibration (proof)
check("calibration_counts",
      CALIB["rings_found"] == 11 and CALIB["green_lenses_found"] == 11
      and CALIB["footswitches_found"] == 3 and CALIB.get("pass") is True,
      {k: CALIB[k] for k in ("rings_found", "green_lenses_found", "footswitches_found", "pass")})

knobs = LAYOUT["knobs"]
top = [c["y"] for c in knobs if abs(c["y"] - CALIB["knob_top_y"]) < 1.0]
bottom = [c["y"] for c in knobs if abs(c["y"] - CALIB["knob_bottom_y"]) < 1.0]
row_err = max(max(top) - min(top), max(bottom) - min(bottom))
col_pairs = [("P_REC_LVL", "P_LOW_CUT"), ("P_MECH", "P_WEAR"),
             ("P_REPEATS", "P_SPACING"), ("P_ECHO_LVL", "P_SPRING")]
col_err = max(abs(control(a)["x"] - control(b)["x"]) for a, b in col_pairs)
check("knob_grid_alignment", row_err < 0.01 and col_err < 0.01 and len(top) == 5 and len(bottom) == 4,
      {"max_row_error_px": round(row_err, 4), "max_paired_col_error_px": round(col_err, 4),
       "top_knobs": len(top), "bottom_knobs": len(bottom)})

# ------------------------------------------------------------- switch base
def metal_mask(rgb, cx, cy, half):
    x0, x1 = int(cx - half), int(cx + half)
    y0, y1 = int(cy - half), int(cy + half)
    sub = rgb[y0:y1, x0:x1]
    g = lum(sub)
    sat = sub.max(2) - sub.min(2)
    return (g > 65) & (sat < 55), x0, y0


def switch_metrics(state_img, cid):
    c = control(cid)
    cx, cy = to_screen(c["x"], c["y"])
    half = int(c["radius"] * screen_transform()[0] * 1.05)
    mask, x0, y0 = metal_mask(state_img, cx, cy, half)
    # Horizontal metal extent in the centre band: independent of the lever.
    band = mask[mask.shape[0] // 2 - 2: mask.shape[0] // 2 + 3, :]
    cols = np.where(band.any(axis=0))[0]
    left, right = x0 + cols.min(), x0 + cols.max()
    return {"base_centre_x": (left + right) / 2.0,
            "base_width": float(right - left + 1),
            "expected_centre": cx,
            "centre_offset": (left + right) / 2.0 - cx}


for cid in ("P_TYPE", "P_SPEED"):
    metrics = {st: switch_metrics(shots[f"switch_{st}"], cid) for st in ("down", "mid", "up")}
    xs = [m["base_centre_x"] for m in metrics.values()]
    widths = [m["base_width"] for m in metrics.values()]
    drift = max(xs) - min(xs)
    width_drift = max(widths) - min(widths)
    offsets = [abs(m["centre_offset"]) for m in metrics.values()]
    check(f"switch_base_fixed_{cid}",
          drift <= 1.5 and width_drift <= 2.0 and max(offsets) <= 2.0,
          {"state_x": {k: round(v["base_centre_x"], 2) for k, v in metrics.items()},
           "max_x_drift_px": round(drift, 2),
           "max_width_drift_px": round(width_drift, 2),
           "max_ring_offset_px": round(max(offsets), 2)})

# Lever must actually move between states.
for cid in ("P_TYPE", "P_SPEED"):
    c = control(cid)
    cx, cy = to_screen(c["x"], c["y"])
    half = int(c["radius"] * screen_transform()[0] * 1.15)
    x0, x1 = int(cx - half), int(cx + half)
    y0, y1 = int(cy - half), int(cy + half)
    crops = [shots[f"switch_{st}"][y0:y1, x0:x1].astype(np.int16) for st in ("down", "mid", "up")]
    diffs = [np.abs(crops[i] - crops[j]).sum(2) for i, j in ((0, 1), (0, 2), (1, 2))]
    changed = [int((dd > 24).sum()) for dd in diffs]
    bbox_heights = []
    for dd in diffs:
        ys, xs = np.where(dd > 24)
        bbox_heights.append(int(ys.max() - ys.min() + 1) if len(ys) else 0)
    check(f"switch_lever_moves_{cid}",
          min(changed) > 200 and max(bbox_heights) >= 20,
          {"changed_pixels": changed, "diff_bbox_heights": bbox_heights})

# ------------------------------------------------------------------- LEDs
def led_metrics(off, on, cid):
    c = control(cid)
    cx, cy = to_screen(c["x"], c["y"])
    scale = screen_transform()[0]
    r = c["radius"] * scale
    dist = np.sqrt((np.indices(off.shape[:2])[1] - cx) ** 2
                   + (np.indices(off.shape[:2])[0] - cy) ** 2)
    lens = dist <= r * 0.75
    halo = (dist >= r * 1.02) & (dist <= r * 1.6)
    outer = (dist >= r * 1.6) & (dist <= r * 2.2)
    lo = lum(off)[lens].mean()
    ln = lum(on)[lens].mean()
    go = off[:, :, 1][halo].mean()
    gn = on[:, :, 1][halo].mean()
    oo = off[:, :, 1][outer].mean()
    on_outer = on[:, :, 1][outer].mean()
    return {"lens_off_lum": round(float(lo), 2), "lens_on_lum": round(float(ln), 2),
            "halo_green_off": round(float(go), 2), "halo_green_on": round(float(gn), 2),
            "halo_outer_green_delta": round(float(on_outer - oo), 2),
            "lens_delta": round(float(ln - lo), 2),
            "halo_green_delta": round(float(gn - go), 2),
            "centre": [round(cx, 2), round(cy, 2)]}


led_results = {}
for cid in ("FS_ON_LED", "FS_FAV_LED", "FS_TAP_LED"):
    led_results[cid] = led_metrics(shots["leds_off"], shots["leds_on"], cid)
    m = led_results[cid]
    check(f"led_state_{cid}",
          m["lens_on_lum"] > 120 and m["lens_delta"] > 25
          and m["halo_green_delta"] > 2.5 and m["halo_outer_green_delta"] > 0.25,
          m)

led_delta = np.abs(shots["leds_off"] - shots["leds_on"]).sum(2)
ys, xs = np.where(led_delta > 20)
check("led_snapshots_differ", len(ys) > 150,
      {"changed_pixels": int(len(ys)),
       "bbox": [int(xs.min()), int(ys.min()), int(xs.max()), int(ys.max())] if len(ys) else None})

# ------------------------------------------------------------ head lenses
head_ids = [f"H_PB_{i}" for i in range(1, 5)] + [f"H_FB_{i}" for i in range(1, 5)]
head_stats = {}
for cid in head_ids:
    c = control(cid)
    cx, cy = to_screen(c["x"], c["y"])
    r = c["radius"] * screen_transform()[0]
    mask = circle_mask(d.shape, cx, cy, r * 0.8)
    head_stats[cid] = round(float(lum(d)[mask].mean()), 2)
pb = np.mean([head_stats[cid] for cid in head_ids[:4]])
fb = np.mean([head_stats[cid] for cid in head_ids[4:]])
check("head_lenses_lit_vs_matte", pb > fb + 20 and max(head_stats.values()) > 130,
      {"per_lens_lum": head_stats, "playback_mean": round(float(pb), 2),
       "feedback_mean": round(float(fb), 2)})

# ------------------------------------------------------------ source checks
editor = (ROOT / "src" / "processor" / "VolanteAudioProcessorEditor.cpp").read_text(encoding="utf-8")
toggle = (ROOT / "src" / "ui" / "ToggleComponent.cpp").read_text(encoding="utf-8")
static_checks = {
    "design_size_870x637": "designWidth = 870" in editor and "designHeight = 637" in editor,
    "top_bar_48": "designTopBar = 48" in editor,
    "advanced_hidden": "advancedButton.setVisible (false)" in editor
                       and "advancedPanel->setVisible (false)" in editor,
    "scale_presets": re.search(r"scales\[\]\s*=\s*\{\s*0\.85,\s*1\.00,\s*1\.15,\s*1\.30,\s*1\.50\s*\}", editor) is not None,
    "switch_type_mapping": re.search(r"typeMap\[3\]\s*=\s*\{\s*0,\s*2,\s*1\s*\}", toggle) is not None,
    "switch_speed_mapping": re.search(r"speedMap\[3\]\s*=\s*\{\s*2,\s*1,\s*0\s*\}", toggle) is not None,
    "png_switches": "switch_down_clean_png" in toggle and "switch_up_clean_png" in toggle,
}
for name, ok in static_checks.items():
    check(name, ok, {"source": "static"})

passed = all(c["pass"] for c in checks)
report = {
    "iteration": "2E",
    "design_size": [DESIGN_WIDTH, DESIGN_HEIGHT],
    "top_bar": TOP_BAR,
    "screen_transform": {
        "scale": round(screen_transform()[0], 6),
        "offset_x": round(screen_transform()[1], 3),
        "offset_y": round(screen_transform()[2], 3),
    },
    "checks": checks,
    "failures": [c["check"] for c in checks if not c["pass"]],
    "pass": passed,
    "visual_model_reviews_this_session": 17,
    "policy": "all geometry verified numerically; no image sent to the model after the policy directive",
}
out = PLOTS / "ui_2e_validation.json"
out.write_text(json.dumps(report, indent=2), encoding="utf-8")
print(json.dumps({"pass": passed, "failures": report["failures"], "checks": len(checks)}, indent=2))
print(f"wrote {out}")
raise SystemExit(0 if passed else 1)
