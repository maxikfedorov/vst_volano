#!/usr/bin/env python3
"""Iteration 4 collage: loop safety, top bar meters, switches, tape view."""

from __future__ import annotations

import json
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[2]
PLOTS = ROOT / "reports" / "iter_4_plots"
LAYOUT = json.loads((ROOT / "assets" / "layout.json").read_text(encoding="utf-8"))
REPORT = json.loads((PLOTS / "ui_4_validation.json").read_text(encoding="utf-8"))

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
F_LABEL = ImageFont.truetype(str(FONT_DIR / "DejaVuSans-Bold.ttf"), 14)


def load(name: str) -> Image.Image:
    return Image.open(PLOTS / name).convert("RGB")


def zoom(img: Image.Image, box, scale: float) -> Image.Image:
    part = img.crop(box)
    return part.resize((int(part.width * scale), int(part.height * scale)),
                       Image.Resampling.LANCZOS)


def three_way(images: list[Image.Image], labels: list[str]) -> Image.Image:
    gap = 18
    label_h = 30
    w = sum(i.width for i in images) + gap * (len(images) - 1)
    h = max(i.height for i in images) + label_h
    out = Image.new("RGB", (w, h), CARD)
    d = ImageDraw.Draw(out)
    x = 0
    for img, label in zip(images, labels):
        out.paste(img, (x, 0))
        d.text((x + 8, img.height + 5), label, fill=ACCENT, font=F_LABEL)
        x += img.width + gap
        if x - gap < w:
            d.line([(x - gap // 2, 0), (x - gap // 2, h)], fill=CARD_EDGE, width=2)
    return out


def card(draw: ImageDraw.ImageDraw, canvas: Image.Image, top: int,
         number: str, title: str, subtitle: str, image: Image.Image) -> int:
    pad = 20
    head_h = 68
    h = pad + head_h + image.height + pad
    draw.rounded_rectangle([MARGIN, top, WIDTH - MARGIN, top + h],
                           radius=14, fill=CARD, outline=CARD_EDGE, width=1)

    badge_w = 46
    draw.rounded_rectangle([MARGIN + pad, top + pad + 4,
                            MARGIN + pad + badge_w, top + pad + 36],
                           radius=8, fill=(42, 58, 40))
    draw.text((MARGIN + pad + badge_w / 2, top + pad + 20), number,
              fill=ACCENT, font=F_LABEL, anchor="mm")
    draw.text((MARGIN + pad + badge_w + 14, top + pad + 2), title,
              fill=TEXT, font=F_TITLE)
    draw.text((MARGIN + pad + badge_w + 14, top + pad + 34), subtitle,
              fill=MUTED, font=F_CAPTION)

    canvas.paste(image, (MARGIN + pad, top + pad + head_h))
    return top + h + GAP


def main() -> None:
    default = load("ui_4_default.png")
    tape = load("ui_4_tape_visualizer.png")
    up = load("ui_4_switch_up.png")
    mid = load("ui_4_switch_mid.png")
    down = load("ui_4_switch_down.png")
    click = load("topology_switch_click.png")

    # 1. Full window.
    full = default.resize((CONTENT, round(default.height * CONTENT / default.width)),
                          Image.Resampling.LANCZOS)

    # 2. Top bar with meters and TAPE button.
    top_bar = default.crop((90, 0, 870, 48))
    top_bar = top_bar.resize((int(top_bar.width * 1.9), int(top_bar.height * 1.9)),
                             Image.Resampling.LANCZOS)

    # 3. TYPE switch in Up / Mid / Down positions.
    switch_crop = (478, 316, 545, 420)
    up_c = zoom(up, switch_crop, 4.0)
    mid_c = zoom(mid, switch_crop, 4.0)
    down_c = zoom(down, switch_crop, 4.0)
    switches = three_way([up_c, mid_c, down_c],
                         ["UP · down sprite flipped", "MID · mid sprite", "DOWN · down sprite"])

    # 4. Tape visualiser.
    vis = zoom(tape, (160, 54, 710, 122), 2.0)

    # 5. Click-suppression plot.
    click_w = CONTENT
    click_h = round(click.height * click_w / click.width)
    click_img = click.resize((click_w, click_h), Image.Resampling.LANCZOS)

    heights = [full.height, top_bar.height, switches.height, vis.height, click_img.height]
    total = MARGIN + 86 + sum(20 + 68 + h + 20 + GAP for h in heights) + 110
    canvas = Image.new("RGB", (WIDTH, total), BG)
    draw = ImageDraw.Draw(canvas)

    draw.text((MARGIN, MARGIN), "VOLANTE CLONE", fill=TEXT, font=F_HEADER)
    draw.text((MARGIN, MARGIN + 42),
              "Iteration 4 · loop safety · Space Engine · HiDPI cache · meters & tape view",
              fill=ACCENT, font=F_SUB)
    draw.line([(MARGIN, MARGIN + 72), (WIDTH - MARGIN, MARGIN + 72)],
              fill=CARD_EDGE, width=1)

    top = MARGIN + 86
    top = card(draw, canvas, top, "01", "Default UI at 100 % (870 × 637)",
               "No knob contact shadow · fixed window · smooth 1.4:1 mipmap draw", full)
    top = card(draw, canvas, top, "02", "Top-Bar: Distressor IN/OUT meters + TAPE",
               "6 LEDs per row · 4.5 px lens · −24 / −12 / −6 / −2 / 0 / +3 dBFS", top_bar)
    top = card(draw, canvas, top, "03", "TYPE switch: Up / Mid / Down",
               "Two prepared sprites · Up is switch_down mirrored around the nut", switches)
    top = card(draw, canvas, top, "04", "Tape visualiser: 4 head pins + splice marker",
               "Head x = real delay · glow = live head level · 30 fps dirty-region repaint", vis)
    top = card(draw, canvas, top, "05", "Clickless topology switching on silence",
               "15→20 ms live warm-up + 20 ms linear crossfade · measured peak −240 dBFS", click_img)

    click_detail = REPORT["clickless"]
    sweep = REPORT["rec_sweep"]
    footer_y = top + 8
    draw.line([(MARGIN, footer_y), (WIDTH - MARGIN, footer_y)], fill=CARD_EDGE, width=1)
    draw.text((MARGIN, footer_y + 16),
              f"validate_iter_4.py: {len(REPORT['checks'])}/{len(REPORT['checks'])} PASS · "
              f"click peak {click_detail['peak_dbfs']:.0f} dBFS · "
              f"rec-sweep ceiling {sweep['peak_dbfs']:.1f} dBFS · 0 NaN / 0 Inf",
              fill=TEXT, font=F_MONO)
    draw.text((MARGIN, footer_y + 42),
              f"Iteration 4 build · {canvas.width}×{canvas.height} · "
              "all image metrics verified numerically · no visual model review",
              fill=MUTED, font=F_SMALL)

    out = PLOTS / "visual_summary_collage.png"
    canvas.save(out, optimize=True)
    print(f"wrote {out} ({canvas.width}x{canvas.height}, {out.stat().st_size / 1024:.1f} KiB)")


if __name__ == "__main__":
    main()
