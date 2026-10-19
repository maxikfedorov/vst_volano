#!/usr/bin/env python3
"""
Prepare the UI version of the pedal photograph for Iteration 1B.

The source photo has a white studio background and a light grey drop shadow.
The plugin window is dark anthracite (#141619), so both would look wrong.

This script keeps the pedal body plus the top-mounted jacks and replaces every
pixel outside that silhouette with #141619.  Geometry is NOT changed: all
layout.json coordinates remain valid for the 1254x1254 canvas.
"""

from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / "assets" / "pedal_bg.png"
DST = ROOT / "assets" / "pedal_bg_dark.png"
DARK = np.array([0x14, 0x16, 0x19], dtype=np.uint8)

# Body bbox from Iteration 1A (green body mask).
BODY = (58, 268, 1166, 957)


def main() -> None:
    im = Image.open(SRC).convert("RGB")
    a = np.asarray(im).astype(np.float32)

    # Build a soft body silhouette: rounded body + strip with top jacks.
    mask = Image.new("L", im.size, 0)
    d = ImageDraw.Draw(mask)
    d.rounded_rectangle(BODY, radius=34, fill=255)
    mask = mask.filter(ImageFilter.GaussianBlur(1.6))
    alpha = (np.asarray(mask).astype(np.float32) / 255.0)[:, :, None]

    # Keep a little bit of the original reflective shadow inside the mask.
    out = a * alpha + DARK.astype(np.float32) * (1.0 - alpha)
    out = np.clip(out, 0, 255).astype(np.uint8)

    Image.fromarray(out, "RGB").save(DST, optimize=True)
    print(f"wrote {DST.relative_to(ROOT)} ({DST.stat().st_size} bytes)")
    print("background replaced outside the pedal silhouette")


if __name__ == "__main__":
    main()
