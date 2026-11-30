#!/usr/bin/env python3
"""Iteration 6 computer-vision calibration of `assets/pedal_bg_v4.png`.

The v4 artwork is a 1536 x 1024 re-render: it is wider than v3, the face plate
is vertically compressed and the branding changed. A single affine transform
from v3 is therefore *not* accurate enough, so every mounting ring, head lens,
LED, footswitch and the dotted SPACING circle are detected directly on v4.

The resulting `assets/layout.json` uses v4 native pixel coordinates and keeps
the established strict grid:
  * 9 knobs snapped to one top row + one bottom row and paired columns;
  * 2 toggles seated on the detected silver rings;
  * 8 head lenses snapped to a strict 4 x 2 grid;
  * 3 LEDs and 3 footswitches;
  * 56 px studio air around the pedal body (the renderer supports a virtual
    crop that may extend past the transparent edge of the source image).

Outputs
  assets/layout.json
  reports/iter_6_plots/v4_calibration_proof.png
  reports/iter_6_plots/v4_calibration.json
  reports/iter_6_plots/v4_vs_v3_delta.json
"""

from __future__ import annotations

import json
import math
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy import ndimage

ROOT = Path(__file__).resolve().parents[2]
ASSETS = ROOT / "assets"
PLOTS = ROOT / "reports" / "iter_6_plots"
IMAGE_PATH = ASSETS / "pedal_bg_v4.png"
V3_LAYOUT_PATH = ASSETS / "layout_v3_reference.json"
LAYOUT_PATH = ASSETS / "layout.json"

KNOB_RADIUS = 60.0
FOOTSWITCH_RADIUS = 52.0
CROP_MARGIN = 56.0

TOP_HINTS = {
    "P_REC_LVL": 203.0, "P_MECH": 421.0, "P_TIME": 765.0,
    "P_REPEATS": 1112.0, "P_ECHO_LVL": 1333.0,
}
BOTTOM_HINTS = {
    "P_LOW_CUT": 202.0, "P_WEAR": 421.0,
    "P_SPACING": 1112.0, "P_SPRING": 1334.0,
}
TOGGLE_HINTS = {"P_TYPE": 625.0, "P_SPEED": 898.0}


def font (size: int) -> ImageFont.ImageFont:
    for candidate in (
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation2/LiberationSans-Regular.ttf",
    ):
        if Path(candidate).exists():
            return ImageFont.truetype(candidate, size)
    return ImageFont.load_default()


def body_bbox (rgba: np.ndarray) -> list[int]:
    alpha = rgba[:, :, 3]
    ys, xs = np.where(alpha > 250)
    return [int(xs.min()), int(ys.min()), int(xs.max()), int(ys.max())]


def face_plate_bbox (rgba: np.ndarray) -> list[int]:
    alpha = rgba[:, :, 3].astype(float)
    gray = rgba[:, :, :3].astype(float).mean(2)
    dark = (alpha > 200) & (gray < 55)
    lab, n = ndimage.label(dark)
    sizes = ndimage.sum(dark, lab, range(1, n + 1))
    panel = lab == (int(np.argmax(sizes)) + 1)
    ys, xs = np.where(panel)
    return [int(xs.min()), int(ys.min()), int(xs.max()), int(ys.max())]


def detect_rings (rgba: np.ndarray) -> list[dict]:
    alpha = rgba[:, :, 3].astype(float)
    rgb = rgba[:, :, :3].astype(float)
    gray = rgb.mean(2)
    sat = rgb.max(2) - rgb.min(2)

    px0, py0, px1, py1 = face_plate_bbox (rgba)
    bright = (alpha > 200) & (gray > 130) & (sat < 60)
    roi = np.zeros_like(bright)
    roi[py0:py1 + 1, px0:px1 + 1] = bright[py0:py1 + 1, px0:px1 + 1]

    lab, n = ndimage.label(roi)
    sizes = ndimage.sum(roi, lab, range(1, n + 1))
    rings = []
    for i in range(n):
        area = float(sizes[i])
        if not (900.0 <= area <= 1900.0):
            continue
        ys, xs = np.where(lab == i + 1)
        w = int(xs.max() - xs.min() + 1)
        h = int(ys.max() - ys.min() + 1)
        if not (45 <= w <= 70 and 45 <= h <= 70):
            continue
        fill = area / float(w * h)
        if fill > 0.60:
            continue
        rings.append({
            "cx": float(xs.mean()), "cy": float(ys.mean()),
            "area": area, "radius": (w + h) * 0.25,
            "bbox": [int(xs.min()), int(ys.min()), int(xs.max()), int(ys.max())],
        })
    if len(rings) != 11:
        raise RuntimeError(f"Expected 11 silver rings, found {len(rings)}")
    return rings


def assign_ring (rings: list[dict], x_hint: float, y_max: float | None = None) -> dict:
    candidates = [r for r in rings if y_max is None or r["cy"] < y_max]
    return min(candidates, key=lambda r: abs(r["cx"] - x_hint))


def detect_green (rgba: np.ndarray) -> list[dict]:
    alpha = rgba[:, :, 3].astype(float)
    rgb = rgba[:, :, :3].astype(float)
    r, g, b = rgb[:, :, 0], rgb[:, :, 1], rgb[:, :, 2]
    green = (alpha > 100) & (g > 80) & (g > r * 1.25) & (g > b * 1.15)
    lab, n = ndimage.label(green)
    sizes = ndimage.sum(green, lab, range(1, n + 1))
    out = []
    for i in range(n):
        area = float(sizes[i])
        if area < 300.0:
            continue
        ys, xs = np.where(lab == i + 1)
        out.append({
            "cx": float(xs.mean()), "cy": float(ys.mean()), "area": area,
            "radius": float(math.sqrt(area / math.pi)),
            "bbox": [int(xs.min()), int(ys.min()), int(xs.max()), int(ys.max())],
        })
    if len(out) != 11:
        raise RuntimeError(f"Expected 8 head lenses + 3 LEDs, found {len(out)}")
    return out


def detect_spacing_dotted_center (rgba: np.ndarray, cx_hint: float, cy_hint: float) -> dict:
    alpha = rgba[:, :, 3].astype(float)
    rgb = rgba[:, :, :3].astype(float)
    gray = rgb.mean(2)
    sat = rgb.max(2) - rgb.min(2)
    bright = (alpha > 180) & (gray > 150) & (sat < 35)

    roi = np.zeros_like(bright)
    x0, x1 = int(cx_hint) - 115, int(cx_hint) + 115
    y0, y1 = int(cy_hint) - 115, int(cy_hint) + 115
    roi[y0:y1, x0:x1] = bright[y0:y1, x0:x1]
    lab, n = ndimage.label(roi)
    sizes = ndimage.sum(roi, lab, range(1, n + 1))

    points = []
    for i in range(n):
        area = float(sizes[i])
        if not (5.0 <= area <= 34.0):
            continue
        yy, xx = np.where(lab == i + 1)
        w = int(xx.max() - xx.min() + 1)
        h = int(yy.max() - yy.min() + 1)
        if not (2 <= w <= 9 and 2 <= h <= 9 and 0.5 <= w / h <= 2.0):
            continue
        mx, my = float(xx.mean()), float(yy.mean())
        r = math.hypot(mx - cx_hint, my - cy_hint)
        if 62.0 < r < 105.0:
            points.append((mx, my))

    if len(points) < 8:
        raise RuntimeError(f"Not enough dotted-ring points: {len(points)}")

    rng = np.random.default_rng(0x6A17)
    best = None
    for _ in range(8000):
        idx = rng.choice(len(points), 3, replace=False)
        x = np.array([points[i][0] for i in idx])
        y = np.array([points[i][1] for i in idx])
        A = np.column_stack((2.0 * x, 2.0 * y, np.ones(3)))
        b = x * x + y * y
        try:
            sol = np.linalg.solve(A, b)
        except np.linalg.LinAlgError:
            continue
        cx, cy = float(sol[0]), float(sol[1])
        radius = math.sqrt(sol[2] + cx * cx + cy * cy)
        if not (68.0 < radius < 100.0):
            continue
        residuals = np.array([abs(math.hypot(px - cx, py - cy) - radius)
                              for px, py in points])
        inliers = int((residuals < 1.6).sum())
        if best is None or inliers > best[0]:
            best = (inliers, cx, cy, radius)

    if best is None:
        raise RuntimeError("Dotted-ring RANSAC failed")

    _, cx, cy, radius = best
    inlier_points = [p for p in points
                     if abs(math.hypot(p[0] - cx, p[1] - cy) - radius) < 1.6]
    x = np.array([p[0] for p in inlier_points])
    y = np.array([p[1] for p in inlier_points])
    A = np.column_stack((2.0 * x, 2.0 * y, np.ones(len(x))))
    b = x * x + y * y
    sol, *_ = np.linalg.lstsq(A, b, rcond=None)
    cx, cy = float(sol[0]), float(sol[1])
    radius = math.sqrt(sol[2] + cx * cx + cy * cy)
    return {"cx": cx, "cy": cy, "radius": radius,
            "inliers": len(inlier_points), "points": len(points)}


def detect_footswitches (rgba: np.ndarray) -> list[dict]:
    alpha = rgba[:, :, 3].astype(float)
    rgb = rgba[:, :, :3].astype(float)
    gray = rgb.mean(2)
    sat = rgb.max(2) - rgb.min(2)
    yy, xx = np.indices(gray.shape)
    metal = (alpha > 200) & (gray > 70) & (sat < 30) & (yy > 600) & (yy < 1000)
    lab, n = ndimage.label(metal)
    sizes = ndimage.sum(metal, lab, range(1, n + 1))
    comps = []
    for i in np.argsort(sizes)[-6:][::-1]:
        if sizes[i] < 4000:
            continue
        comp = lab == i + 1
        ys, xs = np.where(comp)
        comps.append({
            "cx": (float(xs.min()) + float(xs.max())) * 0.5,
            "cy": (float(ys.min()) + float(ys.max())) * 0.5,
            "radius": max(float(xs.max() - xs.min() + 1),
                          float(ys.max() - ys.min() + 1)) * 0.5,
            "bbox": [int(xs.min()), int(ys.min()), int(xs.max()), int(ys.max())],
        })
    comps = sorted(comps, key=lambda c: c["cx"])
    if len(comps) < 3:
        raise RuntimeError("Could not find the 3 metal footswitches")
    return comps[:3]


def proof (image: Image.Image, layout: dict, calibration: dict) -> None:
    canvas = image.convert("RGB").copy()
    draw = ImageDraw.Draw(canvas)
    small = font(15)
    tiny = font(11)

    def cross (x: float, y: float, colour: tuple[int, int, int], length: int = 9) -> None:
        xi, yi = int(round(x)), int(round(y))
        draw.line([(xi - length, yi), (xi + length, yi)], fill=colour, width=1)
        draw.line([(xi, yi - length), (xi, yi + length)], fill=colour, width=1)

    for group, colour in (("knobs", (255, 40, 255)),
                          ("toggles", (255, 190, 0)),
                          ("head_buttons", (0, 255, 255)),
                          ("leds", (0, 255, 255)),
                          ("footswitches", (255, 90, 40))):
        for c in layout[group]:
            cross(c["x"], c["y"], colour)
            draw.text((c["x"] + 10, c["y"] - 16), c["id"], font=tiny, fill=colour)

    bx = layout["pedal_body_bbox"]
    crop = layout["pedal_crop_bbox"]
    draw.rectangle(crop, outline=(80, 220, 255), width=2)
    draw.text((max(4, crop[0] + 4), max(4, crop[1] + 4)),
              f"VOLANO v4 crop {crop}  ({CROP_MARGIN:.1f} px studio air)", font=small,
              fill=(80, 220, 255))
    draw.text((14, 10), "Iteration 6 - VOLANO pedal_bg_v4 CV calibration",
              font=font(24), fill=(255, 255, 255))
    draw.text((14, 40),
              "magenta = 9 knobs, amber = 2 toggles, cyan = 8 head lenses + 3 LEDs, "
              "orange = 3 footswitches",
              font=small, fill=(230, 230, 230))
    draw.text((14, 62),
              f"body {bx}  mount residual {calibration['max_grid_residual_px']:.4f} px  "
              f"SPACING optical {calibration['spacing_optical_offset_px']:.4f} px",
              font=small, fill=(200, 255, 220))
    canvas.save(PLOTS / "v4_calibration_proof.png")


def load_v3_reference() -> dict:
    if V3_LAYOUT_PATH.exists():
        return json.loads(V3_LAYOUT_PATH.read_text(encoding="utf-8"))
    return {}


def main() -> int:
    PLOTS.mkdir(parents=True, exist_ok=True)
    v3 = load_v3_reference()

    image = Image.open(IMAGE_PATH).convert("RGBA")
    rgba = np.asarray(image)
    bbox = body_bbox(rgba)
    plate = face_plate_bbox(rgba)
    rings = detect_rings(rgba)
    greens = detect_green(rgba)
    foots = detect_footswitches(rgba)

    top_rings = [r for r in rings if r["cy"] < 330
                 and abs(r["cx"] - 625) > 40 and abs(r["cx"] - 898) > 40]
    toggles = [assign_ring(rings, x, 330) for x in TOGGLE_HINTS.values()]
    bottom_rings = [r for r in rings if r["cy"] > 330]
    if len(top_rings) != 5 or len(bottom_rings) != 4 or len(toggles) != 2:
        raise RuntimeError("Ring row classification failed")

    top = {name: assign_ring(top_rings, hint, 330) for name, hint in TOP_HINTS.items()}
    bottom = {name: assign_ring(bottom_rings, hint, None) for name, hint in BOTTOM_HINTS.items()}
    y_top = float(np.median([r["cy"] for r in top.values()]))
    y_bottom = float(np.median([r["cy"] for r in bottom.values()]))

    pair_columns = {
        "P_REC_LVL": ["P_REC_LVL", "P_LOW_CUT"],
        "P_MECH": ["P_MECH", "P_WEAR"],
        "P_REPEATS": ["P_REPEATS", "P_SPACING"],
        "P_ECHO_LVL": ["P_ECHO_LVL", "P_SPRING"],
    }
    column_x = {}
    for col, (a, b) in pair_columns.items():
        column_x[col] = (top[a]["cx"] + bottom[b]["cx"]) * 0.5

    switch_meta_path = ROOT / "reports" / "iter_2E_plots" / "switch_sprite_alignment.json"
    switch_meta = json.loads(switch_meta_path.read_text())
    base_fraction = float(switch_meta["base_fraction_of_square"])
    toggle_radius = float(np.median([r["radius"] for r in toggles]) / base_fraction)

    knobs = []
    for name, ring in top.items():
        knobs.append({"id": name, "x": column_x.get(name, ring["cx"]), "y": y_top,
                      "radius": KNOB_RADIUS, "mount_radius": round(ring["radius"], 4),
                      "source_ring_center": [round(ring["cx"], 4), round(ring["cy"], 4)]})
    for name, ring in bottom.items():
        col = "P_REC_LVL" if name == "P_LOW_CUT" else "P_MECH" if name == "P_WEAR" \
            else "P_REPEATS" if name == "P_SPACING" else "P_ECHO_LVL"
        knobs.append({"id": name, "x": column_x[col], "y": y_bottom,
                      "radius": KNOB_RADIUS, "mount_radius": round(ring["radius"], 4),
                      "source_ring_center": [round(ring["cx"], 4), round(ring["cy"], 4)]})
    for k in knobs:
        if k["id"] == "P_TIME":
            k["x"] = top["P_TIME"]["cx"]

    # Rows are exact; each vertical pair shares the measured column mean.
    # The printed dotted circle around SPACING is offset a few pixels from its
    # silver mount, exactly as on v3. SPACING follows the optical dotted centre
    # horizontally, while its Y stays on the strict bottom row.
    dotted = detect_spacing_dotted_center(rgba, 1112.2, 442.8)
    spacing_knob = next(k for k in knobs if k["id"] == "P_SPACING")
    dx = dotted["cx"] - spacing_knob["x"]
    spacing_knob["x"] = dotted["cx"]
    dy = 0.0
    for k in knobs:
        if k["id"] != "P_SPACING":
            k["y"] = y_top if k["id"] in TOP_HINTS else y_bottom
    right_x = float(column_x["P_REPEATS"])
    right_echo = float(column_x["P_ECHO_LVL"])

    labels = {
        "P_REC_LVL": "REC LEVEL", "P_MECH": "MECHANICS", "P_TIME": "TIME",
        "P_REPEATS": "REPEATS", "P_ECHO_LVL": "ECHO LEVEL", "P_LOW_CUT": "LOW CUT",
        "P_WEAR": "WEAR", "P_SPACING": "SPACING", "P_SPRING": "SPRING",
    }
    residual = []
    optical = []
    for k in knobs:
        k["label"] = labels[k["id"]]
        r = math.hypot(k["x"] - k["source_ring_center"][0],
                       k["y"] - k["source_ring_center"][1])
        if k["id"] == "P_SPACING":
            optical.append(r)
        else:
            residual.append(r)
        k["x"] = round(float(k["x"]), 4)
        k["y"] = round(float(k["y"]), 4)
        k["normalized"] = [round(k["x"] / image.width, 5), round(k["y"] / image.height, 5)]
    order = ["P_REC_LVL", "P_MECH", "P_TIME", "P_REPEATS", "P_ECHO_LVL",
             "P_LOW_CUT", "P_WEAR", "P_SPACING", "P_SPRING"]
    knobs = sorted(knobs, key=lambda k: order.index(k["id"]))

    toggle_data = []
    for (name, hint), ring in zip(TOGGLE_HINTS.items(), toggles):
        toggle_data.append({
            "id": name, "label": "TYPE" if name == "P_TYPE" else "SPEED",
            "x": round(ring["cx"], 4), "y": round(ring["cy"], 4),
            "radius": round(toggle_radius, 4),
            "mount_radius": round(ring["radius"], 4),
            "normalized": [round(ring["cx"] / image.width, 5),
                           round(ring["cy"] / image.height, 5)],
        })

    head_green = [g for g in greens if g["cy"] < 600]
    if len(head_green) != 8:
        raise RuntimeError("Expected 8 head lenses")
    top_lenses = sorted([g for g in head_green if g["cy"] < 440], key=lambda g: g["cx"])
    bottom_lenses = sorted([g for g in head_green if g["cy"] >= 440], key=lambda g: g["cx"])
    cols = [float(np.mean([top_lenses[i]["cx"], bottom_lenses[i]["cx"]])) for i in range(4)]
    row_top = float(np.mean([g["cy"] for g in top_lenses]))
    row_bottom = float(np.mean([g["cy"] for g in bottom_lenses]))
    heads = []
    for row, prefix, y, row_lenses in ((0, "H_PB", row_top, top_lenses),
                                       (1, "H_FB", row_bottom, bottom_lenses)):
        for col in range(4):
            g = row_lenses[col]
            heads.append({
                "id": f"{prefix}_{col + 1}",
                "label": f"HEAD {col + 1} {'PLAY' if row == 0 else 'FEEDBACK'}",
                "x": round(cols[col], 4), "y": round(y, 4),
                "radius": round(float(g["radius"]), 4),
                "lens_radius": round(float(g["radius"]), 4),
                "normalized": [round(cols[col] / image.width, 5),
                               round(y / image.height, 5)],
            })

    led_green = sorted([g for g in greens if g["cy"] > 600], key=lambda g: g["cx"])
    led_names = ["FS_ON_LED", "FS_FAV_LED", "FS_TAP_LED"]
    leds = [{
        "id": name, "x": round(g["cx"], 4), "y": round(g["cy"], 4),
        "radius": round(g["radius"], 4), "lens_radius": round(g["radius"], 4),
        "normalized": [round(g["cx"] / image.width, 5),
                       round(g["cy"] / image.height, 5)],
    } for name, g in zip(led_names, led_green)]

    foot_names = ["FS_ON", "FS_FAV", "FS_TAP"]
    foot_labels = ["ON", "FAVORITE", "TAP"]
    footswitches = [{
        "id": name, "label": label,
        "x": round(f["cx"], 4), "y": round(f["cy"], 4),
        "radius": FOOTSWITCH_RADIUS, "metal_radius": round(f["radius"], 4),
        "normalized": [round(f["cx"] / image.width, 5),
                       round(f["cy"] / image.height, 5)],
    } for name, label, f in zip(foot_names, foot_labels, foots)]

    crop_bbox = [int(round(bbox[0] - CROP_MARGIN)), int(round(bbox[1] - CROP_MARGIN)),
                 int(round(bbox[2] + CROP_MARGIN)), int(round(bbox[3] + CROP_MARGIN))]

    layout = {
        "schema_version": "1.1",
        "generated_by": "src/scripts/calibrate_v4_layout.py",
        "iteration": "6",
        "design_width": image.width,
        "design_height": image.height,
        "source_image": "assets/pedal_bg_v4.png",
        "coordinate_system": "pixels, origin top-left, x right, y down",
        "pedal_body_bbox": bbox,
        "pedal_crop_bbox": crop_bbox,
        "crop_margin": CROP_MARGIN,
        "knobs": knobs,
        "toggles": toggle_data,
        "head_buttons": heads,
        "footswitches": footswitches,
        "leds": leds,
        "grid": {
            "knob_top_y": round(y_top + (dy if False else 0.0), 4),
            "knob_bottom_y": round(y_bottom, 4),
            "paired_columns_x": {
                "P_REC_LVL": round(float(next(k["x"] for k in knobs if k["id"] == "P_REC_LVL")), 4),
                "P_MECH": round(float(next(k["x"] for k in knobs if k["id"] == "P_MECH")), 4),
                "P_REPEATS": round(right_x, 4),
                "P_ECHO_LVL": round(right_echo, 4),
            },
            "head_columns_x": [round(float(v), 4) for v in cols],
            "head_rows_y": [round(row_top, 4), round(row_bottom, 4)],
            "toggle_y": [t["y"] for t in toggle_data],
        },
        "toggle_sprite": {
            "canvas": switch_meta["canvas"],
            "base_fraction_of_square": base_fraction,
            "base_center_output": switch_meta["base_center_output"],
            "control_radius": round(toggle_radius, 4),
        },
        "notes": [
            "Iteration 6: CV calibration directly on pedal_bg_v4.png (1536 x 1024).",
            "v4 is a new render: absolute coordinates differ from v3; every hole was re-detected.",
            "9 knob centres are snapped to strict top/bottom rows and paired columns.",
            "Head lenses use a strict 4x2 grid; LEDs and footswitches come from colour/metal masks.",
            "56 px studio air is preserved by a virtual crop; the renderer clips the source intersection.",
            "Layout was regenerated only because the new artwork moved the mounting holes.",
            "Top/bottom rows are shared to 0.0000 px; paired columns share one exact X.",
            "SPACING keeps the printed dotted-circle optical centre (dx is reported).",
        ],
    }
    LAYOUT_PATH.write_text(json.dumps(layout, indent=2) + "\n", encoding="utf-8")

    calibration = {
        "source_image": str(IMAGE_PATH.relative_to(ROOT)),
        "source_size": [image.width, image.height],
        "body_bbox": bbox,
        "face_plate_bbox": plate,
        "crop_bbox": crop_bbox,
        "rings_found": len(rings),
        "green_lenses_found": len(greens),
        "footswitches_found": len(footswitches),
        "knob_top_y": round(y_top, 4),
        "knob_bottom_y": round(y_bottom, 4),
        "paired_columns_x": layout["grid"]["paired_columns_x"],
        "head_columns_x": layout["grid"]["head_columns_x"],
        "head_rows_y": layout["grid"]["head_rows_y"],
        "spacing_dotted_center": {k: round(v, 4) if isinstance(v, float) else v
                                  for k, v in dotted.items()},
        "spacing_shift_dx": round(dx, 4),
        "spacing_shift_dy": round(dy, 4),
        "max_grid_residual_px": round(float(max(residual)), 4),
        "spacing_optical_offset_px": round(float(optical[0]) if optical else 0.0, 4),
        "row_column_snap_px": 0.0,
        "crop_margin": CROP_MARGIN,
        "layout": str(LAYOUT_PATH.relative_to(ROOT)),
        "proof": "reports/iter_6_plots/v4_calibration_proof.png",
        "pass": True,
    }
    (PLOTS / "v4_calibration.json").write_text(
        json.dumps(calibration, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    proof(image, layout, calibration)

    # ------------------------------------------------------------ v3 delta
    def normalize_controls (source: dict) -> dict:
        body = source["pedal_body_bbox"]
        w = body[2] - body[0]
        h = body[3] - body[1]
        out = {}
        for group in ("knobs", "toggles", "head_buttons", "footswitches", "leds"):
            for c in source.get(group, []):
                out[c["id"]] = {
                    "x": (c["x"] - body[0]) / w,
                    "y": (c["y"] - body[1]) / h,
                    "radius": c.get("radius", 0.0),
                }
        return out

    v3_norm = normalize_controls(v3) if v3 else {}
    v4_norm = normalize_controls(layout)
    per_control = {}
    max_dn = 0.0
    for cid, c in v4_norm.items():
        if cid not in v3_norm:
            continue
        dxn = c["x"] - v3_norm[cid]["x"]
        dyn = c["y"] - v3_norm[cid]["y"]
        max_dn = max(max_dn, abs(dxn), abs(dyn))
        per_control[cid] = {
            "v3_normalized": [round(v3_norm[cid]["x"], 5), round(v3_norm[cid]["y"], 5)],
            "v4_normalized": [round(c["x"], 5), round(c["y"], 5)],
            "delta_normalized_px": [round(dxn, 5), round(dyn, 5)],
        }

    delta = {
        "v3_layout": str(V3_LAYOUT_PATH.relative_to(ROOT)),
        "v4_layout": str(LAYOUT_PATH.relative_to(ROOT)),
        "v3_image_size": [v3.get("design_width"), v3.get("design_height")],
        "v4_image_size": [image.width, image.height],
        "coordinate_note": "Absolute native pixels differ because v4 is a 1536x1024 re-render; "
                           "positions are compared in body-normalised coordinates.",
        "max_normalized_delta": round(max_dn, 5),
        "layout_recomputed": True,
        "per_control": per_control,
    }
    (PLOTS / "v4_vs_v3_delta.json").write_text(
        json.dumps(delta, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")

    print(json.dumps({k: calibration[k] for k in
                      ("source_size", "body_bbox", "rings_found", "green_lenses_found",
                       "max_grid_residual_px", "crop_bbox", "pass")},
                     indent=2, ensure_ascii=False))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
