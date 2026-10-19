#!/usr/bin/env python3
"""Iteration 2C validation: tempo sync, P_MIX and Time Warp."""

from __future__ import annotations

import json
import math
import subprocess
from pathlib import Path

import numpy as np
import soundfile as sf
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from scipy.signal import find_peaks

ROOT = Path(__file__).resolve().parents[2]
CLI = ROOT / "build_linux" / "volante_cli"
DATA_IN = ROOT / "data" / "test_inputs"
DATA_OUT = ROOT / "data" / "iteration_2c"
VAL = DATA_OUT / "validation"
PLOTS = ROOT / "reports" / "iter_2C_plots"

NEUTRAL = {
    "P_REC_LVL": 0.0,
    "P_WEAR": 0.0,
    "P_LOW_CUT": 0.0,
    "P_SPRING": 0.0,
    "P_MECH": 0.0,
    "P_REPEATS": 0.0,
    "SYS_OVERSAMPLE": 0,
    "H_PB_1": 0, "H_PB_2": 0, "H_PB_3": 0, "H_PB_4": 2,
}


def run_cli(output: Path, params: dict[str, float], *, input_file: Path,
            tail: float = 0.2, warmup: float = 0.05, bpm: float | None = None) -> dict:
    output.parent.mkdir(parents=True, exist_ok=True)
    args = [str(CLI), "--input", str(input_file), "--output", str(output),
            "--bits", "32", "--quiet", "--tail", f"{tail:g}", "--warmup", f"{warmup:g}"]
    if bpm is not None:
        args += ["--bpm", f"{bpm:g}"]
    for key, value in params.items():
        args += ["--param", f"{key}={value:g}"]

    result = subprocess.run(args, cwd=ROOT, capture_output=True, text=True)
    if result.returncode != 0:
        raise RuntimeError(f"volante_cli failed for {output.name}:\n{result.stderr}\n{result.stdout}")
    meta = json.loads(result.stdout)
    (PLOTS / f"{output.stem}_cli.json").write_text(
        json.dumps(meta, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    return meta


def read(path: Path):
    data, sr = sf.read(path, always_2d=True, dtype="float64")
    return data, int(sr)


def peak_near(signal: np.ndarray, expected: float, radius: int = 20):
    lo = max(0, int(round(expected)) - radius)
    hi = min(len(signal), int(round(expected)) + radius + 1)
    idx = lo + int(np.argmax(np.abs(signal[lo:hi])))
    return idx, float(abs(signal[idx]))


def tempo_sync_test() -> dict:
    output = VAL / "tempo_sync_120bpm_1_8d.wav"
    params = {**NEUTRAL, "P_TIME": 100.0, "P_MIX": 100.0, "P_ECHO_LVL": 0.0,
              "SYS_KILL_DRY": 1.0, "SYS_TEMPO_SYNC": 1.0, "P_SYNC_DIV": 3}
    meta = run_cli(output, params, input_file=DATA_IN / "impulse.wav",
                   tail=1.0, warmup=0.1, bpm=120.0)
    data, sr = read(output)
    signal = np.max(np.abs(data), axis=1)
    offset = int(np.argmax(np.abs(sf.read(DATA_IN / "impulse.wav", always_2d=True)[0][:, 0])))
    expected = offset + 375.0 * sr / 1000.0
    index, amp = peak_near(signal, expected)
    error = index - expected

    return {
        "bpm": 120.0,
        "division": "1/8D",
        "effective_time_ms_from_cli": meta["effective_time_ms"],
        "expected_delay_ms": 375.0,
        "measured_delay_ms": round((index - offset) / sr * 1000.0, 6),
        "error_samples": round(float(error), 6),
        "peak": round(amp, 6),
        "non_finite": meta["non_finite_samples"],
        "pass": bool(abs(error) <= 1.0 and abs(meta["effective_time_ms"] - 375.0) < 1e-3
                     and meta["non_finite_samples"] == 0),
    }


def mix_test() -> dict:
    dry = VAL / "mix_0_dry.wav"
    wet = VAL / "mix_100_wet.wav"
    base = {**NEUTRAL, "P_TIME": 300.0, "P_ECHO_LVL": 0.0, "FS_ON": 1.0}
    run_cli(dry, {**base, "P_MIX": 0.0, "SYS_KILL_DRY": 0.0},
            input_file=DATA_IN / "sine_1khz.wav", tail=0.1, warmup=0.1)
    run_cli(wet, {**base, "P_MIX": 100.0, "SYS_KILL_DRY": 1.0},
            input_file=DATA_IN / "sine_1khz.wav", tail=0.1, warmup=0.1)

    dry_data, sr = read(dry)
    wet_data, _ = read(wet)
    input_data, _ = read(DATA_IN / "sine_1khz.wav")
    input_peak = float(np.max(np.abs(input_data)))
    dry_peak = float(np.max(np.abs(dry_data)))
    wet_peak = float(np.max(np.abs(wet_data)))

    return {
        "input_peak": round(input_peak, 6),
        "dry_peak": round(dry_peak, 6),
        "wet_peak": round(wet_peak, 6),
        "dry_is_input": bool(abs(dry_peak - input_peak) < 1e-5),
        "wet_is_present": bool(wet_peak > 0.1),
        "pass": bool(abs(dry_peak - input_peak) < 1e-5 and wet_peak > 0.1),
    }


def zero_crossing_frequency(signal: np.ndarray, sr: int):
    signs = np.signbit(signal)
    crossings = np.where(signs[:-1] & ~signs[1:])[0]
    if len(crossings) < 4:
        return np.array([]), np.array([])
    x0 = signal[crossings]
    x1 = signal[crossings + 1]
    frac = x0 / (x0 - x1)
    times = (crossings + frac) / sr
    return times[:-1], 1.0 / np.diff(times)


def warp_test() -> dict:
    base = {**NEUTRAL, "P_TIME": 500.0, "P_MIX": 100.0, "P_ECHO_LVL": 0.0,
            "SYS_KILL_DRY": 1.0, "P_WARP_SPEED": 0.5}
    results = {}
    curves = {}
    for enabled in (0, 1):
        output = VAL / f"warp_{'on' if enabled else 'off'}.wav"
        meta = run_cli(output, {**base, "P_WARP_ON": enabled,
                                "P_WARP_AMOUNT": 10.0 if enabled else 0.0},
                       input_file=DATA_IN / "sine_1khz.wav", tail=3.0, warmup=0.1)
        data, sr = read(output)
        x = data[:, 0]
        times, freq = zero_crossing_frequency(x, sr)
        steady = (times > 1.2) & (times < 3.8)
        f = freq[steady]
        results[str(enabled)] = {
            "std_hz": round(float(f.std()), 4),
            "min_hz": round(float(f.min()), 4),
            "max_hz": round(float(f.max()), 4),
            "peak": round(float(np.max(np.abs(data))), 6),
            "non_finite": meta["non_finite_samples"],
        }
        curves[str(enabled)] = (times[steady], f)

    fig, ax = plt.subplots(figsize=(10, 4.5))
    for enabled, colour in (("0", "#8d968a"), ("1", "#a9e36b")):
        t, f = curves[enabled]
        ax.plot(t, f, color=colour, linewidth=0.8,
                label=f"Warp {'ON' if enabled == '1' else 'OFF'}")
    ax.set_xlabel("time, s")
    ax.set_ylabel("instantaneous pitch, Hz")
    ax.set_title("Time Warp / Whammy fluctuation on a 1 kHz tone")
    ax.grid(alpha=0.3)
    ax.legend()
    fig.tight_layout()
    fig.savefig(PLOTS / "time_warp_modulation.png", dpi=150)
    plt.close(fig)

    off_std = results["0"]["std_hz"]
    on_std = results["1"]["std_hz"]
    return {
        "off_std_hz": off_std,
        "on_std_hz": on_std,
        "on_pitch_range_hz": [results["1"]["min_hz"], results["1"]["max_hz"]],
        "non_finite": results["1"]["non_finite"],
        "pass": bool(on_std > max(1.0, off_std * 5.0) and results["1"]["non_finite"] == 0),
    }


def guitar_demo() -> dict:
    output = DATA_OUT / "guitar_time_warp_whammy.wav"
    params = {
        "P_TIME": 520.0, "P_SPACING": 2, "P_SPEED": 1, "P_TYPE": 2,
        "P_REC_LVL": 5.0, "P_WEAR": 5.0, "P_MECH": 4.0, "P_SPRING": 4.0,
        "P_REPEATS": 52.0, "P_ECHO_LVL": -1.0, "P_MIX": 55.0, "P_LOW_CUT": 3.0,
        "P_WARP_ON": 1, "P_WARP_AMOUNT": 7.5, "P_WARP_SPEED": 0.33,
        "H_PB_1": 2, "H_PB_2": 2, "H_PB_3": 2, "H_PB_4": 2,
        "H_FB_4": 1, "SYS_OVERSAMPLE": 2,
    }
    meta = run_cli(output, params, input_file=DATA_IN / "dry_guitar_riff.wav",
                   tail=4.0, warmup=0.1)

    data, sr = read(output)
    envelope = np.max(np.abs(data), axis=1)
    win = int(0.03 * sr)
    env = np.array([np.sqrt(np.mean(envelope[i:i + win] ** 2))
                    for i in range(0, len(envelope) - win, win)])
    fig, ax = plt.subplots(figsize=(10, 4.2))
    ax.plot(np.arange(len(env)) * 0.03, env, color="#a9e36b", linewidth=0.9)
    ax.set_xlabel("time, s")
    ax.set_ylabel("RMS envelope")
    ax.set_title("Guitar Time Warp / Whammy demo")
    ax.grid(alpha=0.3)
    fig.tight_layout()
    fig.savefig(PLOTS / "guitar_time_warp_demo.png", dpi=150)
    plt.close(fig)

    return {
        "file": str(output.relative_to(ROOT)),
        "peak_dbfs": meta["peak_dbfs"],
        "rms_dbfs": meta["rms_dbfs"],
        "render_ms": meta["render_ms"],
        "realtime_factor": meta["realtime_factor"],
        "non_finite": meta["non_finite_samples"],
        "clipped": meta["clipped_samples"],
        "pass": bool(meta["non_finite_samples"] == 0 and meta["clipped_samples"] == 0),
    }


def main() -> int:
    if not CLI.exists():
        raise SystemExit(f"Missing {CLI}; build volante_cli first")
    DATA_OUT.mkdir(parents=True, exist_ok=True)
    VAL.mkdir(parents=True, exist_ok=True)
    PLOTS.mkdir(parents=True, exist_ok=True)

    print("[1/4] Tempo sync 120 BPM / 1/8D")
    tempo = tempo_sync_test()
    print("      effective =", tempo["effective_time_ms_from_cli"],
          "ms | measured =", tempo["measured_delay_ms"], "ms | error =",
          tempo["error_samples"], "samples")

    print("[2/4] P_MIX dry/wet")
    mix = mix_test()
    print("      dry =", mix["dry_peak"], "| wet =", mix["wet_peak"])

    print("[3/4] Time Warp / Whammy")
    warp = warp_test()
    print("      pitch std off/on =", warp["off_std_hz"], "/", warp["on_std_hz"], "Hz")

    print("[4/4] Guitar demo")
    guitar = guitar_demo()
    print("      ", guitar["file"], guitar["peak_dbfs"], "dBFS, clipped", guitar["clipped"])

    all_pass = bool(tempo["pass"] and mix["pass"] and warp["pass"] and guitar["pass"])
    summary = {"iteration": "2C", "tempo_sync": tempo, "mix": mix,
               "time_warp": warp, "guitar_demo": guitar, "all_pass": all_pass}
    (PLOTS / "validation_summary.json").write_text(
        json.dumps(summary, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print("\nALL PASS =", all_pass)
    print("Summary:", PLOTS / "validation_summary.json")
    return 0 if all_pass else 1


if __name__ == "__main__":
    raise SystemExit(main())
