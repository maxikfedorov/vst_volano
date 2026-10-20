#!/usr/bin/env python3
"""Normalise the three photographic TYPE/SPEED switch sprites.

The source photographs are 1254 x 1254 RGBA images on transparent black. Their
hex base is not centred identically, and the lever extends up/down. This script
finds the geometric centre and radius of the hex base, normalises all three to
the same base diameter, and puts that base centre at (384, 384) in a common
768 x 768 canvas. The result is that switching Up/Mid/Down moves only the lever;
the hex nut stays fixed in the pedal hole.
"""

from __future__ import annotations

import json
import math
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter
from scipy import ndimage

ROOT = Path(__file__).resolve().parents[2]
ASSETS = ROOT / "assets"
OUT = ROOT / "reports" / "iter_2E_plots"
SOURCES = {
    "up": ASSETS / "switch_up.png",
    "mid": ASSETS / "switch_mid.png",
    "down": ASSETS / "switch_down.png",
}
TARGET_BASE_DIAMETER = 500.0
CANVAS = 768
CENTER = CANVAS / 2.0


def base_metrics (image: Image.Image) -> dict:
    rgba = np.asarray(image.convert("RGBA")).astype(float)
    alpha = rgba[:, :, 3]
    mask = alpha > 20.0
    mask = ndimage.binary_closing(mask, iterations=3)
    mask = ndimage.binary_fill_holes(mask)

    distance = ndimage.distance_transform_edt(mask)

    widths = mask.sum(axis=1)
    max_width = float(widths.max())
    base_rows = np.where(widths >= max_width * 0.55)[0]
    y0, y1 = int(base_rows.min()), int(base_rows.max())
    base_height = y1 - y0 + 1

    # The widest horizontal chord gives the hex nut diameter. Its midpoint is
    # the horizontal centre; the vertical centre is the midpoint of the broad
    # base rows (the lever is narrower and cannot bias this estimate).
    widest_y = int(np.argmax(widths))
    xs = np.where(mask[widest_y])[0]
    cx = (float(xs.min()) + float(xs.max())) * 0.5
    cy = (float(y0) + float(y1)) * 0.5
    base_diameter = max_width

    # Refine using the distance-transform peak inside the broad base region.
    region = np.zeros_like(mask)
    region[max(0, y0 - 8):min(mask.shape[0], y1 + 9)] = True
    d_region = np.where(region, distance, 0.0)
    peak_y, peak_x = np.unravel_index(np.argmax(d_region), d_region.shape)
    if abs(peak_x - cx) < base_diameter * 0.12 and abs(peak_y - cy) < base_height * 0.25:
        cx = (cx * 0.65) + (float(peak_x) * 0.35)
        cy = (cy * 0.65) + (float(peak_y) * 0.35)

    ys, xs_all = np.where(mask)
    return {
        "center": [round(cx, 4), round(cy, 4)],
        "base_diameter": round(base_diameter, 4),
        "base_radius": round(base_diameter * 0.5, 4),
        "base_rows": [y0, y1],
        "base_height": base_height,
        "object_bbox": [int(xs_all.min()), int(ys.min()), int(xs_all.max()), int(ys.max())],
        "distance_peak": [int(peak_x), int(peak_y)],
    }


def main() -> int:
    OUT.mkdir(parents=True, exist_ok=True)
    metrics = {}
    extents = []

    for key, path in SOURCES.items():
        image = Image.open(path).convert("RGBA")
        info = base_metrics(image)
        scale = TARGET_BASE_DIAMETER / info["base_diameter"]
        bbox = info["object_bbox"]
        cx, cy = info["center"]
        ex = max(cx - bbox[0], bbox[2] - cx,
                 cy - bbox[1], bbox[3] - cy) * scale
        extents.append(ex)

        inv = 1.0 / scale
        # PIL affine maps output -> source.  Source centre goes to CENTER and
        # source pixels are magnified/shrunk by `scale` in the output.
        transform = (
            inv, 0.0, cx - CENTER * inv,
            0.0, inv, cy - CENTER * inv,
        )
        clean = image.transform((CANVAS, CANVAS), Image.AFFINE, transform,
                                resample=Image.BICUBIC, fillcolor=(0, 0, 0, 0))
        # Iteration 5: match the softer knob optics. A tiny gaussian removes
        # the high-frequency photographic crunch, while the specular peak is
        # compressed from 255 to a matte 225 so the metal no longer sparkles
        # harder than the knobs.
        clean = clean.filter(ImageFilter.GaussianBlur(radius=0.85))
        arr = np.asarray(clean).astype(np.float32)
        rgb = arr[:, :, :3]
        hot = rgb.max(axis=2) > 240.0
        rgb[hot] = np.minimum(rgb[hot], 225.0)
        arr[:, :, :3] = np.clip(rgb, 0.0, 255.0)
        clean = Image.fromarray(arr.astype(np.uint8), mode="RGBA")
        target = ASSETS / f"switch_{key}_clean.png"
        clean.save(target)
        metrics[key] = {
            **info,
            "source": str(path.relative_to(ROOT)),
            "output": str(target.relative_to(ROOT)),
            "scale": round(scale, 8),
            "normalised_base_diameter": TARGET_BASE_DIAMETER,
            "normalised_object_extent": round(ex, 3),
            "output_center": [CENTER, CENTER],
            "gaussian_blur_radius": 0.85,
            "highlight_clip": 225,
        }

    # Common canvas must contain every lever at the common scale.
    required = 2.0 * max(extents) + 24.0
    assert CANVAS >= required, f"switch canvas too small: {CANVAS} < {required}"

    result = {
        "canvas": [CANVAS, CANVAS],
        "target_base_diameter": TARGET_BASE_DIAMETER,
        "target_base_radius": TARGET_BASE_DIAMETER * 0.5,
        "base_center_output": [CENTER, CENTER],
        "base_fraction_of_square": round(TARGET_BASE_DIAMETER / CANVAS, 8),
        "required_extent": round(required, 3),
        "switches": metrics,
        "pass": True,
    }
    (OUT / "switch_sprite_alignment.json").write_text(
        json.dumps(result, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(json.dumps(result, indent=2, ensure_ascii=False))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
