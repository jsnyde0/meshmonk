"""Regression gate: compare two builds benchmarked in the same job (ADR-002 D6).

    python benchmarks/compare_runs.py --base base-1.json base-2.json \
        --new new-1.json new-2.json

Each side is a set of pytest-benchmark JSON files from alternating runs. The
fastest median per scenario is compared: a noisy neighbour on a shared runner
only ever slows a run down. Exits 1 when a scenario regresses beyond its
tolerance, or when the two sides did not run the same scenarios.
"""

from __future__ import annotations

import argparse
import json
import sys

TOLERANCE = 0.20
# Pyramid timings are noisier on CI runners.
PYRAMID_TOLERANCE = 0.30


def best_medians(paths: list[str]) -> dict[str, float]:
    """Fastest median per scenario over all *paths*."""
    best: dict[str, float] = {}
    for path in paths:
        with open(path) as f:
            for bench in json.load(f)["benchmarks"]:
                median = bench["stats"]["median"]
                best[bench["name"]] = min(median, best.get(bench["name"], median))
    return best


def compare(base: dict[str, float], new: dict[str, float]) -> list[str]:
    """Print one line per scenario; return the failures."""
    failures = [f"{n}: ran on one side only" for n in sorted(base.keys() ^ new.keys())]
    if not base or not new:
        failures.append("no benchmark results to compare")
    for name in sorted(base.keys() & new.keys()):
        tolerance = PYRAMID_TOLERANCE if "pyramid" in name else TOLERANCE
        change = new[name] / base[name] - 1
        ok = change <= tolerance
        line = (
            f"{name}: base {base[name]:.4f}s  new {new[name]:.4f}s  "
            f"{change:+.1%} (limit +{tolerance:.0%})"
        )
        print(f"{'OK  ' if ok else 'FAIL'} {line}")
        if not ok:
            failures.append(line)
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description="Benchmark regression gate.")
    parser.add_argument("--base", nargs="+", required=True, metavar="JSON")
    parser.add_argument("--new", nargs="+", required=True, metavar="JSON")
    args = parser.parse_args()
    failures = compare(best_medians(args.base), best_medians(args.new))
    for failure in failures:
        print(f"regression gate: {failure}", file=sys.stderr)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
