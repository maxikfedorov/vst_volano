#!/usr/bin/env python3
"""Numeric audit of every VOLANO release/marketing image.

No PNG is ever sent to a vision model. The script measures:
  * exact dimensions and colour space;
  * text bounding boxes vs artwork bounding boxes (overlap / air);
  * safe margins, contrast of the text panels;
  * subject placement (left/right/top) for cinematic assets;
  * ICO frame set;
  * collage/chart panel margins.

Writes reports/iter_7_plots/visual_audit.json.
"""

from __future__ import annotations

import json
import math
from pathlib import Path

import numpy as np
from PIL import Image, ImageFont

ROOT = Path(__file__).resolve().parents[2]
ASSETS = ROOT / "assets"
DOCS = ROOT / "docs" / "images"
INSTALLER = ROOT / "installer"
PLOTS = ROOT / "reports" / "iter_7_plots"
REPORTS = ROOT / "reports" / "iter_6_plots"

WHITE = np.array([241, 245, 248])
ACCENT = np.array([137, 188, 230])
MUTED = np.array([166, 181, 194])

checks: list[dict] = []


def check(name: str, passed: bool, detail) -> None:
    checks.append({"check": name, "pass": bool(passed), "detail": detail})


def load(path: Path) -> tuple[np.ndarray, Image.Image]:
    im = Image.open(path)
    return np.asarray(im.convert("RGB")).astype(np.float32), im


def bbox(mask: np.ndarray) -> list[int] | None:
    ys, xs = np.where(mask)
    if len(xs) == 0:
        return None
    return [int(xs.min()), int(ys.min()), int(xs.max()) + 1, int(ys.max()) + 1]


def margin(box: list[int] | None, w: int, h: int) -> dict | None:
    if box is None:
        return None
    return {"left": box[0], "right": w - box[2],
            "top": box[1], "bottom": h - box[3]}


def near_colour(a: np.ndarray, colour: np.ndarray, tol: float = 30.0) -> np.ndarray:
    return np.linalg.norm(a - colour, axis=2) < tol


def luminance(a: np.ndarray) -> np.ndarray:
    return 0.2126 * a[:, :, 0] + 0.7152 * a[:, :, 1] + 0.0722 * a[:, :, 2]


def contrast_ratio(l1: float, l2: float) -> float:
    a = (max(l1, l2) + 0.05) / (min(l1, l2) + 0.05)
    return round(float(a), 2)


def text_box(a: np.ndarray, region: tuple[slice, slice],
             colours=(WHITE, ACCENT, MUTED), tol: float = 34.0) -> list[int] | None:
    sub = a[region]
    mask = np.zeros(sub.shape[:2], dtype=bool)
    for c in colours:
        mask |= near_colour(sub, c, tol)
    # Ignore isolated 1-pixel noise.
    from scipy import ndimage
    lab, n = ndimage.label(mask)
    if n == 0:
        return None
    sizes = ndimage.sum(mask, lab, range(1, n + 1))
    keep = np.isin(lab, np.where(sizes >= 3)[0] + 1)
    b = bbox(keep)
    if b is None:
        return None
    y0, x0 = region[0].start or 0, region[1].start or 0
    return [b[0] + x0, b[1] + y0, b[2] + x0, b[3] + y0]


# ---------------------------------------------------------------- icon
icon_path = ASSETS / "volano_icon.png"
a, im = load(icon_path)
alpha = np.asarray(Image.open(icon_path).convert("RGBA"))[:, :, 3]
accent_dist = np.linalg.norm(a - ACCENT, axis=2)
yy, xx = np.indices(a.shape[:2])
blue = (accent_dist < 55) & (alpha > 150) & (yy >= 100) & (yy < 420) & (xx >= 55) & (xx < 460)
pedal_box = bbox(blue)
white = near_colour(a, WHITE, 20) & (np.indices(a.shape[:2])[0] > 400)
v_box = bbox(white)
gap_v = (v_box[1] - pedal_box[3]) if pedal_box and v_box else None
corner_alpha = int(alpha[0, 0])
check("icon_master", im.size == (512, 512) and im.mode == "RGBA"
      and corner_alpha < 8 and pedal_box is not None,
      {"size": im.size, "mode": im.mode, "corner_alpha": corner_alpha,
       "pedal_bbox": pedal_box, "v_bbox": v_box, "pedal_v_gap_px": gap_v})
check("icon_internal_air", gap_v is not None and gap_v >= 20
      and pedal_box[0] >= 40 and pedal_box[2] <= 472,
      {"pedal_v_gap_px": gap_v, "pedal_left": pedal_box[0],
       "pedal_right_margin": 512 - pedal_box[2]})

ico = Image.open(ASSETS / "volano.ico")
ico_sizes = sorted(tuple(x) for x in ico.info.get("sizes", set()))
check("ico_multi_size", {(16, 16), (32, 32), (48, 48), (256, 256)}.issubset(set(ico_sizes)),
      {"sizes": ico_sizes})

# ---------------------------------------------------------------- header
a, im = load(INSTALLER / "volano_header.bmp")
h, w = a.shape[:2]
blue = (a[:, :, 2] > a[:, :, 0] + 15) & (a[:, :, 1] > a[:, :, 0] + 5) & (a[:, :, 2] > 80)
left_art = blue.copy()
left_art[:, 54:] = False
art_box = bbox(left_art)
txt_box = text_box(a, (slice(8, 50), slice(52, w)))
gap = (txt_box[0] - art_box[2]) if art_box and txt_box else None
check("installer_header", im.size == (150, 57) and art_box is not None
      and txt_box is not None and gap is not None and gap >= 8
      and txt_box[2] <= w - 8 and txt_box[1] >= 8 and txt_box[3] <= h - 8,
      {"size": im.size, "art_bbox": art_box, "text_bbox": txt_box,
       "gap_px": gap, "right_margin": w - txt_box[2] if txt_box else None})

# ---------------------------------------------------------------- welcome
a, im = load(INSTALLER / "volano_welcome.bmp")
h, w = a.shape[:2]
photo_box = [0, 0, w, 236]
text_bottom = text_box(a, (slice(248, h), slice(0, w)))
check("installer_welcome", im.size == (164, 314)
      and text_bottom is not None and text_bottom[1] >= 248
      and text_bottom[0] >= 12 and text_bottom[2] <= w - 12
      and text_bottom[3] <= h - 6,
      {"size": im.size, "photo_bbox": photo_box,
       "text_bbox": text_bottom,
       "text_top_margin_from_photo": (text_bottom[1] - 236) if text_bottom else None,
       "left_margin": text_bottom[0] if text_bottom else None,
       "right_margin": w - text_bottom[2] if text_bottom else None})

# ---------------------------------------------------------------- social preview
a, im = load(DOCS / "volano_social_preview.png")
h, w = a.shape[:2]
subject_mask = (luminance(a) > 70) & ((a.max(2) - a.min(2)) > 18)
subject_mask[:, :int(w * 0.40)] = False
subject = bbox(subject_mask)
txt = text_box(a, (slice(60, 430), slice(40, 500)))
text_right = txt[2] if txt else None
gap_subject = (subject[0] - text_right) if subject and text_right else None

# Approximate contrast: background under the title vs the title colour.
title_region = a[95:190, 64:440]
bg_lum = float(np.percentile(luminance(title_region), 20) / 255.0)
white_lum = float(np.dot(WHITE, [0.2126, 0.7152, 0.0722]) / 255.0)
accent_lum = float(np.dot(ACCENT, [0.2126, 0.7152, 0.0722]) / 255.0)
check("social_preview_layout", im.size == (1280, 640)
      and txt is not None and subject is not None
      and gap_subject is not None and gap_subject >= 40
      and txt[0] >= 32 and txt[1] >= 32 and h - txt[3] >= 32
      and txt[2] <= 500,
      {"size": im.size, "text_bbox": txt, "subject_bbox": subject,
       "text_subject_gap_px": gap_subject,
       "margins": margin(txt, w, h)})
check("social_preview_contrast",
      contrast_ratio(white_lum, bg_lum) >= 4.5
      and contrast_ratio(accent_lum, bg_lum) >= 4.5,
      {"background_luminance": round(bg_lum, 3),
       "white_contrast": contrast_ratio(white_lum, bg_lum),
       "accent_contrast": contrast_ratio(accent_lum, bg_lum)})

# ---------------------------------------------------------------- marketing photos
for name, size in (("volano_hero.png", (1600, 900)),
                   ("volano_detail.png", (1600, 1000))):
    a, im = load(DOCS / name)
    h, w = a.shape[:2]
    # Detect accidental letterbox bars.
    edge_rows = a[[0, h - 1]].mean(axis=(1, 2))
    edge_cols = a[:, [0, w - 1]].mean(axis=(1, 2))
    blue = (a[:, :, 2] > a[:, :, 0] + 15) & (a[:, :, 1] > a[:, :, 0] + 5)
    check(f"marketing_{name}", im.size == size and im.mode == "RGB"
          and edge_rows.min() > 1.0 and edge_cols.min() > 1.0
          and float(blue.mean()) > 0.05,
          {"size": im.size, "mode": im.mode,
           "edge_rows_min": round(float(edge_rows.min()), 2),
           "edge_cols_min": round(float(edge_cols.min()), 2),
           "blue_fraction": round(float(blue.mean()), 4)})

# Texture: report wrap continuity rather than pretending it is seamless.
a, im = load(DOCS / "volano_texture.png")
lr = float(np.abs(a[:, 0] - a[:, -1]).mean())
tb = float(np.abs(a[0, :] - a[-1, :]).mean())
norm = max(1.0, float(a.std()))
wrap = (lr + tb) / (2.0 * norm)
check("texture_asset", im.size == (2048, 2048) and float(a.std()) > 4.0,
      {"size": im.size, "edge_mismatch_lr": round(lr, 2),
       "edge_mismatch_tb": round(tb, 2),
       "normalised_wrap_error": round(wrap, 4),
       "tileable": wrap < 0.50,
       "note": "not seamless; use only as a decorative crop, never as a tiled background"
               if wrap >= 0.50 else "seamless within tolerance"})

# ---------------------------------------------------------------- app screenshots
for name, size in (("volano_main.png", (870, 637)),
                   ("volano_advanced.png", (870, 637))):
    a, im = load(DOCS / name)
    check(f"screenshot_{name}", im.size == size and im.mode == "RGB"
          and float(a.std()) > 8.0,
          {"size": im.size, "mode": im.mode, "std": round(float(a.std()), 2)})

# ---------------------------------------------------------------- collage
a, im = load(REPORTS / "visual_summary_collage.png")
h, w = a.shape[:2]
bg = np.array([16, 19, 23])
content = np.abs(a - bg).max(2) > 18
cb = bbox(content)
# Horizontal separator bands: rows that are almost pure background.
row_has_content = content.any(axis=1)
gaps = []
run = 0
for has in row_has_content:
    if not has:
        run += 1
    else:
        if run >= 12:
            gaps.append(run)
        run = 0
check("collage_margins_and_gaps", im.size[0] == 1300 and cb is not None
      and cb[0] >= 20 and w - cb[2] >= 20 and cb[1] >= 10
      and len(gaps) >= 3,
      {"size": im.size, "content_bbox": cb,
       "separator_gap_runs": gaps[:12]})

# ---------------------------------------------------------------- charts
for name in ("iter6_benchmark_rtf.png", "iter6_pingpong_lr.png"):
    a, im = load(REPORTS / name)
    h, w = a.shape[:2]
    bg = np.median(np.concatenate([a[:10, :10].reshape(-1, 3),
                                   a[-10:, -10:].reshape(-1, 3)]), axis=0)
    content = np.abs(a - bg).max(2) > 10
    cb = bbox(content)
    check(f"chart_{name}", cb is not None and cb[0] >= 8 and w - cb[2] >= 8
          and cb[1] >= 5 and h - cb[3] >= 5,
          {"size": im.size, "content_bbox": cb,
           "margins": margin(cb, w, h)})

# ---------------------------------------------------------------- report
summary = {"pass": all(c["pass"] for c in checks),
           "checks": len(checks),
           "failures": [c["check"] for c in checks if not c["pass"]]}
PLOTS.mkdir(parents=True, exist_ok=True)
(PLOTS / "visual_audit.json").write_text(
    json.dumps({"summary": summary, "checks": checks}, indent=2,
               ensure_ascii=False) + "\n", encoding="utf-8")
print(json.dumps(summary, indent=2))
for c in checks:
    if not c["pass"]:
        print("FAIL:", c["check"], json.dumps(c["detail"], ensure_ascii=False))
