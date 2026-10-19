#!/usr/bin/env python3
"""
VolanteClone Iteration 1B - bit-transparency / null test.

Usage:
    .venv/bin/python src/scripts/null_test.py \
        --pairs data/test_inputs/impulse.wav data/iteration_1/impulse_pass.wav \
        ... --json reports/iter_1B_plots/null_test.json \
        --plot reports/iter_1B_plots/null_test_summary.png

The pass criterion is max |input - output| < -120 dBFS.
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

ROOT = Path(__file__).resolve().parents[2]


def db(x: float) -> float | None:
    return round(20.0 * math.log10(max(float(x), 1e-15)), 3) if x > 0 else None


def null_pair(inp: Path, out: Path) -> dict:
    a, sr_a = sf.read(inp, always_2d=True, dtype="float64")
    b, sr_b = sf.read(out, always_2d=True, dtype="float64")
    n = min(len(a), len(b))
    ch = min(a.shape[1], b.shape[1])
    d = a[:n, :ch] - b[:n, :ch]

    max_abs = float(np.max(np.abs(d))) if d.size else 0.0
    rms = float(np.sqrt(np.mean(d * d))) if d.size else 0.0
    peak_in = float(np.max(np.abs(a))) if a.size else 0.0
    peak_out = float(np.max(np.abs(b))) if b.size else 0.0
    dc_in = float(np.mean(a)) if a.size else 0.0
    dc_out = float(np.mean(b)) if b.size else 0.0

    return {
        "input": str(inp.relative_to(ROOT)) if inp.is_relative_to(ROOT) else str(inp),
        "output": str(out.relative_to(ROOT)) if out.is_relative_to(ROOT) else str(out),
        "sample_rate_in": int(sr_a),
        "sample_rate_out": int(sr_b),
        "channels": ch,
        "frames_compared": n,
        "max_abs_diff": max_abs,
        "max_diff_dbfs": db(max_abs),
        "rms_diff_dbfs": db(rms),
        "peak_in": peak_in,
        "peak_out": peak_out,
        "peak_delta_dbfs": db(abs(peak_out - peak_in)) if peak_in > 0 else None,
        "dc_in": dc_in,
        "dc_out": dc_out,
        "dc_delta": dc_out - dc_in,
        "non_finite_diff_samples": int(np.sum(~np.isfinite(d))),
        "pass_lt_minus_120_dbfs": bool(max_abs < 10 ** (-120.0 / 20.0)),
    }


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--pairs", nargs="+", required=True,
                    help="alternating input.wav output.wav pairs")
    ap.add_argument("--json", default="reports/iter_1B_plots/null_test.json")
    ap.add_argument("--plot", default="reports/iter_1B_plots/null_test_summary.png")
    ap.add_argument("--outdir", default="reports/iter_1B_plots")
    args = ap.parse_args()

    if len(args.pairs) % 2 != 0:
        raise SystemExit("--pairs needs an even number of paths")

    outdir = ROOT / args.outdir
    outdir.mkdir(parents=True, exist_ok=True)

    results = []
    for i in range(0, len(args.pairs), 2):
        inp = Path(args.pairs[i])
        out = Path(args.pairs[i + 1])
        if not inp.is_absolute():
            inp = ROOT / inp
        if not out.is_absolute():
            out = ROOT / out
        r = null_pair(inp, out)
        results.append(r)
        print(
            f"{Path(r['input']).name:24s} max={r['max_diff_dbfs']!s:>8s} dBFS  "
            f"rms={r['rms_diff_dbfs']!s:>8s} dBFS  pass={r['pass_lt_minus_120_dbfs']}"
        )

    payload = {
        "criterion": "max |input - output| < -120 dBFS",
        "all_pass": all(r["pass_lt_minus_120_dbfs"] for r in results),
        "results": results,
    }
    json_path = ROOT / args.json
    json_path.write_text(json.dumps(payload, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")

    # Bar chart: worst-case null residual per signal.
    names = [Path(r["input"]).stem.replace("_", " ") for r in results]
    vals = [r["max_diff_dbfs"] if r["max_diff_dbfs"] is not None else -300.0 for r in results]
    plot_floor = -180.0
    plot_vals = [plot_floor if v <= -300.0 else max(v, plot_floor) for v in vals]

    fig, ax = plt.subplots(figsize=(10, 4.2))
    ax.scatter(names, plot_vals, s=90, color="#53d8ff", zorder=3, label="max null residual")
    ax.axhline(-120.0, color="#ff5c7a", linestyle="--", linewidth=1.2, label="-120 dBFS criterion")
    ax.set_ylabel("max |input - output|, dBFS")
    ax.set_title("VolanteClone 1B - Null test (pass-through, digital dry)")
    ax.set_ylim(-205.0, 5.0)
    ax.set_xlim(-0.6, len(names) - 0.4)
    ax.grid(axis="y", alpha=0.35)
    ax.legend(loc="upper right")
    for i, (v, pv) in enumerate(zip(vals, plot_vals)):
        ax.text(i, pv - 8.0, "digital zero (0.0)" if v <= -300.0 else f"{v:.1f} dBFS",
                ha="center", va="top", fontsize=8)
    fig.tight_layout()
    fig.savefig(ROOT / args.plot, dpi=150)
    plt.close(fig)

    print(f"JSON: {json_path.relative_to(ROOT)}")
    print(f"Plot: {Path(args.plot)}")
    print(f"ALL PASS: {payload['all_pass']}")


if __name__ == "__main__":
    main()
