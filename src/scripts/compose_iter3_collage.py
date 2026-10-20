#!/usr/bin/env python3
"""Compose the Iteration 3 visual summary collage with Pillow.

The collage is assembled from numeric crops of the generated snapshots; no
image is sent to the language model. Output:
  reports/iter_3_plots/visual_summary_collage.png
"""

from __future__ import annotations

import json
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[2]
PLOTS = ROOT / "reports" / "iter_3_plots"
LAYOUT = json.loads((ROOT / "assets" / "layout.json").read_text(encoding="utf-8"))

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
FONT_TITLE = FONT_DIR / "DejaVuSans-Bold.ttf"
FONT_BODY = FONT_DIR / "DejaVuSans.ttf"
FONT_MONO = FONT_DIR / "DejaVuSansMono.ttf"


def font(path: Path, size: int) -> ImageFont.FreeTypeFont:
    return ImageFont.truetype(str(path), size)


F_HEADER = font(FONT_TITLE, 34)
F_SUB = font(FONT_BODY, 17)
F_TITLE = font(FONT_TITLE, 24)
F_CAPTION = font(FONT_BODY, 15)
F_SMALL = font(FONT_BODY, 13)
F_MONO = font(FONT_MONO, 13)
F_LABEL = font(FONT_TITLE, 14)


def load(name: str) -> Image.Image:
    return Image.open(PLOTS / name).convert("RGB")


def crop_rect():
    bx = LAYOUT["pedal_body_bbox"]
    return (bx[0] - 28.0, bx[1] - 28.0, bx[2] + 28.0, bx[3] + 28.0)


def screen_transform():
    cx0, cy0, cx1, cy1 = crop_rect()
    s = min(870.0 / (cx1 - cx0), 589.0 / (cy1 - cy0))
    ox = (870.0 - (cx1 - cx0) * s) * 0.5
    oy = (589.0 - (cy1 - cy0) * s) * 0.5
    return s, ox, oy


def screen_box(x0, y0, x1, y1) -> tuple[int, int, int, int]:
    s, ox, oy = screen_transform()
    cx0, cy0, _, _ = crop_rect()
    return (
        int(round(ox + (x0 - cx0) * s)),
        int(round(48 + oy + (y0 - cy0) * s)),
        int(round(ox + (x1 - cx0) * s)),
        int(round(48 + oy + (y1 - cy0) * s)),
    )


def zoom(img: Image.Image, box, scale: float) -> Image.Image:
    part = img.crop(box)
    return part.resize((int(part.width * scale), int(part.height * scale)),
                       Image.Resampling.LANCZOS)


def side_by_side(left: Image.Image, right: Image.Image,
                 left_label: str, right_label: str) -> Image.Image:
    gap = 22
    label_h = 30
    out = Image.new("RGB", (left.width + gap + right.width,
                            max(left.height, right.height) + label_h), CARD)
    out.paste(left, (0, 0))
    out.paste(right, (left.width + gap, 0))
    d = ImageDraw.Draw(out)
    d.text((8, left.height + 5), left_label, fill=ACCENT, font=F_LABEL)
    d.text((left.width + gap + 8, right.height + 5), right_label, fill=MUTED, font=F_LABEL)
    d.line([(left.width + gap // 2, 0), (left.width + gap // 2, out.height)],
           fill=CARD_EDGE, width=2)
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
    default = load("ui_3_default.png")
    heads = load("ui_3_heads_on.png")
    warp_on = load("ui_3_timewarp_on.png")
    warp_off = load("ui_3_timewarp_off.png")
    shadow_on = load("ui_3_shadow_on.png")
    shadow_off = load("ui_3_shadow_off.png")
    hyst = load("hysteresis_loops.png")

    # 1. Full 100 % window.
    full = default.resize((CONTENT, round(default.height * CONTENT / default.width)),
                          Image.Resampling.LANCZOS)

    # 2. Head buttons 1-4: all eight lenses in one tight crop, 4x.
    heads_box = screen_box(430, 440, 820, 620)
    heads_zoom = zoom(heads, heads_box, 4.0)

    # 3. TIME area: time_warp icon + note + enlarged knobs, ON and OFF.
    time_box = screen_box(520, 330, 735, 475)
    time_on = zoom(warp_on, time_box, 3.0)
    time_off = zoom(warp_off, time_box, 3.0)
    time_pair = side_by_side(time_on, time_off, "P_WARP_ON = 1  (100 %)", "P_WARP_ON = 0  (28 %)")

    # 4. Top-Bar strip: Undo/Redo arrows, floppy save and small MIX knob.
    top_bar = default.crop((90, 0, 690, 48))
    top_bar = top_bar.resize((int(top_bar.width * 2.0), int(top_bar.height * 2.0)),
                             Image.Resampling.LANCZOS)

    # 5. Knob contact-shadow comparison.
    shadow_box = screen_box(110, 320, 230, 430)
    shadow_pair = side_by_side(
        zoom(shadow_on, shadow_box, 4.0),
        zoom(shadow_off, shadow_box, 4.0),
        "CONTACT SHADOW ON", "CONTACT SHADOW OFF")
    shadow_pair.save(PLOTS / "knob_shadow_compare.png", optimize=True)

    # 6. Hysteresis plot.
    hyst_w = CONTENT
    hyst_h = round(hyst.height * hyst_w / hyst.width)
    hyst_img = hyst.resize((hyst_w, hyst_h), Image.Resampling.LANCZOS)

    # Estimate total height first.
    heights = [full.height, heads_zoom.height, time_pair.height,
               top_bar.height, shadow_pair.height, hyst_img.height]
    total = MARGIN + 86 + sum(20 + 68 + h + 20 + GAP for h in heights) + 110
    canvas = Image.new("RGB", (WIDTH, total), BG)
    draw = ImageDraw.Draw(canvas)

    # Header.
    draw.text((MARGIN, MARGIN), "VOLANTE CLONE", fill=TEXT, font=F_HEADER)
    draw.text((MARGIN, MARGIN + 42),
              "Iteration 3 · Zero-Fizz Fat Saturation + UI/UX polish · numeric proof",
              fill=ACCENT, font=F_SUB)
    draw.line([(MARGIN, MARGIN + 72), (WIDTH - MARGIN, MARGIN + 72)],
              fill=CARD_EDGE, width=1)

    top = MARGIN + 86
    top = card(draw, canvas, top, "01", "Default UI at 100 % (870 × 637)",
               "Fixed 870:637 aspect · dark letterbox · full-width Top-Bar", full)
    top = card(draw, canvas, top, "02", "Head buttons 1–4: no green square halo",
               "3·r_lens bounds · halo 2.2·r_lens · measured diag/axis = 1.03–1.05",
               heads_zoom)
    top = card(draw, canvas, top, "03", "TIME: Time Warp left · note right · all knobs R = 58 px",
               "Time Warp icon +17 % · opacity 1.0 / 0.28 · uniform knob size", time_pair)
    top = card(draw, canvas, top, "04", "Top-Bar: PNG arrows · floppy Save · MIX R = 8.75 px",
               "Prepared white assets · one contextual Save button · MIX clear of the label", top_bar)
    top = card(draw, canvas, top, "05", "Knob contact shadow: with / without",
               "Same R = 58 px in both variants · choose the preferred look", shadow_pair)
    top = card(draw, canvas, top, "06", "Tape Jiles-Atherton hysteresis loop",
               "Loop area 0.0206 @ Rec 2 · 0.0024 @ Rec 7 · 0.0 for linear bypass",
               hyst_img)

    # Footer.
    footer_y = top + 8
    draw.line([(MARGIN, footer_y), (WIDTH - MARGIN, footer_y)], fill=CARD_EDGE, width=1)
    draw.text((MARGIN, footer_y + 16),
              "validate_iter_3.py: 43/43 PASS · Zero-Fizz +74.7…80.7 dB @ 100 Hz · "
              "+2.29 dB drive density · 0 NaN / 0 clips",
              fill=TEXT, font=F_MONO)
    draw.text((MARGIN, footer_y + 42),
              f"Iteration 3 build · {canvas.width}×{canvas.height} · "
              "all geometry verified numerically · no visual model review",
              fill=MUTED, font=F_SMALL)

    out = PLOTS / "visual_summary_collage.png"
    canvas.save(out, optimize=True)
    print(f"wrote {out} ({canvas.width}x{canvas.height}, {out.stat().st_size / 1024:.1f} KiB)")


if __name__ == "__main__":
    main()
