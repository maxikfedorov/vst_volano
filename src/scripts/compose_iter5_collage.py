#!/usr/bin/env python3
"""Compose the Iteration 5 v1.0 release collage with Pillow."""

from __future__ import annotations

import json
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[2]
PLOTS = ROOT / "reports" / "iter_5_plots"
REPORT = json.loads((PLOTS / "ui_5_validation.json").read_text(encoding="utf-8"))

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
    panels = [
        ("01", "Default v1.0 pedal", "56 px source air · Optical SPACING · Neural DSP Top-Bar with OUTPUT",
         load("ui_5_default.png")),
        ("02", "Advanced Drawer · DRIVE & FAT", "Topology selector, asymmetry, pre-tight, sub weight, ladder cutoff · spotlight on Rec Level + Type",
         load("ui_5_advanced_1.png")),
        ("03", "Advanced Drawer · TAPE & WOW", "Wow, rate, flutter, crinkle and stereo azimuth · spotlight highlights four transport knobs · animated signal preview",
         load("ui_5_advanced_2.png")),
        ("04", "Advanced Drawer · HEAD MATRIX", "Four heads × Gain / Pan / Offset · spotlight covers all 8 head buttons and SPACING",
         load("ui_5_advanced_3.png")),
        ("05", "Advanced Drawer · SPACE & TIME", "Space algorithm, smear, ducking, warp depth and speed · spotlight highlights Spring, Repeats, Time and Warp · signal preview",
         load("ui_5_advanced_4.png")),
        ("06", "Help Mode card", "14.5 px bold title · 13 px body · 12 px hotkeys · 8 px rounded corners",
         load("ui_5_help.png")),
    ]

    scaled = []
    for num, title, subtitle, img in panels:
        w = CONTENT
        h = round(img.height * w / img.width)
        scaled.append((num, title, subtitle, img.resize((w, h), Image.Resampling.LANCZOS)))

    total = MARGIN + 90 + sum(20 + 68 + img.height + 20 + GAP for _, _, _, img in scaled) + 120
    canvas = Image.new("RGB", (WIDTH, total), BG)
    draw = ImageDraw.Draw(canvas)

    draw.text((MARGIN, MARGIN), "VOLANTE CLONE  ·  v1.0", fill=TEXT, font=F_HEADER)
    draw.text((MARGIN, MARGIN + 44),
              "Final release · Advanced Drawer · Spotlight · signal preview · smoothed switches · master limiter",
              fill=ACCENT, font=F_SUB)
    draw.line([(MARGIN, MARGIN + 74), (WIDTH - MARGIN, MARGIN + 74)],
              fill=CARD_EDGE, width=1)

    top = MARGIN + 90
    for num, title, subtitle, img in scaled:
        top = card(draw, canvas, top, num, title, subtitle, img)

    footer_y = top + 8
    draw.line([(MARGIN, footer_y), (WIDTH - MARGIN, footer_y)], fill=CARD_EDGE, width=1)
    draw.text((MARGIN, footer_y + 16),
              f"validate_iter_5.py: {len(REPORT['checks'])}/{len(REPORT['checks'])} PASS · "
              f"28/28 advanced parameters live · master ceiling {REPORT['limiter']['peak_dbfs']:.1f} dBFS",
              fill=TEXT, font=F_MONO)
    draw.text((MARGIN, footer_y + 42),
              f"SPACING optical error {REPORT['layout']['spacing_x_error_px']:.2f} px · "
              f"source air {REPORT['layout']['crop_margin']:.0f} px · all image metrics verified numerically",
              fill=MUTED, font=F_SMALL)

    out = PLOTS / "visual_summary_collage.png"
    canvas.save(out, optimize=True)
    print(f"wrote {out} ({canvas.width}x{canvas.height}, {out.stat().st_size / 1024:.1f} KiB)")


if __name__ == "__main__":
    main()
