"""The benchmark regression gate must fail on a slowdown and on missing data."""

import importlib.util
import json
from pathlib import Path

import pytest

_PATH = Path(__file__).parent.parent / "benchmarks" / "compare_runs.py"
_spec = importlib.util.spec_from_file_location("compare_runs", _PATH)
compare_runs = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(compare_runs)


@pytest.mark.parametrize(
    "base, new, fails",
    [
        ({"rigid[1K]": 1.0}, {"rigid[1K]": 1.19}, False),
        ({"rigid[1K]": 1.0}, {"rigid[1K]": 1.21}, True),
        ({"pyramid[1K]": 1.0}, {"pyramid[1K]": 1.29}, False),
        ({"pyramid[1K]": 1.0}, {"pyramid[1K]": 1.31}, True),
        ({"rigid[1K]": 1.0}, {"rigid[1K]": 0.5}, False),
        ({"rigid[1K]": 1.0, "rigid[3K]": 1.0}, {"rigid[1K]": 1.0}, True),
        ({}, {}, True),
    ],
)
def test_compare(base, new, fails):
    assert bool(compare_runs.compare(base, new)) is fails


def test_best_medians_takes_the_fastest_run(tmp_path):
    paths = []
    for i, median in enumerate((2.0, 1.0, 3.0)):
        path = tmp_path / f"{i}.json"
        path.write_text(
            json.dumps({"benchmarks": [{"name": "a", "stats": {"median": median}}]})
        )
        paths.append(str(path))
    assert compare_runs.best_medians(paths) == {"a": 1.0}
