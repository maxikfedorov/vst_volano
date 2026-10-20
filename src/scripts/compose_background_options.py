#!/usr/bin/env python3
"""Showroom collage: the v1.0 UI on the seven requested background colours."""

from __future__ import annotations

from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[2]
PLOTS = ROOT / "reports" / "iter_5_plots"

FONT_DIR = Path("/usr/share/fonts/truetype/dejavu")
F_TITLE = ImageFont.truetype(str(FONT_DIR / "DejaVuSans-Bold.ttf"), 30)
F_LABEL = ImageFont.truetype(str(FONT_DIR / "DejaVuSans-Bold.ttf"), 18)
F_SUB = ImageFont.truetype(str(FONT_DIR / "DejaVuSans.ttf"), 14)

BG = (18, 21, 24)
CARD = (30, 36, 42)
CARD_EDGE = (58, 68, 76)
TEXT = (241, 232, 204)
MUTED = (141, 150, 138)
ACCENT = (169, 227, 107)

COLOURS = [
    ("6595B8", "Steel blue"),
    ("B86765", "Dusty brick"),
    ("EFF6EC", "Mint paper"),
    ("E3DAC9", "Warm parchment"),
    ("F7F1DE", "Ivory"),
    ("8BA7A1", "Sage"),
    ("6593A4", "Petrol blue"),
]

TILE_W = 600
COLS = 2
PAD = 30
GAP = 22


def main() -> None:
    tiles = []
    for hex_name, label in COLOURS:
        img = Image.open(PLOTS / f"ui_5_bg_{hex_name.lower()}.png").convert("RGB")
        img = img.resize((TILE_W, round(img.height * TILE_W / img.width)),
                         Image.Resampling.LANCZOS)
        tiles.append((hex_name, label, img))

    tile_h = max(t[2].height for t in tiles)
    rows = (len(tiles) + COLS - 1) // COLS
    width = PAD * 2 + COLS * TILE_W + (COLS - 1) * GAP
    height = PAD + 92 + rows * (tile_h + 54) + (rows - 1) * GAP + 34
    canvas = Image.new("RGB", (width, height), BG)
    draw = ImageDraw.Draw(canvas)

    draw.text((PAD, PAD), "VOLANTE CLONE  ·  BACKGROUND STUDY", fill=TEXT, font=F_TITLE)
    draw.text((PAD, PAD + 42),
              "v1.0 UI rendered at 2×; pick a surround colour and I will make it the default",
              fill=ACCENT, font=F_SUB)
    draw.line([(PAD, PAD + 74), (width - PAD, PAD + 74)], fill=CARD_EDGE, width=1)

    for i, (hex_name, label, img) in enumerate(tiles):
        col = i % COLS
        row = i // COLS
        x = PAD + col * (TILE_W + GAP)
        y = PAD + 92 + row * (tile_h + 54 + GAP)
        draw.rounded_rectangle([x - 10, y - 10, x + TILE_W + 10, y + tile_h + 40],
                               radius=12, fill=CARD, outline=CARD_EDGE, width=1)
        canvas.paste(img, (x, y))
        draw.text((x, y + tile_h + 8), f"#{hex_name}", fill=TEXT, font=F_LABEL)
        draw.text((x + 120, y + tile_h + 11), label, fill=MUTED, font=F_SUB)

    out = PLOTS / "background_options_collage.png"
    canvas.save(out, optimize=True)
    print(f"wrote {out} ({canvas.width}x{canvas.height}, {out.stat().st_size / 1024:.1f} KiB)")


if __name__ == "__main__":
    main()
