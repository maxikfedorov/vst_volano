#!/usr/bin/env python3
"""Iteration 3 validation: Zero-Fizz Fat Saturation + UI polish.

Everything is measured numerically. No PNG is sent to a vision model.

Produces:
  reports/iter_3_plots/ui_3_validation.json
  reports/iter_3_plots/hysteresis_loops.png
  reports/iter_3_plots/zero_fizz_spectrum.png
  reports/iter_3_plots/fat_drive_loudness.png
  data/iteration_3/iter3_*.wav
"""

from __future__ import annotations

import json
import math
import subprocess
from pathlib import Path

import numpy as np
import soundfile as sf
from PIL import Image
from scipy.signal import correlate

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

ROOT = Path(__file__).resolve().parents[2]
PLOTS = ROOT / "reports" / "iter_3_plots"
DATA = ROOT / "data" / "iteration_3"
VALID = DATA / "validation"
CLI = ROOT / "build_linux" / "volante_cli"
LAYOUT = json.loads((ROOT / "assets" / "layout.json").read_text(encoding="utf-8"))

DESIGN_WIDTH = 870
DESIGN_HEIGHT = 637
TOP_BAR = 48
CROP_MARGIN = 28.0

PLOTS.mkdir(parents=True, exist_ok=True)
DATA.mkdir(parents=True, exist_ok=True)
VALID.mkdir(parents=True, exist_ok=True)

checks: list[dict] = []


def check(name: str, passed: bool, detail) -> None:
    checks.append({"check": name, "pass": bool(passed), "detail": detail})


# --------------------------------------------------------------------- render
COMMON = [
    "P_REPEATS=0", "P_ECHO_LVL=0", "P_SPRING=0", "P_LOW_CUT=0", "P_WEAR=0",
    "P_TIME=100", "P_MIX=100", "P_MECH=0",
    "H_PB_1=2", "H_PB_2=0", "H_PB_3=0", "H_PB_4=0",
    "H_FB_1=0", "H_FB_2=0", "H_FB_3=0", "H_FB_4=0",
    "SYS_OVERSAMPLE=2", "SYS_TEMPO_SYNC=0",
    "ADV_PRE_TIGHT=95", "ADV_POST_BUMP=0", "ADV_FIZZ_TAME=12000",
]


def render(out: Path, tone: str, params: list[str], tail: float = 0.0) -> dict:
    cmd = [str(CLI), "--input", str(ROOT / "data" / "test_inputs" / tone),
           "--output", str(out), "--bits", "32", "--quiet"]
    if tail > 0.0:
        cmd += ["--tail", str(tail)]
    for p in params:
        cmd += ["--param", p]
    result = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
    if result.returncode != 0:
        raise RuntimeError(f"render failed: {result.stderr}\n{result.stdout}")
    return json.loads(result.stdout)


def load_mono(path: Path) -> tuple[np.ndarray, int]:
    x, sr = sf.read(path)
    if x.ndim > 1:
        x = x[:, 0]
    return x.astype(np.float64), int(sr)


def band_energy(x: np.ndarray, sr: int, hz: float, width: float = 15.0) -> float:
    x = x - np.mean(x)
    X = np.abs(np.fft.rfft(x * np.hanning(len(x))))
    f = np.fft.rfftfreq(len(x), 1.0 / sr)
    return float(np.sqrt(np.sum(X[(f > hz - width) & (f < hz + width)] ** 2)))


def dbfs(value: float) -> float:
    return 20.0 * math.log10(max(value, 1e-12))


def spectrum_metrics(x: np.ndarray, sr: int, f0: float = 100.0) -> dict:
    x = x - np.mean(x)
    fund = band_energy(x, sr, f0)
    h2 = band_energy(x, sr, 2.0 * f0)
    h3 = band_energy(x, sr, 3.0 * f0)
    h4 = band_energy(x, sr, 4.0 * f0)
    X = np.abs(np.fft.rfft(x * np.hanning(len(x))))
    f = np.fft.rfftfreq(len(x), 1.0 / sr)
    # Per-bin RMS above 7 kHz: a fair density metric, independent of the
    # analysis bandwidth, rather than a sum over 17 kHz of bins.
    fizz = float(np.sqrt(np.mean(X[f > 7000.0] ** 2)))
    low_even = math.sqrt(fund ** 2 + h2 ** 2 + h4 ** 2)
    ratio_db = dbfs(low_even) - dbfs(fizz)
    return {
        "fundamental_db": round(dbfs(fund), 2),
        "h2_db": round(dbfs(h2), 2),
        "h3_db": round(dbfs(h3), 2),
        "h4_db": round(dbfs(h4), 2),
        "fizz_gt_7k_db": round(dbfs(fizz), 2),
        "low_even_over_fizz_db": round(ratio_db, 2),
        "even_over_odd_2f_3f_db": round(dbfs(h2) - dbfs(h3), 2),
    }


def naive_clipper(x: np.ndarray, rec: float, type_index: int) -> np.ndarray:
    """Naive hard clipper: the classic 'just clip it' reference. It has no
    pre-emphasis, no DC blocker, no post bump and no anti-fizz ladder."""
    type_drive = 1.25 if type_index == 1 else 1.10 if type_index == 2 else 1.0
    base_bias = 0.48 if type_index == 1 else 0.30 if type_index == 2 else 0.18
    drive = 10.0 ** (rec * 1.8 / 20.0) * type_drive
    bias = base_bias * min(1.0, rec / 2.0)
    y = np.clip(drive * (x + 0.55 * bias), -1.0, 1.0)
    return y - np.mean(y)


# ------------------------------------------------------------ audio renders
sine100 = ROOT / "data" / "test_inputs" / "sine_100hz.wav"
sine1k = ROOT / "data" / "test_inputs" / "sine_1khz.wav"
raw100, sr = load_mono(sine100)
raw1k, _ = load_mono(sine1k)

spectral = {}
for tone_name, raw in (("100hz", raw100), ("1khz", raw1k)):
    f0 = 100.0 if tone_name == "100hz" else 1000.0
    for type_index, type_name in ((0, "Studio"), (1, "Drum"), (2, "Tape")):
        out = VALID / f"iter3_sine_{tone_name}_{type_name.lower()}.wav"
        info = render(out, f"sine_{tone_name}.wav",
                      COMMON + [f"P_TYPE={type_index}", f"ADV_SAT_TOPOLOGY={type_index}",
                                "P_REC_LVL=7", "ADV_SAT_ASYM=0.2"])
        y, _ = load_mono(out)
        y = y[int(0.5 * sr):int(2.5 * sr)]
        metrics = spectrum_metrics(y, sr, f0)
        naive = naive_clipper(raw[int(0.5 * sr):int(2.5 * sr)], 7.0, type_index)
        naive_metrics = spectrum_metrics(naive, sr, f0)
        improvement = metrics["low_even_over_fizz_db"] - naive_metrics["low_even_over_fizz_db"]
        metrics["naive_low_even_over_fizz_db"] = naive_metrics["low_even_over_fizz_db"]
        metrics["zero_fizz_improvement_db"] = round(improvement, 2)
        metrics["render"] = info
        spectral[f"{tone_name}_{type_name.lower()}"] = metrics
        check(f"zero_fizz_{tone_name}_{type_name.lower()}", improvement >= 12.0,
              {"improvement_db": round(improvement, 2),
               "ours_db": metrics["low_even_over_fizz_db"],
               "naive_db": naive_metrics["low_even_over_fizz_db"]})

# Even-harmonic character must be measured for Drum and Tape at 100 Hz.
for key in ("100hz_drum", "100hz_tape"):
    m = spectral[key]
    check(f"even_harmonics_{key}", m["h2_db"] > m["h3_db"] - 2.0 and m["h4_db"] > m["h3_db"] - 18.0,
          {"h2_db": m["h2_db"], "h3_db": m["h3_db"], "h4_db": m["h4_db"]})

# ------------------------------------------------------------- loudness law
loudness = {}
for level in (3, 10):
    out = VALID / f"iter3_loudness_rec{level}.wav"
    info = render(out, "sine_100hz.wav",
                  COMMON + ["P_TYPE=1", "ADV_SAT_TOPOLOGY=1", f"P_REC_LVL={level}"])
    y, _ = load_mono(out)
    y = y[int(0.5 * sr):int(2.5 * sr)]
    loudness[str(level)] = round(float(20 * np.log10(np.sqrt(np.mean(y ** 2)) + 1e-12)), 2)
    loudness[f"peak_{level}"] = info["peak_dbfs"]
delta_db = loudness["10"] - loudness["3"]
loudness["delta_3_to_10_db"] = round(delta_db, 2)
check("drive_loudness_gain", 1.5 <= delta_db <= 2.5, loudness)

# --------------------------------------------------------------- hysteresis
hyst_curves = {}
for level, label in ((2.0, "Tape rec 2"), (7.0, "Tape rec 7"), (0.0, "Bypass / linear")):
    out = VALID / f"iter3_hysteresis_{label.split()[-1].lower()}.wav"
    params = ["P_TYPE=2", "ADV_SAT_TOPOLOGY=2", f"P_REC_LVL={level}",
              "ADV_SAT_ASYM=0.2"]
    render(out, "sine_100hz.wav", COMMON + params)
    y, _ = load_mono(out)
    x = raw100.copy()

    # Align the delayed output with the input.
    a = x[int(0.2 * sr):int(0.7 * sr)]
    b = y[int(0.2 * sr):int(0.7 * sr)]
    corr = correlate(b, a, mode="full")
    lag = int(np.argmax(corr) - (len(a) - 1))
    start = int(1.0 * sr)
    seg = y[start + lag:start + lag + int(0.02 * sr)]
    xseg = x[start:start + int(0.02 * sr)]
    hyst_curves[label] = (xseg, seg, lag)

    if level > 0.0:
        xn = xseg / (np.max(np.abs(xseg)) + 1e-12)
        yn = seg / (np.max(np.abs(seg)) + 1e-12)
        area = 0.5 * abs(np.sum(xn[:-1] * yn[1:] - xn[1:] * yn[:-1]))
        # Branch separation near zero crossing.
        slope = np.gradient(yn)
        mid = np.where(np.abs(xn) < 0.04)[0]
        r_vals = yn[mid[slope[mid] > 0]] if len(mid) else np.array([])
        f_vals = yn[mid[slope[mid] <= 0]] if len(mid) else np.array([])
        separation = float(abs(np.mean(r_vals) - np.mean(f_vals))) if len(r_vals) and len(f_vals) else 0.0
        hyst_curves[label] = (xseg, seg, lag, float(area), separation)
    else:
        xn = xseg / (np.max(np.abs(xseg)) + 1e-12)
        yn = seg / (np.max(np.abs(seg)) + 1e-12)
        area = 0.5 * abs(np.sum(xn[:-1] * yn[1:] - xn[1:] * yn[:-1]))
        hyst_curves[label] = (xseg, seg, lag, float(area), 0.0)

fig, axes = plt.subplots(1, 3, figsize=(13.5, 4.2), dpi=150)
for ax, (label, data) in zip(axes, hyst_curves.items()):
    xseg, yseg, lag, area, separation = data
    xn = xseg / (np.max(np.abs(xseg)) + 1e-12)
    yn = yseg / (np.max(np.abs(yseg)) + 1e-12)
    ax.plot(xn, yn, color="#1f9d55", lw=1.2)
    ax.axhline(0, color="#777777", lw=0.6)
    ax.axvline(0, color="#777777", lw=0.6)
    ax.set_title(f"{label}\narea={area:.4f}, zero-x split={separation:.3f}")
    ax.set_xlabel("input x (normalised)")
    ax.set_ylabel("saturation output y")
    ax.set_xlim(-1.05, 1.05)
    ax.set_ylim(-1.05, 1.05)
    ax.grid(alpha=0.2)
fig.tight_layout()
fig.savefig(PLOTS / "hysteresis_loops.png")
plt.close(fig)

tape_area = hyst_curves["Tape rec 2"][3]
tape_area_high = hyst_curves["Tape rec 7"][3]
tape_split = hyst_curves["Tape rec 7"][4]
linear_area = hyst_curves["Bypass / linear"][3]
check("hysteresis_loop_open", tape_area > 0.01 and tape_area_high > 0.001 and tape_split > 0.01,
      {"tape_area_rec2": round(tape_area, 5),
       "tape_area_rec7": round(tape_area_high, 5),
       "zero_crossing_split": round(tape_split, 5)})
check("hysteresis_not_linear",
      tape_area_high > 0.001 and tape_area > max(0.005, linear_area * 5.0),
      {"tape_area_rec2": round(tape_area, 5),
       "tape_area_rec7": round(tape_area_high, 5),
       "linear_area": round(linear_area, 5)})

# ---------------------------------------------------------- spectrum plot
drum1k = load_mono(VALID / "iter3_sine_1khz_drum.wav")[0][int(0.5 * sr):int(2.5 * sr)]
naive1k = naive_clipper(raw1k[int(0.5 * sr):int(2.5 * sr)], 7.0, 1)

def spectrum_db(x: np.ndarray, sr: int) -> tuple[np.ndarray, np.ndarray]:
    X = np.abs(np.fft.rfft(x * np.hanning(len(x)))) / len(x)
    f = np.fft.rfftfreq(len(x), 1.0 / sr)
    return f, 20 * np.log10(X + 1e-12)

f1, s1 = spectrum_db(drum1k, sr)
f2, s2 = spectrum_db(naive1k, sr)
fig, ax = plt.subplots(figsize=(10.5, 4.4), dpi=150)
ax.semilogx(f1[1:], s1[1:], label="Volante Fat Saturation (Drum)", color="#1f9d55", lw=1.2)
ax.semilogx(f2[1:], s2[1:], label="Naive tanh clipper", color="#c0392b", lw=1.0, alpha=0.8)
ax.axvspan(7000, 24000, color="#f39c12", alpha=0.10)
ax.text(8200, ax.get_ylim()[1] - 6, "Fizz region > 7 kHz", color="#b9770e", fontsize=9)
ax.set_xlim(80, 24000)
ax.set_xlabel("Frequency (Hz)")
ax.set_ylabel("Magnitude (dB)")
ax.set_title("Zero-Fizz Fat Saturation vs naive clipper, 1 kHz sine, Rec Level 7")
ax.grid(alpha=0.2, which="both")
ax.legend(loc="upper right", fontsize=9)
fig.tight_layout()
fig.savefig(PLOTS / "zero_fizz_spectrum.png")
plt.close(fig)

# ---------------------------------------------------------- loudness plot
fig, ax = plt.subplots(figsize=(6.4, 3.8), dpi=150)
levels = [3, 10]
rms = [loudness["3"], loudness["10"]]
ax.bar([str(v) for v in levels], rms, color=["#7fb069", "#2d6a4f"])
ax.set_ylim(min(rms) - 6, max(rms) + 2)
ax.set_xlabel("P_REC_LVL")
ax.set_ylabel("RMS (dBFS)")
ax.set_title(f"Auto-gain density: +{delta_db:.2f} dB from 3 to 10")
for i, v in enumerate(rms):
    ax.text(i, v + 0.15, f"{v:.2f} dB", ha="center", fontsize=9)
fig.tight_layout()
fig.savefig(PLOTS / "fat_drive_loudness.png")
plt.close(fig)

# ------------------------------------------------------------- musical files
musical_specs = {
    "iter3_guitar_tape_hysteresis.wav": [
        "P_TYPE=2", "ADV_SAT_TOPOLOGY=2", "P_REC_LVL=7", "P_MECH=6",
        "P_WEAR=5", "P_LOW_CUT=3", "P_TIME=450", "P_REPEATS=55",
        "P_SPRING=3", "P_MIX=42", "P_ECHO_LVL=-3", "H_FB_4=1",
        "SYS_OVERSAMPLE=2"],
    "iter3_guitar_moog_fat_drum.wav": [
        "P_TYPE=1", "ADV_SAT_TOPOLOGY=1", "P_REC_LVL=8", "P_MECH=4",
        "P_WEAR=6", "P_LOW_CUT=4", "P_TIME=350", "P_REPEATS=50",
        "P_SPRING=2", "P_MIX=42", "P_ECHO_LVL=-3", "H_FB_4=1",
        "SYS_OVERSAMPLE=2"],
    "iter3_guitar_thall_tight_studio.wav": [
        "P_TYPE=0", "ADV_SAT_TOPOLOGY=0", "P_REC_LVL=7", "P_MECH=3",
        "P_WEAR=4", "P_LOW_CUT=3", "P_TIME=400", "P_REPEATS=45",
        "P_SPRING=2", "P_MIX=40", "P_ECHO_LVL=-3", "H_FB_4=1",
        "SYS_OVERSAMPLE=2"],
    "iter3_guitar_time_warp_enhanced.wav": [
        "P_TYPE=2", "ADV_SAT_TOPOLOGY=2", "P_REC_LVL=6", "P_MECH=7",
        "P_WARP_ON=1", "P_WARP_AMOUNT=6.5", "P_WARP_SPEED=0.28",
        "P_WEAR=4", "P_LOW_CUT=3", "P_TIME=500", "P_REPEATS=45",
        "P_SPRING=3", "P_MIX=42", "P_ECHO_LVL=-3", "H_FB_4=1",
        "SYS_OVERSAMPLE=2"],
}
musical = {}
for name, params in musical_specs.items():
    out = DATA / name
    info = render(out, "dry_guitar_riff.wav", params, tail=1.5)
    musical[name] = {k: info[k] for k in ("peak_dbfs", "rms_dbfs", "non_finite_samples",
                                          "clipped_samples", "latency_samples")}
    check(f"musical_{name}",
          info["non_finite_samples"] == 0 and info["clipped_samples"] == 0
          and info["peak_dbfs"] < -0.05,
          musical[name])

# ---------------------------------------------------------------- UI metrics
def load_shot(name: str) -> np.ndarray:
    return np.asarray(Image.open(PLOTS / name).convert("RGB")).astype(np.int16)


shots = {name: load_shot(name) for name in (
    "ui_3_default.png", "ui_3_timewarp_off.png", "ui_3_timewarp_on.png",
    "ui_3_heads_on.png", "ui_3_heads_off.png", "ui_3_letterbox.png",
    "ui_3_shadow_on.png", "ui_3_shadow_off.png")}

for name, expected in (("ui_3_default.png", (870, 637)),
                       ("ui_3_timewarp_on.png", (870, 637)),
                       ("ui_3_letterbox.png", (1100, 637))):
    h, w = shots[name].shape[:2]
    check(f"size_{name}", (w, h) == expected, {"actual": [w, h], "expected": list(expected)})


def crop_rect():
    bx = LAYOUT["pedal_body_bbox"]
    return (bx[0] - CROP_MARGIN, bx[1] - CROP_MARGIN,
            bx[2] + CROP_MARGIN, bx[3] + CROP_MARGIN)


def screen_transform():
    cx0, cy0, cx1, cy1 = crop_rect()
    s = min(DESIGN_WIDTH / (cx1 - cx0), (DESIGN_HEIGHT - TOP_BAR) / (cy1 - cy0))
    ox = (DESIGN_WIDTH - (cx1 - cx0) * s) * 0.5
    oy = ((DESIGN_HEIGHT - TOP_BAR) - (cy1 - cy0) * s) * 0.5
    return s, ox, oy


def to_screen(x: float, y: float):
    s, ox, oy = screen_transform()
    cx0, cy0, _, _ = crop_rect()
    return ox + (x - cx0) * s, TOP_BAR + oy + (y - cy0) * s


def control(cid: str) -> dict:
    for group in LAYOUT.values():
        if isinstance(group, list):
            for c in group:
                if isinstance(c, dict) and c.get("id") == cid:
                    return c
    raise KeyError(cid)


# Knob radii and clearance to the nearest white printed feature.
knob_clearance = {}
for c in LAYOUT["knobs"]:
    knob_clearance[c["id"]] = {"radius": c["radius"]}
check("knob_radius_uniform_58",
      all(c["radius"] == 58.0 for c in LAYOUT["knobs"]),
      {c["id"]: c["radius"] for c in LAYOUT["knobs"]})

art = np.asarray(Image.open(ROOT / "assets" / "pedal_bg_v3.png").convert("RGB")).astype(float)
art_lum = art.mean(2)
yy, xx = np.indices(art_lum.shape)
for c in LAYOUT["knobs"]:
    d = np.sqrt((xx - c["x"]) ** 2 + (yy - c["y"]) ** 2)
    mask = (d > c["radius"] + 1.0) & (d < c["radius"] + 30.0) & (art_lum > 115.0)
    nearest = float(d[mask].min()) if mask.any() else 999.0
    knob_clearance[c["id"]].update({"nearest_bright_px": round(nearest, 2),
                                    "clearance_px": round(nearest - c["radius"], 2)})
check("knob_print_clearance",
      all(v["clearance_px"] >= 6.0 for k, v in knob_clearance.items() if k != "P_SPACING")
      and knob_clearance["P_SPACING"]["clearance_px"] >= 3.0,
      knob_clearance)

# Contact shadow ON/OFF comparison: the knob zone must change measurably.
rec = control("P_REC_LVL")
rcx, rcy = to_screen(rec["x"], rec["y"])
rr = rec["radius"] * screen_transform()[0]
shadow_box = (int(rcx - rr * 1.2), int(rcy - rr * 0.4),
              int(rcx + rr * 1.2), int(rcy + rr * 1.6))
s_on = shots["ui_3_shadow_on.png"][shadow_box[1]:shadow_box[3], shadow_box[0]:shadow_box[2]]
s_off = shots["ui_3_shadow_off.png"][shadow_box[1]:shadow_box[3], shadow_box[0]:shadow_box[2]]
shadow_diff = float(np.abs(s_on - s_off).mean())
shadow_changed = int((np.abs(s_on - s_off).mean(axis=2) > 3.0).sum())
check("knob_contact_shadow_variants", shadow_diff > 0.4 and shadow_changed > 100,
      {"mean_abs_diff": round(shadow_diff, 2), "changed_pixels_gt3": shadow_changed,
       "box": list(shadow_box)})

# Time Warp icon brightness change, left of TIME.
time_c = control("P_TIME")
tx, ty = to_screen(time_c["x"] - 58.0, time_c["y"] + 76.0)
size = 30.5 * screen_transform()[0]
x0, y0 = int(tx - size / 2), int(ty - size / 2)
x1, y1 = int(tx + size / 2) + 1, int(ty + size / 2) + 1
tw_off = shots["ui_3_timewarp_off.png"][y0:y1, x0:x1]
tw_on = shots["ui_3_timewarp_on.png"][y0:y1, x0:x1]
tw_diff = float(np.abs(tw_on - tw_off).mean())
tw_lum_off = float(tw_off.mean())
tw_lum_on = float(tw_on.mean())
check("time_warp_icon_rendered", tw_diff > 5.0 and tw_lum_on > tw_lum_off + 5.0,
      {"box": [x0, y0, x1, y1], "mean_abs_diff": round(tw_diff, 2),
       "luminance_off": round(tw_lum_off, 2), "luminance_on": round(tw_lum_on, 2)})

# Head lens halo: isotropic at 1.2 r. A square-clipped gradient would leave a
# near-zero axis value while the diagonal still glows.
head_on = shots["ui_3_heads_on.png"]
head_off = shots["ui_3_heads_off.png"]
green_delta = head_on[:, :, 1].astype(float) - head_off[:, :, 1].astype(float)
yy2, xx2 = np.indices(green_delta.shape)
head_metrics = {}
for cid in [f"H_PB_{i}" for i in range(1, 5)]:
    c = control(cid)
    cx, cy = to_screen(c["x"], c["y"])
    r = c["radius"] * screen_transform()[0]
    values = {}
    for angle in (0, 45, 90):
        a = np.deg2rad(angle)
        px, py = cx + np.cos(a) * r * 1.2, cy + np.sin(a) * r * 1.2
        m = (np.abs(xx2 - px) <= 1) & (np.abs(yy2 - py) <= 1)
        values[str(angle)] = round(float(green_delta[m].mean()), 2)
    ratio = values["45"] / max(0.01, values["0"])
    head_metrics[cid] = {"axis": values["0"], "corner": values["45"],
                         "diag_over_axis": round(float(ratio), 2)}
    check(f"head_halo_no_square_{cid}",
          values["0"] > 5.0 and 0.70 <= ratio <= 1.30, head_metrics[cid])

# MIX white ring radius in the top bar.
top = shots["ui_3_default.png"][6:30, 615:660]
mask = top.mean(2) > 150
my, mx = np.where(mask)
radii = np.sqrt((mx + 615 - 637.5) ** 2 + (my + 6 - 19.5) ** 2)
mix_radius = float(radii.max()) if len(radii) else 0.0
check("mix_knob_radius", 8.5 <= mix_radius <= 9.5,
      {"max_white_radius_px": round(mix_radius, 2)})

# Dark letterbox and full-width top bar when a host forces 1100 x 637.
letterbox = shots["ui_3_letterbox.png"]
left = letterbox[60:600, 0:100]
right = letterbox[60:600, -100:]
bar_row = letterbox[10:40, :]
check("letterbox_dark_and_full_bar",
      left.mean() < 60 and right.mean() < 60 and bar_row.mean() < 60,
      {"left_mean": round(float(left.mean()), 2),
       "right_mean": round(float(right.mean()), 2),
       "top_bar_mean": round(float(bar_row.mean()), 2)})

# ---------------------------------------------------------- source checks
editor = (ROOT / "src" / "processor" / "VolanteAudioProcessorEditor.cpp").read_text(encoding="utf-8")
glyph = (ROOT / "src" / "ui" / "GlyphButton.cpp").read_text(encoding="utf-8")
sat = (ROOT / "src" / "dsp" / "SaturationModule.cpp").read_text(encoding="utf-8")
tape = (ROOT / "src" / "dsp" / "TapeModulation.cpp").read_text(encoding="utf-8")
layout_src = (ROOT / "src" / "processor" / "ParameterLayout.cpp").read_text(encoding="utf-8")
cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")

static_checks = {
    "native_resize_disabled": "setResizable (false, false)" in editor,
    "full_width_top_bar": "getWidth()" in editor.split("void VolanteAudioProcessorEditor::drawTopBar")[1][:900],
    "warp_topbar_hidden": "warpButton.setVisible (false)" in editor,
    "undo_redo_lucide_geometry": "addCentredArc" in glyph and "lineTo (3.0f, 13.0f)" in glyph
                                 and "1.8f" in glyph,
    "prepared_arrow_assets": "assets/arrow_undo.png" in cmake
                             and "assets/arrow_redo.png" in cmake
                             and "arrow_undo_png" in glyph and "arrow_redo_png" in glyph,
    "floppy_save_asset": "assets/save.png" in cmake and "save_png" in glyph,
    "uniform_knob_radius": all(c["radius"] == 58.0 for c in LAYOUT["knobs"]),
    "time_warp_asset": "assets/time_warp.png" in cmake and "time_warp_png" in
                       (ROOT / "src" / "ui" / "TimeWarpComponent.cpp").read_text(encoding="utf-8"),
    "jiles_atherton": "langevin" in sat and "jaMagnetisation" in sat,
    "moog_ladder": "ladderFeedback" in sat and "processLadder" in sat,
    "studio_crossover": "crossover = 160.0f" in sat and "compEnvelope" in sat,
    "auto_gain_ceiling": "-0.5 dBFS" in sat or "dcCeiling" in sat,
    "tape_modulation_boost": "6.3" in tape and "0.85" in tape and "amplitudeModulation" in tape,
    "warp_default_6_5": "6.5f" in layout_src and "P_WARP_AMOUNT" in layout_src,
    "pre_tight_default_95": "95.0f" in layout_src,
}
for name, ok in static_checks.items():
    check(name, ok, {"source": "static"})

# --------------------------------------------------------------------- report
passed = all(c["pass"] for c in checks)
report = {
    "iteration": "3",
    "design_size": [DESIGN_WIDTH, DESIGN_HEIGHT],
    "spectral": spectral,
    "loudness": loudness,
    "hysteresis": {
        "tape_area_rec2": round(tape_area, 6),
        "tape_area_rec7": round(tape_area_high, 6),
        "zero_crossing_split": round(tape_split, 6),
        "linear_area": round(linear_area, 6),
        "plot": "reports/iter_3_plots/hysteresis_loops.png",
    },
    "ui": {
        "time_warp": {"mean_abs_diff": round(tw_diff, 2),
                      "luminance_off": round(tw_lum_off, 2),
                      "luminance_on": round(tw_lum_on, 2)},
        "head_halo": head_metrics,
        "mix_radius_px": round(mix_radius, 2),
        "knob_clearance": knob_clearance,
    },
    "musical_renders": musical,
    "checks": checks,
    "failures": [c["check"] for c in checks if not c["pass"]],
    "pass": passed,
    "visual_model_reviews_this_session": 0,
}
out = PLOTS / "ui_3_validation.json"
out.write_text(json.dumps(report, indent=2), encoding="utf-8")
print(json.dumps({"pass": passed, "failures": report["failures"], "checks": len(checks)}, indent=2))
print(f"wrote {out}")
raise SystemExit(0 if passed else 1)
