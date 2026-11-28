"""Bead mm-1f8: skipping redundant kd-tree rebuilds must not change output.

Compares rigid / nonrigid / pyramid aligned vertices (symmetric = push + pull
filters, and asymmetric = single filter) against a fixture captured from the
pre-change library.  A stale pull-filter tree (floating mesh mutates in place
every ICP iteration) makes the symmetric outputs diverge, so this test fails
if the pull rebuild is dropped.
"""

from __future__ import annotations

from pathlib import Path

import numpy as np
import pytest

pytest.importorskip("trimesh")

from tests.utils.neighbour_rebuild_1f8 import capture  # noqa: E402

FIXTURE = Path(__file__).parent / "fixtures" / "neighbour_rebuild_1f8.npz"


@pytest.fixture(scope="module")
def outputs():
    return capture()


@pytest.mark.parametrize("sym", ["sym", "asym"])
@pytest.mark.parametrize("mode", ["rigid", "nonrigid", "pyramid"])
def test_bit_identical_to_prechange(outputs, mode, sym):
    key = f"{mode}_{sym}"
    expected = np.load(FIXTURE)[key]
    assert np.array_equal(outputs[key], expected), (
        f"{key} diverged from pre-change capture: max diff "
        f"{np.abs(outputs[key] - expected).max():.3e}"
    )
