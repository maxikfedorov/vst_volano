#!/usr/bin/env python3
"""
VolanteClone Iteration 1A - deterministic test signal generator.

Usage:
    .venv/bin/python src/scripts/generate_test_signals.py
    .venv/bin/python src/scripts/generate_test_signals.py --import-user-wavs

Outputs (48 kHz, 24-bit PCM WAV) in data/test_inputs/:
    impulse.wav          2.0 s, single 1.0 sample at index 100
    sine_100hz.wav       3.0 s, -6 dBFS
    sine_1khz.wav        3.0 s, -6 dBFS
    sweep_20_20k.wav     5.0 s, exponential 20 Hz -> 20 kHz sweep
    dry_guitar_riff.wav  5.0 s, Karplus-Strong arpeggio with sharp transients

Any *.wav dropped into data/ (not data/test_inputs/) can be imported and
resampled to the project reference format with --import-user-wavs.
"""

from __future__ import annotations

import argparse
from pathlib import Path

import numpy as np
import soundfile as sf
from scipy.signal import lfilter, resample_poly

ROOT = Path(__file__).resolve().parents[2]
DATA = ROOT / "data"
OUT = DATA / "test_inputs"
SR = 48_000
RNG = np.random.default_rng(0xC0FFEE)


def write_wav(name: str, data: np.ndarray, sr: int = SR) -> Path:
    path = OUT / name
    data = np.asarray(data, dtype=np.float64)
    peak = float(np.max(np.abs(data))) if data.size else 0.0
    if peak > 1.0:
        data = data / peak
    # 24-bit PCM: soundfile accepts float in [-1, 1] and dithers/converts correctly.
    sf.write(path, data, sr, subtype="PCM_24", format="WAV")
    info = sf.info(path)
    print(
        f"  {name:24s} {info.samplerate} Hz  {info.channels} ch  "
        f"{info.frames / info.samplerate:.3f} s  {info.subtype}  peak={peak:.4f}"
    )
    return path


def make_impulse(seconds: float = 2.0) -> np.ndarray:
    n = int(round(seconds * SR))
    x = np.zeros(n, dtype=np.float64)
    x[100] = 1.0
    return x


def make_sine(freq: float, seconds: float = 3.0, level_db: float = -6.0) -> np.ndarray:
    t = np.arange(int(round(seconds * SR)), dtype=np.float64) / SR
    return 10.0 ** (level_db / 20.0) * np.sin(2.0 * np.pi * freq * t)


def make_sweep(seconds: float = 5.0, f0: float = 20.0, f1: float = 20_000.0) -> np.ndarray:
    n = int(round(seconds * SR))
    t = np.arange(n, dtype=np.float64) / SR
    k = np.log(f1 / f0)
    # exponential sweep phase (integral of instantaneous frequency)
    phase = 2.0 * np.pi * f0 * seconds / k * (np.exp(k * t / seconds) - 1.0)
    x = 0.5 * np.sin(phase)
    fade = int(0.01 * SR)
    x[:fade] *= np.linspace(0, 1, fade)
    x[-fade:] *= np.linspace(1, 0, fade)
    return x


def pluck(freq: float, duration: float, decay: float = 0.9965, pick: float = 0.55) -> np.ndarray:
    """Karplus-Strong plucked string with a bright, clicky excitation."""
    n = int(round(duration * SR))
    period = max(2, int(round(SR / freq)))
    # Excitation: filtered noise + a short pick click for a clear transient.
    exc = RNG.uniform(-1.0, 1.0, period)
    exc = 0.35 * exc + 0.65 * np.roll(exc, 1)
    exc *= pick
    click = np.zeros(n)
    click_len = min(64, n)
    click[:click_len] = RNG.uniform(-0.35, 0.35, click_len) * np.linspace(1.0, 0.0, click_len) ** 2

    out = np.zeros(n, dtype=np.float64)
    buf = exc.copy()
    idx = 0
    loop_decay = decay ** (1.0 / max(1, period))
    for i in range(n):
        out[i] = buf[idx]
        nxt = (idx + 1) % period
        # classic KS averaging low-pass + loop gain
        buf[idx] = 0.5 * (buf[idx] + buf[nxt]) * loop_decay
        idx = nxt
    out += click
    # body resonance / gentle high cut feel: one-pole low-pass
    alpha = 0.35
    for i in range(1, n):
        out[i] = out[i] + alpha * (out[i - 1] - out[i])
    # natural decay envelope, keeps transient intact
    env = np.exp(-np.linspace(0, 3.2, n))
    return out * env


def make_guitar_riff(seconds: float = 5.0) -> np.ndarray:
    """
    5-second, 96 BPM (4 beats = 2.5 s) arpeggiated progression:
    Em -> G -> A -> Bm.  Eighth-note grid, alternating stereo placement.
    """
    n_total = int(round(seconds * SR))
    mix = np.zeros((n_total, 2), dtype=np.float64)

    # chord tones (Hz): Em, G, A, Bm
    chords = [
        [82.41, 123.47, 164.81, 196.00, 246.94],  # E2 B2 E3 G3 B3
        [98.00, 123.47, 146.83, 196.00, 246.94],  # G2 B2 D3 G3 B3
        [110.00, 164.81, 220.00, 261.63, 329.63],  # A2 E3 A3 C4 E4
        [123.47, 185.00, 246.94, 293.66, 369.99],  # B2 F#3 B3 D4 F#4
    ]
    chord_len = seconds / len(chords)
    step = 60.0 / 96.0 / 2.0  # eighth note at 96 BPM = 0.3125 s
    events = []
    t = 0.0
    bar = 0
    pattern = [0, 2, 1, 3, 2, 4, 1, 3]  # arpeggio indices
    k = 0
    while t < seconds - 1e-6:
        chord = chords[bar % len(chords)]
        tone = chord[pattern[k % len(pattern)] % len(chord)]
        dur = min(2.4, seconds - t)
        note = pluck(tone, dur, decay=0.996 if k % 4 else 0.997, pick=0.65)
        start = int(round(t * SR))
        end = min(n_total, start + len(note))
        pan = (-0.35, 0.0, 0.35, 0.15)[k % 4]
        gl = np.sqrt(0.5 * (1.0 - pan))
        gr = np.sqrt(0.5 * (1.0 + pan))
        mix[start:end, 0] += note[: end - start] * gl * 0.42
        mix[start:end, 1] += note[: end - start] * gr * 0.42
        # occasional doubled note for a realistic strummed accent
        if k % 8 == 0:
            second = chord[(pattern[k % len(pattern)] + 2) % len(chord)]
            dbl = pluck(second, dur, decay=0.996, pick=0.5) * 0.6
            mix[start:end, 0] += dbl[: end - start] * gl * 0.25
            mix[start:end, 1] += dbl[: end - start] * gr * 0.25
        t += step
        k += 1
        bar = int(t // chord_len)

    peak = float(np.max(np.abs(mix)))
    # Remove the slow Karplus-Strong DC component before normalising.
    mix = lfilter([1.0, -1.0], [1.0, -0.995], mix, axis=0)
    peak = float(np.max(np.abs(mix)))
    if peak > 0:
        mix *= 10.0 ** (-6.0 / 20.0) / peak
    fade = int(0.08 * SR)
    mix[-fade:] *= np.linspace(1.0, 0.0, fade)[:, None]
    return mix


def import_user_wavs() -> None:
    """Resample user *.wav from data/ (recursively, excluding test_inputs) to 48 kHz."""
    candidates = [p for p in DATA.rglob("*.wav") if OUT not in p.parents and p.parent != OUT]
    if not candidates:
        print("  No user WAV files found in data/ (outside data/test_inputs).")
        return
    for p in sorted(candidates):
        data, sr = sf.read(p, always_2d=True, dtype="float64")
        if sr != SR:
            g = np.gcd(int(sr), SR)
            data = resample_poly(data, SR // g, int(sr) // g, axis=0)
        name = f"user_{p.stem}.wav"
        write_wav(name, data)
        print(f"    imported from {p.relative_to(ROOT)}")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument(
        "--import-user-wavs",
        action="store_true",
        help="also import any *.wav from data/ (outside test_inputs), resampled to 48 kHz",
    )
    args = ap.parse_args()

    OUT.mkdir(parents=True, exist_ok=True)
    print(f"Generating reference signals in {OUT.relative_to(ROOT)} (SR={SR} Hz)")
    write_wav("impulse.wav", make_impulse())
    write_wav("sine_100hz.wav", make_sine(100.0))
    write_wav("sine_1khz.wav", make_sine(1000.0))
    write_wav("sweep_20_20k.wav", make_sweep())
    write_wav("dry_guitar_riff.wav", make_guitar_riff())

    if args.import_user_wavs:
        print("Importing user WAV files:")
        import_user_wavs()

    total = sum(p.stat().st_size for p in OUT.glob("*.wav"))
    print(f"Done. {len(list(OUT.glob('*.wav')))} file(s), {total / 1024 / 1024:.2f} MiB.")


if __name__ == "__main__":
    main()
