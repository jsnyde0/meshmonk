"""Shared runner for the bead mm-1f8 kd-tree-rebuild regression fixture.

``capture()`` runs rigid / nonrigid / pyramid registrations on the committed
1K meshes (symmetric = push+pull, and asymmetric) and returns a dict of
aligned-vertex arrays.  The fixture ``tests/fixtures/neighbour_rebuild_1f8.npz``
was captured from the PRE-change library (commit 547e65f) with::

    uv run python tests/utils/neighbour_rebuild_1f8.py tests/fixtures/neighbour_rebuild_1f8.npz

The rigid keys were re-captured 2026-12-29 after the RigidTransformer composition
fix (mm-85l); the nonrigid and pyramid keys are still the original capture.
"""

from __future__ import annotations

import sys
from pathlib import Path

import numpy as np

DATA = Path(__file__).resolve().parents[2] / "data"


def _load():
    import trimesh

    f = trimesh.load(str(DATA / "Template_1K.obj"), process=False)
    t = trimesh.load(str(DATA / "DemoFace_1K.obj"), process=False)
    return (
        np.asarray(f.vertices, dtype=np.float32),
        np.asarray(f.faces, dtype=np.int32),
        np.asarray(t.vertices, dtype=np.float32),
        np.asarray(t.faces, dtype=np.int32),
    )


def capture() -> dict[str, np.ndarray]:
    import meshmonk

    meshmonk.set_log_level("silent")
    fv, ff, tv, tf = _load()
    feat_f = meshmonk.features_from_vertices(fv, ff)
    feat_t = meshmonk.features_from_vertices(tv, tf)
    base = dict(
        floating_features=feat_f,
        target_features=feat_t,
        floating_faces=ff,
        target_faces=tf,
    )
    out: dict[str, np.ndarray] = {}
    for sym in (True, False):
        tag = "sym" if sym else "asym"
        kw = dict(correspondences_symmetric=sym)
        out[f"rigid_{tag}"] = meshmonk.rigid_register(
            **base, num_iterations=10, **kw
        ).aligned_vertices.copy()
        out[f"nonrigid_{tag}"] = meshmonk.nonrigid_register(
            **base, num_iterations=10, **kw
        ).aligned_vertices.copy()
        out[f"pyramid_{tag}"] = meshmonk.pyramid_register(
            **base, num_iterations=6, **kw
        ).aligned_vertices.copy()
    return out


if __name__ == "__main__":
    np.savez_compressed(sys.argv[1], **capture())
    print("wrote", sys.argv[1])
