"""ScopedTimer must not truncate sub-microsecond scopes to zero (bead mm-u0v).

The per-query ``NeighbourFinder::tree_query`` scope lasts well under 1 us at
1K. When each scope was truncated to whole microseconds before accumulation,
the label's total collapsed to ~0 and its cost reappeared as "outside
tree_query" in the parent ``NeighbourFinder::update``. Accumulating in
nanoseconds keeps the sum of many short scopes honest.

Profiling-build only: skipped in the default (MESHMONK_PROFILING=OFF) wheel.
"""

import numpy as np
import pytest

import meshmonk
from tests.test_profiling_bindings_748_2 import (
    _populate_accumulator_with_registration,
)

pytestmark = pytest.mark.skipif(
    not meshmonk.profiling_enabled(), reason="needs a MESHMONK_PROFILING=ON build"
)


def test_sub_microsecond_scopes_accumulate():
    snap = _populate_accumulator_with_registration()
    query = snap["NeighbourFinder::tree_query"]
    update = snap["NeighbourFinder::update"]
    assert query["count"] > 10_000
    # The kd-tree traversal is the bulk of NeighbourFinder::update. With
    # per-scope truncation to whole us it read as ~8% of its parent at 1K.
    share = query["total_us"] / update["total_us"]
    assert share > 0.25, f"tree_query is {share:.1%} of NF::update: truncated?"


def test_total_us_stays_an_integer_microsecond_count():
    snap = _populate_accumulator_with_registration()
    for label, entry in snap.items():
        assert isinstance(entry["total_us"], int), label
        assert np.isfinite(entry["total_us"]), label
