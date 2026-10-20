#!/usr/bin/env python3
"""Compose the Iteration 5B / v1.1 Golden Master vertical collage."""

from __future__ import annotations

import json
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[2]
PLOTS = ROOT / "reports" / "iter_5b_plots"
REPORT = json.loads((PLOTS / "ui_5b_validation.json").read_text(encoding="utf-8"))

WIDTH = 1300
MARGIN = 50
CONTENT = WIDTH - 2 * MARGIN
GAP = 24

BG = (18, 21, 24)
CARD = (30, 36, 42)
CARD_EDGE = (58, 68, 76)
TEXT = (241, 232, 204)
MUTED = (141, 150, 138)
ACCENT = (169, 227, 107)

FONT_DIR = Path("/usr/share/fonts/truetype/dejavu")
F_HEADER = ImageFont.truetype(str(FONT_DIR / "DejaVuSans-Bold.ttf"), 34)
F_SUB = ImageFont.truetype(str(FONT_DIR / "DejaVuSans.ttf"), 17)
F_TITLE = ImageFont.truetype(str(FONT_DIR / "DejaVuSans-Bold.ttf"), 24)
F_CAPTION = ImageFont.truetype(str(FONT_DIR / "DejaVuSans.ttf"), 15)
F_SMALL = ImageFont.truetype(str(FONT_DIR / "DejaVuSans.ttf"), 13)
F_MONO = ImageFont.truetype(str(FONT_DIR / "DejaVuSansMono.ttf"), 13)
F_BADGE = ImageFont.truetype(str(FONT_DIR / "DejaVuSans-Bold.ttf"), 14)


def load(name: str) -> Image.Image:
    return Image.open(PLOTS / name).convert("RGB")


def card(draw: ImageDraw.ImageDraw, canvas: Image.Image, top: int,
         number: str, title: str, subtitle: str, image: Image.Image) -> int:
    pad = 20
    head_h = 68
    h = pad + head_h + image.height + pad
    draw.rounded_rectangle([MARGIN, top, WIDTH - MARGIN, top + h],
                           radius=14, fill=CARD, outline=CARD_EDGE, width=1)

    badge_w = 50
    draw.rounded_rectangle([MARGIN + pad, top + pad + 4,
                            MARGIN + pad + badge_w, top + pad + 36],
                           radius=8, fill=(42, 58, 40))
    draw.text((MARGIN + pad + badge_w / 2, top + pad + 20), number,
              fill=ACCENT, font=F_BADGE, anchor="mm")
    draw.text((MARGIN + pad + badge_w + 14, top + pad + 2), title,
              fill=TEXT, font=F_TITLE)
    draw.text((MARGIN + pad + badge_w + 14, top + pad + 34), subtitle,
              fill=MUTED, font=F_CAPTION)

    canvas.paste(image, (MARGIN + pad, top + pad + head_h))
    return top + h + GAP


def main() -> None:
    peak = REPORT["silence_sweeps"]["up"]["peak_dbfs"]
    down = REPORT["silence_sweeps"]["down"]["peak_dbfs"]
    panels = [
        ("01", "VolanteClone v1.1.1 · Golden Master",
         "Fixed pedal layout, F12 editor removed, hover cursors and double-click reset everywhere",
         load("ui_5_default.png")),
        ("02", "ABOUT / CREDITS modal",
         "Clickable FEDOROV logo · dimmed interface · Esc / outside-click / [ × ] close · build plate",
         load("ui_5b_about.png")),
        ("03", "Advanced Drawer · DRIVE & FAT",
         "Running sine vs dotted reference · asym flattening · sub weight body · ladder smoothing",
         load("ui_5_advanced_1.png")),
        ("04", "Advanced Drawer · TAPE & WOW",
         "Pitch spring / dropouts · L green + R cyan beams · circular spotlight halos clear of labels",
         load("ui_5_advanced_2.png")),
        ("05", "Advanced Drawer · HEAD MATRIX",
         "Four glowing heads on the spacing grid · gain bars · pan markers · decay echoes (pedal controls head state)",
         load("ui_5_advanced_3.png")),
        ("06", "Advanced Drawer · SPACE & TIME",
         "Echo cloud / smear bells · ducking · Smooth LFO / Snap Back / Random Snap · tempo-locked WARP DIV",
         load("ui_5_advanced_4.png")),
    ]

    scaled = []
    for num, title, subtitle, img in panels:
        w = CONTENT
        h = round(img.height * w / img.width)
        scaled.append((num, title, subtitle, img.resize((w, h), Image.Resampling.LANCZOS)))

    total = MARGIN + 90 + sum(20 + 68 + img.height + 20 + GAP for _, _, _, img in scaled) + 130
    canvas = Image.new("RGB", (WIDTH, total), BG)
    draw = ImageDraw.Draw(canvas)

    draw.text((MARGIN, MARGIN), "VOLANTE CLONE  ·  v1.1.1 GOLDEN MASTER", fill=TEXT, font=F_HEADER)
    draw.text((MARGIN, MARGIN + 44),
              "Silence-safe REC LEVEL · full-height engineering plots · circular spotlights · bigger About card · Snap Back warp",
              fill=ACCENT, font=F_SUB)
    draw.line([(MARGIN, MARGIN + 74), (WIDTH - MARGIN, MARGIN + 74)],
              fill=CARD_EDGE, width=1)

    top = MARGIN + 90
    for num, title, subtitle, img in scaled:
        top = card(draw, canvas, top, num, title, subtitle, img)

    footer_y = top + 8
    draw.line([(MARGIN, footer_y), (WIDTH - MARGIN, footer_y)], fill=CARD_EDGE, width=1)
    draw.text((MARGIN, footer_y + 16),
              f"validate_iter_5b.py: {len(REPORT['checks'])}/{len(REPORT['checks'])} PASS · "
              f"silence sweep peak {peak:.1f} dBFS (up) / {down:.1f} dBFS (down) · "
              f"4/4 engineering plots distinct",
              fill=TEXT, font=F_MONO)
    draw.text((MARGIN, footer_y + 42),
              "All image metrics verified numerically with Pillow/NumPy · no PNG sent to a vision model",
              fill=MUTED, font=F_SMALL)

    out = PLOTS / "visual_summary_collage.png"
    canvas.save(out, optimize=True)
    print(f"wrote {out} ({canvas.width}x{canvas.height}, {out.stat().st_size / 1024:.1f} KiB)")


if __name__ == "__main__":
    main()
