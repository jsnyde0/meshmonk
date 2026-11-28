"""Bead mm-1f8: skipping redundant kd-tree rebuilds must not change output.

Compares rigid / nonrigid / pyramid aligned vertices (symmetric = push + pull
filters, and asymmetric = single filter) against a fixture captured from the
pre-change library.  A stale pull-filter tree (floating mesh mutates in place
every ICP iteration) makes the symmetric outputs diverge, so this test fails
if the pull rebuild is dropped.
"""

from __future__ import annotations

import os
from pathlib import Path

import numpy as np
import pytest

pytest.importorskip("trimesh")

from tests.utils.neighbour_rebuild_1f8 import capture  # noqa: E402

FIXTURE = Path(__file__).parent / "fixtures" / "neighbour_rebuild_1f8.npz"

# The fixture was captured on linux x86_64 (GCC). Other compilers / OSes in the
# CI matrix legitimately differ in the last float bits, so by default compare
# with a tolerance far below the stale-pull-tree signature (max diff ~65 mm)
# and far above cross-platform FP noise. Set MESHMONK_BIT_IDENTICAL=1 on the
# capture platform to assert exact bit-identity (the mm-1f8 acceptance proof).
STRICT = os.environ.get("MESHMONK_BIT_IDENTICAL") == "1"
ATOL_MM = 0.05


@pytest.fixture(scope="module")
def outputs():
    return capture()


@pytest.mark.parametrize("sym", ["sym", "asym"])
@pytest.mark.parametrize("mode", ["rigid", "nonrigid", "pyramid"])
def test_bit_identical_to_prechange(outputs, mode, sym):
    key = f"{mode}_{sym}"
    expected = np.load(FIXTURE)[key]
    max_diff = float(np.abs(outputs[key] - expected).max())
    if STRICT:
        assert np.array_equal(outputs[key], expected), (
            f"{key} not bit-identical to pre-change capture: max diff {max_diff:.3e}"
        )
    else:
        assert max_diff <= ATOL_MM, (
            f"{key} diverged from pre-change capture: max diff {max_diff:.3e}"
        )
