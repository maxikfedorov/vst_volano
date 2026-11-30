#!/usr/bin/env python3
"""Generate the VOLANO Windows/installer/GitHub branding from pedal_icon.png.

All image inspection is numeric (Pillow/numpy); no PNG is sent to a vision
model. Produces:

  assets/volano.ico                  multi-size Windows icon
  assets/volano_icon.png             512 px master icon
  installer/volano_header.bmp        150x57 NSIS header
  installer/volano_welcome.bmp       164x314 NSIS welcome bitmap
  docs/images/volano_icon.png        512 px GitHub/readme icon
  docs/images/volano_social_preview.png  1280x640 social preview
"""

from __future__ import annotations

import math
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parents[2]
ASSETS = ROOT / "assets"
INSTALLER = ROOT / "installer"
DOCS = ROOT / "docs" / "images"

ACCENT = (137, 188, 230)       # #89BCE6
ACCENT_DARK = (74, 143, 196)
WHITE = (241, 245, 248)
MUTED = (166, 181, 194)
BG_TOP = (22, 29, 36)
BG_BOTTOM = (9, 13, 17)


def font(size: int, bold: bool = False) -> ImageFont.ImageFont:
    for candidate in (
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf" if bold
        else "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation2/LiberationSans-Bold.ttf" if bold
        else "/usr/share/fonts/truetype/liberation2/LiberationSans-Regular.ttf",
    ):
        if Path(candidate).exists():
            return ImageFont.truetype(candidate, size)
    return ImageFont.load_default()


def vertical_gradient(width: int, height: int,
                      top: tuple[int, int, int],
                      bottom: tuple[int, int, int]) -> Image.Image:
    a = np.zeros((height, width, 3), dtype=np.uint8)
    for y in range(height):
        t = y / max(1, height - 1)
        a[y, :, 0] = int(top[0] + (bottom[0] - top[0]) * t)
        a[y, :, 1] = int(top[1] + (bottom[1] - top[1]) * t)
        a[y, :, 2] = int(top[2] + (bottom[2] - top[2]) * t)
    return Image.fromarray(a, "RGB")


def pedal_silhouette(colour: tuple[int, int, int]) -> Image.Image:
    source = Image.open(ASSETS / "pedal_icon.png").convert("RGBA")
    rgba = np.asarray(source)
    alpha = rgba[:, :, 3]
    ys, xs = np.where(alpha > 8)
    crop = source.crop((int(xs.min()), int(ys.min()),
                        int(xs.max()) + 1, int(ys.max()) + 1))
    out = Image.new("RGBA", crop.size, colour + (0,))
    out.putalpha(crop.getchannel("A"))
    return out


def rounded_mask(size: tuple[int, int], radius: int) -> Image.Image:
    mask = Image.new("L", size, 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, size[0] - 1, size[1] - 1],
                                           radius=radius, fill=255)
    return mask


def make_icon() -> Image.Image:
    size = 512
    canvas = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    body = vertical_gradient(size, size, (25, 33, 41), (8, 12, 16)).convert("RGBA")
    body.putalpha(rounded_mask((size, size), 104))
    canvas.alpha_composite(body)

    # Inner sky-blue rim.
    rim = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    rd = ImageDraw.Draw(rim)
    rd.rounded_rectangle([6, 6, size - 7, size - 7], radius=99,
                         outline=ACCENT + (205,), width=4)
    canvas.alpha_composite(rim)

    pedal = pedal_silhouette(ACCENT)
    pedal.thumbnail((388, 300), Image.LANCZOS)
    # Soft glow behind the mark.
    glow = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    gd = ImageDraw.Draw(glow)
    gx = (size - pedal.width) // 2
    gy = (size - pedal.height) // 2
    gd.rounded_rectangle([gx - 10, gy - 10, gx + pedal.width + 10, gy + pedal.height + 10],
                         radius=26, fill=ACCENT + (35,))
    glow = glow.filter(ImageFilter.GaussianBlur(12))
    canvas.alpha_composite(glow)
    canvas.alpha_composite(pedal, (gx, gy))

    # Small "V" monogram at the bottom, readable at tiny sizes.
    d = ImageDraw.Draw(canvas)
    d.text((size / 2, size - 46), "V", font=font(54, True), fill=WHITE + (235,),
           anchor="mm")
    return canvas


def make_header() -> Image.Image:
    w, h = 150, 57
    img = vertical_gradient(w, h, (24, 31, 39), (11, 15, 19)).convert("RGBA")
    pedal = pedal_silhouette(ACCENT)
    pedal.thumbnail((36, 36), Image.LANCZOS)
    img.alpha_composite(pedal, (10, (h - pedal.height) // 2))
    d = ImageDraw.Draw(img)
    d.text((56, 15), "VOLANO", font=font(17, True), fill=WHITE)
    d.text((57, 34), "FEDOROV", font=font(7, True), fill=ACCENT)
    img.convert("RGB").save(INSTALLER / "volano_header.bmp")
    return img


def make_welcome() -> Image.Image:
    w, h = 164, 314
    photo = ASSETS / "volano_installer_welcome.png"

    if photo.exists():
        img = Image.open(photo).convert("RGB").resize((w, 236), Image.LANCZOS)
        canvas = vertical_gradient(w, h, (18, 24, 30), (8, 11, 15)).convert("RGB")
        canvas.paste(img, (0, 0))
        d = ImageDraw.Draw(canvas)
        d.line([(22, 243), (w - 22, 243)], fill=ACCENT, width=1)
        d.text((w / 2, 260), "VOLANO", font=font(14, True), fill=WHITE, anchor="mm")
        d.text((w / 2, 276), "v1.2.1", font=font(7, True), fill=ACCENT, anchor="mm")
        d.text((w / 2, 293), "FEDOROV Audio Labs", font=font(6, True),
               fill=MUTED, anchor="mm")
        canvas.save(INSTALLER / "volano_welcome.bmp")
        return canvas

    img = vertical_gradient(w, h, (27, 35, 44), (8, 11, 15)).convert("RGBA")
    d = ImageDraw.Draw(img)
    d.rounded_rectangle([8, 8, w - 9, h - 9], radius=10,
                        outline=ACCENT + (90,), width=1)

    pedal = pedal_silhouette(ACCENT)
    pedal.thumbnail((116, 100), Image.LANCZOS)
    img.alpha_composite(pedal, ((w - pedal.width) // 2, 28))

    d = ImageDraw.Draw(img)
    d.text((w / 2, 148), "VOLANO", font=font(26, True), fill=WHITE, anchor="mm")
    d.text((w / 2, 173), "v1.2.1", font=font(10, True), fill=ACCENT, anchor="mm")
    d.line([(28, 190), (w - 28, 190)], fill=ACCENT + (100,), width=1)
    d.text((w / 2, 207), "PROGRESSIVE", font=font(9, True), fill=MUTED, anchor="mm")
    d.text((w / 2, 222), "MAGNETIC ECHO", font=font(9, True), fill=MUTED, anchor="mm")
    d.text((w / 2, 237), "ZERO-FIZZ SATURATION", font=font(7, True), fill=MUTED,
           anchor="mm")
    d.text((w / 2, h - 30), "FEDOROV Audio Labs", font=font(8, True),
           fill=ACCENT, anchor="mm")
    img.convert("RGB").save(INSTALLER / "volano_welcome.bmp")
    return img


def make_social_preview() -> Image.Image:
    w, h = 1280, 640
    source = ASSETS / "volano_social_bg.png"

    if source.exists():
        img = Image.open(source).convert("RGB").resize((w, h), Image.LANCZOS)
    else:
        img = vertical_gradient(w, h, (18, 24, 31), (7, 10, 13)).convert("RGB")

    # Left readability panel: a soft gradient that never touches the pedal.
    shade = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    sd = ImageDraw.Draw(shade)
    for x in range(0, 560):
        alpha = int(215 * (1.0 - x / 560.0) ** 1.25)
        sd.line([(x, 0), (x, h)], fill=(5, 9, 13, alpha))
    img = Image.alpha_composite(img.convert("RGBA"), shade)
    d = ImageDraw.Draw(img)

    d.text((64, 100), "VOLANO", font=font(78, True), fill=WHITE)
    d.text((66, 205), "Progressive Multi-Head Magnetic Echo",
           font=font(16, True), fill=ACCENT)
    d.text((66, 232), "Zero-Fizz Saturation  ·  Ping-Pong  ·  Time Warp",
           font=font(13), fill=MUTED)
    d.text((66, 272), "by FEDOROV Audio Labs", font=font(15, True),
           fill=ACCENT_DARK)
    d.line([(66, 312), (430, 312)], fill=ACCENT + (90,), width=2)
    d.text((66, 336), "VST3  ·  Standalone  ·  Windows x64  ·  GPLv3",
           font=font(12, True), fill=MUTED)
    d.text((66, 368), "v1.2.1", font=font(14, True), fill=WHITE)
    img.convert("RGB").save(DOCS / "volano_social_preview.png")
    return img


def make_docs_marketing() -> None:
    for source_name, output_name, size in (
        ("volano_hero.png", "volano_hero.png", (1600, 900)),
        ("volano_detail.png", "volano_detail.png", (1600, 1000)),
    ):
        source = ASSETS / source_name
        if not source.exists():
            continue
        img = Image.open(source).convert("RGB").resize(size, Image.LANCZOS)
        img.save(DOCS / output_name)

    texture = ASSETS / "volano_texture.png"
    if texture.exists():
        img = Image.open(texture).convert("RGB")
        side = min(img.size)
        left = (img.width - side) // 2
        top = (img.height - side) // 2
        img = img.crop((left, top, left + side, top + side)).resize(
            (2048, 2048), Image.LANCZOS)
        img.save(DOCS / "volano_texture.png")


def main() -> int:
    ASSETS.mkdir(exist_ok=True)
    INSTALLER.mkdir(exist_ok=True)
    DOCS.mkdir(parents=True, exist_ok=True)

    icon = make_icon()
    icon.save(ASSETS / "volano_icon.png")
    icon.save(DOCS / "volano_icon.png")
    icon.save(ASSETS / "volano.ico",
              sizes=[(16, 16), (24, 24), (32, 32), (48, 48),
                     (64, 64), (128, 128), (256, 256)])

    make_header()
    make_welcome()
    make_social_preview()
    make_docs_marketing()

    print("wrote assets/volano.ico, assets/volano_icon.png")
    print("wrote installer/volano_header.bmp, installer/volano_welcome.bmp")
    print("wrote docs/images/volano_icon.png, volano_social_preview.png,")
    print("      volano_hero.png, volano_detail.png, volano_texture.png")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
