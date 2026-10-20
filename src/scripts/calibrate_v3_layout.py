#!/usr/bin/env python3
"""Computer-vision calibration of pedal_bg_v3.png.

All coordinates are in the native 1254 x 1254 source-image space used by
PedalCanvas. The output crop is defined exclusively by `pedal_body_bbox` in
layout.json, so the calibration and the renderer cannot drift apart.

Detected features:
  * 11 bright silver mounting rings (9 knobs + 2 toggles), snapped to a strict
    5+4 knob grid with shared rows and shared paired columns.
  * 8 green head-button lenses and 3 green footswitch LEDs (HSV green mask).
  * 3 large silver footswitch centres.

Outputs:
  assets/layout.json
  reports/iter_2E_plots/v3_calibration_proof.png
  reports/iter_2E_plots/v3_calibration.json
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
PLOTS = ROOT / "reports" / "iter_2E_plots"
IMAGE_PATH = ASSETS / "pedal_bg_v3.png"
LAYOUT_PATH = ASSETS / "layout.json"

KNOB_RADIUS = 60.0
SPACING_RADIUS = 60.0
FOOTSWITCH_RADIUS = 52.0
CROP_MARGIN = 56.0

TOP_HINTS = {
    "P_REC_LVL": 166.0, "P_MECH": 344.0, "P_TIME": 624.0,
    "P_REPEATS": 908.0, "P_ECHO_LVL": 1088.0,
}
BOTTOM_HINTS = {
    "P_LOW_CUT": 165.0, "P_WEAR": 343.0,
    "P_SPACING": 908.0, "P_SPRING": 1088.0,
}
TOGGLE_HINTS = {"P_TYPE": 510.0, "P_SPEED": 732.0}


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


def detect_rings (rgba: np.ndarray) -> list[dict]:
    alpha = rgba[:, :, 3].astype(float)
    rgb = rgba[:, :, :3].astype(float)
    gray = rgb.mean(2)
    sat = rgb.max(2) - rgb.min(2)

    # The black face plate is the largest very dark region inside the body.
    dark = (alpha > 200) & (gray < 55)
    lab, n = ndimage.label(dark)
    sizes = ndimage.sum(dark, lab, range(1, n + 1))
    panel = lab == (int(np.argmax(sizes)) + 1)
    ys, xs = np.where(panel)
    px0, py0, px1, py1 = xs.min(), ys.min(), xs.max(), ys.max()

    bright = (alpha > 200) & (gray > 130) & (sat < 60)
    roi = np.zeros_like(bright)
    roi[py0:py1 + 1, px0:px1 + 1] = bright[py0:py1 + 1, px0:px1 + 1]

    lab, n = ndimage.label(roi)
    sizes = ndimage.sum(roi, lab, range(1, n + 1))
    rings = []
    for i in range(n):
        area = float(sizes[i])
        if not (680.0 <= area <= 930.0):
            continue
        ys, xs = np.where(lab == i + 1)
        w = int(xs.max() - xs.min() + 1)
        h = int(ys.max() - ys.min() + 1)
        if not (38 <= w <= 50 and 40 <= h <= 50):
            continue
        fill = area / float(w * h)
        if fill > 0.60:
            continue
        rings.append({
            "cx": float(xs.mean()),
            "cy": float(ys.mean()),
            "area": area,
            "radius": (w + h) * 0.25,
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
            "cx": float(xs.mean()),
            "cy": float(ys.mean()),
            "area": area,
            "radius": float(math.sqrt(area / math.pi)),
            "bbox": [int(xs.min()), int(ys.min()), int(xs.max()), int(ys.max())],
        })
    if len(out) != 11:
        raise RuntimeError(f"Expected 8 head lenses + 3 LEDs, found {len(out)}")
    return out


def detect_spacing_dotted_center(rgba: np.ndarray, cx_hint: float, cy_hint: float) -> dict:
    """Fit the small white dotted circle printed around SPACING.

    Only tiny round specular dots (5..18 px area, 2..6 px bbox) inside a
    55..95 px annulus are considered. A deterministic RANSAC rejects the
    printed letters and the silver mount ring, then a least-squares fit gives
    the optical centre used to nudge the knob into place.
    """
    alpha = rgba[:, :, 3].astype(float)
    rgb = rgba[:, :, :3].astype(float)
    gray = rgb.mean(2)
    sat = rgb.max(2) - rgb.min(2)
    bright = (alpha > 180) & (gray > 150) & (sat < 35)

    roi = np.zeros_like(bright)
    x0, x1 = int(cx_hint) - 90, int(cx_hint) + 90
    y0, y1 = int(cy_hint) - 90, int(cy_hint) + 90
    roi[y0:y1, x0:x1] = bright[y0:y1, x0:x1]
    lab, n = ndimage.label(roi)
    sizes = ndimage.sum(roi, lab, range(1, n + 1))

    points = []
    for i in range(n):
        area = float(sizes[i])
        if not (5.0 <= area <= 18.0):
            continue
        yy, xx = np.where(lab == i + 1)
        w = int(xx.max() - xx.min() + 1)
        h = int(yy.max() - yy.min() + 1)
        if not (2 <= w <= 6 and 2 <= h <= 6 and 0.6 <= w / h <= 1.6):
            continue
        mx, my = float(xx.mean()), float(yy.mean())
        r = math.hypot(mx - cx_hint, my - cy_hint)
        if 55.0 < r < 95.0:
            points.append((mx, my))

    if len(points) < 8:
        raise RuntimeError(f"Not enough dotted-ring points: {len(points)}")

    rng = np.random.default_rng(0x5A17)
    best = None
    for _ in range(6000):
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
        if not (60.0 < radius < 85.0):
            continue
        residuals = np.array([abs(math.hypot(px - cx, py - cy) - radius)
                              for px, py in points])
        inliers = int((residuals < 1.5).sum())
        if best is None or inliers > best[0]:
            best = (inliers, cx, cy, radius)

    if best is None:
        raise RuntimeError("Dotted-ring RANSAC failed")

    _, cx, cy, radius = best
    inlier_points = [p for p in points
                     if abs(math.hypot(p[0] - cx, p[1] - cy) - radius) < 1.5]
    x = np.array([p[0] for p in inlier_points])
    y = np.array([p[1] for p in inlier_points])
    A = np.column_stack((2.0 * x, 2.0 * y, np.ones(len(x))))
    b = x * x + y * y
    sol, *_ = np.linalg.lstsq(A, b, rcond=None)
    cx, cy = float(sol[0]), float(sol[1])
    radius = math.sqrt(sol[2] + cx * cx + cy * cy)
    return {
        "cx": cx,
        "cy": cy,
        "radius": radius,
        "inliers": len(inlier_points),
        "points": len(points),
    }


def detect_footswitches (rgba: np.ndarray) -> list[dict]:
    alpha = rgba[:, :, 3].astype(float)
    rgb = rgba[:, :, :3].astype(float)
    gray = rgb.mean(2)
    sat = rgb.max(2) - rgb.min(2)
    yy, xx = np.indices(gray.shape)
    metal = (alpha > 200) & (gray > 70) & (sat < 30) & (yy > 700) & (yy < 950)
    lab, n = ndimage.label(metal)
    sizes = ndimage.sum(metal, lab, range(1, n + 1))
    comps = []
    for i in np.argsort(sizes)[-6:][::-1]:
        if sizes[i] < 2500:
            continue
        comp = lab == i + 1
        ys, xs = np.where(comp)
        boundary = comp & ~ndimage.binary_erosion(comp, iterations=2)
        by, bx = np.where(boundary)
        A = np.column_stack((bx.astype(float), by.astype(float), np.ones(len(bx))))
        rhs = -(bx.astype(float) ** 2 + by.astype(float) ** 2)
        sol, *_ = np.linalg.lstsq(A, rhs, rcond=None)
        cx = -sol[0] * 0.5
        cy = -sol[1] * 0.5
        comps.append({
            "cx": float(cx), "cy": float(cy),
            "radius": float(max(xs.max() - xs.min() + 1, ys.max() - ys.min() + 1) * 0.5),
            "bbox": [int(xs.min()), int(ys.min()), int(xs.max()), int(ys.max())],
        })
    comps = sorted(comps, key=lambda c: c["cx"])
    if len(comps) < 3:
        raise RuntimeError("Could not find the 3 metal footswitches")

    # Refine each centre on the complete neutral-metal / chrome footprint. The
    # bright low-saturation mask alone is biased by the specular highlight.
    refined = []
    for c in comps[:3]:
        x0 = max(0, int(c["cx"]) - 90)
        x1 = min(gray.shape[1], int(c["cx"]) + 90)
        y0 = max(0, int(c["cy"]) - 90)
        y1 = min(gray.shape[0], int(c["cy"]) + 90)
        local = ((alpha > 200) & (sat < 45) & (gray > 45) & (gray < 245))[y0:y1, x0:x1]
        lab2, n2 = ndimage.label(local)
        if n2 > 0:
            sizes2 = ndimage.sum(local, lab2, range(1, n2 + 1))
            comp2 = lab2 == (int(np.argmax(sizes2)) + 1)
            ys2, xs2 = np.where(comp2)
            refined.append({
                "cx": (float(xs2.min()) + float(xs2.max())) * 0.5 + x0,
                "cy": (float(ys2.min()) + float(ys2.max())) * 0.5 + y0,
                "radius": max(float(xs2.max() - xs2.min() + 1),
                              float(ys2.max() - ys2.min() + 1)) * 0.5,
                "bbox": [int(xs2.min()) + x0, int(ys2.min()) + y0,
                         int(xs2.max()) + x0, int(ys2.max()) + y0],
            })
    return sorted(refined or comps[:3], key=lambda c: c["cx"])


def make_proof (image: Image.Image, layout: dict) -> None:
    canvas = image.convert("RGB").copy()
    draw = ImageDraw.Draw(canvas)
    small = font(13)
    tiny = font(10)

    def cross (x: float, y: float, colour: tuple[int, int, int], length: int = 7) -> None:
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
            label = c["id"]
            draw.text((c["x"] + 8, c["y"] - 14), label, font=tiny, fill=colour)

    # Exact crop used by PedalCanvas.
    bx = layout["pedal_body_bbox"]
    crop = [bx[0] - CROP_MARGIN, bx[1] - CROP_MARGIN,
            bx[2] + CROP_MARGIN, bx[3] + CROP_MARGIN]
    draw.rectangle(crop, outline=(80, 220, 255), width=1)
    draw.text((crop[0] + 4, crop[1] + 4),
              f"PedalCanvas crop {crop}  (56 px air)", font=small, fill=(80, 220, 255))
    draw.text((14, 10), "Iteration 2E - pedal_bg_v3 CV calibration",
              font=font(20), fill=(255, 255, 255))
    draw.text((14, 34), "magenta = 9 knobs, amber = 2 toggles, cyan = 8 head lenses + 3 LEDs, orange = 3 footswitches",
              font=small, fill=(230, 230, 230))
    canvas.save(PLOTS / "v3_calibration_proof.png")


def main() -> int:
    PLOTS.mkdir(parents=True, exist_ok=True)
    image = Image.open(IMAGE_PATH).convert("RGBA")
    rgba = np.asarray(image)
    bbox = body_bbox(rgba)
    rings = detect_rings(rgba)
    greens = detect_green(rgba)
    foots = detect_footswitches(rgba)

    # Split rings: top knob row, bottom knob row, two toggles.
    top_rings = [r for r in rings if r["cy"] < 450 and abs(r["cx"] - 510) > 40 and abs(r["cx"] - 732) > 40]
    toggles = [assign_ring(rings, x, 450) for x in TOGGLE_HINTS.values()]
    bottom_rings = [r for r in rings if r["cy"] > 450]
    if len(top_rings) != 5 or len(bottom_rings) != 4 or len(toggles) != 2:
        raise RuntimeError("Ring row classification failed")

    top = {name: assign_ring(top_rings, hint, 450) for name, hint in TOP_HINTS.items()}
    bottom = {name: assign_ring(bottom_rings, hint, None) for name, hint in BOTTOM_HINTS.items()}
    y_top = float(np.median([r["cy"] for r in top.values()]))
    y_bottom = float(np.median([r["cy"] for r in bottom.values()]))

    # Strict paired columns.
    pair_columns = {
        "P_REC_LVL": ["P_REC_LVL", "P_LOW_CUT"],
        "P_MECH": ["P_MECH", "P_WEAR"],
        "P_REPEATS": ["P_REPEATS", "P_SPACING"],
        "P_ECHO_LVL": ["P_ECHO_LVL", "P_SPRING"],
    }
    column_x = {}
    for col, (a, b) in pair_columns.items():
        column_x[col] = (top[a]["cx"] + bottom[b]["cx"]) * 0.5

    # Switch base fraction from the prepared sprite sheet.
    switch_meta = json.loads((PLOTS / "switch_sprite_alignment.json").read_text())
    base_fraction = float(switch_meta["base_fraction_of_square"])
    toggle_radius = float(np.median([r["radius"] for r in toggles]) / base_fraction)

    knobs = []
    for name, ring in top.items():
        knobs.append({
            "id": name,
            "x": column_x.get(name, ring["cx"]),
            "y": y_top,
            "radius": SPACING_RADIUS if name == "P_SPACING" else KNOB_RADIUS,
            "mount_radius": round(ring["radius"], 4),
            "source_ring_center": [round(ring["cx"], 4), round(ring["cy"], 4)],
        })
    for name, ring in bottom.items():
        knobs.append({
            "id": name,
            "x": column_x.get("P_REC_LVL" if name == "P_LOW_CUT" else
                              "P_MECH" if name == "P_WEAR" else
                              "P_REPEATS" if name == "P_SPACING" else "P_ECHO_LVL", ring["cx"]),
            "y": y_bottom,
            "radius": SPACING_RADIUS if name == "P_SPACING" else KNOB_RADIUS,
            "mount_radius": round(ring["radius"], 4),
            "source_ring_center": [round(ring["cx"], 4), round(ring["cy"], 4)],
        })
    # P_TIME has no lower partner and keeps its detected x.
    for k in knobs:
        if k["id"] == "P_TIME":
            k["x"] = top["P_TIME"]["cx"]

    # Iteration 5 optical alignment: the printed dotted circle around SPACING
    # is a few pixels to the left of the silver mount. Nudge SPACING to its
    # true optical centre and carry the same delta to the four left-column
    # knobs so the whole left group keeps a coherent vertical rhythm.
    dotted = detect_spacing_dotted_center(rgba, 908.15, 538.14)
    spacing_knob = next(k for k in knobs if k["id"] == "P_SPACING")
    dx = dotted["cx"] - spacing_knob["x"]
    dy = dotted["cy"] - spacing_knob["y"]
    for k in knobs:
        if k["id"] in ("P_REC_LVL", "P_LOW_CUT", "P_MECH", "P_WEAR"):
            k["x"] += dx
        elif k["id"] == "P_SPACING":
            k["x"] += dx
            k["y"] += dy
    column_x["P_REC_LVL"] += dx
    column_x["P_MECH"] += dx

    # Iteration 5b: make the right quartet exactly congruent to the left one.
    # SPACING keeps its fitted optical X, but the whole right group adopts the
    # left group's column pitch and row height. REPEATS sits directly above
    # SPACING; ECHO LEVEL and SPRING share the second vertical.
    left_pitch = float(column_x["P_MECH"] - column_x["P_REC_LVL"])
    right_x = next(k for k in knobs if k["id"] == "P_SPACING")["x"]
    for k in knobs:
        if k["id"] in ("P_REPEATS", "P_SPACING"):
            k["x"] = right_x
            k["y"] = y_top if k["id"] == "P_REPEATS" else y_bottom
        elif k["id"] in ("P_ECHO_LVL", "P_SPRING"):
            k["x"] = right_x + left_pitch
            k["y"] = y_top if k["id"] == "P_ECHO_LVL" else y_bottom
    column_x["P_REPEATS"] = right_x
    column_x["P_ECHO_LVL"] = right_x + left_pitch

    labels = {
        "P_REC_LVL": "REC LEVEL", "P_MECH": "MECHANICS", "P_TIME": "TIME",
        "P_REPEATS": "REPEATS", "P_ECHO_LVL": "ECHO LEVEL", "P_LOW_CUT": "LOW CUT",
        "P_WEAR": "WEAR", "P_SPACING": "SPACING", "P_SPRING": "SPRING",
    }
    for k in knobs:
        k["label"] = labels[k["id"]]
        k["x"] = round(float(k["x"]), 4)
        k["y"] = round(float(k["y"]), 4)
        k["normalized"] = [round(k["x"] / 1254.0, 5), round(k["y"] / 1254.0, 5)]
    # Preserve the conventional UI order.
    order = ["P_REC_LVL", "P_MECH", "P_TIME", "P_REPEATS", "P_ECHO_LVL",
             "P_LOW_CUT", "P_WEAR", "P_SPACING", "P_SPRING"]
    knobs = sorted(knobs, key=lambda k: order.index(k["id"]))

    toggle_data = []
    for (name, hint), ring in zip(TOGGLE_HINTS.items(), toggles):
        toggle_data.append({
            "id": name,
            "label": "TYPE" if name == "P_TYPE" else "SPEED",
            "x": round(ring["cx"], 4),
            "y": round(ring["cy"], 4),
            "radius": round(toggle_radius, 4),
            "mount_radius": round(ring["radius"], 4),
            "normalized": [round(ring["cx"] / 1254.0, 5), round(ring["cy"] / 1254.0, 5)],
        })

    # Head lenses and LEDs. Snap head centres to a strict 4-column x 2-row grid.
    head_green = [g for g in greens if g["cy"] < 650]
    if len(head_green) != 8:
        raise RuntimeError("Expected 8 head lenses")
    top_lenses = sorted([g for g in head_green if g["cy"] < 530], key=lambda g: g["cx"])
    bottom_lenses = sorted([g for g in head_green if g["cy"] >= 530], key=lambda g: g["cx"])
    if len(top_lenses) != 4 or len(bottom_lenses) != 4:
        raise RuntimeError("Could not split head lenses into two rows")
    cols = [np.mean([top_lenses[i]["cx"], bottom_lenses[i]["cx"]]) for i in range(4)]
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
                "x": round(float(cols[col]), 4),
                "y": round(float(y), 4),
                "radius": round(float(g["radius"]), 4),
                "lens_radius": round(float(g["radius"]), 4),
                "normalized": [round(float(cols[col]) / 1254.0, 5), round(float(y) / 1254.0, 5)],
            })

    led_green = sorted([g for g in greens if g["cy"] > 650], key=lambda g: g["cx"])
    led_names = ["FS_ON_LED", "FS_FAV_LED", "FS_TAP_LED"]
    leds = []
    for name, g in zip(led_names, led_green):
        leds.append({
            "id": name,
            "x": round(g["cx"], 4),
            "y": round(g["cy"], 4),
            "radius": round(g["radius"], 4),
            "lens_radius": round(g["radius"], 4),
            "normalized": [round(g["cx"] / 1254.0, 5), round(g["cy"] / 1254.0, 5)],
        })

    foot_names = ["FS_ON", "FS_FAV", "FS_TAP"]
    foot_labels = ["ON", "FAVORITE", "TAP"]
    footswitches = []
    for name, label, f in zip(foot_names, foot_labels, foots):
        footswitches.append({
            "id": name, "label": label,
            "x": round(f["cx"], 4), "y": round(f["cy"], 4),
            "radius": FOOTSWITCH_RADIUS,
            "metal_radius": round(f["radius"], 4),
            "normalized": [round(f["cx"] / 1254.0, 5), round(f["cy"] / 1254.0, 5)],
        })

    layout = {
        "schema_version": "1.0",
        "generated_by": "src/scripts/calibrate_v3_layout.py",
        "iteration": "2E",
        "design_width": 1254,
        "design_height": 1254,
        "source_image": "assets/pedal_bg_v3.png",
        "coordinate_system": "pixels, origin top-left, x right, y down",
        "pedal_body_bbox": bbox,
        "pedal_crop_bbox": [bbox[0] - int(CROP_MARGIN), bbox[1] - int(CROP_MARGIN),
                            bbox[2] + int(CROP_MARGIN), bbox[3] + int(CROP_MARGIN)],
        "crop_margin": CROP_MARGIN,
        "knobs": knobs,
        "toggles": toggle_data,
        "head_buttons": heads,
        "footswitches": footswitches,
        "leds": leds,
        "grid": {
            "knob_top_y": round(y_top, 4),
            "knob_bottom_y": round(y_bottom, 4),
            "paired_columns_x": {k: round(float(v), 4) for k, v in column_x.items()},
            "head_columns_x": [round(float(v), 4) for v in cols],
            "head_rows_y": [round(row_top, 4), round(row_bottom, 4)],
            "toggle_y": [round(t["y"], 4) for t in toggle_data],
        },
        "toggle_sprite": {
            "canvas": switch_meta["canvas"],
            "base_fraction_of_square": base_fraction,
            "base_center_output": switch_meta["base_center_output"],
            "control_radius": round(toggle_radius, 4),
        },
        "notes": [
            "Iteration 2E: CV calibration directly on pedal_bg_v3.png.",
            "Iteration 3: main knob radius 58 px, P_SPACING 58 px; 8.6..11.9 px clearance to printed white rings and dotted SPACING circle.",
            "Iteration 5: SPACING nudged to the fitted dotted-circle centre; left four knobs share the same X delta; 56 px source air around the body.",
            "Iteration 5b: right quartet is exactly congruent to the left quartet; REPEATS/SPACING share one vertical, ECHO/SPRING the other; knobs R=60.",
            "All coordinates are native 1254 px source coordinates; PedalCanvas uses the exact pedal_body_bbox crop.",
            "9 knob centres are snapped to strict top/bottom rows and paired columns.",
            "Head lenses use a strict 4x2 grid; LED centres come from the green HSV mask.",
            "Switch sprites share base centre (384,384) and base fraction 500/768.",
        ],
    }
    LAYOUT_PATH.write_text(json.dumps(layout, indent=2) + "\n", encoding="utf-8")
    make_proof(image, layout)

    calibration = {
        "source_image": str(IMAGE_PATH.relative_to(ROOT)),
        "body_bbox": bbox,
        "crop_bbox": layout["pedal_crop_bbox"],
        "rings_found": len(rings),
        "green_lenses_found": len(greens),
        "footswitches_found": len(footswitches),
        "knob_top_y": round(y_top, 4),
        "knob_bottom_y": round(y_bottom, 4),
        "paired_columns_x": layout["grid"]["paired_columns_x"],
        "head_columns_x": layout["grid"]["head_columns_x"],
        "head_rows_y": layout["grid"]["head_rows_y"],
        "toggle_control_radius": round(toggle_radius, 4),
        "spacing_dotted_center": {k: round(v, 4) if isinstance(v, float) else v
                                  for k, v in dotted.items()},
        "spacing_shift_dx": round(dx, 4),
        "spacing_shift_dy": round(dy, 4),
        "crop_margin": CROP_MARGIN,
        "layout": str(LAYOUT_PATH.relative_to(ROOT)),
        "proof": "reports/iter_2E_plots/v3_calibration_proof.png",
        "pass": True,
    }
    (PLOTS / "v3_calibration.json").write_text(
        json.dumps(calibration, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(json.dumps(calibration, indent=2, ensure_ascii=False))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
