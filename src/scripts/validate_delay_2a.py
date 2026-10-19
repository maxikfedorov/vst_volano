#!/usr/bin/env python3
"""
VolanteClone Iteration 2A - automated delay / modulation validation.

The script renders impulse and sine test signals through `volante_cli` and
checks:

  1. exact 4-head timing for all spacing x speed combinations (<= 1 sample),
  2. decaying feedback comb with H_FB_4 + P_REPEATS = 60 %,
  3. smooth wow/flutter modulation (spectrogram + instantaneous frequency),
  4. smooth P_TIME sweep (no clicks / phase discontinuities),
  5. the C++ 4-point Lagrange kernel at frac == 0 and across 0..1.

Usage:
    .venv/bin/python src/scripts/validate_delay_2a.py
"""

from __future__ import annotations

import json
import math
import subprocess
import sys
from pathlib import Path

import numpy as np
import soundfile as sf
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from scipy.signal import stft
from scipy.ndimage import median_filter

ROOT = Path(__file__).resolve().parents[2]
CLI = ROOT / "build_linux" / "volante_cli"
DATA_IN = ROOT / "data" / "test_inputs"
DATA_OUT = ROOT / "data" / "iteration_2"
PLOTS = ROOT / "reports" / "iter_2A_plots"

SPACING_NAMES = ["even", "triplet", "golden", "silver"]
SPEED_NAMES = ["half", "norm", "double"]
SPEED_SCALES = [2.0, 1.0, 0.5]
RATIOS = [
    [0.250000, 0.500000, 0.750000, 1.000000],
    [0.333333, 0.500000, 0.666667, 1.000000],
    [0.236068, 0.381966, 0.618034, 1.000000],
    [0.292893, 0.414214, 0.707107, 1.000000],
]
P_TIME_MS = 400.0
FEEDBACK_TIME_MS = 200.0
FEEDBACK_AMOUNT = 60.0

# 2A is the linear delay-core regression. Disable the 2B saturation, loop
# filters, spring and oversampling latency so the measured head times remain
# directly comparable with the original 2A report.
NEUTRAL_2A = {
    "P_REC_LVL": 0.0,
    "P_WEAR": 0.0,
    "P_LOW_CUT": 0.0,
    "P_SPRING": 0.0,
    "SYS_OVERSAMPLE": 0,
    "P_ECHO_LVL": 0.0,
    "P_MIX": 100.0,
}


def db(x: float) -> float | None:
    return round(20.0 * math.log10(max(float(x), 1e-15)), 3) if x > 0 else None


def run_cli(output: Path,
            params: dict[str, float],
            *,
            input_file: Path | None = None,
            tail: float = 2.0,
            warmup: float = 0.05,
            sweep: str | None = None) -> dict:
    output.parent.mkdir(parents=True, exist_ok=True)
    args = [
        str(CLI),
        "--input", str(input_file or (DATA_IN / "impulse.wav")),
        "--output", str(output),
        "--bits", "32",
        "--quiet",
        "--tail", f"{tail:g}",
        "--warmup", f"{warmup:g}",
    ]
    for key, value in params.items():
        args += ["--param", f"{key}={value:g}"]
    if sweep:
        args += ["--sweep", sweep]

    result = subprocess.run(args, cwd=ROOT, capture_output=True, text=True)
    if result.returncode != 0:
        raise RuntimeError(f"volante_cli failed for {output.name}:\n{result.stderr}\n{result.stdout}")

    meta = json.loads(result.stdout)
    (PLOTS / f"{output.stem}_cli.json").write_text(
        json.dumps(meta, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    return meta


def read_audio(path: Path) -> tuple[np.ndarray, int]:
    data, sr = sf.read(path, always_2d=True, dtype="float64")
    return data, int(sr)


def impulse_offset(sr: int) -> int:
    data, input_sr = sf.read(DATA_IN / "impulse.wav", always_2d=True, dtype="float64")
    if int(input_sr) != sr:
        raise RuntimeError("impulse.wav sample rate changed")
    return int(np.argmax(np.abs(data[:, 0])))


def peak_near(signal: np.ndarray, expected: float, radius: int = 20) -> tuple[int, float]:
    center = int(round(expected))
    lo = max(0, center - radius)
    hi = min(len(signal), center + radius + 1)
    index = lo + int(np.argmax(signal[lo:hi]))
    return index, float(signal[index])


def timing_tests() -> tuple[list[dict], np.ndarray, dict]:
    offset = impulse_offset(48000)
    rows: list[dict] = []
    impulse_plots: dict[tuple[int, int], np.ndarray] = {}

    for spacing in range(4):
        for speed in range(3):
            output = DATA_OUT / f"timing_{SPACING_NAMES[spacing]}_{SPEED_NAMES[speed]}.wav"
            params = {
                "P_TIME": P_TIME_MS,
                "P_SPACING": spacing,
                "P_SPEED": speed,
                "P_REPEATS": 0.0,
                "P_MECH": 0.0,
                "P_ECHO_LVL": 0.0,
                "SYS_KILL_DRY": 1.0,
                "H_PB_1": 2, "H_PB_2": 2, "H_PB_3": 2, "H_PB_4": 2,
                **NEUTRAL_2A,
            }
            run_cli(output, params, tail=2.0)
            data, sr = read_audio(output)
            signal = np.max(np.abs(data), axis=1)
            impulse_plots[(spacing, speed)] = signal

            for head, ratio in enumerate(RATIOS[spacing], start=1):
                theory_ms = P_TIME_MS * ratio * SPEED_SCALES[speed]
                expected = offset + theory_ms * sr / 1000.0
                measured_index, amplitude = peak_near(signal, expected, radius=20)
                measured_ms = (measured_index - offset) / sr * 1000.0
                error_samples = measured_index - expected
                rows.append({
                    "spacing": spacing,
                    "spacing_name": SPACING_NAMES[spacing],
                    "speed": speed,
                    "speed_name": SPEED_NAMES[speed],
                    "head": head,
                    "theory_ms": round(theory_ms, 6),
                    "measured_ms": round(measured_ms, 6),
                    "error_ms": round(measured_ms - theory_ms, 6),
                    "error_samples": round(float(error_samples), 6),
                    "peak": round(amplitude, 8),
                    "pass": bool(abs(error_samples) <= 1.0),
                })

    summary = {
        "criterion": "abs(error_samples) <= 1.0",
        "all_pass": all(r["pass"] for r in rows),
        "max_abs_error_samples": max(abs(r["error_samples"]) for r in rows),
        "rows": len(rows),
    }
    return rows, impulse_plots, summary


def plot_impulse_responses(impulses: dict[tuple[int, int], np.ndarray], sr: int) -> None:
    offset = impulse_offset(sr)
    fig, axes = plt.subplots(4, 1, figsize=(11, 9), sharex=True)
    t = np.arange(next(iter(impulses.values())).size) / sr
    for spacing, ax in enumerate(axes):
        signal = impulses[(spacing, 1)]
        ax.plot(t, signal, color="#53d8ff", linewidth=0.8)
        for head, ratio in enumerate(RATIOS[spacing], start=1):
            x = (offset + P_TIME_MS * ratio * sr / 1000.0) / sr
            ax.axvline(x, color="#ffb347", linestyle="--", linewidth=0.8)
            ax.text(x, ax.get_ylim()[1] * 0.9 if ax.get_ylim()[1] > 0 else 0.7,
                    f"H{head}", color="#ffb347", fontsize=8, ha="left", va="top")
        ax.set_xlim(0, 0.55)
        ax.set_ylabel("|peak|")
        ax.set_title(f"Spacing = {SPACING_NAMES[spacing].title()} (Norm speed, P_TIME = 400 ms)")
        ax.grid(alpha=0.25)
    axes[-1].set_xlabel("time, s")
    fig.suptitle("VolanteClone 2A - impulse response of the 4-head matrix")
    fig.tight_layout()
    fig.savefig(PLOTS / "impulse_responses_spacing.png", dpi=150)
    plt.close(fig)


def plot_timing_errors(rows: list[dict]) -> None:
    names = [f"{SPACING_NAMES[s]}\n{SPEED_NAMES[v]}" for s in range(4) for v in range(3)]
    matrix = np.zeros((len(names), 4), dtype=float)
    for r in rows:
        row = r["spacing"] * 3 + r["speed"]
        matrix[row, r["head"] - 1] = r["error_samples"]

    fig, ax = plt.subplots(figsize=(8.5, 6.2))
    im = ax.imshow(matrix, cmap="coolwarm", vmin=-1.0, vmax=1.0, aspect="auto")
    ax.set_xticks(range(4), [f"Head {h}" for h in range(1, 5)])
    ax.set_yticks(range(len(names)), names, fontsize=8)
    ax.set_title("Timing error, samples (green = early, red = late)")
    for row in range(len(names)):
        for col in range(4):
            ax.text(col, row, f"{matrix[row, col]:+.2f}", ha="center", va="center", fontsize=8)
    fig.colorbar(im, ax=ax, label="samples")
    fig.tight_layout()
    fig.savefig(PLOTS / "timing_errors.png", dpi=150)
    plt.close(fig)


def feedback_test() -> dict:
    output = DATA_OUT / "feedback_60pct.wav"
    params = {
        "P_TIME": FEEDBACK_TIME_MS,
        "P_SPACING": 0,
        "P_SPEED": 1,
        "P_REPEATS": FEEDBACK_AMOUNT,
        "P_MECH": 0.0,
        "P_ECHO_LVL": 0.0,
        "SYS_KILL_DRY": 1.0,
        "H_PB_1": 0, "H_PB_2": 0, "H_PB_3": 0, "H_PB_4": 2,
        "H_FB_1": 0, "H_FB_2": 0, "H_FB_3": 0, "H_FB_4": 1,
        **NEUTRAL_2A,
    }
    meta = run_cli(output, params, tail=4.0)
    data, sr = read_audio(output)
    signal = np.max(np.abs(data), axis=1)
    offset = impulse_offset(sr)

    repeats = []
    for n in range(1, 10):
        expected = offset + n * FEEDBACK_TIME_MS * sr / 1000.0
        index, amplitude = peak_near(signal, expected, radius=10)
        repeats.append({
            "repeat": n,
            "time_ms": round((index - offset) / sr * 1000.0, 6),
            "peak": amplitude,
            "peak_dbfs": db(amplitude),
        })

    amps = np.array([r["peak"] for r in repeats], dtype=float)
    ratios = amps[1:] / np.maximum(amps[:-1], 1e-12)
    monotonic = bool(np.all(np.diff(amps) < 1e-6))
    no_growth = bool(np.all(ratios < 1.05))
    no_peak_above_first = bool(np.all(amps <= amps[0] * 1.01))

    result = {
        "feedback_percent": FEEDBACK_AMOUNT,
        "theory_ratio": FEEDBACK_AMOUNT / 100.0,
        "measured_ratios": [round(float(x), 5) for x in ratios],
        "monotonic_decay": monotonic,
        "no_explosive_growth": no_growth and no_peak_above_first,
        "repeats": repeats,
        "cli": meta,
    }

    # Safety check above the self-oscillation threshold: the soft limiter must
    # keep the loop bounded and finite even at 110 % repeats.
    high_out = DATA_OUT / "feedback_110pct_limited.wav"
    high_meta = run_cli(high_out, {**params, "P_REPEATS": 110.0}, tail=4.0)
    high_data, _ = read_audio(high_out)
    high_peak = float(np.max(np.abs(high_data)))
    result["high_repeats"] = {
        "feedback_percent": 110.0,
        "peak": round(high_peak, 6),
        "peak_dbfs": db(high_peak),
        "non_finite_samples": high_meta["non_finite_samples"],
        "clipped_samples": high_meta["clipped_samples"],
        "bounded": bool(high_peak <= 1.01 and high_meta["non_finite_samples"] == 0),
    }

    fig, ax = plt.subplots(figsize=(9, 4.5))
    ax.plot([r["repeat"] for r in repeats], amps, "o-", color="#53d8ff", label="measured peak")
    theory = amps[0] * (FEEDBACK_AMOUNT / 100.0) ** np.arange(len(amps))
    ax.plot(np.arange(1, len(amps) + 1), theory, "--", color="#ffb347", label=r"$0.6^{n}$ theory")
    ax.set_yscale("log")
    ax.set_xlabel("feedback repeat index")
    ax.set_ylabel("peak amplitude")
    ax.set_title("VolanteClone 2A - feedback comb (H_FB_4, Repeats = 60 %)")
    ax.grid(alpha=0.3, which="both")
    ax.legend()
    fig.tight_layout()
    fig.savefig(PLOTS / "feedback_decay.png", dpi=150)
    plt.close(fig)

    return result


def spectrogram(signal: np.ndarray, sr: int, lo_hz: float = 800.0, hi_hz: float = 1200.0):
    f, t, z = stft(signal, fs=sr, nperseg=4096, noverlap=3072)
    mask = (f >= lo_hz) & (f <= hi_hz)
    return f, t, z, mask


def zero_crossing_frequency(signal: np.ndarray, sr: int):
    """Full-period frequency from interpolated negative->positive crossings."""
    signs = np.signbit(signal)
    crossings = np.where((signs[:-1]) & (~signs[1:]))[0]
    if len(crossings) < 3:
        return np.array([]), np.array([])

    x0 = signal[crossings]
    x1 = signal[crossings + 1]
    frac = x0 / (x0 - x1)
    times = (crossings + frac) / sr
    freq = 1.0 / np.diff(times)
    return times[:-1], freq


def modulation_test() -> dict:
    output = DATA_OUT / "modulation_wow_flutter.wav"
    params = {
        "P_TIME": 400.0,
        "P_SPACING": 0,
        "P_SPEED": 1,
        "P_REPEATS": 0.0,
        "P_MECH": 5.0,
        "ADV_WOW_DEPTH": 10.0,
        "ADV_WOW_RATE": 0.6,
        "ADV_FLUTTER_DEPTH": 10.0,
        "P_ECHO_LVL": 0.0,
        "SYS_KILL_DRY": 1.0,
        "H_PB_1": 0, "H_PB_2": 0, "H_PB_3": 0, "H_PB_4": 2,
        **NEUTRAL_2A,
    }
    meta = run_cli(output, params, input_file=DATA_IN / "sine_1khz.wav", tail=1.0)
    data, sr = read_audio(output)
    x = data[:, 0]

    f, t, z, mask = spectrogram(x, sr)
    cross_t, cross_f = zero_crossing_frequency(x, sr)
    steady = (cross_t > 0.7) & (cross_t < 3.2)
    freq = cross_f[steady]
    smooth = median_filter(freq, size=5)
    deviation = smooth - smooth.mean()

    max_jump = float(np.max(np.abs(np.diff(x))))
    max_second_diff = float(np.max(np.abs(np.diff(x, 2))))
    result = {
        "mean_hz": round(float(freq.mean()), 4),
        "std_hz": round(float(freq.std()), 4),
        "min_hz": round(float(freq.min()), 4),
        "max_hz": round(float(freq.max()), 4),
        "peak_to_peak_hz": round(float(freq.max() - freq.min()), 4),
        "max_sample_jump": round(max_jump, 6),
        "max_second_difference": round(max_second_diff, 6),
        "modulation_present": bool(freq.std() > 0.5),
        "no_click_threshold": 0.2,
        "no_click_pass": bool(max_jump < 0.2),
        "cli": meta,
    }

    fig, axes = plt.subplots(2, 1, figsize=(11, 7), sharex=True)
    t_plot = t
    ax = axes[0]
    mesh = ax.pcolormesh(t_plot, f[mask], 20 * np.log10(np.abs(z[mask]) + 1e-12),
                         shading="auto", cmap="magma")
    ax.set_ylabel("frequency, Hz")
    ax.set_title("Wow / Flutter - spectrogram around 1 kHz")
    fig.colorbar(mesh, ax=ax, label="dB")
    ax = axes[1]
    ax.plot(cross_t[steady], freq, color="#53d8ff", linewidth=0.7, alpha=0.55, marker=".", markersize=2,
            label="zero-crossing frequency")
    ax.plot(cross_t[steady], smooth, color="#ffb347", linewidth=1.4, label="median filtered")
    ax.set_xlabel("time, s")
    ax.set_ylabel("frequency, Hz")
    ax.set_title("Instantaneous pitch deviation (P_MECH = 5, Wow/Flutter depth = 10)")
    ax.grid(alpha=0.3)
    ax.legend(loc="upper right")
    fig.tight_layout()
    fig.savefig(PLOTS / "wow_flutter_spectrogram.png", dpi=150)
    plt.close(fig)

    return result


def sweep_test() -> dict:
    output = DATA_OUT / "time_sweep_200_800ms.wav"
    params = {
        "P_TIME": 200.0,
        "P_SPACING": 0,
        "P_SPEED": 1,
        "P_REPEATS": 0.0,
        "P_MECH": 0.0,
        "P_ECHO_LVL": 0.0,
        "SYS_KILL_DRY": 1.0,
        "H_PB_1": 0, "H_PB_2": 0, "H_PB_3": 0, "H_PB_4": 2,
        **NEUTRAL_2A,
    }
    meta = run_cli(output, params, input_file=DATA_IN / "sine_1khz.wav",
                   tail=1.5, sweep="P_TIME=200:800")
    data, sr = read_audio(output)
    x = data[:, 0]

    f, t, z, mask = spectrogram(x, sr, lo_hz=700.0, hi_hz=1200.0)
    cross_t, cross_f = zero_crossing_frequency(x, sr)
    steady = (cross_t > 0.5) & (cross_t < 3.6)
    freq = cross_f[steady]
    smooth_freq = median_filter(freq, size=9)
    max_jump = float(np.max(np.abs(np.diff(x))))

    result = {
        "sweep": "P_TIME 200 -> 800 ms over the render",
        "mean_hz": round(float(freq.mean()), 4),
        "std_hz": round(float(freq.std()), 4),
        "median_filtered_std_hz": round(float(smooth_freq.std()), 4),
        "median_filtered_max_jump_hz": round(float(np.max(np.abs(np.diff(smooth_freq)))), 4),
        "min_hz": round(float(freq.min()), 4),
        "max_hz": round(float(freq.max()), 4),
        "max_sample_jump": round(max_jump, 6),
        "no_click_threshold": 0.2,
        "no_click_pass": bool(max_jump < 0.2),
        "cli": meta,
    }

    fig, axes = plt.subplots(2, 1, figsize=(11, 7), sharex=True)
    ax = axes[0]
    mesh = ax.pcolormesh(t, f[mask], 20 * np.log10(np.abs(z[mask]) + 1e-12),
                         shading="auto", cmap="magma")
    ax.set_ylabel("frequency, Hz")
    ax.set_title("P_TIME sweep 200 -> 800 ms - smooth tape pitch glide")
    fig.colorbar(mesh, ax=ax, label="dB")

    ax = axes[1]
    ax.plot(cross_t[steady], freq, color="#53d8ff", linewidth=0.8,
            label="zero-crossing frequency")
    ax.plot(cross_t[steady], median_filter(freq, size=9), color="#ffb347", linewidth=1.4,
            label="median filtered")
    ax.set_xlabel("time, s")
    ax.set_ylabel("frequency, Hz")
    mean_hz = float(np.mean(freq))
    ax.set_ylim(mean_hz - 20.0, mean_hz + 20.0)
    ax.set_title("Linear ramp -> constant Doppler shift; no steps or phase clicks")
    ax.grid(alpha=0.3)
    ax.legend(loc="upper right")
    fig.tight_layout()
    fig.savefig(PLOTS / "time_sweep_glide.png", dpi=150)
    plt.close(fig)

    return result


def mix_and_pan_tests() -> dict:
    offset = impulse_offset(48000)
    base = {
        "P_TIME": 400.0,
        "P_SPACING": 0,
        "P_SPEED": 1,
        "P_REPEATS": 0.0,
        "P_MECH": 0.0,
        "H_PB_1": 0, "H_PB_2": 0, "H_PB_3": 0, "H_PB_4": 2,
        **NEUTRAL_2A,
    }

    # Dry-only path: Echo Level 0 must silence the wet, dry stays at unity.
    dry_out = DATA_OUT / "mix_dry_only.wav"
    run_cli(dry_out, {**base, "P_MIX": 0.0}, tail=0.1)
    dry_data, sr = read_audio(dry_out)
    dry_signal = np.max(np.abs(dry_data), axis=1)
    dry_peak = float(dry_signal[max(0, offset - 4):offset + 5].max())

    # Kill Dry + Echo Level 0 must be silence.
    kill_out = DATA_OUT / "mix_kill_dry_silence.wav"
    run_cli(kill_out, {**base, "P_MIX": 0.0, "P_ECHO_LVL": 0.0,
                       "SYS_KILL_DRY": 1.0}, tail=0.1)
    kill_data, _ = read_audio(kill_out)
    kill_peak = float(np.max(np.abs(kill_data)))

    # Constant-power pan law on Head 4.
    pan_results = {}
    expected = offset + P_TIME_MS * sr / 1000.0
    for pan in (-1.0, 0.0, 1.0):
        name = { -1.0: "left", 0.0: "center", 1.0: "right" }[pan]
        out = DATA_OUT / f"pan_{name}.wav"
        run_cli(out, {**base, "P_TIME": 400.0, "P_ECHO_LVL": 0.0,
                      "SYS_KILL_DRY": 1.0, "H_PAN_4": pan}, tail=0.5)
        data, _ = read_audio(out)
        center = int(round(expected))
        window = slice(max(0, center - 5), min(len(data), center + 6))
        left = float(np.max(np.abs(data[window, 0])))
        right = float(np.max(np.abs(data[window, 1])))
        pan_results[name] = {
            "left": round(left, 6),
            "right": round(right, 6),
            "left_db": db(left),
            "right_db": db(right),
        }

    # Maximum 4 s head delay: P_TIME = 2000 ms at Half speed.
    max_out = DATA_OUT / "max_delay_4s.wav"
    run_cli(max_out, {**base, "P_TIME": 2000.0, "P_SPEED": 0,
                      "P_ECHO_LVL": 0.0, "SYS_KILL_DRY": 1.0}, tail=5.0)
    max_data, _ = read_audio(max_out)
    max_signal = np.max(np.abs(max_data), axis=1)
    max_expected = offset + 4000.0 * sr / 1000.0
    max_index, max_amp = peak_near(max_signal, max_expected, radius=20)
    max_error = float(max_index - max_expected)

    result = {
        "dry_only_peak": round(dry_peak, 6),
        "dry_path_pass": bool(dry_peak > 0.99),
        "kill_dry_peak": round(kill_peak, 9),
        "kill_dry_pass": bool(kill_peak < 1e-6),
        "pan": pan_results,
        "pan_left_pass": bool(pan_results["left"]["left"] > 0.99 and pan_results["left"]["right"] < 1e-5),
        "pan_center_pass": bool(abs(pan_results["center"]["left"] - 0.707107) < 0.01
                                and abs(pan_results["center"]["right"] - 0.707107) < 0.01),
        "pan_right_pass": bool(pan_results["right"]["right"] > 0.99 and pan_results["right"]["left"] < 1e-5),
        "max_delay_expected_ms": 4000.0,
        "max_delay_measured_ms": round((max_index - offset) / sr * 1000.0, 6),
        "max_delay_error_samples": round(max_error, 6),
        "max_delay_peak": round(max_amp, 6),
        "max_delay_pass": bool(abs(max_error) <= 1.0 and max_amp > 0.5),
    }
    result["all_pass"] = bool(result["dry_path_pass"] and result["kill_dry_pass"]
                              and result["pan_left_pass"] and result["pan_center_pass"]
                              and result["pan_right_pass"] and result["max_delay_pass"])
    return result


def lagrange_test() -> dict:
    result = subprocess.run([str(CLI), "--selftest-lagrange"],
                            cwd=ROOT, capture_output=True, text=True, check=True)
    data = json.loads(result.stdout)
    (PLOTS / "lagrange_selftest.json").write_text(
        json.dumps(data, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")

    fracs = np.array([p["frac"] for p in data["coefficients"]])
    coeffs = np.array([p["c"] for p in data["coefficients"]])
    sums = coeffs.sum(axis=1)

    zero = data["zero_frac"]
    result = {
        "zero_frac": zero,
        "zero_is_exact": bool(data["zero_is_exact"]),
        "max_coefficient_sum_error": round(float(np.max(np.abs(sums - 1.0))), 9),
        "coefficients": data["coefficients"],
    }

    fig, ax = plt.subplots(figsize=(8, 4.5))
    for i in range(4):
        ax.plot(fracs, coeffs[:, i], marker="o", markersize=3, label=f"c{i}")
    ax.set_xlabel("fractional delay frac")
    ax.set_ylabel("coefficient")
    ax.set_title("4-point cubic Lagrange kernel (frac = 0 -> [0, 1, 0, 0])")
    ax.grid(alpha=0.3)
    ax.legend(ncol=4)
    fig.tight_layout()
    fig.savefig(PLOTS / "lagrange_coefficients.png", dpi=150)
    plt.close(fig)

    return result


def main() -> int:
    if not CLI.exists():
        print(f"Missing {CLI}; build it with: cmake --build build_linux --target volante_cli -j 4",
              file=sys.stderr)
        return 2

    DATA_OUT.mkdir(parents=True, exist_ok=True)
    PLOTS.mkdir(parents=True, exist_ok=True)

    print("[1/6] Lagrange kernel self-test")
    lagrange = lagrange_test()
    print("      zero_is_exact =", lagrange["zero_is_exact"],
          "| max sum error =", lagrange["max_coefficient_sum_error"])

    print("[2/6] 4-head timing: 4 spacing x 3 speed x 4 heads")
    timing_rows, impulses, timing_summary = timing_tests()
    plot_impulse_responses(impulses, 48000)
    plot_timing_errors(timing_rows)
    print("      all_pass =", timing_summary["all_pass"],
          "| max error =", timing_summary["max_abs_error_samples"], "samples")

    print("[3/6] Dry/wet, Kill Dry, constant-power pan and 4 s buffer")
    mix = mix_and_pan_tests()
    print("      dry =", mix["dry_only_peak"],
          "| pan center L/R =", mix["pan"]["center"]["left"], "/", mix["pan"]["center"]["right"],
          "| 4 s error =", mix["max_delay_error_samples"], "samples")

    print("[4/6] feedback comb (H_FB_4, Repeats = 60 %)")
    feedback = feedback_test()
    print("      measured ratios =", feedback["measured_ratios"],
          "| no explosion =", feedback["no_explosive_growth"])

    print("[5/6] Wow/Flutter modulation")
    modulation = modulation_test()
    print("      pitch std =", modulation["std_hz"], "Hz | no clicks =", modulation["no_click_pass"])

    print("[6/6] P_TIME sweep 200 -> 800 ms")
    sweep = sweep_test()
    print("      max sample jump =", sweep["max_sample_jump"],
          "| no clicks =", sweep["no_click_pass"])

    summary = {
        "iteration": "2A",
        "criterion_timing_samples": 1.0,
        "timing": timing_summary,
        "mix_and_pan": mix,
        "feedback": feedback,
        "modulation": modulation,
        "sweep": sweep,
        "lagrange": lagrange,
        "all_pass": bool(timing_summary["all_pass"]
                         and mix["all_pass"]
                         and feedback["no_explosive_growth"]
                         and feedback["high_repeats"]["bounded"]
                         and modulation["no_click_pass"]
                         and sweep["no_click_pass"]
                         and lagrange["zero_is_exact"]),
    }

    (PLOTS / "timing_results.json").write_text(
        json.dumps({"summary": timing_summary, "rows": timing_rows}, indent=2, ensure_ascii=False) + "\n",
        encoding="utf-8")
    (PLOTS / "validation_summary.json").write_text(
        json.dumps(summary, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")

    print("\nALL PASS =", summary["all_pass"])
    print("Timing:", PLOTS / "timing_results.json")
    print("Summary:", PLOTS / "validation_summary.json")
    return 0 if summary["all_pass"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
