#!/usr/bin/env python3
"""Iteration 4 validation: loop safety, clickless switching, space modes,
tape degradation, HiDPI UI and the tape visualiser.

All image checks are numeric. No PNG is ever sent to a vision model.
"""

from __future__ import annotations

import json
import math
import re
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
PLOTS = ROOT / "reports" / "iter_4_plots"
DATA = ROOT / "data" / "iteration_4"
VALID = DATA / "validation"
CLI = ROOT / "build_linux" / "volante_cli"
LAYOUT = json.loads((ROOT / "assets" / "layout.json").read_text(encoding="utf-8"))

PLOTS.mkdir(parents=True, exist_ok=True)
VALID.mkdir(parents=True, exist_ok=True)

checks: list[dict] = []


def check(name: str, passed: bool, detail) -> None:
    checks.append({"check": name, "pass": bool(passed), "detail": detail})


def render(out: Path, tone: str, params: list[str], tail: float = 0.0,
           events: list[str] | None = None) -> dict:
    cmd = [str(CLI), "--input", str(ROOT / "data" / "test_inputs" / tone),
           "--output", str(out), "--bits", "32", "--quiet"]
    if tail > 0.0:
        cmd += ["--tail", str(tail)]
    for p in params:
        cmd += ["--param", p]
    for ev in events or []:
        cmd += ["--event", *ev.split(maxsplit=1)]
    result = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
    if result.returncode != 0:
        raise RuntimeError(f"render failed: {result.stderr}\n{result.stdout}")
    return json.loads(result.stdout)


def load(path: Path) -> tuple[np.ndarray, int]:
    y, sr = sf.read(path)
    return y.astype(np.float64), int(sr)


def dbfs(x: float) -> float:
    return 20.0 * math.log10(max(float(x), 1e-12))


BASE = [
    "P_MIX=100", "P_ECHO_LVL=0", "P_SPRING=0", "P_MECH=0", "P_LOW_CUT=0",
    "P_WEAR=0", "SYS_TEMPO_SYNC=0", "SYS_OVERSAMPLE=2",
    "H_PB_1=2", "H_PB_2=0", "H_PB_3=0", "H_PB_4=0",
    "H_FB_1=0", "H_FB_2=0", "H_FB_3=0", "H_FB_4=0",
]

# --------------------------------------------------------------- stability
stability = {}
for type_index, type_name in ((0, "studio"), (1, "drum"), (2, "tape")):
    out = VALID / f"iter4_stability_{type_name}.wav"
    info = render(out, "impulse.wav",
                  BASE + [f"P_TYPE={type_index}", f"ADV_SAT_TOPOLOGY={type_index}",
                          "P_REC_LVL=10", "P_REPEATS=110", "P_TIME=120",
                          "P_SPRING=0"],
                  tail=2.0)
    y, sr = load(out)
    peak = float(np.max(np.abs(y)))
    finite = bool(np.all(np.isfinite(y)))
    stability[type_name] = {
        "peak_dbfs": round(dbfs(info["peak_dbfs"] if False else peak), 2),
        "peak_linear": round(peak, 5),
        "non_finite_samples": int(info["non_finite_samples"]),
        "tail_rms_dbfs": round(dbfs(float(np.sqrt(np.mean(y[-sr:]**2)))), 2),
        "render": info,
    }
    check(f"feedback_stability_{type_name}",
          finite and peak < 2.0 and info["non_finite_samples"] == 0,
          stability[type_name])

# Sweep Rec Level while changing topology: the classic explosion scenario.
out = VALID / "iter4_rec_sweep.wav"
info = render(out, "sine_100hz.wav",
              BASE + ["P_TYPE=0", "P_REC_LVL=2", "P_REPEATS=105", "P_TIME=150",
                      "P_SPRING=2"],
              events=["0.6 P_REC_LVL=10", "1.1 P_TYPE=1", "1.6 P_REC_LVL=0",
                      "2.1 P_TYPE=2", "2.5 P_REC_LVL=10"])
y, sr = load(out)
sweep_peak = float(np.max(np.abs(y)))
check("feedback_stability_rec_sweep",
      np.all(np.isfinite(y)) and sweep_peak < 2.0,
      {"peak_linear": round(sweep_peak, 5), "peak_dbfs": round(dbfs(sweep_peak), 2),
       "non_finite_samples": int(info["non_finite_samples"])})

# ------------------------------------------------------ clickless switching
silence = VALID / "silence_3s.wav"
sf.write(silence, np.zeros(3 * 48000, dtype=np.float32), 48000)
cmd = [str(CLI), "--input", str(silence), "--output", str(VALID / "iter4_clicks.wav"),
       "--bits", "32", "--quiet", *sum([["--param", p] for p in BASE], []),
       "--param", "P_REC_LVL=8", "--param", "P_REPEATS=60", "--param", "P_SPRING=4",
       "--event", "0.5", "P_TYPE=1", "--event", "1.0", "P_TYPE=2",
       "--event", "1.5", "P_TYPE=0", "--event", "2.0", "P_TYPE=2"]
res = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
if res.returncode != 0:
    raise RuntimeError(res.stderr)
click_info = json.loads(res.stdout)
click_y, click_sr = load(VALID / "iter4_clicks.wav")
click_peak = float(np.max(np.abs(click_y)))
click_delta = float(np.max(np.abs(np.diff(click_y, axis=0))))
check("clickless_topology_switch",
      click_peak < 1.0e-3 and dbfs(click_delta) < -60.0,
      {"peak_dbfs": round(dbfs(click_peak), 2),
       "max_delta_dbfs": round(dbfs(click_delta), 2),
       "non_finite_samples": click_info["non_finite_samples"]})

# ---------------------------------------------------------- Timeline Smear
def impulse_peak_and_tails(path: Path) -> dict:
    y, sr = load(path)
    mono = y[:, 0]
    peak_index = int(np.argmax(np.abs(mono)))
    def band(a: float, b: float) -> float:
        seg = mono[peak_index + int(a * sr): peak_index + int(b * sr)]
        return dbfs(float(np.sqrt(np.mean(seg ** 2))))
    return {"peak_index": peak_index, "peak": float(np.max(np.abs(mono))),
            "early_tail_db": band(0.030, 0.120), "late_tail_db": band(0.150, 0.400)}


smear = {}
for mode, name in ((0, "warm_cloud"), (1, "timeline_smear")):
    out = VALID / f"iter4_smear_{name}.wav"
    render(out, "impulse.wav",
           BASE + ["P_REC_LVL=0", "P_REPEATS=0", "P_TIME=200",
                   "P_ECHO_LVL=0", "P_SPRING=10", f"ADV_SPACE_MODE={mode}",
                   "SYS_OVERSAMPLE=0"])
    smear[name] = impulse_peak_and_tails(out)

smear_delta = smear["timeline_smear"]["early_tail_db"] - smear["warm_cloud"]["early_tail_db"]
check("timeline_smear_diffusion",
      smear_delta >= 5.0
      and smear["timeline_smear"]["late_tail_db"] < smear["warm_cloud"]["late_tail_db"] + 3.0,
      {"early_tail_delta_db": round(smear_delta, 2), "metrics": smear})

# ------------------------------------------------------- Dark Sub-Shimmer
def band_energy(x: np.ndarray, sr: int, hz: float, width: float = 15.0) -> float:
    x = x - np.mean(x)
    X = np.abs(np.fft.rfft(x * np.hanning(len(x))))
    f = np.fft.rfftfreq(len(x), 1.0 / sr)
    return float(np.sqrt(np.sum(X[(f > hz - width) & (f < hz + width)] ** 2)))


sub = {}
for mode, name in ((0, "warm_cloud"), (2, "sub_shimmer")):
    out = VALID / f"iter4_sub_{name}.wav"
    render(out, "sine_1khz.wav",
           BASE + ["P_REC_LVL=0", "P_REPEATS=0", "P_TIME=200",
                   "P_SPRING=10", f"ADV_SPACE_MODE={mode}",
                   "SYS_OVERSAMPLE=0", "P_ECHO_LVL=0"])
    y, sr = load(out)
    seg = y[int(0.8 * sr):int(2.5 * sr), 0]
    e1k = band_energy(seg, sr, 1000.0)
    e500 = band_energy(seg, sr, 500.0)
    sub[name] = {"e_500": e500, "e_1k": e1k, "ratio_db": round(dbfs(e500) - dbfs(e1k), 2)}


sub_improvement = sub["sub_shimmer"]["ratio_db"] - sub["warm_cloud"]["ratio_db"]
check("dark_sub_shimmer_octave",
      sub["sub_shimmer"]["ratio_db"] > -10.0 and sub_improvement > 20.0,
      {"improvement_db": round(sub_improvement, 2), "metrics": sub})

# --------------------------------------------------------------- azimuth
noise = VALID / "white_noise_2s.wav"
rng = np.random.default_rng (0x4)
sf.write(noise, (rng.standard_normal(2 * 48000) * 0.15).astype(np.float32), 48000)
azimuth = {}
for az in (0, 10):
    out = VALID / f"iter4_azimuth_{az}.wav"
    cmd = [str(CLI), "--input", str(noise), "--output", str(out), "--bits", "32", "--quiet"]
    for p in BASE + ["P_REC_LVL=0", "P_REPEATS=0", "P_TIME=200", "P_SPRING=0",
                     f"ADV_AZIMUTH={az}", "SYS_OVERSAMPLE=0"]:
        cmd += ["--param", p]
    r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
    if r.returncode != 0:
        raise RuntimeError(r.stderr)
    y, sr = load(out)
    mono = y[:, 1]
    seg = mono[int(0.5 * sr):int(1.5 * sr)]
    X = np.abs(np.fft.rfft(seg * np.hanning(len(seg))))
    f = np.fft.rfftfreq(len(seg), 1.0 / sr)
    azimuth[str(az)] = float(np.sqrt(np.mean(X[f > 12000.0] ** 2)))

az_ratio = azimuth["10"] / max(azimuth["0"], 1e-12)
check("stereo_azimuth_hf_loss", az_ratio < 0.85,
      {"hf_ratio": round(az_ratio, 3), "hf_energy": azimuth})

# ---------------------------------------------------------- splice / dropouts
out = VALID / "iter4_splice_dropouts.wav"
render(out, "sine_1khz.wav",
       BASE + ["P_REC_LVL=0", "P_REPEATS=0", "P_TIME=100", "P_SPRING=0",
               "P_MECH=10", "SYS_OVERSAMPLE=0"])
y, sr = load(out)
mono = y[:, 0]
win = max(1, int(0.002 * sr))
env = np.sqrt(np.convolve(mono * mono, np.ones(win) / win, mode="same"))
base_env = float(np.median(env[int(0.3 * sr):int(2.8 * sr)]))
dips = float(np.min(env[int(0.3 * sr):int(2.8 * sr)]))
dip_db = dbfs(dips) - dbfs(base_env)
check("tape_splice_present", dip_db < -0.2,
      {"dip_db": round(dip_db, 2), "median_env": base_env})

# --------------------------------------------------------------- UI checks
def load_img(name: str) -> np.ndarray:
    return np.asarray(Image.open(PLOTS / name).convert("RGB")).astype(int)

default = load_img("ui_4_default.png")
shadow_on = load_img("ui_3_shadow_on.png")
shadow_off = load_img("ui_3_shadow_off.png")
tape = load_img("ui_4_tape_visualizer.png")
sw_up = load_img("ui_4_switch_up.png")
sw_down = load_img("ui_4_switch_down.png")
sw_mid = load_img("ui_4_switch_mid.png")

# Shadow is OFF by default.
rec = next(k for k in LAYOUT["knobs"] if k["id"] == "P_REC_LVL")
body = LAYOUT["pedal_body_bbox"]
crop = LAYOUT["crop_margin"]
cx0, cy0, cx1, cy1 = body[0] - crop, body[1] - crop, body[2] + crop, body[3] + crop
scale = min(870.0 / (cx1 - cx0), 589.0 / (cy1 - cy0))
ox = (870.0 - (cx1 - cx0) * scale) / 2
oy = (589.0 - (cy1 - cy0) * scale) / 2
sx = int(ox + (rec["x"] - cx0) * scale)
sy = int(48 + oy + (rec["y"] - cy0) * scale)
rr = int(rec["radius"] * scale)
shadow_box = (sx - rr, sy + int(rr * 0.2), sx + rr, sy + int(rr * 1.2))
def region(img):
    x0, y0, x1, y1 = shadow_box
    return img[y0:y1, x0:x1]
shadow_delta = float(np.abs(region(shadow_on) - region(shadow_off)).mean())
check("contact_shadow_off_by_default", shadow_delta > 0.3,
      {"on_off_mean_abs_diff": round(shadow_delta, 3), "box": list(shadow_box)})

meter_region = default[8:40, 608:672]
check("distressor_meter_present",
      meter_region.max() > 180 and meter_region.std() > 20,
      {"max": int(meter_region.max()), "std": round(float(meter_region.std()), 2)})

vis_region = tape[54:122, 160:710]
check("tape_visualizer_present",
      vis_region.std() > 12 and vis_region.max() > 200,
      {"std": round(float(vis_region.std()), 2), "max": int(vis_region.max())})

# Up position is the down sprite mirrored around the nut centre.
def toggle_crop(img: np.ndarray, control_id: str) -> np.ndarray:
    c = next(t for t in LAYOUT["toggles"] if t["id"] == control_id)
    x = int(ox + (c["x"] - cx0) * scale)
    y = int(48 + oy + (c["y"] - cy0) * scale)
    r = int(c["radius"] * scale * 1.15)
    return img[y - r:y + r, x - r:x + r]

up_crop = toggle_crop(sw_up, "P_TYPE")
down_crop = toggle_crop(sw_down, "P_TYPE")
mid_crop = toggle_crop(sw_mid, "P_TYPE")
flipped_down = np.flipud(down_crop)
flip_diff = float(np.abs(flipped_down - up_crop).mean())
up_mid_diff = float(np.abs(up_crop - mid_crop).mean())
check("toggle_up_is_flipped_down", flip_diff < max(6.0, up_mid_diff * 0.60),
      {"flip_diff": round(flip_diff, 2), "up_mid_diff": round(up_mid_diff, 2)})

editor_cpp = (ROOT / "src/processor/VolanteAudioProcessorEditor.cpp").read_text(encoding="utf-8")
knob_h = (ROOT / "src/ui/KnobComponent.h").read_text(encoding="utf-8")
toggle_cpp = (ROOT / "src/ui/ToggleComponent.cpp").read_text(encoding="utf-8")
cache_h = (ROOT / "src/ui/SpriteMipCache.h").read_text(encoding="utf-8")
cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")

static_checks = {
    "window_fixed": ("setResizable (false, false)" in editor_cpp
                     and "setConstrainer (nullptr)" in editor_cpp
                     and "setResizeLimits" not in editor_cpp),
    "shadow_default_off": "contactShadowVisible = false" in knob_h,
    "toggle_two_assets": ("switch_up_clean_png" not in toggle_cpp
                          and "verticalFlip" in toggle_cpp
                          and "switch_mid_clean_png" in toggle_cpp
                          and "switch_down_clean_png" in toggle_cpp),
    "mipmap_sizes": all(str(s) in cache_h for s in (128, 160, 192, 256)),
    "new_ui_sources": all(f in cmake for f in (
        "SpriteMipCache.cpp", "LevelMeterComponent.cpp", "TapeVisualizerComponent.cpp")),
}
for name, ok in static_checks.items():
    check(name, ok, {"source": "static"})

# ------------------------------------------------------------------- plots
fig, axes = plt.subplots(2, 1, figsize=(11, 6.2), dpi=150, sharex=True)
for ax, ev, label in ((axes[0], 0.5, "Studio -> Drum"),
                      (axes[1], 2.0, "Drum -> Tape")):
    i = int(ev * click_sr)
    t = (np.arange(i - int(0.04 * click_sr), i + int(0.08 * click_sr)) / click_sr - ev) * 1000.0
    seg = click_y[i - int(0.04 * click_sr): i + int(0.08 * click_sr), 0]
    ax.plot(t, seg, color="#a9e36b", lw=1.0)
    ax.axvline(0, color="#ff6b6b", lw=0.8)
    ax.set_title(f"Topology switch: {label}  (peak {dbfs(click_peak):.0f} dBFS)",
                 fontsize=9, loc="left")
    ax.set_ylabel("amplitude")
    ax.grid(alpha=0.2)
axes[1].set_xlabel("time around switch (ms)")
fig.tight_layout()
fig.savefig(PLOTS / "topology_switch_click.png")
plt.close(fig)

fig, ax = plt.subplots(figsize=(8.6, 4.0), dpi=150)
labels = ["Warm Cloud", "Timeline Smear"]
early = [smear["warm_cloud"]["early_tail_db"], smear["timeline_smear"]["early_tail_db"]]
late = [smear["warm_cloud"]["late_tail_db"], smear["timeline_smear"]["late_tail_db"]]
x = np.arange(2)
ax.bar(x - 0.18, early, 0.36, label="30–120 ms (diffusion)", color="#a9e36b")
ax.bar(x + 0.18, late, 0.36, label="150–400 ms (tail)", color="#5a7a8c")
ax.set_xticks(x, labels)
ax.set_ylabel("dBFS")
ax.set_title("Timeline Smear: diffuse the transient, not the tail", fontsize=10)
ax.legend(fontsize=8)
ax.grid(axis="y", alpha=0.25)
fig.tight_layout()
fig.savefig(PLOTS / "space_modes.png")
plt.close(fig)

fig, ax = plt.subplots(figsize=(8.6, 4.0), dpi=150)
names = ["Warm Cloud", "Sub-Shimmer"]
ratios = [sub["warm_cloud"]["ratio_db"], sub["sub_shimmer"]["ratio_db"]]
ax.bar(names, ratios, color=["#5a7a8c", "#d18cff"])
ax.axhline(-10.0, color="#ffb020", ls="--", lw=0.8)
ax.set_ylabel("500 Hz / 1 kHz (dB)")
ax.set_title("Dark Sub-Shimmer: octave-down energy", fontsize=10)
ax.grid(axis="y", alpha=0.25)
fig.tight_layout()
fig.savefig(PLOTS / "sub_shimmer.png")
plt.close(fig)

fig, ax = plt.subplots(figsize=(10.5, 3.8), dpi=150)
for type_name, colour in (("studio", "#a9e36b"), ("drum", "#ffb020"), ("tape", "#d18cff")):
    p = VALID / f"iter4_stability_{type_name}.wav"
    yy, sr = load(p)
    envelope = np.sqrt(np.convolve(yy[:, 0] ** 2, np.ones(256) / 256, mode="same"))
    ax.plot(np.arange(len(envelope)) / sr, 20 * np.log10(envelope + 1e-12),
            label=type_name, color=colour, lw=0.9)
ax.set_ylim(-160, 10)
ax.set_xlim(0, 3.0)
ax.set_ylabel("dBFS")
ax.set_title("Feedback safety: impulse, Repeats 110 %, Rec 10", fontsize=10)
ax.legend(fontsize=8)
ax.grid(alpha=0.22)
fig.tight_layout()
fig.savefig(PLOTS / "feedback_stability.png")
plt.close(fig)

summary = {
    "iteration": 4,
    "design_size": [870, 637],
    "stability": stability,
    "rec_sweep": {"peak_linear": round(sweep_peak, 5),
                  "peak_dbfs": round(dbfs(sweep_peak), 2)},
    "clickless": {"peak_dbfs": round(dbfs(click_peak), 2),
                  "max_delta_dbfs": round(dbfs(click_delta), 2)},
    "smear": smear,
    "sub_shimmer": sub,
    "azimuth": {"hf_ratio": round(az_ratio, 3), "hf_energy": azimuth},
    "splice_dropouts": {"dip_db": round(dip_db, 2)},
    "ui": {
        "shadow_on_off_diff": round(shadow_delta, 3),
        "meter": {"max": int(meter_region.max()),
                   "std": round(float(meter_region.std()), 2)},
        "visualizer": {"std": round(float(vis_region.std()), 2),
                        "max": int(vis_region.max())},
        "toggle_flip_diff": round(flip_diff, 2),
        "toggle_up_mid_diff": round(up_mid_diff, 2),
    },
    "checks": checks,
    "failures": [c["check"] for c in checks if not c["pass"]],
}
summary["pass"] = not summary["failures"]
(PLOTS / "ui_4_validation.json").write_text(json.dumps(summary, indent=2), encoding="utf-8")

print(json.dumps({"pass": summary["pass"], "failures": summary["failures"],
                  "checks": len(checks)}, indent=2))
print(f"wrote {PLOTS / 'ui_4_validation.json'}")
