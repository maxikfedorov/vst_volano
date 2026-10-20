#!/usr/bin/env python3
"""Iteration 2D UI geometry / background / label smoke checks."""

from __future__ import annotations

import json
import subprocess
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
SNAPSHOT = ROOT / "build_linux" / "volante_ui_snapshot"
PLOTS = ROOT / "reports" / "iter_2D_plots"


def run(*args: str) -> str:
    result = subprocess.run([str(SNAPSHOT), *args], cwd=ROOT, capture_output=True, text=True)
    if result.returncode != 0:
        raise RuntimeError(result.stderr or result.stdout)
    return result.stdout


def white_strip(path: Path, y0: int, y1: int) -> dict:
    image = np.asarray(Image.open(path).convert("RGB")).astype(int)
    strip = image[y0:y1, 80:image.shape[1] - 80]
    minimum = int(strip.min())
    mean = float(strip.mean())
    return {"min_channel": minimum, "mean": round(mean, 3), "pass": bool(minimum >= 245)}


def main() -> int:
    PLOTS.mkdir(parents=True, exist_ok=True)
    run(str(PLOTS))
    ui_test_output = run("--ui-test")
    (PLOTS / "time_label_test.json").write_text(ui_test_output, encoding="utf-8")

    default = PLOTS / "ui_2d_default.png"
    small = PLOTS / "ui_2d_resized_75pct.png"
    large = PLOTS / "ui_2d_resized_125pct.png"

    expected_sizes = {
        str(default): (986, 716),
        str(small): (870, 632),
        str(large): (1450, 1053),
    }
    sizes = {}
    for path, expected in expected_sizes.items():
        size = Image.open(path).size
        sizes[Path(path).name] = {"size": list(size), "expected": list(expected),
                                  "pass": bool(size == expected)}

    # The strip between the dark Top-Bar (49 px at 85 %) and the first pedal
    # pixels must be clean white: no grey rounded plate / double background.
    background = white_strip(default, 52, 60)

    centering = json.loads((PLOTS / "knob_centering_test.json").read_text())
    labels = json.loads((PLOTS / "time_label_test.json").read_text())

    result = {
        "iteration": "2D",
        "sizes": sizes,
        "background_strip": background,
        "knob_centering": {
            "max_pair_drift_px": centering["max_pair_drift_px"],
            "raw_max_drift_px": centering["raw_max_drift_px"],
            "pass": bool(centering["pass"] and centering["raw_max_drift_px"] < 1.0),
        },
        "time_label": labels,
        "all_pass": bool(
            all(v["pass"] for v in sizes.values())
            and background["pass"]
            and centering["pass"]
            and centering["raw_max_drift_px"] < 1.0
            and labels["pass"]
        ),
    }
    (PLOTS / "ui_geometry_summary.json").write_text(
        json.dumps(result, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(json.dumps(result, indent=2, ensure_ascii=False))
    return 0 if result["all_pass"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
