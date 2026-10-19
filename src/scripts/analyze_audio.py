#!/usr/bin/env python3
"""
VolanteClone Iteration 1A - audio analysis and plotting.

Usage:
    .venv/bin/python src/scripts/analyze_audio.py data/test_inputs/sine_1khz.wav \
        --outdir reports/iter_1A_plots

For every input WAV it writes:
    <prefix>_waveform.png
    <prefix>_spectrum.png
    <prefix>_spectrogram.png
    <prefix>_summary.json

and prints a text summary: peak/RMS dBFS, DC offset, NaN/Inf, clipped samples,
crest factor and dominant spectral peaks.
"""

from __future__ import annotations

import argparse
import json
import math
from pathlib import Path

import numpy as np
import soundfile as sf
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from scipy import signal

ROOT = Path(__file__).resolve().parents[2]
plt.rcParams.update(
    {
        "figure.facecolor": "#15171c",
        "axes.facecolor": "#1c1f26",
        "axes.edgecolor": "#5a6270",
        "axes.labelcolor": "#e6e9ef",
        "text.color": "#e6e9ef",
        "xtick.color": "#b8c0cc",
        "ytick.color": "#b8c0cc",
        "grid.color": "#333945",
        "grid.alpha": 0.6,
        "font.size": 9,
    }
)


def db(x: float) -> float:
    return 20.0 * math.log10(max(float(x), 1e-12))


def safe_db(x: float) -> float | None:
    return round(db(x), 3) if x > 0 else None


def analyze(path: Path, outdir: Path, wave_seconds: float | None = None) -> dict:
    data, sr = sf.read(path, always_2d=True, dtype="float64")
    frames, channels = data.shape
    duration = frames / sr
    finite = np.isfinite(data)
    nan_inf = int((~finite).sum())
    clean = np.where(finite, data, 0.0)

    ch_stats = []
    for ch in range(channels):
        x = clean[:, ch]
        peak = float(np.max(np.abs(x))) if x.size else 0.0
        rms = float(np.sqrt(np.mean(x * x))) if x.size else 0.0
        dc = float(np.mean(x)) if x.size else 0.0
        # True overload means |x| > 1.0; a deliberate 1.0 impulse is full-scale,
        # not clipped.  Both counts are reported separately.
        clipped = int(np.sum(np.abs(x) > 1.0 + 1e-9))
        full_scale = int(np.sum(np.abs(x) >= 1.0 - 1e-6))
        ch_stats.append(
            {
                "channel": ch + 1,
                "peak_dbfs": safe_db(peak),
                "peak_linear": round(peak, 6),
                "rms_dbfs": safe_db(rms),
                "rms_linear": round(rms, 6),
                "dc_offset": round(dc, 8),
                "dc_offset_dbfs": safe_db(abs(dc)),
                "crest_factor_db": round(db(peak) - db(rms), 3) if rms > 0 else None,
                "clipped_samples": clipped,
                "full_scale_samples": full_scale,
            }
        )

    summary = {
        "file": str(path),
        "sample_rate": int(sr),
        "channels": int(channels),
        "frames": int(frames),
        "duration_s": round(duration, 4),
        "subtype": sf.info(path).subtype,
        "nan_inf_samples": nan_inf,
        "all_finite": nan_inf == 0,
        "per_channel": ch_stats,
        "spectral": {},
    }

    # --- spectrum (averaged channels, Welch-like single FFT with Hann) ---
    mono = clean.mean(axis=1)
    n = mono.size
    if n > 16:
        win = np.hanning(n)
        spec = np.abs(np.fft.rfft(mono * win)) / (np.sum(win) / 2.0)
        freqs = np.fft.rfftfreq(n, 1.0 / sr)
        spec_db = 20.0 * np.log10(np.maximum(spec, 1e-12))
        # dominant peaks (local maxima, ignore DC)
        band = (freqs >= 20.0) & (freqs <= min(20_000.0, sr / 2))
        idx = np.where(band)[0]
        peaks = []
        if idx.size:
            order = idx[np.argsort(spec[idx])[::-1]]
            used = []
            for i in order:
                if all(abs(freqs[i] - f) > 5.0 for f, _ in used):
                    used.append((float(freqs[i]), float(spec_db[i])))
                if len(used) >= 6:
                    break
            peaks = [{"freq_hz": round(f, 2), "level_dbfs": round(l, 2)} for f, l in used]
        summary["spectral"] = {
            "fft_size": int(n),
            "bin_hz": round(sr / n, 4),
            "dominant_peaks": peaks,
        }
        # plot spectrum
        fig, ax = plt.subplots(figsize=(12, 4.2))
        ax.plot(freqs[1:], spec_db[1:], color="#53d8ff", linewidth=0.8)
        ax.set_xlim(20, min(24_000, sr / 2))
        ax.set_xscale("log")
        ax.set_ylim(max(-140, float(np.max(spec_db)) - 100), float(np.max(spec_db)) + 6)
        ax.set_xlabel("Frequency, Hz (log)")
        ax.set_ylabel("Magnitude, dBFS")
        ax.set_title(f"Spectrum — {path.name}")
        ax.grid(True, which="both")
        fig.tight_layout()
        fig.savefig(outdir / f"{path.stem}_spectrum.png", dpi=150)
        plt.close(fig)

        # --- spectrogram ---
        nperseg = 2048 if n >= 2048 else max(64, n // 2)
        f_sg, t_sg, sxx = signal.spectrogram(
            mono,
            fs=sr,
            window="hann",
            nperseg=nperseg,
            noverlap=int(nperseg * 0.75),
            mode="magnitude",
        )
        sxx_db = 20.0 * np.log10(np.maximum(sxx, 1e-12))
        fig, ax = plt.subplots(figsize=(12, 4.2))
        mesh = ax.pcolormesh(
            t_sg,
            np.maximum(f_sg, 1e-3),
            sxx_db,
            shading="auto",
            cmap="magma",
            vmin=np.max(sxx_db) - 100,
            vmax=np.max(sxx_db),
        )
        ax.set_yscale("log")
        ax.set_ylim(20, min(24_000, sr / 2))
        ax.set_xlabel("Time, s")
        ax.set_ylabel("Frequency, Hz (log)")
        ax.set_title(f"Spectrogram — {path.name}")
        fig.colorbar(mesh, ax=ax, label="dB")
        fig.tight_layout()
        fig.savefig(outdir / f"{path.stem}_spectrogram.png", dpi=150)
        plt.close(fig)

    # --- waveform ---
    view = clean if wave_seconds is None else clean[: int(round(wave_seconds * sr))]
    t = np.arange(view.shape[0]) / sr
    fig, ax = plt.subplots(figsize=(12, 3.8))
    for ch in range(channels):
        ax.plot(t, view[:, ch], linewidth=0.7, label=f"Ch {ch + 1}", alpha=0.9)
    ax.axhline(0, color="#8892a4", linewidth=0.6, alpha=0.6)
    ymax = max(0.01, float(np.max(np.abs(view))) * 1.15) if view.size else 1.0
    ax.set_ylim(-ymax, ymax)
    ax.set_xlabel("Time, s")
    ax.set_ylabel("Amplitude")
    title = f"Waveform — {path.name}"
    if wave_seconds is not None:
        title += f" (first {wave_seconds:g} s)"
    ax.set_title(title)
    if channels > 1:
        ax.legend(loc="upper right", fontsize=8)
    ax.grid(True)
    fig.tight_layout()
    fig.savefig(outdir / f"{path.stem}_waveform.png", dpi=150)
    plt.close(fig)

    path_json = outdir / f"{path.stem}_summary.json"
    path_json.write_text(json.dumps(summary, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    summary["_json"] = str(path_json)
    return summary


def print_summary(s: dict) -> None:
    print(f"\n[{Path(s['file']).name}]")
    print(
        f"  {s['sample_rate']} Hz, {s['channels']} ch, {s['duration_s']:.3f} s, "
        f"{s['subtype']}, finite={s['all_finite']} (NaN/Inf={s['nan_inf_samples']})"
    )
    for c in s["per_channel"]:
        print(
            f"  ch{c['channel']}: peak {c['peak_dbfs']} dBFS | RMS {c['rms_dbfs']} dBFS | "
            f"DC {c['dc_offset']:+.8f} | crest {c['crest_factor_db']} dB | "
            f"clipped {c['clipped_samples']} | full-scale {c['full_scale_samples']}"
        )
    peaks = s.get("spectral", {}).get("dominant_peaks", [])
    if peaks:
        txt = ", ".join(f"{p['freq_hz']:.1f} Hz @ {p['level_dbfs']:.1f} dB" for p in peaks[:4])
        print(f"  dominant peaks: {txt}")
    print(f"  summary json: {s['_json']}")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("inputs", nargs="+", help="input WAV file(s)")
    ap.add_argument("--outdir", default="reports/iter_1A_plots", help="output directory for plots/JSON")
    ap.add_argument(
        "--wave-seconds",
        type=float,
        default=None,
        help="plot only the first N seconds of the waveform (useful for impulse)",
    )
    args = ap.parse_args()

    outdir = Path(args.outdir)
    if not outdir.is_absolute():
        outdir = ROOT / outdir
    outdir.mkdir(parents=True, exist_ok=True)

    for name in args.inputs:
        p = Path(name)
        if not p.is_absolute():
            p = ROOT / p
        print_summary(analyze(p, outdir, args.wave_seconds))


if __name__ == "__main__":
    main()
