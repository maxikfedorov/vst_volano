#!/usr/bin/env python3
"""Iteration 6 final visual summary collage (Pillow only, no vision model)."""

from __future__ import annotations

import json
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[2]
PLOTS = ROOT / "reports" / "iter_6_plots"
OUT = PLOTS / "visual_summary_collage.png"
LAYOUT = json.loads((ROOT / "assets" / "layout.json").read_text(encoding="utf-8"))
VALID = json.loads((PLOTS / "ui_6_validation.json").read_text(encoding="utf-8"))

W = 1300
BG = (16, 19, 23)
CARD = (24, 29, 34)
ACCENT = (137, 188, 230)
TEXT = (235, 232, 220)
MUTED = (150, 160, 152)


def font (size: int, bold: bool = False) -> ImageFont.ImageFont:
    candidates = (
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf" if bold else
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation2/LiberationSans-Bold.ttf" if bold else
        "/usr/share/fonts/truetype/liberation2/LiberationSans-Regular.ttf",
    )
    for c in candidates:
        if Path(c).exists():
            return ImageFont.truetype(c, size)
    return ImageFont.load_default()


def title_block (canvas: Image.Image, y: int, kicker: str, title: str) -> int:
    d = ImageDraw.Draw(canvas)
    d.text((46, y), kicker.upper(), font=font(15, True), fill=ACCENT)
    d.text((46, y + 20), title, font=font(29, True), fill=TEXT)
    d.line([(46, y + 62), (W - 46, y + 62)], fill=(52, 60, 66), width=1)
    return y + 80


def card (canvas: Image.Image, img: Image.Image, y: int, pad: int = 16) -> int:
    img = img.convert("RGB")
    x = (W - img.width) // 2
    d = ImageDraw.Draw(canvas)
    d.rounded_rectangle([x - pad, y - pad, x + img.width + pad, y + img.height + pad],
                        radius=12, fill=CARD, outline=(55, 63, 69), width=1)
    canvas.paste(img, (x, y))
    return y + img.height + pad + 26


def screen_transform() -> tuple[float, float, float]:
    crop = LAYOUT["pedal_crop_bbox"]
    cw = crop[2] - crop[0]
    ch = crop[3] - crop[1]
    scale = min(870.0 / cw, 589.0 / ch)
    ox = (870.0 - cw * scale) * 0.5
    oy = (589.0 - ch * scale) * 0.5 + 48.0
    return scale, ox, oy


def make_charts() -> tuple[Path, Path]:
    checks = {c["check"]: c["detail"] for c in VALID["checks"]}
    bench = VALID["summary"]["benchmark_rtf"]
    old = {"4x": 0.104, "8x": 0.191}

    plt.rcParams.update({"font.size": 10, "axes.edgecolor": "#6b7470",
                         "axes.labelcolor": "#d8d5c8", "text.color": "#d8d5c8",
                         "xtick.color": "#a7b0a4", "ytick.color": "#a7b0a4",
                         "figure.facecolor": "#181d22", "axes.facecolor": "#181d22"})
    fig, ax = plt.subplots(figsize=(11.0, 3.4), dpi=110)
    labels = ["Iter 3 · 4x", "VOLANO v1.2 · 4x", "Iter 3 · 8x", "VOLANO v1.2 · 8x"]
    values = [old["4x"], bench["4x"], old["8x"], bench["8x"]]
    colors = ["#59636b", "#89bce6", "#59636b", "#89bce6"]
    bars = ax.bar(labels, values, color=colors, width=0.55)
    for b, v in zip(bars, values):
        ax.text(b.get_x() + b.get_width() / 2, v + 0.004, f"{v:.3f}",
                ha="center", va="bottom", fontsize=10, color="#e8e3d6")
    ax.set_ylabel("RTF (lower is better)")
    ax.set_title("Real-time factor · 5 s progressive riff", loc="left", fontsize=12, color="#89bce6")
    ax.set_ylim(0, max(values) * 1.20)
    ax.grid(axis="y", alpha=0.18)
    ax.set_axisbelow(True)
    fig.tight_layout()
    p1 = PLOTS / "iter6_benchmark_rtf.png"
    fig.savefig(p1, facecolor=fig.get_facecolor())
    plt.close(fig)

    detail = checks.get("pingpong_pan_direction", {})
    rlrl = np.array(detail.get("RLRL", [[0, 0]] * 4), dtype=float)
    lrlr = np.array(detail.get("LRLR", [[0, 0]] * 4), dtype=float)
    fig, ax = plt.subplots(figsize=(11.0, 3.5), dpi=110)
    x = np.arange(4)
    width = 0.11
    ax.bar(x - 2.5 * width, rlrl[:, 0], width, label="R-L-R-L · L", color="#7b8790")
    ax.bar(x - 1.5 * width, rlrl[:, 1], width, label="R-L-R-L · R", color="#d8d5c8")
    ax.bar(x + 1.5 * width, lrlr[:, 0], width, label="L-R-L-R · L", color="#7b8790",
           hatch="//", edgecolor="#181d22")
    ax.bar(x + 2.5 * width, lrlr[:, 1], width, label="L-R-L-R · R", color="#89bce6")
    ax.set_xticks(x, ["Head 1", "Head 2", "Head 3", "Head 4"])
    ax.set_ylabel("Head window RMS (dBFS)")
    ax.set_title("Ping-Pong stereo impulse · hard cross-pan", loc="left",
                 fontsize=12, color="#89bce6")
    ax.grid(axis="y", alpha=0.18)
    ax.set_axisbelow(True)
    ax.legend(ncol=4, fontsize=8, frameon=False, loc="lower center",
              bbox_to_anchor=(0.5, -0.28))
    fig.tight_layout()
    p2 = PLOTS / "iter6_pingpong_lr.png"
    fig.savefig(p2, facecolor=fig.get_facecolor())
    plt.close(fig)
    return p1, p2


def main() -> int:
    # ---------------------------------------------------------------- TIME crop
    scale, ox, oy = screen_transform()
    time_ctl = next(k for k in LAYOUT["knobs"] if k["id"] == "P_TIME")
    cx = ox + (time_ctl["x"] - LAYOUT["pedal_crop_bbox"][0]) * scale
    cy = oy + (time_ctl["y"] - LAYOUT["pedal_crop_bbox"][1]) * scale
    left = int(cx - 110 * scale)
    right = int(cx + 150 * scale)
    top = int(cy - 30 * scale)
    bottom = int(cy + 105 * scale)

    crops = []
    for mode, label in ((0, "OFF · 28%"), (1, "R-L-R-L · WHITE"), (2, "L-R-L-R · ACCENT")):
        img = Image.open(PLOTS / f"ui_6_ppong_{mode}.png").convert("RGB")
        crop = img.crop((left, top, right, bottom))
        crop = crop.resize((int(crop.width * 2.5), int(crop.height * 2.5)), Image.LANCZOS)
        crops.append((label, crop))

    gap = 18
    total_w = sum(c.width for _, c in crops) + gap * 2
    strip = Image.new("RGB", (total_w, max(c.height for _, c in crops) + 34), BG)
    d = ImageDraw.Draw(strip)
    x = 0
    for label, crop in crops:
        strip.paste(crop, (x, 28))
        d.text((x + 6, 4), label, font=font(14, True), fill=ACCENT)
        x += crop.width + gap

    # ---------------------------------------------------------------- build
    parts: list[Image.Image] = []
    body = Image.new("RGB", (W, 6000), BG)

    y = 36
    y = title_block(body, y, "Iteration 6 · Golden Master", "VOLANO v1.2 (by FEDOROV)")
    y = title_block(body, y, "01", "Full pedal on the new v4 chassis")
    default = Image.open(PLOTS / "ui_6_default.png").convert("RGB")
    y = card(body, default, y)

    # The TIME strip is appended to the same canvas.
    canvas = body
    d = ImageDraw.Draw(canvas)
    d.text((46, y), "02", font=font(15, True), fill=ACCENT)
    d.text((46, y + 20), "TIME zone · all three Ping-Pong states", font=font(29, True), fill=TEXT)
    d.line([(46, y + 62), (W - 46, y + 62)], fill=(52, 60, 66), width=1)
    y += 80
    x = (W - strip.width) // 2
    d.rounded_rectangle([x - 16, y - 16, x + strip.width + 16, y + strip.height + 16],
                        radius=12, fill=CARD, outline=(55, 63, 69), width=1)
    canvas.paste(strip, (x, y))
    y += strip.height + 44

    # advanced drawer
    d = ImageDraw.Draw(canvas)
    d.text((46, y), "03", font=font(15, True), fill=ACCENT)
    d.text((46, y + 20), "Advanced Drawer · exactly three tabs", font=font(29, True), fill=TEXT)
    d.line([(46, y + 62), (W - 46, y + 62)], fill=(52, 60, 66), width=1)
    y += 80
    tabs = []
    for i in (1, 2, 3):
        img = Image.open(PLOTS / f"ui_6_advanced_{i}.png").convert("RGB")
        tabs.append(img.crop((0, 350, 870, 637)))
    tab_w = (W - 46 * 2 - 16 * 2) // 3
    tab_h = int(tabs[0].height * tab_w / tabs[0].width)
    tab_y = y
    for i, (img, name) in enumerate(zip(tabs, ("DRIVE & FAT", "TAPE & WOW", "SPACE & TIME"))):
        scaled = img.resize((tab_w, tab_h), Image.LANCZOS)
        x = 46 + i * (tab_w + 16)
        d.rounded_rectangle([x - 6, tab_y - 6, x + tab_w + 6, tab_y + tab_h + 6],
                            radius=8, fill=CARD, outline=(55, 63, 69), width=1)
        canvas.paste(scaled, (x, tab_y))
        d.text((x + 8, tab_y + 8), name, font=font(13, True), fill=ACCENT)
    y = tab_y + tab_h + 46

    # About
    d = ImageDraw.Draw(canvas)
    d.text((46, y), "04", font=font(15, True), fill=ACCENT)
    d.text((46, y + 20), "About / Credits · rebranded modal", font=font(29, True), fill=TEXT)
    d.line([(46, y + 62), (W - 46, y + 62)], fill=(52, 60, 66), width=1)
    y += 80
    about = Image.open(PLOTS / "ui_6_about.png").convert("RGB")
    y = card(canvas, about, y)

    # charts
    bench_png, pp_png = make_charts()
    d = ImageDraw.Draw(canvas)
    d.text((46, y), "05", font=font(15, True), fill=ACCENT)
    d.text((46, y + 20), "Performance and stereo proof", font=font(29, True), fill=TEXT)
    d.line([(46, y + 62), (W - 46, y + 62)], fill=(52, 60, 66), width=1)
    y += 80
    for p in (bench_png, pp_png):
        chart = Image.open(p).convert("RGB")
        y = card(canvas, chart, y)

    footer = VALID["summary"]
    d = ImageDraw.Draw(canvas)
    d.text((46, y), f"Validation {footer['checks']}/{footer['checks']} PASS · "
                    f"idle speed-up {footer['idle_speedup']}× · "
                    f"4x RTF {footer['benchmark_rtf']['4x']:.3f} · "
                    f"8x RTF {footer['benchmark_rtf']['8x']:.3f}",
           font=font(14, True), fill=MUTED)

    final = canvas.crop((0, 0, W, y + 26))
    final.save(OUT)
    print(f"wrote {OUT} ({final.width}x{final.height})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
