#!/usr/bin/env python3
"""
VolanteClone Iteration 1A - asset audit, knob cleanup and pedal layout calibration.

Usage (project-local environment!):
    .venv/bin/python src/scripts/inspect_assets.py

Outputs:
    assets/knob_clean.png                       - centred, transparent knob sprite
    assets/layout.json                          - preliminary UI layout (pixel + normalised)
    reports/iter_1A_plots/pedal_grid_overlay.png - 50 px coordinate grid + markers
    reports/iter_1A_plots/knob_audit.png         - alpha / centring visual audit
    stdout                                       - human-readable report (also markdown table)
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
PLOTS = ROOT / "reports" / "iter_1A_plots"
PEDAL_PATH = ASSETS / "pedal_bg.png"
KNOB_PATH = ASSETS / "knob.png"
KNOB_CLEAN_PATH = ASSETS / "knob_clean.png"
LAYOUT_PATH = ASSETS / "layout.json"

DESIGN_W = DESIGN_H = 1254  # native asset resolution


# --------------------------------------------------------------------------- #
# helpers
# --------------------------------------------------------------------------- #
def font(size: int):
    for p in (
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
    ):
        if Path(p).exists():
            return ImageFont.truetype(p, size)
    return ImageFont.load_default()


def image_stats(path: Path) -> dict:
    im = Image.open(path)
    arr = np.asarray(im)
    stats = {
        "file": path.name,
        "mode": im.mode,
        "width": im.width,
        "height": im.height,
        "bytes": path.stat().st_size,
        "has_alpha": im.mode in ("RGBA", "LA") or "transparency" in im.info,
    }
    if stats["has_alpha"]:
        alpha = arr[:, :, -1]
        ys, xs = np.where(alpha > 8)
        stats.update(
            alpha_min=int(alpha.min()),
            alpha_max=int(alpha.max()),
            transparent_fraction=round(float((alpha == 0).mean()), 4),
            opaque_fraction=round(float((alpha == 255).mean()), 4),
            content_bbox=[int(xs.min()), int(ys.min()), int(xs.max()), int(ys.max())],
            content_center=[
                round(float((xs.min() + xs.max()) / 2), 1),
                round(float((ys.min() + ys.max()) / 2), 1),
            ],
            content_size=[int(xs.max() - xs.min() + 1), int(ys.max() - ys.min() + 1)],
            canvas_center=[im.width / 2, im.height / 2],
        )
        stats["center_offset_px"] = [
            round(stats["content_center"][0] - im.width / 2, 1),
            round(stats["content_center"][1] - im.height / 2, 1),
        ]
    return stats


def refine_dark_center(gray: np.ndarray, cx: float, cy: float, win: int = 42) -> tuple[float, float]:
    """Refine a mounting-hole centre using the dark core inside a local window."""
    x0, x1 = int(cx - win), int(cx + win)
    y0, y1 = int(cy - win), int(cy + win)
    patch = gray[y0:y1, x0:x1]
    mask = patch < 28.0
    lab, n = ndimage.label(mask)
    if n == 0:
        return round(cx, 1), round(cy, 1)
    # component closest to the middle of the window
    best, best_d = None, 1e9
    for i in range(1, n + 1):
        ys, xs = np.where(lab == i)
        if len(xs) < 30:
            continue
        mx, my = xs.mean(), ys.mean()
        d = (mx - win) ** 2 + (my - win) ** 2
        if d < best_d:
            best_d, best = d, (mx, my)
    if best is None:
        return round(cx, 1), round(cy, 1)
    return round(best[0] + x0, 1), round(best[1] + y0, 1)


def refine_chrome_center(rgb: np.ndarray, cx: float, cy: float, win: int = 70) -> tuple[float, float]:
    """Refine a footswitch centre using bright, low-saturation chrome pixels."""
    x0, x1 = int(cx - win // 2), int(cx + win // 2 + win % 2)
    y0, y1 = int(cy - win // 2), int(cy + win // 2 + win % 2)
    patch = rgb[y0:y1, x0:x1].astype(int)
    mx, mn = patch.max(2), patch.min(2)
    mean = patch.mean(2)
    mask = ((mx - mn) < 30) & (mean > 115)
    ys, xs = np.where(mask)
    if len(xs) < 100:
        return round(cx, 1), round(cy, 1)
    return round(float(xs.mean() + x0), 1), round(float(ys.mean() + y0), 1)


def detect_knob_indicator(knob: Image.Image) -> dict:
    """
    Try to locate a painted/embossed pointer line on the knob.

    The supplied AI-rendered knob is radially symmetric (scalloped rim + brushed
    aluminium cap) and has no riska.  We measure both the global angular
    luminance range (dominated by the studio lighting gradient) and the local
    prominence over a circular median baseline.  A real pointer produces a
    narrow high-prominence notch; a lighting gradient does not.
    """
    rgba = np.asarray(knob.convert("RGBA")).astype(float)
    alpha = rgba[:, :, 3]
    ys, xs = np.where(alpha > 128)
    cx, cy = (xs.min() + xs.max()) / 2, (ys.min() + ys.max()) / 2
    radius = (xs.max() - xs.min()) / 2

    angles = np.linspace(0, 360, 360, endpoint=False)
    profile = []
    for ang in angles:
        rad = math.radians(ang)
        vals = []
        for rr in np.linspace(0.20 * radius, 0.52 * radius, 24):
            x = int(cx + rr * math.cos(rad))
            y = int(cy + rr * math.sin(rad))
            if 0 <= x < rgba.shape[1] and 0 <= y < rgba.shape[0] and alpha[y, x] > 128:
                vals.append(rgba[y, x, :3].mean())
        profile.append(np.mean(vals) if vals else np.nan)
    profile = np.asarray(profile)
    from scipy.ndimage import median_filter

    baseline = median_filter(np.nan_to_num(profile, nan=np.nanmean(profile)), 41, mode="wrap")
    deviation = profile - baseline
    contrast = float(np.nanmax(profile) - np.nanmin(profile))
    prominence = float(np.nanmax(np.abs(deviation)))
    # A real riska is a narrow feature (>=45 grey levels over local baseline);
    # the soft lighting gradient on this render stays below ~25.
    detected = prominence > 45.0
    peak_angle = float(angles[int(np.nanargmax(np.abs(deviation)))]) if detected else None
    # 0 deg = up, clockwise positive
    return {
        "indicator_detected": bool(detected),
        "indicator_angle_deg_cw_from_up": peak_angle,
        "angular_luminance_range": round(contrast, 2),
        "local_prominence": round(prominence, 2),
        "detection_threshold_prominence": 45.0,
        "note": (
            "No pointer line found: sprite is radially symmetric (scalloped rim + "
            "brushed cap, lighting gradient only). UI must draw a vector riska or "
            "add a separate pointer overlay, rotated with the parameter value."
            if not detected
            else "Pointer candidate found."
        ),
    }


def make_knob_clean(knob: Image.Image) -> dict:
    """Crop to alpha content and paste centred onto a square transparent canvas."""
    rgba = knob.convert("RGBA")
    arr = np.asarray(rgba)
    alpha = arr[:, :, 3]
    ys, xs = np.where(alpha > 8)
    x0, y0, x1, y1 = xs.min(), ys.min(), xs.max() + 1, ys.max() + 1
    cropped = rgba.crop((x0, y0, x1, y1))

    side = max(cropped.width, cropped.height) + 32  # 16 px transparent guard
    canvas = Image.new("RGBA", (side, side), (0, 0, 0, 0))
    canvas.paste(
        cropped,
        ((side - cropped.width) // 2, (side - cropped.height) // 2),
        cropped,
    )
    target = 1024
    canvas = canvas.resize((target, target), Image.LANCZOS)
    canvas.save(KNOB_CLEAN_PATH)
    return {
        "output": str(KNOB_CLEAN_PATH.relative_to(ROOT)),
        "crop_bbox_source": [int(x0), int(y0), int(x1), int(y1)],
        "crop_size": [int(x1 - x0), int(y1 - y0)],
        "output_size": [target, target],
        "centered": True,
        "transparent_padding_px": 16,
        "alpha_bbox_centered": True,
    }


def detect_green(rgb: np.ndarray) -> list[dict]:
    R, G, B = rgb[:, :, 0], rgb[:, :, 1], rgb[:, :, 2]
    mask = (G > 110) & (G > R * 1.8) & (G > B * 1.5)
    lab, n = ndimage.label(mask)
    out = []
    for i, sl in enumerate(ndimage.find_objects(lab)):
        if sl is None:
            continue
        h = sl[0].stop - sl[0].start
        w = sl[1].stop - sl[1].start
        area = int((lab[sl] == i + 1).sum())
        if area < 80:
            continue
        out.append(
            {
                "x": round((sl[1].start + sl[1].stop) / 2, 1),
                "y": round((sl[0].start + sl[0].stop) / 2, 1),
                "w": int(w),
                "h": int(h),
                "area": area,
            }
        )
    return sorted(out, key=lambda d: (d["y"], d["x"]))


# --------------------------------------------------------------------------- #
# layout calibration
# --------------------------------------------------------------------------- #
KNOB_HINTS = [
    # id, label, param_id, hint x, hint y, radius
    ("P_REC_LVL", "REC LEVEL", "P_REC_LVL", 168, 381, 40),
    ("P_MECH", "MECHANICS", "P_MECH", 341, 381, 40),
    ("P_TIME", "TIME", "P_TIME", 616, 382, 40),
    ("P_REPEATS", "REPEATS", "P_REPEATS", 885, 383, 40),
    ("P_ECHO_LVL", "ECHO LEVEL", "P_ECHO_LVL", 1061, 383, 40),
    ("P_LOW_CUT", "LOW CUT", "P_LOW_CUT", 175, 545, 40),
    ("P_WEAR", "WEAR", "P_WEAR", 343, 545, 40),
    ("P_SPACING", "SPACING", "P_SPACING", 885, 545, 32),
    ("P_SPRING", "SPRING", "P_SPRING", 1061, 545, 40),
]
TOGGLE_HINTS = [
    ("P_TYPE", "TYPE", 507, 388, 28),
    ("P_SPEED", "SPEED", 720, 389, 28),
]
FOOTSWITCH_HINTS = [
    ("FS_ON", "ON", 185, 820, 52),
    ("FS_FAV", "FAVORITE", 614, 820, 50),
    ("FS_TAP", "TAP", 1043, 825, 52),
]


def build_layout(pedal: Image.Image) -> dict:
    rgb = np.asarray(pedal.convert("RGB"))
    gray = rgb.astype(float).mean(2)

    knobs = []
    for kid, label, param, hx, hy, radius in KNOB_HINTS:
        x, y = refine_dark_center(gray, hx, hy)
        knobs.append(
            {
                "id": kid,
                "label": label,
                "param_id": param,
                "x": x,
                "y": y,
                "radius": radius,
                "normalized": [round(x / DESIGN_W, 5), round(y / DESIGN_H, 5)],
            }
        )

    toggles = []
    for tid, label, hx, hy, radius in TOGGLE_HINTS:
        x, y = refine_dark_center(gray, hx, hy, win=38)
        toggles.append(
            {
                "id": tid,
                "label": label,
                "x": x,
                "y": y,
                "radius": radius,
                "normalized": [round(x / DESIGN_W, 5), round(y / DESIGN_H, 5)],
            }
        )

    footswitches = []
    for fid, label, hx, hy, radius in FOOTSWITCH_HINTS:
        x, y = refine_chrome_center(rgb, hx, hy)
        footswitches.append(
            {
                "id": fid,
                "label": label,
                "x": x,
                "y": y,
                "radius": radius,
                "normalized": [round(x / DESIGN_W, 5), round(y / DESIGN_H, 5)],
            }
        )

    greens = detect_green(rgb)
    heads = []
    # 8 green buttons: playback row y~515, feedback row y~575
    top = sorted([g for g in greens if 495 < g["y"] < 535], key=lambda g: g["x"])
    bottom = sorted([g for g in greens if 555 < g["y"] < 595], key=lambda g: g["x"])
    for idx, g in enumerate(top[:4], start=1):
        heads.append(
            {
                "id": f"H_PB_{idx}",
                "label": f"HEAD {idx} PLAY",
                "param_id": f"H_PB_{idx}",
                "x": g["x"],
                "y": g["y"],
                "radius": 16,
                "normalized": [round(g["x"] / DESIGN_W, 5), round(g["y"] / DESIGN_H, 5)],
            }
        )
    for idx, g in enumerate(bottom[:4], start=1):
        heads.append(
            {
                "id": f"H_FB_{idx}",
                "label": f"HEAD {idx} FEEDBACK",
                "param_id": f"H_FB_{idx}",
                "x": g["x"],
                "y": g["y"],
                "radius": 16,
                "normalized": [round(g["x"] / DESIGN_W, 5), round(g["y"] / DESIGN_H, 5)],
            }
        )

    leds = []
    led_names = ["FS_ON_LED", "FS_FAV_LED", "FS_TAP_LED"]
    for name, g in zip(led_names, sorted([g for g in greens if 710 < g["y"] < 755], key=lambda g: g["x"])):
        leds.append(
            {
                "id": name,
                "x": g["x"],
                "y": g["y"],
                "radius": 10,
                "normalized": [round(g["x"] / DESIGN_W, 5), round(g["y"] / DESIGN_H, 5)],
            }
        )

    # pedal body: green-ish body mask, ignoring soft shadow
    R, G, B = rgb[:, :, 0].astype(int), rgb[:, :, 1].astype(int), rgb[:, :, 2].astype(int)
    body = (G > 90) & (G > B + 10) & (R < G)
    ys, xs = np.where(body)
    body_bbox = [int(xs.min()), int(ys.min()), int(xs.max()), int(ys.max())]

    # black front panel: large dark connected region
    panel_mask = (gray < 100) & (np.indices(gray.shape)[0] > 250) & (np.indices(gray.shape)[0] < 650)
    lab, n = ndimage.label(panel_mask)
    sizes = ndimage.sum(panel_mask, lab, range(1, n + 1))
    panel_bbox = None
    if n:
        sl = ndimage.find_objects(lab)[int(np.argmax(sizes))]
        panel_bbox = [int(sl[1].start), int(sl[0].start), int(sl[1].stop), int(sl[0].stop)]

    return {
        "schema_version": "1.0",
        "generated_by": "src/scripts/inspect_assets.py",
        "iteration": "1A",
        "design_width": DESIGN_W,
        "design_height": DESIGN_H,
        "source_image": "assets/pedal_bg.png",
        "coordinate_system": "pixels, origin top-left, x right, y down",
        "pedal_body_bbox": body_bbox,
        "front_panel_bbox": panel_bbox,
        "knobs": knobs,
        "toggles": toggles,
        "head_buttons": heads,
        "footswitches": footswitches,
        "leds": leds,
        "notes": [
            "Preliminary coordinates; final calibration is performed in Iteration 1B with Debug Layout Mode (F12).",
            "P_SPACING uses radius 32 because it is the smaller mode selector inside the dotted arc.",
            "Head buttons are the 8 green pads: playback row on top, feedback row below.",
        ],
    }


# --------------------------------------------------------------------------- #
# overlays
# --------------------------------------------------------------------------- #
def draw_grid_overlay(pedal: Image.Image, layout: dict) -> Path:
    im = pedal.convert("RGB").copy()
    ov = Image.new("RGBA", im.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(ov)
    f_small = font(11)
    f_tiny = font(9)

    # 50 px grid
    for x in range(0, im.width, 50):
        major = x % 100 == 0
        d.line([(x, 0), (x, im.height)], fill=(0, 220, 255, 90 if major else 40), width=1)
        if major:
            d.text((x + 2, 4), str(x), font=f_tiny, fill=(0, 240, 255, 230))
    for y in range(0, im.height, 50):
        major = y % 100 == 0
        d.line([(0, y), (im.width, y)], fill=(0, 220, 255, 90 if major else 40), width=1)
        if major:
            d.text((3, y + 1), str(y), font=f_tiny, fill=(0, 240, 255, 230))

    def cross(x, y, label, r, color):
        d.ellipse([x - r, y - r, x + r, y + r], outline=color + (255,), width=2)
        d.line([(x - 7, y), (x + 7, y)], fill=color + (255,), width=2)
        d.line([(x, y - 7), (x, y + 7)], fill=color + (255,), width=2)
        d.text((x + r + 4, y - 6), f"{label} ({x:.0f},{y:.0f})", font=f_small, fill=color + (255,))

    for k in layout["knobs"]:
        cross(k["x"], k["y"], k["label"], k["radius"], (255, 40, 200))
    for t in layout["toggles"]:
        cross(t["x"], t["y"], t["label"], t["radius"], (255, 200, 0))
    for h in layout["head_buttons"]:
        cross(h["x"], h["y"], h["id"], h["radius"], (0, 255, 120))
    for fs in layout["footswitches"]:
        cross(fs["x"], fs["y"], fs["label"], fs["radius"], (255, 120, 0))
    for led in layout["leds"]:
        d.ellipse([led["x"] - 5, led["y"] - 5, led["x"] + 5, led["y"] + 5], outline=(0, 255, 255, 255), width=2)

    out = Image.alpha_composite(im.convert("RGBA"), ov).convert("RGB")
    path = PLOTS / "pedal_grid_overlay.png"
    out.save(path)
    return path


def draw_knob_audit(knob: Image.Image, clean: Image.Image) -> Path:
    size = 620
    canvas = Image.new("RGB", (size * 2, size + 40), (32, 32, 34))
    # checkerboard to expose transparency
    checker = Image.new("RGB", (size, size), (70, 70, 74))
    dc = ImageDraw.Draw(checker)
    for y in range(0, size, 24):
        for x in range(0, size, 24):
            if (x // 24 + y // 24) % 2:
                dc.rectangle([x, y, x + 23, y + 23], fill=(96, 96, 102))
    k1 = knob.convert("RGBA").resize((size, size), Image.LANCZOS)
    checker.paste(k1, (0, 0), k1)
    canvas.paste(checker, (0, 40))

    checker2 = checker.copy()
    k2 = clean.convert("RGBA").resize((size, size), Image.LANCZOS)
    checker2.paste(k2, (0, 0), k2)
    canvas.paste(checker2, (size, 40))

    d = ImageDraw.Draw(canvas)
    d.text((10, 10), "Original: 1254x1254, content offset (not centred)", font=font(18), fill=(255, 255, 255))
    d.text((size + 10, 10), "knob_clean.png: cropped + centred 1024x1024", font=font(18), fill=(255, 255, 255))
    path = PLOTS / "knob_audit.png"
    canvas.save(path)
    return path


# --------------------------------------------------------------------------- #
def main() -> None:
    PLOTS.mkdir(parents=True, exist_ok=True)
    pedal = Image.open(PEDAL_PATH)
    knob = Image.open(KNOB_PATH)

    print("=" * 78)
    print("VOLANTE CLONE - ITERATION 1A ASSET AUDIT")
    print("=" * 78)
    for p in (PEDAL_PATH, KNOB_PATH):
        s = image_stats(p)
        print(f"\n[{s['file']}]")
        for k, v in s.items():
            if k != "file":
                print(f"  {k:20s}: {v}")

    indicator = detect_knob_indicator(knob)
    print("\n[knob indicator / riska]")
    for k, v in indicator.items():
        print(f"  {k:32s}: {v}")

    clean_info = make_knob_clean(knob)
    print("\n[knob cleanup]")
    for k, v in clean_info.items():
        print(f"  {k:32s}: {v}")
    print(f"  clean content bbox            : {image_stats(KNOB_CLEAN_PATH)['content_bbox']}")

    layout = build_layout(pedal)
    layout["knob_audit"] = {
        "source": image_stats(KNOB_PATH),
        "indicator": indicator,
        "clean": clean_info,
        "clean_stats": image_stats(KNOB_CLEAN_PATH),
    }
    LAYOUT_PATH.write_text(json.dumps(layout, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")

    grid_path = draw_grid_overlay(pedal, layout)
    audit_path = draw_knob_audit(knob, Image.open(KNOB_CLEAN_PATH))

    print("\n[layout.json]")
    print(f"  {'ID':14s} {'label':12s} {'x':>7s} {'y':>7s} {'r':>4s}  normalized")
    for group in ("knobs", "toggles", "head_buttons", "footswitches"):
        for item in layout[group]:
            nx, ny = item["normalized"]
            print(
                f"  {item['id']:14s} {item.get('label',''):12s} {item['x']:7.1f} "
                f"{item['y']:7.1f} {item['radius']:4.0f}  ({nx:.4f}, {ny:.4f})"
            )
    print(f"\n  pedal_body_bbox  : {layout['pedal_body_bbox']}")
    print(f"  front_panel_bbox : {layout['front_panel_bbox']}")
    print(f"\n  grid overlay     : {grid_path.relative_to(ROOT)}")
    print(f"  knob audit       : {audit_path.relative_to(ROOT)}")
    print(f"  layout json      : {LAYOUT_PATH.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
