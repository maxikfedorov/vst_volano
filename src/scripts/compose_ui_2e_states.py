#!/usr/bin/env python3
"""Compose reports/iter_2E_plots/ui_2e_switches_states.png.

The collage proves two things visually:

1. the three photographed lever sprites (down / mid / up) keep the hex base
   fixed in the printed mounting ring and only move the metal lever;
2. the native LEDs are really ignited / extinguished without "sticker" circles.

Crops are computed with exactly the same crop + affine transform that
PedalCanvas uses, so the collage and the live plugin cannot drift apart.
"""

from __future__ import annotations

import json
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[2]
PLOTS = ROOT / "reports" / "iter_2E_plots"
LAYOUT = json.loads((ROOT / "assets" / "layout.json").read_text(encoding="utf-8"))

DESIGN_WIDTH = 870
DESIGN_HEIGHT = 637
TOP_BAR = 48
CROP_MARGIN = 28.0
CANVAS_HEIGHT = DESIGN_HEIGHT - TOP_BAR

SHOTS = {name: PLOTS / f"ui_2e_{name}.png"
         for name in ("switch_down", "switch_mid", "switch_up", "leds_off", "leds_on")}


def font(size: int, bold: bool = False) -> ImageFont.FreeTypeFont:
    names = [
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf" if bold
        else "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf" if bold
        else "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
    ]
    for name in names:
        if Path(name).is_file():
            return ImageFont.truetype(name, size)
    return ImageFont.load_default()


def crop_rect() -> tuple[float, float, float, float]:
    bx = LAYOUT["pedal_body_bbox"]
    return (bx[0] - CROP_MARGIN, bx[1] - CROP_MARGIN,
            bx[2] + CROP_MARGIN, bx[3] + CROP_MARGIN)


def screen_transform() -> tuple[float, float, float]:
    """Return (scale, offset_x, offset_y) used by PedalCanvas."""
    cx0, cy0, cx1, cy1 = crop_rect()
    scale = min(DESIGN_WIDTH / (cx1 - cx0), CANVAS_HEIGHT / (cy1 - cy0))
    off_x = (DESIGN_WIDTH - (cx1 - cx0) * scale) * 0.5
    off_y = (CANVAS_HEIGHT - (cy1 - cy0) * scale) * 0.5
    return scale, off_x, off_y


def source_to_screen(x: float, y: float) -> tuple[float, float]:
    scale, off_x, off_y = screen_transform()
    cx0, cy0, _, _ = crop_rect()
    return (off_x + (x - cx0) * scale, TOP_BAR + off_y + (y - cy0) * scale)


def control(control_id: str) -> dict:
    for group in LAYOUT.values():
        if isinstance(group, list):
            for c in group:
                if isinstance(c, dict) and c.get("id") == control_id:
                    return c
    raise KeyError(control_id)


def control_box(control_id: str, factor: float, pad: int = 2) -> tuple[int, int, int, int]:
    """Square screen-space crop around a control, in *rendered* pixels."""
    c = control(control_id)
    scale, _, _ = screen_transform()
    sx, sy = source_to_screen(c["x"], c["y"])
    half = max(14.0, c["radius"] * scale * factor) + pad
    return (round(sx - half), round(sy - half), round(sx + half), round(sy + half))


def paste_tile(canvas: Image.Image, shot: Image.Image, box, xy, size: int,
               label: str, f_tiny, border=(58, 64, 72)) -> None:
    crop = shot.crop(box).resize((size, size), Image.LANCZOS)
    canvas.paste(crop, xy)
    draw = ImageDraw.Draw(canvas)
    x, y = xy
    draw.rectangle((x - 1, y - 1, x + size, y + size), outline=border)
    if label:
        draw.text((x + 4, y + 3), label, font=f_tiny, fill=(214, 220, 228))


def main() -> int:
    for name, path in SHOTS.items():
        if not path.is_file():
            raise SystemExit(f"missing snapshot: {path}")

    tile = 300
    gap = 40
    margin = 28
    header_h = 78
    row_title_h = 30
    row_gap = 16
    led_tile = 110
    led_row_h = led_tile + 26

    type_box = control_box("P_TYPE", 1.35, 2)
    speed_box = control_box("P_SPEED", 1.35, 2)
    led_boxes = {cid: control_box(cid, 1.6, 1)
                 for cid in ("FS_ON_LED", "FS_FAV_LED", "FS_TAP_LED")}

    width = margin * 2 + tile * 2 + gap
    height = (header_h
              + 3 * (row_title_h + tile + row_gap)
              + row_title_h + 2 * led_row_h
              + margin)
    canvas = Image.new("RGB", (width, height), (16, 19, 23))
    draw = ImageDraw.Draw(canvas)

    f_title = font(22, True)
    f_sub = font(14)
    f_row = font(18, True)
    f_tiny = font(12)

    draw.text((margin, 14),
              "Iteration 2E - PNG lever sprites and native lens ignition",
              font=f_title, fill=(232, 236, 240))
    draw.text((margin, 44),
              "hex base stays fixed in all states / footswitch LEDs off vs on",
              font=f_sub, fill=(150, 160, 172))

    states = [("switch_down", "DOWN  -  TYPE Studio / SPEED Double"),
              ("switch_mid", "MID  -  TYPE Tape / SPEED Norm"),
              ("switch_up", "UP  -  TYPE Drum / SPEED Half")]

    y = header_h
    for key, title in states:
        shot = Image.open(SHOTS[key]).convert("RGB")
        draw.text((margin, y), title, font=f_row, fill=(184, 220, 160))
        draw.text((margin + 390, y + 3), f"ui_2e_{key}.png", font=f_tiny,
                  fill=(120, 130, 140))
        ty = y + row_title_h
        paste_tile(canvas, shot, type_box, (margin, ty), tile, "TYPE", f_tiny)
        paste_tile(canvas, shot, speed_box, (margin + tile + gap, ty), tile,
                   "SPEED", f_tiny)
        y = ty + tile + row_gap

    draw.text((margin, y), "Footswitch LEDs - native lens OFF / ON",
              font=f_row, fill=(184, 220, 160))
    led_names = [("FS_ON_LED", "ON / reverse"),
                 ("FS_FAV_LED", "FAVORITE / pause"),
                 ("FS_TAP_LED", "TAP / splice")]
    y += row_title_h
    for key, state_label in (("leds_off", "OFF"), ("leds_on", "ON")):
        shot = Image.open(SHOTS[key]).convert("RGB")
        draw.text((margin, y + led_tile // 2 - 8), state_label,
                  font=f_row, fill=(210, 216, 224))
        for col, (cid, label) in enumerate(led_names):
            x = margin + 70 + col * (led_tile + 26)
            crop = shot.crop(led_boxes[cid]).resize((led_tile, led_tile), Image.LANCZOS)
            canvas.paste(crop, (x, y))
            draw.rectangle((x - 1, y - 1, x + led_tile, y + led_tile),
                           outline=(58, 64, 72))
            draw.text((x, y + led_tile + 2), label, font=f_tiny, fill=(170, 180, 190))
        y += led_row_h

    out = PLOTS / "ui_2e_switches_states.png"
    canvas.save(out)
    print(f"wrote {out} ({canvas.width}x{canvas.height})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
