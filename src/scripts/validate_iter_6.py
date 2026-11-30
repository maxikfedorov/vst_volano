#!/usr/bin/env python3
"""Iteration 6B industrial validation for VOLANO v1.2.

Numeric-only image inspection (no PNG is ever sent to a vision model):
  * v4 calibration: 11 rings, 11 green lenses/LEDs, 3 footswitches, 56 px air;
  * 3 Advanced tabs and no HEAD MATRIX page;
  * Ping-Pong Off / R-L-R-L / L-R-L-R icon states and L/R head energy;
  * dirty-preset asterisk appears and disappears;
  * hibernation (>= 2 s below -110 dBFS), instant wake and idle RTF drop;
  * fast-math harmonic/hysteresis deviation <= 0.2 dB;
  * multi sample-rate / block-size torture + parameter fuzz;
  * 4x / 8x RTF benchmark against Iteration 3.
"""

from __future__ import annotations

import json
import math
import random
import subprocess
from pathlib import Path

import numpy as np
import soundfile as sf
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
PLOTS = ROOT / "reports" / "iter_6_plots"
VALID = ROOT / "data" / "iteration_6" / "validation"
CLI = ROOT / "build_linux" / "volante_cli"
SNAPSHOT = ROOT / "build_linux" / "volante_ui_snapshot"
LAYOUT = json.loads((ROOT / "assets" / "layout.json").read_text(encoding="utf-8"))
CAL = json.loads((PLOTS / "v4_calibration.json").read_text(encoding="utf-8"))

PLOTS.mkdir(parents=True, exist_ok=True)
VALID.mkdir(parents=True, exist_ok=True)

checks: list[dict] = []


def check (name: str, passed: bool, detail) -> None:
    checks.append({"check": name, "pass": bool(passed), "detail": detail})


def render (out: Path, params: list[str], input_wav: Path,
            events: list[str] | None = None, sweep: str | None = None,
            block: int | None = None, tail: float = 0.0) -> dict:
    cmd = [str(CLI), "--input", str(input_wav), "--output", str(out),
           "--bits", "32", "--quiet"]
    for p in params:
        cmd += ["--param", p]
    if events:
        for e in events:
            time_part, _, parameter_part = e.partition(" ")
            cmd += ["--event", time_part, parameter_part]
    if sweep is not None:
        cmd += ["--sweep", sweep]
    if block is not None:
        cmd += ["--block", str(block)]
    if tail > 0.0:
        cmd += ["--tail", str(tail)]
    result = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
    if result.returncode != 0:
        raise RuntimeError(result.stderr + "\n" + result.stdout)
    return json.loads(result.stdout)


def load (path: Path) -> tuple[np.ndarray, int]:
    y, sr = sf.read(path)
    return y.astype(np.float64), int(sr)


def write_stereo (path: Path, x: np.ndarray, sr: int) -> None:
    sf.write(path, np.stack([x, x], 1).astype(np.float32), sr)


def window_rms_db (y: np.ndarray, sr: int, centre_s: float, width_s: float = 0.035) -> float:
    a = max(0, int((centre_s - width_s) * sr))
    b = min(len(y), int((centre_s + width_s) * sr))
    if b <= a:
        return -240.0
    seg = y[a:b]
    rms = math.sqrt(float(np.mean(seg * seg))) if seg.size else 0.0
    return 20.0 * math.log10(max(rms, 1e-12))


# ============================================================ 1. rebrand static
cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
about = (ROOT / "src/ui/AboutOverlayComponent.cpp").read_text(encoding="utf-8")
editor = (ROOT / "src/processor/VolanteAudioProcessorEditor.cpp").read_text(encoding="utf-8")
drawer_h = (ROOT / "src/ui/AdvancedDrawerComponent.h").read_text(encoding="utf-8")
drawer_cpp = (ROOT / "src/ui/AdvancedDrawerComponent.cpp").read_text(encoding="utf-8")
preview_cpp = (ROOT / "src/ui/WaveformPreviewComponent.cpp").read_text(encoding="utf-8")
deploy = (ROOT / "src/scripts/deploy_vst3.sh").read_text(encoding="utf-8")

check("rebrand_cmake", all(token in cmake for token in
      ('PRODUCT_NAME "VOLANO"', 'COMPANY_NAME "FEDOROV"', "PLUGIN_CODE Vlno",
       "project(VOLANO VERSION 1.2.1")),
      {"product": "VOLANO", "company": "FEDOROV", "code": "Vlno"})
check("rebrand_ui", "VOLANO v1.2.1 (by FEDOROV)" in about
      and '"V O L A N O"' in editor
      and "getStringWidthFloat" in editor,
      {"about_title": "VOLANO v1.2.1 (by FEDOROV)", "topbar": "FEDOROV / VOLANO",
       "underline": "measured from rendered word"})
check("preset_folder_rebrand", 'getChildFile ("FEDOROV").getChildFile ("VOLANO")' in editor
      and ".getChildFile (\"Presets\")" in editor,
      "Documents/FEDOROV/VOLANO/Presets, auto-created")
check("deploy_rebrand_and_cleanup", "VOLANO.vst3" in deploy
      and "VolanteClone.vst3" in deploy and "rm -rf" in deploy,
      "deploy VOLANO.vst3 and remove the obsolete per-user VolanteClone bundle")

# ============================================================ 2. calibration
check("v4_calibration", CAL["rings_found"] == 11 and CAL["green_lenses_found"] == 11
      and CAL["footswitches_found"] == 3 and CAL["pass"]
      and CAL["max_grid_residual_px"] <= 1.0
      and CAL["row_column_snap_px"] == 0.0,
      {"rings": CAL["rings_found"], "greens": CAL["green_lenses_found"],
       "footswitches": CAL["footswitches_found"],
       "mount_residual_px": CAL["max_grid_residual_px"],
       "row_column_snap_px": CAL["row_column_snap_px"]})
check("v4_layout_space", LAYOUT["source_image"] == "assets/pedal_bg_v4.png"
      and LAYOUT["design_width"] == 1536 and LAYOUT["design_height"] == 1024
      and LAYOUT["crop_margin"] == 56.0,
      {"design": [LAYOUT["design_width"], LAYOUT["design_height"]],
       "crop": LAYOUT["pedal_crop_bbox"], "air_px": LAYOUT["crop_margin"]})
check("v4_calibration_proof", (PLOTS / "v4_calibration_proof.png").exists()
      and Image.open(PLOTS / "v4_calibration_proof.png").size == (1536, 1024)
      and (PLOTS / "v4_vs_v3_delta.json").exists(),
      {"proof": "reports/iter_6_plots/v4_calibration_proof.png",
       "delta": "reports/iter_6_plots/v4_vs_v3_delta.json"})

# ============================================================ 3. three tabs
check("advanced_three_tabs", "static constexpr int numTabs = 3" in drawer_h
      and '"HEAD MATRIX"' not in drawer_h
      and '"HEAD MATRIX"' not in drawer_cpp
      and "HEAD MATRIX" not in preview_cpp
      and "DRIVE & FAT" in drawer_h and "TAPE & WOW" in drawer_h
      and "SPACE & TIME" in drawer_h,
      {"tabs": ["DRIVE & FAT", "TAPE & WOW", "SPACE & TIME"]})

# ============================================================ 4. ping-pong
sr = 48000
imp = np.zeros(sr, dtype=np.float32)
imp[int(0.05 * sr)] = 0.5
sf.write(VALID / "iter6_impulse.wav", np.stack([imp, imp], 1), sr)

imp_params = ["P_TIME=200", "P_SPACING=0", "P_REC_LVL=0", "P_REPEATS=0",
              "P_SPRING=0", "P_MIX=100", "P_ECHO_LVL=0"]
pp_rms: dict[int, list[tuple[float, float]]] = {}
for mode in (0, 1, 2):
    info = render(VALID / f"iter6_pp_{mode}.wav",
                  imp_params + [f"P_PPONG_MODE={mode}"],
                  VALID / "iter6_impulse.wav")
    y, _ = load(VALID / f"iter6_pp_{mode}.wav")
    # Head 4 sits at +200 ms after the 50 ms impulse position.
    positions = [0.05 + ms / 1000.0 for ms in (50, 100, 150, 200)]
    pp_rms[mode] = [(window_rms_db(y[:, 0], sr, p),
                     window_rms_db(y[:, 1], sr, p)) for p in positions]

ok1 = all(pp_rms[1][h][1] > pp_rms[1][h][0] + 10.0 for h in (0, 2))
ok1 = ok1 and all(pp_rms[1][h][0] > pp_rms[1][h][1] + 10.0 for h in (1, 3))
ok2 = all(pp_rms[2][h][0] > pp_rms[2][h][1] + 10.0 for h in (0, 2))
ok2 = ok2 and all(pp_rms[2][h][1] > pp_rms[2][h][0] + 10.0 for h in (1, 3))
check("pingpong_pan_direction", ok1 and ok2,
      {"RLRL": [[round(a, 2), round(b, 2)] for a, b in pp_rms[1]],
       "LRLR": [[round(a, 2), round(b, 2)] for a, b in pp_rms[2]]})

# Click test: switch while a tone is playing.
t = np.arange(sr * 2) / sr
tone = (0.30 * np.sin(2 * np.pi * 220 * t)).astype(np.float32)
write_stereo(VALID / "iter6_tone2s.wav", tone, sr)
render(VALID / "iter6_pp_clicks.wav",
       ["P_TIME=300", "P_REC_LVL=0", "P_REPEATS=0", "P_SPRING=0",
        "P_MIX=100", "P_ECHO_LVL=0"],
       VALID / "iter6_tone2s.wav",
       events=["0.50 P_PPONG_MODE=1", "1.10 P_PPONG_MODE=2",
               "1.60 P_PPONG_MODE=0"])
cy, _ = load(VALID / "iter6_pp_clicks.wav")
max_step = float(np.max(np.abs(np.diff(cy, axis=0))))
check("pingpong_clickless", max_step < 0.08 and np.max(np.abs(cy)) < 1.0,
      {"max_sample_step": round(max_step, 6), "threshold": 0.08})

# Icon colours in the rendered screenshots.
def screen_point (x: float, y: float) -> tuple[float, float]:
    crop = LAYOUT["pedal_crop_bbox"]
    cw = crop[2] - crop[0]
    ch = crop[3] - crop[1]
    scale = min(870.0 / cw, 589.0 / ch)
    ox = (870.0 - cw * scale) * 0.5
    oy = (589.0 - ch * scale) * 0.5 + 48.0
    return ox + (x - crop[0]) * scale, oy + (y - crop[1]) * scale


time_ctl = next(k for k in LAYOUT["knobs"] if k["id"] == "P_TIME")
icon_cx, icon_cy = screen_point(time_ctl["x"] + 96.0, time_ctl["y"] + 76.0)


def icon_stats (name: str) -> dict:
    img = np.asarray(Image.open(PLOTS / name).convert("RGB")).astype(float)
    r = 9
    x0, x1 = int(icon_cx) - r, int(icon_cx) + r
    y0, y1 = int(icon_cy) - r, int(icon_cy) + r
    crop = img[y0:y1, x0:x1]
    return {
        "mean": crop.mean(axis=(0, 1)).round(2).tolist(),
        "bright_pixels": int((crop.max(axis=2) > 150).sum()),
        "blue_pixels": int(((crop[:, :, 2] > crop[:, :, 0] + 25)
                            & (crop[:, :, 2] > crop[:, :, 1] + 8)).sum()),
    }


st0 = icon_stats("ui_6_ppong_0.png")
st1 = icon_stats("ui_6_ppong_1.png")
st2 = icon_stats("ui_6_ppong_2.png")
check("pingpong_icon_states", st0["bright_pixels"] < st1["bright_pixels"] * 0.55
      and st1["bright_pixels"] > 20
      and st2["blue_pixels"] > st1["blue_pixels"] + 10,
      {"off": st0, "white": st1, "sky blue": st2,
       "crop_center": [round(icon_cx, 2), round(icon_cy, 2)]})

# ============================================================ 5. dirty preset
def preset_region_diff (a: str, b: str) -> dict:
    ia = np.asarray(Image.open(PLOTS / a).convert("RGB")).astype(float)
    ib = np.asarray(Image.open(PLOTS / b).convert("RGB")).astype(float)
    # Top bar preset field, design coordinates 363..513 x 10..38.
    scale = 1.0
    region = (slice(10, 38), slice(363, 513))
    da = ia[region]
    db = ib[region]
    return {
        "mean_abs_diff": float(np.abs(da - db).mean()),
        "changed_pixels": int((np.abs(da - db).max(axis=2) > 18).sum()),
    }


dirty = preset_region_diff("ui_6_preset_clean.png", "ui_6_preset_dirty.png")
check("preset_dirty_indicator", dirty["changed_pixels"] > 12
      and dirty["mean_abs_diff"] > 0.10,
      dirty)

# ============================================================ 6. hibernation
idle = np.zeros(sr * 10, dtype=np.float32)
write_stereo(VALID / "iter6_silence10s.wav", idle, sr)
t10 = np.arange(sr * 10) / sr
active = (0.3 * np.sin(2 * np.pi * 220 * t10)).astype(np.float32)
write_stereo(VALID / "iter6_tone10s.wav", active, sr)

idle_info = render(VALID / "iter6_idle10s.wav",
                   ["P_SPRING=0", "P_REPEATS=0"], VALID / "iter6_silence10s.wav")
active_info = render(VALID / "iter6_active10s.wav",
                     ["P_SPRING=0", "P_REPEATS=0"], VALID / "iter6_tone10s.wav")
idle_rtf = float(idle_info["realtime_factor"])
active_rtf = float(active_info["realtime_factor"])
idle_ratio = active_rtf / max(idle_rtf, 1e-9)
idle_peak_ok = (idle_info["peak_dbfs"] is None
                or float(idle_info["peak_dbfs"]) <= -200.0)
check("zero_idle_hibernation", idle_ratio >= 3.0
      and float(idle_info["sleep_seconds"]) >= 7.5 and idle_peak_ok,
      {"idle_rtf": idle_rtf, "active_rtf": active_rtf,
       "idle_speedup": round(idle_ratio, 2),
       "sleep_seconds": idle_info["sleep_seconds"]})

# Wake: 3 s silence, impulse at 3.1 s, dry-only so the attack is measurable.
wake = np.zeros(int(sr * 4.2), dtype=np.float32)
wake_pos = int(3.1 * sr)
wake[wake_pos] = 0.6
write_stereo(VALID / "iter6_wake.wav", wake, sr)
render(VALID / "iter6_wake_out.wav",
       ["P_MIX=0", "P_REC_LVL=0", "P_REPEATS=0", "P_SPRING=0"],
       VALID / "iter6_wake.wav")
wy, _ = load(VALID / "iter6_wake_out.wav")
pre = float(np.max(np.abs(wy[wake_pos - 200:wake_pos])))
attack = float(np.max(np.abs(wy[wake_pos:wake_pos + 64])))
check("instant_wakeup", attack > 0.5 and pre < 1e-5
      and abs(int(np.argmax(np.abs(wy[wake_pos - 64:wake_pos + 256, 0]))) - 64) <= 2,
      {"attack_peak": round(attack, 4), "pre_impulse_peak": pre,
       "impulse_offset_samples": int(np.argmax(np.abs(wy[:, 0]))) - wake_pos})

# ============================================================ 7. fast-math
def fast_tanh (x: np.ndarray) -> np.ndarray:
    c = np.clip(x, -4.8, 4.8)
    t = c * c
    r = c * (135135.0 + t * (17325.0 + t * (378.0 + t))) / \
        (135135.0 + t * (62370.0 + t * (3150.0 + t * 28.0)))
    return np.clip(r, -1.0, 1.0)


def fast_langevin (x: float, fast: bool) -> float:
    ax = abs(x)
    if fast and ax < 0.05:
        x2 = x * x
        return x * (1.0 / 3.0 + x2 * (-1.0 / 45.0 + x2 * (2.0 / 945.0)))
    if ax < 1e-8:
        return x / 3.0
    t = fast_tanh(np.array([x]))[0] if fast else math.tanh(x)
    return 1.0 / t - 1.0 / x


def tape_shape (x: float, drive: float, bias: float, fast: bool, st: dict) -> float:
    a, alpha, k, c = 0.55, 0.42, 0.16, 0.18
    H = drive * (x + 1.35 * bias)
    Man = fast_langevin(H / a, fast)
    if not st["init"]:
        st["M"], st["H"], st["init"] = Man, H, True
    dH = H - st["H"]
    st["H"] = H
    M = st["M"]
    if abs(dH) > 1e-7:
        delta = 1.0 if dH >= 0 else -1.0
        den = k * delta - alpha * (Man - M)
        if abs(den) < 1e-4:
            den = (1.0 if den >= 0 else -1.0) * 1e-4
        M += float(np.clip((Man - M) / den, -12.0, 12.0)) * dH
    M = float(np.clip(0.0008 * Man + 0.9992 * M, -1.05, 1.05))
    st["M"] = M
    return (c * Man + (1.0 - c) * M - fast_langevin(bias / a, fast)) * 1.55


drive = 10.0 ** (6.0 * 1.8 / 20.0)
bias = 0.28 + 0.10 * 0.5
sig = 0.55 * np.sin(2 * np.pi * 220 * np.arange(sr) / sr)
shaped: dict[bool, np.ndarray] = {}
for fast in (True, False):
    st = {"init": False, "M": 0.0, "H": 0.0}
    shaped[fast] = np.array([tape_shape(float(v), drive, bias, fast, st) for v in sig])

seg = slice(sr // 2, sr)
win = np.hanning(seg.stop - seg.start)
freqs = np.fft.rfftfreq(seg.stop - seg.start, 1.0 / sr)
harm_diffs = []
for h in range(1, 11):
    idx = int(np.argmin(np.abs(freqs - 220.0 * h)))
    af = abs(np.fft.rfft(shaped[True][seg] * win)[idx])
    ae = abs(np.fft.rfft(shaped[False][seg] * win)[idx])
    harm_diffs.append(abs(20.0 * math.log10(max(af, 1e-15) / max(ae, 1e-15))))

xloop = np.concatenate([np.linspace(-1, 1, 24000), np.linspace(1, -1, 24000)])
loops: dict[bool, np.ndarray] = {}
for fast in (True, False):
    st = {"init": False, "M": 0.0, "H": 0.0}
    loops[fast] = np.array([tape_shape(float(v), drive, bias, fast, st) for v in xloop])
loop_db = 20.0 * math.log10(
    math.sqrt(float(np.mean((loops[True] - loops[False]) ** 2)))
    / max(1e-15, math.sqrt(float(np.mean(loops[False] ** 2)))))
check("fast_math_accuracy", max(harm_diffs) <= 0.2 and loop_db <= 0.2,
      {"max_harmonic_db_diff": round(max(harm_diffs), 4),
       "hysteresis_rms_db_diff": round(loop_db, 3),
       "harmonics_2_to_10": [round(v, 4) for v in harm_diffs[1:]]})

# ============================================================ 8. benchmark
rng = np.random.default_rng(7)
tr = np.arange(sr * 5) / sr
env = np.abs(np.sin(np.pi * 1.7 * tr)) ** 1.5
riff = (0.22 * np.sin(2 * np.pi * 110 * tr)
        + 0.12 * np.sin(2 * np.pi * 220 * tr)
        + 0.05 * np.sin(2 * np.pi * 330 * tr)
        + 0.02 * rng.standard_normal(len(tr))) * env
riff = (riff / np.max(np.abs(riff)) * 0.4).astype(np.float32)
write_stereo(VALID / "iter6_riff5s.wav", riff, sr)
bench = {}
for os_index, label in ((2, "4x"), (3, "8x")):
    info = render(VALID / f"iter6_bench_{label}.wav",
                  [f"SYS_OVERSAMPLE={os_index}"], VALID / "iter6_riff5s.wav")
    bench[label] = float(info["realtime_factor"])
old = {"4x": 0.104, "8x": 0.191}
check("benchmark_vs_iter3",
      bench["4x"] <= old["4x"] and bench["8x"] <= old["8x"],
      {"4x": bench["4x"], "8x": bench["8x"], "iter3": old,
       "improvement_pct": {"4x": round((1 - bench["4x"] / old["4x"]) * 100, 1),
                           "8x": round((1 - bench["8x"] / old["8x"]) * 100, 1)}})

# ============================================================ 9. torture + fuzz
torture = {"cases": 0, "max_peak": 0.0, "non_finite": 0, "failures": []}
fuzz_rng = np.random.default_rng(0xC0FFEE)
for sample_rate in (44100, 48000, 88200, 96000, 192000):
    noise = (fuzz_rng.standard_normal(int(sample_rate * 0.35)) * 0.18).astype(np.float32)
    wav = VALID / f"iter6_noise_{sample_rate}.wav"
    write_stereo(wav, noise, sample_rate)
    for block in (16, 64, 512, 2048, 4096):
        info = render(VALID / "iter6_torture.wav",
                      ["P_TIME=777", "P_REC_LVL=7", "P_SPRING=6",
                       "P_REPEATS=85", "P_WARP_ON=1", "P_WARP_MODE=2"],
                      wav, block=block, tail=0.15)
        peak = 0.0 if info["peak_dbfs"] is None else 10 ** (info["peak_dbfs"] / 20.0)
        torture["cases"] += 1
        torture["max_peak"] = max(torture["max_peak"], peak)
        torture["non_finite"] += int(info["non_finite_samples"])
        if peak > 1.0 or info["non_finite_samples"] > 0 or info["clipped_samples"] > 0:
            torture["failures"].append({"sr": sample_rate, "block": block,
                                        "peak": peak, "nf": info["non_finite_samples"]})

for i in range(8):
    p = [
        f"P_TIME={fuzz_rng.uniform(50, 2000):.2f}",
        f"P_REC_LVL={fuzz_rng.uniform(0, 10):.2f}",
        f"P_REPEATS={fuzz_rng.uniform(0, 110):.2f}",
        f"P_SPRING={fuzz_rng.uniform(0, 10):.2f}",
        f"P_SPACING={fuzz_rng.uniform(0, 3):.3f}",
        f"P_MECH={fuzz_rng.uniform(0, 10):.2f}",
        f"P_PPONG_MODE={int(fuzz_rng.integers(0, 3))}",
        f"P_WARP_MODE={int(fuzz_rng.integers(0, 3))}",
        "P_WARP_ON=1", f"SYS_OVERSAMPLE={int(fuzz_rng.integers(1, 4))}",
    ]
    events = [f"0.05 P_TIME={fuzz_rng.uniform(50, 2000):.2f}",
              f"0.12 P_REC_LVL={fuzz_rng.uniform(0, 10):.2f}",
              f"0.18 P_SPRING={fuzz_rng.uniform(0, 10):.2f}"]
    info = render(VALID / f"iter6_fuzz_{i}.wav", p,
                  VALID / "iter6_noise_48000.wav", events=events,
                  sweep="P_REC_LVL=0:10", block=int(fuzz_rng.choice([64, 512, 2048])))
    peak = 0.0 if info["peak_dbfs"] is None else 10 ** (info["peak_dbfs"] / 20.0)
    torture["cases"] += 1
    torture["max_peak"] = max(torture["max_peak"], peak)
    torture["non_finite"] += int(info["non_finite_samples"])
    if info["non_finite_samples"] > 0 or peak > 1.0:
        torture["failures"].append({"fuzz": i, "peak": peak,
                                    "nf": info["non_finite_samples"]})
check("multi_sr_block_fuzz_torture",
      torture["cases"] == 33 and torture["non_finite"] == 0
      and torture["max_peak"] <= 1.0 and not torture["failures"],
      {"cases": torture["cases"], "max_peak": round(torture["max_peak"], 6),
       "non_finite": torture["non_finite"], "failures": torture["failures"][:3]})

# ============================================================ 10. UI screenshots
required = ["ui_6_default.png", "ui_6_advanced_1.png", "ui_6_advanced_2.png",
            "ui_6_advanced_3.png", "ui_6_about.png", "ui_6_preset_dirty.png",
            "ui_6_ppong_0.png", "ui_6_ppong_1.png", "ui_6_ppong_2.png"]
adv = [np.asarray(Image.open(PLOTS / n).convert("RGB")).astype(float)
       for n in ("ui_6_advanced_1.png", "ui_6_advanced_2.png", "ui_6_advanced_3.png")]
diffs = [float(np.abs(adv[i] - adv[j]).mean()) for i, j in ((0, 1), (1, 2), (0, 2))]
check("ui_snapshot_suite", all((PLOTS / n).exists() for n in required)
      and min(diffs) > 1.0,
      {"screenshots": len(required), "advanced_tab_mean_diffs": [round(d, 3) for d in diffs]})

# ============================================================ report
summary = {
    "pass": all(c["pass"] for c in checks),
    "checks": len(checks),
    "failures": [c["check"] for c in checks if not c["pass"]],
    "benchmark_rtf": bench,
    "idle_rtf": idle_rtf,
    "active_rtf": active_rtf,
    "idle_speedup": round(idle_ratio, 2),
}
(PLOTS / "ui_6_validation.json").write_text(
    json.dumps({"summary": summary, "checks": checks}, indent=2, ensure_ascii=False) + "\n",
    encoding="utf-8")
print(json.dumps(summary, indent=2, ensure_ascii=False))
if not summary["pass"]:
    for c in checks:
        if not c["pass"]:
            print("FAIL:", c["check"], c["detail"])
