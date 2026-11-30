#!/usr/bin/env python3
"""Iteration 6 asset preparation (no vision model involved).

* `assets/ppong.png` is alpha-cropped to its visible silhouette, padded to a
  square and normalised to 256 x 256 so the Ping-Pong button can share the
  exact optical size of the TIME note / Time Warp glyphs.
* `assets/pedal_bg_v4.png` is only measured here; the layout calibration lives
  in calibrate_v4_layout.py.

Outputs
  assets/ppong_icon.png
  reports/iter_6_plots/ppong_asset.json
"""

from __future__ import annotations

import json
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
ASSETS = ROOT / "assets"
PLOTS = ROOT / "reports" / "iter_6_plots"


def alpha_crop (rgba: np.ndarray, threshold: int = 8) -> tuple[int, int, int, int]:
    alpha = rgba[:, :, 3]
    ys, xs = np.where(alpha > threshold)
    return int(xs.min()), int(ys.min()), int(xs.max()) + 1, int(ys.max()) + 1


def main() -> int:
    PLOTS.mkdir(parents=True, exist_ok=True)

    source = Image.open(ASSETS / "ppong.png").convert("RGBA")
    rgba = np.asarray(source)
    crop = alpha_crop(rgba, 8)
    icon = source.crop(crop)

    # Normalise: square canvas with 10 % breathing room, 256 px master.
    side = max(icon.width, icon.height)
    pad = int(round(side * 0.10))
    canvas = Image.new("RGBA", (side + 2 * pad, side + 2 * pad), (0, 0, 0, 0))
    canvas.paste(icon, ((canvas.width - icon.width) // 2,
                        (canvas.height - icon.height) // 2))
    canvas = canvas.resize((256, 256), Image.LANCZOS)
    canvas.save(ASSETS / "ppong_icon.png")

    out_rgba = np.asarray(canvas)
    alpha = out_rgba[:, :, 3]
    visible = alpha > 8
    ys, xs = np.where(visible)
    report = {
        "source": "assets/ppong.png",
        "source_size": list(source.size),
        "alpha_crop_bbox": list(crop),
        "cropped_size": [icon.width, icon.height],
        "output": "assets/ppong_icon.png",
        "output_size": list(canvas.size),
        "visible_bbox": [int(xs.min()), int(ys.min()),
                         int(xs.max() + 1), int(ys.max() + 1)],
        "visible_coverage": round(float(visible.mean()), 6),
        "fully_opaque_pixels": int((alpha == 255).sum()),
        "pass": bool(canvas.size == (256, 256) and visible.any()),
    }
    (PLOTS / "ppong_asset.json").write_text(
        json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(report, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
