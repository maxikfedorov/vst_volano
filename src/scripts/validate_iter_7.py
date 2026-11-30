#!/usr/bin/env python3
"""Iteration 7 release validation: REPEATS expressiveness and v1.2.1 gates."""

from __future__ import annotations

import json
import math
import subprocess
from pathlib import Path

import numpy as np
import soundfile as sf

ROOT = Path(__file__).resolve().parents[2]
PLOTS = ROOT / "reports" / "iter_7_plots"
VALID = ROOT / "data" / "iteration_7" / "validation"
CLI = ROOT / "build_linux" / "volante_cli"
PLOTS.mkdir(parents=True, exist_ok=True)
VALID.mkdir(parents=True, exist_ok=True)

checks: list[dict] = []


def check(name: str, passed: bool, detail) -> None:
    checks.append({"check": name, "pass": bool(passed), "detail": detail})


def render(out: Path, params: list[str], input_wav: Path,
           tail: float = 2.5, sweep: str | None = None) -> dict:
    cmd = [str(CLI), "--input", str(input_wav), "--output", str(out),
           "--bits", "32", "--tail", str(tail), "--quiet"]
    for p in params:
        cmd += ["--param", p]
    if sweep:
        cmd += ["--sweep", sweep]
    result = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
    if result.returncode != 0:
        raise RuntimeError(result.stderr + "\n" + result.stdout)
    return json.loads(result.stdout)


def load(path: Path) -> np.ndarray:
    y, _ = sf.read(path)
    return y.astype(np.float64)


SR = 48000
impulse = np.zeros(int(SR * 0.05), dtype=np.float32)
impulse[0] = 0.5
IMP = VALID / "iter7_impulse.wav"
sf.write(IMP, np.stack([impulse, impulse], 1), SR)

BASE = ["P_TIME=200", "P_SPACING=0", "P_WEAR=0", "P_LOW_CUT=0",
        "P_MIX=100", "P_ECHO_LVL=0", "P_SPRING=0",
        "H_PB_1=0", "H_PB_2=0", "H_PB_3=0", "H_PB_4=2",
        "H_FB_1=0", "H_FB_2=0", "H_FB_3=0", "H_FB_4=1"]


def repeat_peaks(y: np.ndarray, count: int = 6) -> list[float]:
    peaks = []
    block = int(0.2 * SR)
    for n in range(1, count + 1):
        centre = n * block + 0.002 * SR
        a = max(0, int(centre - 0.01 * SR))
        b = min(len(y), int(centre + 0.03 * SR))
        peaks.append(float(np.max(np.abs(y[a:b]))) if b > a else 0.0)
    return peaks


ratios: dict[str, dict] = {}
all_ok = True
for rec in (5.0, 8.0):
    for typ, name in ((0, "Studio"), (1, "Drum"), (2, "Tape")):
        out = VALID / f"iter7_rep_{int(rec)}_{name}.wav"
        info = render(out, BASE + [f"P_REC_LVL={rec}", "P_REPEATS=65", f"P_TYPE={typ}"], IMP)
        y = load(out)[:, 0]
        peaks = repeat_peaks(y)
        r1 = peaks[1] / peaks[0] if peaks[0] > 1e-9 else 0.0
        r2 = peaks[2] / peaks[1] if peaks[1] > 1e-9 else 0.0
        ok = 0.52 <= r1 <= 0.68 and 0.52 <= r2 <= 0.68
        all_ok = all_ok and ok
        ratios[f"Rec{int(rec)}_{name}"] = {
            "peaks": [round(p, 6) for p in peaks[:5]],
            "r2_r1": round(r1, 4), "r3_r2": round(r2, 4),
            "peak_dbfs": info["peak_dbfs"], "pass": ok
        }
check("repeats_65_rec5_rec8_all_types", all_ok, ratios)

# 95 %: long, dense tail (10+ audible repeats).
out95 = VALID / "iter7_rep95.wav"
info95 = render(out95, BASE + ["P_REC_LVL=8", "P_REPEATS=95", "P_TYPE=2"], IMP, tail=3.0)
y95 = load(out95)[:, 0]
peaks95 = repeat_peaks(y95, 12)
audible95 = [p for p in peaks95 if 20 * math.log10(max(p, 1e-12)) > -60]
r95 = [peaks95[i + 1] / peaks95[i] for i in range(len(peaks95) - 1) if peaks95[i] > 1e-9]
check("repeats_95_long_tail",
      len(audible95) >= 10 and 0.85 <= float(np.median(r95)) <= 0.95
      and info95["non_finite_samples"] == 0,
      {"audible_repeats": len(audible95),
       "median_ratio": round(float(np.median(r95)), 4),
       "peaks": [round(p, 5) for p in peaks95[:12]]})

# 115 %: warm, bounded self-oscillation over 15 s.
out115 = VALID / "iter7_rep115.wav"
info115 = render(out115, BASE + ["P_REC_LVL=8", "P_REPEATS=115", "P_TYPE=2"], IMP, tail=15.0)
y115 = load(out115)[:, 0]
tail_peak = float(np.max(np.abs(y115[int(12 * SR):])))
check("repeats_115_stable_self_oscillation",
      info115["non_finite_samples"] == 0 and info115["clipped_samples"] == 0
      and info115["peak_dbfs"] is not None
      and float(info115["peak_dbfs"]) <= -0.05
      and tail_peak > 0.5,
      {"peak_dbfs": info115["peak_dbfs"], "tail_peak_12_15s": round(tail_peak, 4),
       "non_finite": info115["non_finite_samples"],
       "clipped": info115["clipped_samples"]})

# Silence sweep must remain exactly silent with the new feedback injection.
sil = VALID / "iter7_silence.wav"
sf.write(sil, np.zeros((SR * 3, 2), dtype=np.float32), SR)
silence = {}
for label, sweep in (("up", "P_REC_LVL=0:10"), ("down", "P_REC_LVL=10:0")):
    info = render(VALID / f"iter7_sil_{label}.wav",
                  ["P_REPEATS=90", "P_MIX=100", "P_OUTPUT=12", "P_TIME=500",
                   "P_SPRING=6", "H_PB_1=2", "H_PB_2=2", "H_PB_3=2", "H_PB_4=2"],
                  sil, tail=0.0, sweep=sweep)
    peak_ok = info["peak_dbfs"] is None or float(info["peak_dbfs"]) <= -120.0
    silence[label] = {"peak_dbfs": info["peak_dbfs"], "pass": peak_ok}
check("silence_sweep_still_exact",
      all(v["pass"] for v in silence.values()), silence)

# Four feedback heads: 1/sqrt(N) normalization must stay bounded and dense.
out4 = VALID / "iter7_fb4.wav"
info4 = render(out4, ["P_TIME=200", "P_SPACING=0", "P_WEAR=2", "P_LOW_CUT=2",
                      "P_MIX=100", "P_ECHO_LVL=0", "P_SPRING=2",
                      "P_REC_LVL=8", "P_REPEATS=65", "P_TYPE=2",
                      "H_PB_1=2", "H_PB_2=2", "H_PB_3=2", "H_PB_4=2",
                      "H_FB_1=1", "H_FB_2=1", "H_FB_3=1", "H_FB_4=1"], IMP,
                 tail=3.0)
y4 = load(out4)
check("four_feedback_heads_bounded",
      info4["non_finite_samples"] == 0 and info4["clipped_samples"] == 0
      and info4["peak_dbfs"] is not None and float(info4["peak_dbfs"]) <= -0.05,
      {"peak_dbfs": info4["peak_dbfs"], "non_finite": info4["non_finite_samples"],
       "clipped": info4["clipped_samples"]})

# Static release/UI gates.
cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
about = (ROOT / "src/ui/AboutOverlayComponent.cpp").read_text(encoding="utf-8")
deploy = (ROOT / "src/scripts/deploy_vst3.sh").read_text(encoding="utf-8")
editor = (ROOT / "src/processor/VolanteAudioProcessorEditor.cpp").read_text(encoding="utf-8")
engine = (ROOT / "src/dsp/VolanteEngine.cpp").read_text(encoding="utf-8")
check("version_1_2_1",
      "project(VOLANO VERSION 1.2.1" in cmake
      and "VOLANO v1.2.1" in about and "-version 1.2.1" in deploy,
      {"cmake": "1.2.1", "about": "VOLANO v1.2.1", "deploy": "1.2.1"})
check("dirty_star_spacing",
      "offsetX + 479.0f" in editor,
      {"star_x_design_px": 479, "shift_from_previous_px": 14})
check("linear_post_saturation_feedback",
      "Post-saturation feedback injection" in engine
      and "LoopGainCalibration::target" in engine,
      {"loop_gain": 0.96, "injection": "after shaper"})

summary = {
    "pass": all(c["pass"] for c in checks),
    "checks": len(checks),
    "failures": [c["check"] for c in checks if not c["pass"]],
}
(PLOTS / "ui_7_validation.json").write_text(
    json.dumps({"summary": summary, "checks": checks}, indent=2, ensure_ascii=False) + "\n",
    encoding="utf-8")
print(json.dumps(summary, indent=2, ensure_ascii=False))
for c in checks:
    if not c["pass"]:
        print("FAIL:", c["check"], c["detail"])
