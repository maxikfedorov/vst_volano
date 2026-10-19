#!/usr/bin/env python3
"""
VolanteClone Iteration 2B - MVP validation.

Covers:
  1. saturation harmonics for Studio / Drum / Tape at Rec Level 2/5/8,
     DC blocker and 1x-vs-4x aliasing;
  2. progressive loop aging (Wear + Low Cut) on a two-tone burst;
  3. P_SPRING Warm Cloud density and FS_FAV infinite-hold stability;
  4. three musical guitar presets;
  5. CPU / RTF summary.

Usage:
    .venv/bin/python src/scripts/validate_mvp_2b.py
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
from scipy.signal import welch

ROOT = Path(__file__).resolve().parents[2]
CLI = ROOT / "build_linux" / "volante_cli"
DATA_IN = ROOT / "data" / "test_inputs"
DATA_OUT = ROOT / "data" / "iteration_2"
VAL = DATA_OUT / "validation"
PLOTS = ROOT / "reports" / "iter_2B_plots"

TYPE_NAMES = ["Studio", "Drum", "Tape"]
LEVELS = [2, 5, 8]
HARMONIC_TYPES = 10


def db(x: float) -> float | None:
    return round(20.0 * math.log10(max(float(x), 1e-15)), 3) if x > 0 else None


def run_cli(output: Path,
            params: dict[str, float],
            *,
            input_file: Path | None = None,
            tail: float = 0.2,
            warmup: float = 0.05) -> dict:
    output.parent.mkdir(parents=True, exist_ok=True)
    args = [
        str(CLI),
        "--input", str(input_file or (DATA_IN / "sine_1khz.wav")),
        "--output", str(output),
        "--bits", "32",
        "--quiet",
        "--tail", f"{tail:g}",
        "--warmup", f"{warmup:g}",
    ]
    for key, value in params.items():
        args += ["--param", f"{key}={value:g}"]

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


def spectrum(signal: np.ndarray, sr: int):
    window = np.hanning(len(signal))
    mag = np.abs(np.fft.rfft(signal * window))
    freq = np.fft.rfftfreq(len(signal), 1.0 / sr)
    return freq, mag


def amplitude_at(freq: np.ndarray, mag: np.ndarray, target: float, radius_bins: int = 3) -> float:
    center = int(np.argmin(np.abs(freq - target)))
    lo = max(0, center - radius_bins)
    hi = min(len(mag), center + radius_bins + 1)
    return float(mag[lo:hi].max())


def harmonic_metrics(signal: np.ndarray, sr: int, f0: float) -> dict:
    mean = float(np.mean(signal))
    centered = signal - mean
    freq, mag = spectrum(centered, sr)
    harmonics = [amplitude_at(freq, mag, f0 * k) for k in range(1, HARMONIC_TYPES + 1)]
    h1 = max(harmonics[0], 1e-20)
    thd = math.sqrt(sum(h * h for h in harmonics[1:])) / h1
    even = math.sqrt(harmonics[1] ** 2 + harmonics[3] ** 2 + harmonics[5] ** 2) / h1

    return {
        "dc_offset": round(mean, 9),
        "h1": harmonics[0],
        "h2_relative_db": round(20.0 * math.log10(max(harmonics[1], 1e-20) / h1), 3),
        "h3_relative_db": round(20.0 * math.log10(max(harmonics[2], 1e-20) / h1), 3),
        "h4_relative_db": round(20.0 * math.log10(max(harmonics[3], 1e-20) / h1), 3),
        "thd_percent": round(thd * 100.0, 3),
        "even_percent": round(even * 100.0, 3),
        "harmonics": [round(h, 9) for h in harmonics],
    }


def saturation_params(level: int, sat_type: int, oversample: int = 2) -> dict:
    return {
        "P_TIME": 100.0,
        "P_SPACING": 0,
        "P_SPEED": 1,
        "P_REPEATS": 0.0,
        "P_MECH": 0.0,
        "P_ECHO_LVL": 0.0,
        "P_MIX": 100.0,
        "P_SPRING": 0.0,
        "P_WEAR": 0.0,
        "P_LOW_CUT": 0.0,
        "SYS_KILL_DRY": 1.0,
        "H_PB_1": 0, "H_PB_2": 0, "H_PB_3": 0, "H_PB_4": 2,
        "P_TYPE": sat_type,
        "P_REC_LVL": level,
        "SYS_OVERSAMPLE": oversample,
    }


def saturation_tests() -> tuple[list[dict], dict]:
    rows: list[dict] = []
    spectra: dict[tuple[str, int, int], tuple[np.ndarray, np.ndarray]] = {}

    for sine_name, f0 in (("sine_100hz", 100.0), ("sine_1khz", 1000.0)):
        for sat_type in range(3):
            for level in LEVELS:
                output = VAL / f"sat_{sine_name}_type{sat_type}_rec{level}.wav"
                meta = run_cli(output, saturation_params(level, sat_type),
                               input_file=DATA_IN / f"{sine_name}.wav", tail=0.2)
                data, sr = read_audio(output)
                segment = data[int(0.5 * sr):int(2.5 * sr), 0]
                m = harmonic_metrics(segment, sr, f0)
                m.update({
                    "sine": sine_name,
                    "frequency_hz": f0,
                    "type": sat_type,
                    "type_name": TYPE_NAMES[sat_type],
                    "rec_level": level,
                    "cli": meta,
                })
                rows.append(m)
                spectra[(sine_name, sat_type, level)] = welch(
                    segment - np.mean(segment), sr, nperseg=8192, noverlap=4096)

    # Panels: one per type, one line per Rec Level.
    for sine_name, f0, xmax in (("sine_100hz", 100.0, 1600.0),
                                ("sine_1khz", 1000.0, 12000.0)):
        fig, axes = plt.subplots(3, 1, figsize=(10, 9), sharex=True)
        for sat_type, ax in enumerate(axes):
            for level in LEVELS:
                freq, mag = spectra[(sine_name, sat_type, level)]
                ax.plot(freq, 10 * np.log10(mag + 1e-30), linewidth=0.8,
                        label=f"Rec {level}")
            ax.set_xlim(0, xmax)
            ax.set_ylim(-130, 10)
            ax.set_ylabel("dB")
            ax.set_title(f"{TYPE_NAMES[sat_type]}")
            ax.grid(alpha=0.25)
            ax.legend(loc="upper right", fontsize=8)
        axes[-1].set_xlabel("frequency, Hz")
        fig.suptitle(f"Saturation spectra - {sine_name} (4x oversampling)")
        fig.tight_layout()
        fig.savefig(PLOTS / f"saturation_spectra_{sine_name}.png", dpi=150)
        plt.close(fig)

    # THD and 2nd-harmonic comparison.
    fig, axes = plt.subplots(2, 1, figsize=(9, 7), sharex=True)
    for sine_name, ax in zip(("sine_100hz", "sine_1khz"), axes):
        for sat_type in range(3):
            ys = [next(r for r in rows if r["sine"] == sine_name
                       and r["type"] == sat_type and r["rec_level"] == level)["thd_percent"]
                  for level in LEVELS]
            ax.plot(LEVELS, ys, "o-", label=TYPE_NAMES[sat_type])
        ax.set_ylabel("THD, %")
        ax.set_title(f"THD - {sine_name}")
        ax.grid(alpha=0.3)
        ax.legend()
    axes[-1].set_xlabel("Rec Level")
    fig.tight_layout()
    fig.savefig(PLOTS / "saturation_thd.png", dpi=150)
    plt.close(fig)

    fig, axes = plt.subplots(2, 1, figsize=(9, 7), sharex=True)
    for sine_name, ax in zip(("sine_100hz", "sine_1khz"), axes):
        for sat_type in range(3):
            ys = [next(r for r in rows if r["sine"] == sine_name
                       and r["type"] == sat_type and r["rec_level"] == level)["h2_relative_db"]
                  for level in LEVELS]
            ax.plot(LEVELS, ys, "o-", label=TYPE_NAMES[sat_type])
        ax.set_ylabel("2nd harmonic, dB")
        ax.set_title(f"Even harmonics (2f) - {sine_name}")
        ax.grid(alpha=0.3)
        ax.legend()
    axes[-1].set_xlabel("Rec Level")
    fig.tight_layout()
    fig.savefig(PLOTS / "saturation_even_h2.png", dpi=150)
    plt.close(fig)

    all_dc_ok = all(abs(r["dc_offset"]) < 1e-4 for r in rows)
    all_h2 = all(r["h2_relative_db"] > -40.0 for r in rows)
    return rows, {"all_dc_ok": all_dc_ok, "all_second_harmonic": all_h2, "rows": len(rows)}


def oversampling_test() -> dict:
    rows = []
    for name, index in (("1x", 0), ("2x", 1), ("4x", 2), ("8x", 3)):
        output = VAL / f"oversampling_{name}.wav"
        meta = run_cli(output, saturation_params(8, 2, index),
                       input_file=DATA_IN / "sine_1khz.wav", tail=0.2)
        rows.append({
            "factor": name,
            "parameter_index": index,
            "latency_samples": meta["latency_samples"],
            "render_ms": meta["render_ms"],
            "realtime_factor": meta["realtime_factor"],
            "non_finite": meta["non_finite_samples"],
            "peak_dbfs": meta["peak_dbfs"],
        })

    latencies = [r["latency_samples"] for r in rows]
    result = {
        "rows": rows,
        "latencies_increasing": bool(all(b >= a for a, b in zip(latencies, latencies[1:]))),
        "pass": bool(all(r["non_finite"] == 0 for r in rows)
                     and all(b >= a for a, b in zip(latencies, latencies[1:]))),
    }

    fig, ax = plt.subplots(figsize=(8, 4.4))
    ax.plot([r["factor"] for r in rows], [r["latency_samples"] for r in rows], "o-",
            label="reported latency, samples")
    ax.set_xlabel("oversampling")
    ax.set_ylabel("latency, samples")
    ax.set_title("Oversampling latency reporting")
    ax.grid(alpha=0.3)
    ax.legend()
    fig.tight_layout()
    fig.savefig(PLOTS / "oversampling_latency.png", dpi=150)
    plt.close(fig)

    return result


def make_alias_tone(path: Path) -> None:
    sr = 48000
    t = np.arange(3 * sr) / sr
    x = 0.5 * np.sin(2 * np.pi * 7000.0 * t)
    sf.write(path, x.astype(np.float32), sr, subtype="FLOAT")


def aliasing_test() -> dict:
    tone = VAL / "aliasing_7khz_input.wav"
    make_alias_tone(tone)

    params = {
        "P_TIME": 100.0,
        "P_SPACING": 0,
        "P_SPEED": 1,
        "P_REPEATS": 0.0,
        "P_MECH": 0.0,
        "P_ECHO_LVL": 0.0,
        "P_MIX": 100.0,
        "P_SPRING": 0.0,
        "P_WEAR": 0.0,
        "P_LOW_CUT": 0.0,
        "SYS_KILL_DRY": 1.0,
        "H_PB_1": 0, "H_PB_2": 0, "H_PB_3": 0, "H_PB_4": 2,
        "P_TYPE": 1,
        "P_REC_LVL": 10.0,
        "ADV_FIZZ_TAME": 16000.0,
    }

    out_1x = VAL / "aliasing_1x.wav"
    out_4x = VAL / "aliasing_4x.wav"
    meta_1x = run_cli(out_1x, {**params, "SYS_OVERSAMPLE": 0}, input_file=tone, tail=0.2)
    meta_4x = run_cli(out_4x, {**params, "SYS_OVERSAMPLE": 2}, input_file=tone, tail=0.2)

    results = {}
    for name, path, meta in (("1x", out_1x, meta_1x), ("4x", out_4x, meta_4x)):
        data, sr = read_audio(path)
        x = data[int(0.5 * sr):int(2.5 * sr), 0]
        freq, power = welch(x, sr, nperseg=8192, noverlap=4096)
        mag = np.sqrt(power)

        # Remove the 7 kHz fundamental and its first two harmonics. Everything
        # else in 100 Hz..20 kHz is alias / non-harmonic residue.
        harmonic_mask = np.ones_like(freq, dtype=bool)
        for h in (7000.0, 14000.0, 21000.0):
            harmonic_mask &= np.abs(freq - h) > 50.0

        band = (freq > 100.0) & (freq < 20000.0)
        alias = float(power[harmonic_mask & band].sum())
        total = float(power[band].sum())
        results[name] = {
            "alias_ratio": alias / max(total, 1e-30),
            "alias_db": round(10.0 * math.log10(max(alias / max(total, 1e-30), 1e-30)), 3),
            "latency_samples": meta["latency_samples"],
            "freq": freq,
            "mag": mag,
        }

    improvement = results["1x"]["alias_db"] - results["4x"]["alias_db"]

    fig, ax = plt.subplots(figsize=(10, 4.6))
    for name, colour in (("1x", "#ff7b7b"), ("4x", "#53d8ff")):
        ax.plot(results[name]["freq"], 10 * np.log10(results[name]["mag"] ** 2 + 1e-30),
                color=colour, linewidth=0.8,
                label=f"{name}: alias {results[name]['alias_db']:.1f} dB")
    ax.set_xlim(0, 24000)
    ax.set_ylim(-150, 5)
    ax.set_xlabel("frequency, Hz")
    ax.set_ylabel("dB")
    ax.set_title("Saturation aliasing stress tone: 7 kHz, Drum, Rec 10 (1x vs 4x)")
    ax.grid(alpha=0.25)
    ax.legend()
    fig.tight_layout()
    fig.savefig(PLOTS / "aliasing_4x_vs_1x.png", dpi=150)
    plt.close(fig)

    return {
        "test_tone_hz": 7000.0,
        "alias_1x_db": results["1x"]["alias_db"],
        "alias_4x_db": results["4x"]["alias_db"],
        "improvement_db": round(improvement, 3),
        "latency_1x": results["1x"]["latency_samples"],
        "latency_4x": results["4x"]["latency_samples"],
        "pass": bool(improvement > 10.0),
    }


def make_two_tone_burst(path: Path) -> None:
    sr = 48000
    n = int(0.10 * sr)
    t = np.arange(n) / sr
    x = 0.25 * np.sin(2 * np.pi * 60.0 * t) + 0.25 * np.sin(2 * np.pi * 5000.0 * t)
    x *= np.hanning(n)
    sf.write(path, x.astype(np.float32), sr, subtype="FLOAT")


def loop_aging_test() -> dict:
    burst = VAL / "aging_twotone_input.wav"
    make_two_tone_burst(burst)

    params = {
        "P_TIME": 200.0,
        "P_SPACING": 0,
        "P_SPEED": 1,
        "P_REPEATS": 75.0,
        "P_MECH": 0.0,
        "P_ECHO_LVL": 0.0,
        "P_MIX": 100.0,
        "P_SPRING": 0.0,
        "P_WEAR": 6.0,
        "P_LOW_CUT": 5.0,
        "SYS_KILL_DRY": 1.0,
        "H_PB_1": 0, "H_PB_2": 0, "H_PB_3": 0, "H_PB_4": 2,
        "H_FB_1": 0, "H_FB_2": 0, "H_FB_3": 0, "H_FB_4": 1,
        "P_TYPE": 2,
        "P_REC_LVL": 5.0,
        "SYS_OVERSAMPLE": 2,
    }

    output = VAL / "loop_aging_twotone.wav"
    meta = run_cli(output, params, input_file=burst, tail=4.0)
    data, sr = read_audio(output)
    signal = np.max(np.abs(data), axis=1)
    latency = int(meta["latency_samples"])
    interval = 200.0 * sr / 1000.0 + latency

    repeats = []
    spectra = []
    for n in range(1, 5):
        start = int(round(n * interval))
        end = min(len(signal), start + int(0.18 * sr))
        segment = signal[start:end]
        if len(segment) < 256:
            break
        freq, mag = spectrum(segment - np.mean(segment), sr)
        a60 = amplitude_at(freq, mag, 60.0, radius_bins=4)
        a5k = amplitude_at(freq, mag, 5000.0, radius_bins=4)
        repeats.append({
            "repeat": n,
            "start_ms": round(start / sr * 1000.0, 3),
            "amp_60hz": a60,
            "amp_5khz": a5k,
            "amp_60hz_db": db(a60),
            "amp_5khz_db": db(a5k),
        })
        spectra.append(welch(segment - np.mean(segment), sr, nperseg=8192, noverlap=4096))

    a60 = np.array([r["amp_60hz"] for r in repeats])
    a5k = np.array([r["amp_5khz"] for r in repeats])
    rel60 = 20 * np.log10(a60 / max(a60[0], 1e-20) + 1e-20)
    rel5k = 20 * np.log10(a5k / max(a5k[0], 1e-20) + 1e-20)

    fig, axes = plt.subplots(2, 1, figsize=(10, 8))
    ax = axes[0]
    for idx, (freq, mag) in enumerate(spectra, start=1):
        ax.plot(freq, 10 * np.log10(mag + 1e-30), linewidth=0.8, label=f"repeat {idx}")
    ax.axvline(60, color="#ffb347", linestyle="--", linewidth=0.8)
    ax.axvline(5000, color="#ff7b7b", linestyle="--", linewidth=0.8)
    ax.set_xlim(0, 8000)
    ax.set_ylim(-130, 0)
    ax.set_xlabel("frequency, Hz")
    ax.set_ylabel("dB")
    ax.set_title("Loop aging - two-tone burst, Repeats 75 %, Wear 6, Low Cut 5")
    ax.grid(alpha=0.25)
    ax.legend(fontsize=8)

    ax = axes[1]
    ax.plot(range(1, len(repeats) + 1), rel60, "o-", label="60 Hz (sub-bass)")
    ax.plot(range(1, len(repeats) + 1), rel5k, "s-", label="5 kHz (highs)")
    ax.set_xlabel("repeat")
    ax.set_ylabel("level relative to repeat 1, dB")
    ax.set_title("Progressive magnetic aging")
    ax.grid(alpha=0.3)
    ax.legend()
    fig.tight_layout()
    fig.savefig(PLOTS / "loop_aging.png", dpi=150)
    plt.close(fig)

    high_decreases = bool(len(a5k) >= 3 and a5k[-1] < a5k[0] * 0.5)
    low_decreases = bool(len(a60) >= 3 and a60[-1] < a60[0])
    return {
        "repeats": repeats,
        "amplitude_60hz_rel_db": [round(float(x), 3) for x in rel60],
        "amplitude_5khz_rel_db": [round(float(x), 3) for x in rel5k],
        "highs_decrease": high_decreases,
        "sub_bass_decreases": low_decreases,
        "cli": meta,
        "pass": bool(high_decreases and low_decreases),
    }


def make_noise_burst(path: Path) -> None:
    sr = 48000
    n = int(0.25 * sr)
    rng = np.random.default_rng(0xB15E)
    x = rng.standard_normal(n) * 0.22
    x *= np.hanning(n)
    sf.write(path, x.astype(np.float32), sr, subtype="FLOAT")


def spring_test() -> dict:
    burst = VAL / "spring_burst_input.wav"
    make_noise_burst(burst)

    base = {
        "P_TIME": 150.0,
        "P_SPACING": 0,
        "P_SPEED": 1,
        "P_REPEATS": 0.0,
        "P_MECH": 0.0,
        "P_ECHO_LVL": 0.0, "P_MIX": 100.0,
        "P_WEAR": 0.0,
        "P_LOW_CUT": 0.0,
        "SYS_KILL_DRY": 1.0,
        "H_PB_1": 0, "H_PB_2": 0, "H_PB_3": 0, "H_PB_4": 2,
        "P_TYPE": 0,
        "P_REC_LVL": 0.0,
        "SYS_OVERSAMPLE": 2,
    }

    results = {}
    envelopes = {}
    for amount in (0.0, 7.0):
        output = VAL / f"spring_{int(amount)}.wav"
        meta = run_cli(output, {**base, "P_SPRING": amount}, input_file=burst, tail=4.0)
        data, sr = read_audio(output)
        signal = np.max(np.abs(data), axis=1)
        win = int(0.05 * sr)
        env = np.array([np.sqrt(np.mean(signal[i:i + win] ** 2))
                        for i in range(0, len(signal) - win, win)])
        tail = env[int(0.5 / 0.05):int(2.5 / 0.05)]
        results[str(int(amount))] = {
            "tail_rms_05_25": float(np.sqrt(np.mean(tail * tail))),
            "peak": float(np.max(np.abs(data))),
            "non_finite": meta["non_finite_samples"],
            "latency": meta["latency_samples"],
        }
        envelopes[int(amount)] = env

    fig, ax = plt.subplots(figsize=(10, 4.6))
    for amount, env in envelopes.items():
        t = np.arange(len(env)) * 0.05
        ax.plot(t, env, label=f"P_SPRING = {amount}")
    ax.set_yscale("log")
    ax.set_ylim(1e-7, 1.0)
    ax.set_xlabel("time, s")
    ax.set_ylabel("RMS envelope")
    ax.set_title("Warm Cloud tail (noise burst, 0 vs 7)")
    ax.grid(alpha=0.3, which="both")
    ax.legend()
    fig.tight_layout()
    fig.savefig(PLOTS / "spring_tail.png", dpi=150)
    plt.close(fig)

    tail0 = results["0"]["tail_rms_05_25"]
    tail7 = results["7"]["tail_rms_05_25"]
    return {
        "spring_0_tail_rms": tail0,
        "spring_7_tail_rms": tail7,
        "tail_ratio": tail7 / max(tail0, 1e-12),
        "spring_7_peak": results["7"]["peak"],
        "spring_7_non_finite": results["7"]["non_finite"],
        "pass": bool(tail7 > max(tail0 * 10.0, 1e-4) and results["7"]["non_finite"] == 0),
    }


def hold_test() -> dict:
    base = {
        "P_TIME": 200.0,
        "P_SPACING": 0,
        "P_SPEED": 1,
        "P_REPEATS": 50.0,
        "P_MECH": 0.0,
        "P_ECHO_LVL": 0.0, "P_MIX": 100.0,
        "P_WEAR": 4.0,
        "P_LOW_CUT": 2.0,
        "SYS_KILL_DRY": 1.0,
        "H_PB_1": 0, "H_PB_2": 0, "H_PB_3": 0, "H_PB_4": 2,
        "H_FB_1": 0, "H_FB_2": 0, "H_FB_3": 0, "H_FB_4": 1,
        "P_TYPE": 2,
        "P_REC_LVL": 5.0,
        "SYS_OVERSAMPLE": 2,
    }

    out_hold = VAL / "hold_infinite.wav"
    meta_hold = run_cli(out_hold, {**base, "FS_FAV": 1}, tail=16.0)
    data, sr = read_audio(out_hold)
    x = data[:, 0]
    win = 2 * sr
    rms = np.array([np.sqrt(np.mean(x[i:i + win] ** 2))
                    for i in range(0, len(x) - win, win)])
    last = rms[-4:]
    stable = float(last.std() / max(last.mean(), 1e-12))
    peak = float(np.max(np.abs(data)))

    out_decay = VAL / "hold_off_decay.wav"
    run_cli(out_decay, {**base, "FS_FAV": 0}, tail=6.0)
    data_d, _ = read_audio(out_decay)
    xd = data_d[:, 0]
    rms_d = np.array([np.sqrt(np.mean(xd[i:i + win] ** 2))
                      for i in range(0, len(xd) - win, win)])

    fig, ax = plt.subplots(figsize=(10, 4.6))
    ax.plot(np.arange(1, len(rms) + 1) * 2.0, rms, "o-", label="FS_FAV on")
    ax.plot(np.arange(1, len(rms_d) + 1) * 2.0, rms_d, "s--", label="FS_FAV off")
    ax.set_yscale("log")
    ax.set_ylim(1e-5, 1.0)
    ax.set_xlabel("time, s")
    ax.set_ylabel("RMS per 2 s")
    ax.set_title("FS_FAV infinite hold vs normal decay")
    ax.grid(alpha=0.3, which="both")
    ax.legend()
    fig.tight_layout()
    fig.savefig(PLOTS / "hold_infinite.png", dpi=150)
    plt.close(fig)

    return {
        "rms_per_2s": [round(float(v), 6) for v in rms],
        "last4_std_over_mean": round(stable, 6),
        "peak": round(peak, 6),
        "non_finite": meta_hold["non_finite_samples"],
        "clipped": meta_hold["clipped_samples"],
        "fs_fav_off_rms": [round(float(v), 6) for v in rms_d],
        "pass": bool(stable < 0.15 and peak <= 1.01 and meta_hold["non_finite_samples"] == 0),
    }


def fs_on_test() -> dict:
    base = {
        "P_TIME": 200.0,
        "P_SPACING": 0,
        "P_SPEED": 1,
        "P_REPEATS": 60.0,
        "P_MECH": 0.0,
        "P_ECHO_LVL": 0.0, "P_MIX": 100.0,
        "P_WEAR": 4.0,
        "P_LOW_CUT": 2.0,
        "H_PB_1": 0, "H_PB_2": 0, "H_PB_3": 0, "H_PB_4": 2,
        "H_FB_1": 0, "H_FB_2": 0, "H_FB_3": 0, "H_FB_4": 1,
        "P_TYPE": 2,
        "P_REC_LVL": 5.0,
        "SYS_OVERSAMPLE": 2,
    }
    offset = int(np.argmax(np.abs(sf.read(DATA_IN / "impulse.wav", always_2d=True)[0][:, 0])))

    out_dry = VAL / "fs_on_off_dry.wav"
    run_cli(out_dry, {**base, "FS_ON": 0, "SYS_KILL_DRY": 0, "P_MIX": 0.0},
            input_file=DATA_IN / "impulse.wav", tail=0.5, warmup=0.2)
    dry_data, _ = read_audio(out_dry)
    dry_signal = np.max(np.abs(dry_data), axis=1)
    dry_peak = float(dry_signal[offset - 3:offset + 4].max())

    out_silence = VAL / "fs_on_off_wet_silence.wav"
    run_cli(out_silence, {**base, "FS_ON": 0, "SYS_KILL_DRY": 1, "P_MIX": 100.0},
            input_file=DATA_IN / "impulse.wav", tail=1.0, warmup=0.2)
    sil_data, _ = read_audio(out_silence)
    silence_peak = float(np.max(np.abs(sil_data)))

    out_on = VAL / "fs_on_on_wet.wav"
    run_cli(out_on, {**base, "FS_ON": 1, "SYS_KILL_DRY": 1, "P_MIX": 100.0},
            input_file=DATA_IN / "impulse.wav", tail=1.0, warmup=0.2)
    on_data, _ = read_audio(out_on)
    on_peak = float(np.max(np.abs(on_data)))

    return {
        "off_dry_peak": round(dry_peak, 6),
        "off_wet_silence_peak": round(silence_peak, 9),
        "on_wet_peak": round(on_peak, 6),
        "pass": bool(abs(dry_peak - 1.0) < 0.01 and silence_peak < 1e-6 and on_peak > 0.01),
    }


def tap_tempo_test() -> dict:
    tool = ROOT / "build_linux" / "volante_ui_snapshot"
    if not tool.exists():
        return {"pass": False, "error": "volante_ui_snapshot not built"}

    result = subprocess.run([str(tool), "--tap-test"], cwd=ROOT,
                            capture_output=True, text=True)
    if result.returncode != 0:
        return {"pass": False, "error": result.stderr.strip()}

    data = json.loads(result.stdout)
    (PLOTS / "tap_tempo_test.json").write_text(
        json.dumps(data, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    return data


def guitar_presets() -> dict:
    presets = {
        "mvp_guitar_warm_tape.wav": {
            "P_TIME": 500.0, "P_SPACING": 2, "P_SPEED": 1, "P_TYPE": 2,
            "P_REC_LVL": 5.5, "P_WEAR": 5.0, "P_MECH": 4.0, "P_SPRING": 3.5,
            "P_REPEATS": 55.0, "P_ECHO_LVL": 0.0, "P_MIX": 50.0, "P_LOW_CUT": 3.0,
            "H_PB_1": 2, "H_PB_2": 2, "H_PB_3": 2, "H_PB_4": 2,
            "H_FB_4": 1, "SYS_OVERSAMPLE": 2,
        },
        "mvp_guitar_fat_drum.wav": {
            "P_TIME": 350.0, "P_SPACING": 0, "P_SPEED": 1, "P_TYPE": 1,
            "P_REC_LVL": 7.5, "P_WEAR": 6.0, "P_MECH": 3.0, "P_SPRING": 1.5,
            "P_REPEATS": 60.0, "P_ECHO_LVL": 0.0, "P_MIX": 50.0, "P_LOW_CUT": 4.0,
            "H_PB_1": 2, "H_PB_2": 2, "H_PB_3": 2, "H_PB_4": 2,
            "H_FB_4": 1, "SYS_OVERSAMPLE": 2,
        },
        "mvp_guitar_ambient_cloud.wav": {
            "P_TIME": 600.0, "P_SPACING": 3, "P_SPEED": 0, "P_TYPE": 0,
            "P_REC_LVL": 3.0, "P_WEAR": 4.0, "P_MECH": 5.0, "P_SPRING": 7.0,
            "P_REPEATS": 80.0, "P_ECHO_LVL": -3.0, "P_MIX": 55.0, "P_LOW_CUT": 2.0,
            "H_PB_1": 2, "H_PB_2": 2, "H_PB_3": 2, "H_PB_4": 2,
            "H_FB_3": 1, "H_FB_4": 1, "SYS_OVERSAMPLE": 2,
        },
    }

    results = {}
    for filename, params in presets.items():
        output = DATA_OUT / filename
        meta = run_cli(output, params, input_file=DATA_IN / "dry_guitar_riff.wav", tail=4.0)
        results[filename] = {
            "peak_dbfs": meta["peak_dbfs"],
            "rms_dbfs": meta["rms_dbfs"],
            "render_ms": meta["render_ms"],
            "realtime_factor": meta["realtime_factor"],
            "latency_samples": meta["latency_samples"],
            "non_finite": meta["non_finite_samples"],
            "clipped": meta["clipped_samples"],
        }

    result = {
        "presets": results,
        "pass": all(v["non_finite"] == 0 and v["clipped"] == 0 for v in results.values()),
    }
    return result


def main() -> int:
    if not CLI.exists():
        print(f"Missing {CLI}; build volante_cli first", file=sys.stderr)
        return 2

    DATA_OUT.mkdir(parents=True, exist_ok=True)
    VAL.mkdir(parents=True, exist_ok=True)
    PLOTS.mkdir(parents=True, exist_ok=True)

    print("[1/6] Saturation harmonics / DC / even harmonics")
    sat_rows, sat_summary = saturation_tests()
    print("      rows =", sat_summary["rows"],
          "| DC < 1e-4 =", sat_summary["all_dc_ok"],
          "| 2nd harmonic present =", sat_summary["all_second_harmonic"])

    print("[2/6] Oversampling latency 1x / 2x / 4x / 8x")
    oversampling = oversampling_test()
    print("      latencies =", [r["latency_samples"] for r in oversampling["rows"]],
          "| non-finite =", [r["non_finite"] for r in oversampling["rows"]])

    print("[3/6] Aliasing 1x vs 4x")
    aliasing = aliasing_test()
    print("      1x =", aliasing["alias_1x_db"], "dB | 4x =", aliasing["alias_4x_db"],
          "dB | improvement =", aliasing["improvement_db"], "dB")

    print("[4/6] Progressive loop aging")
    aging = loop_aging_test()
    print("      5 kHz rel =", aging["amplitude_5khz_rel_db"],
          "| 60 Hz rel =", aging["amplitude_60hz_rel_db"])

    print("[5/6] Warm Cloud and FS_FAV")
    spring = spring_test()
    hold = hold_test()
    fs_on = fs_on_test()
    tap = tap_tempo_test()
    print("      spring tail ratio =", round(spring["tail_ratio"], 1),
          "| hold stable =", hold["last4_std_over_mean"], "| peak =", hold["peak"])
    print("      FS_ON dry/wet =", fs_on["off_dry_peak"], "/", fs_on["off_wet_silence_peak"],
          "| FS_TAP pass =", tap.get("pass", False))

    print("[6/6] Three musical guitar presets")
    guitars = guitar_presets()
    for name, info in guitars["presets"].items():
        print("     ", name, info["peak_dbfs"], "dBFS, clipped", info["clipped"])

    all_pass = bool(sat_summary["all_dc_ok"] and sat_summary["all_second_harmonic"]
                    and oversampling["pass"]
                    and aliasing["pass"] and aging["pass"]
                    and spring["pass"] and hold["pass"] and fs_on["pass"]
                    and tap.get("pass", False) and guitars["pass"])

    summary = {
        "iteration": "2B",
        "saturation": {"summary": sat_summary, "rows": sat_rows},
        "oversampling": oversampling,
        "aliasing": aliasing,
        "loop_aging": aging,
        "spring": spring,
        "hold": hold,
        "fs_on": fs_on,
        "tap_tempo": tap,
        "guitars": guitars,
        "all_pass": all_pass,
    }
    (PLOTS / "validation_summary.json").write_text(
        json.dumps(summary, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")

    print("\nALL PASS =", all_pass)
    print("Summary:", PLOTS / "validation_summary.json")
    return 0 if all_pass else 1


if __name__ == "__main__":
    raise SystemExit(main())
