"""Property-based tests for registration invariants (bead mm-q3y).

Tool: hypothesis (the PyPI package named ``hegel`` is an unrelated LLM-eval
client, not a property-testing tool).

Invariants:
  1. rigid_register recovers a known SE(3) applied to a mesh.
  2. malformed input raises (MeshMonkError or the Python-boundary ValueError),
     never crashes the process.
  3. downsample_mesh never grows the vertex count; indices/faces stay valid.
  4. compute_inlier_weights output lies in [0, 1].
"""

import numpy as np
import pytest
pytest.importorskip("hypothesis")  # absent from minimal wheel/sdist test envs
from hypothesis import HealthCheck, given, settings  # noqa: E402
from hypothesis import strategies as st  # noqa: E402

import meshmonk  # noqa: E402

# Derandomized (fixed seed), bounded, no deadline: keeps the file well under 30s.
settings.register_profile(
    "meshmonk-props",
    derandomize=True,
    max_examples=25,
    deadline=None,
    suppress_health_check=[HealthCheck.too_slow],
)
settings.load_profile("meshmonk-props")

# Non-degenerate 8-vertex cube (N > NUM_FEATURES, see test_rigid_analytical.py).
_CUBE_V = np.array(
    [[x, y, z] for x in (1, -1) for y in (1, -1) for z in (1, -1)], dtype="float32"
)
_CUBE_F = np.array(
    [
        [0, 4, 1], [4, 5, 1], [2, 3, 6], [3, 7, 6], [0, 2, 4], [2, 6, 4],
        [1, 5, 3], [5, 7, 3], [0, 1, 2], [1, 3, 2], [4, 6, 5], [6, 7, 5],
    ],
    dtype="int32",
)  # fmt: skip
_CUBE_FEAT = meshmonk.features_from_vertices(_CUBE_V, _CUBE_F)
_FLAGS = np.ones(len(_CUBE_V), dtype="float32")


def _rodrigues(axis: np.ndarray, angle: float) -> np.ndarray:
    axis = axis / np.linalg.norm(axis)
    K = np.array(
        [[0, -axis[2], axis[1]], [axis[2], 0, -axis[0]], [-axis[1], axis[0], 0]]
    )
    return (np.eye(3) + np.sin(angle) * K + (1 - np.cos(angle)) * (K @ K)).astype(
        "float32"
    )


def _register(floating, target, faces=_CUBE_F, flags=_FLAGS, **kw):
    return meshmonk.rigid_register(
        floating_features=floating,
        target_features=target,
        floating_faces=faces,
        target_faces=faces,
        floating_flags=flags,
        target_flags=flags,
        **kw,
    )


# --- (1) rigid recovery ------------------------------------------------------


@given(
    axis=st.tuples(*[st.floats(-1, 1)] * 3).filter(
        lambda a: np.linalg.norm(a) > 0.3
    ),
    angle_deg=st.floats(-25, 25),
    t=st.tuples(*[st.floats(-0.5, 0.5)] * 3),
)
def test_rigid_register_recovers_known_se3(axis, angle_deg, t):
    R = _rodrigues(np.array(axis), np.radians(angle_deg))
    t = np.array(t, dtype="float32")
    target = _CUBE_FEAT.copy()
    target[:, :3] = _CUBE_FEAT[:, :3] @ R.T + t
    target[:, 3:] = _CUBE_FEAT[:, 3:] @ R.T

    result = _register(_CUBE_FEAT, target, num_iterations=80)

    expected = np.eye(4, dtype="float32")
    expected[:3, :3] = R
    expected[:3, 3] = t
    np.testing.assert_allclose(result.transform.matrix, expected, atol=2e-3)


# --- (2) malformed input never crashes --------------------------------------
# Sanctioned rejections: MeshMonkError (C++ validation), ValueError (Python
# boundary, e.g. non-finite features) and TypeError (nanobind shape/dtype
# mismatch). Anything else, or a process crash, fails.
_REJECTED = (meshmonk.MeshMonkError, ValueError, TypeError)


@given(
    n_rows=st.integers(0, 12),
    n_cols=st.sampled_from([0, 1, 3, 5, 6, 7]),
    bad=st.sampled_from([None, np.nan, np.inf, -np.inf]),
)
def test_malformed_features_raise_not_crash(n_rows, n_cols, bad):
    feat = np.ones((n_rows, n_cols), dtype="float32")
    if bad is not None and feat.size:
        feat[0, 0] = bad
    elif bad is not None or (n_cols == 6 and n_rows > 0):
        return  # nothing malformed injected / shape is valid
    # Empty meshes need empty faces: 0 rows + non-empty faces segfaults today
    # (see test_zero_row_features_with_faces_known_gap).
    faces = _CUBE_F if n_rows else np.zeros((0, 3), dtype="int32")
    flags = np.ones(n_rows, dtype="float32")
    with pytest.raises(_REJECTED):
        _register(feat, _CUBE_FEAT, faces=faces, flags=flags)


@given(flag_len=st.integers(0, 16).filter(lambda n: n != len(_CUBE_V)))
def test_mismatched_flags_raise_not_crash(flag_len):
    with pytest.raises(_REJECTED):
        _register(_CUBE_FEAT, _CUBE_FEAT, flags=np.ones(flag_len, dtype="float32"))


# Known library gaps surfaced by this file (library/src is out of scope here).
@pytest.mark.xfail(run=False, reason="segfault: _compute_normals on 0-row features")
def test_zero_row_features_with_faces_known_gap():
    with pytest.raises(_REJECTED):
        _register(
            np.zeros((0, 6), dtype="float32"),
            _CUBE_FEAT,
            flags=np.zeros(0, dtype="float32"),
        )


@pytest.mark.xfail(reason="out-of-range / negative face indices are not rejected")
@given(bad_face=st.one_of(st.integers(-5, -1), st.integers(8, 40)))
def test_out_of_range_face_index_known_gap(bad_face):
    faces = _CUBE_F.copy()
    faces[0, 0] = bad_face
    with pytest.raises(_REJECTED):
        _register(_CUBE_FEAT, _CUBE_FEAT, faces=faces)


# --- (3) downsample ----------------------------------------------------------


@given(ratio=st.floats(0.2, 0.95))
def test_downsample_never_grows_and_indices_valid(ratio):
    trimesh = pytest.importorskip("trimesh")
    m = trimesh.creation.icosphere(subdivisions=2)
    feat = np.hstack([m.vertices, m.vertex_normals]).astype("float32")
    faces = np.asarray(m.faces, dtype="int32")
    flags = np.ones(len(feat), dtype="float32")

    low_feat, low_faces, low_flags, low_idx = meshmonk.downsample_mesh(
        feat, faces, flags, downsample_ratio=ratio
    )
    n_low = len(low_feat)
    assert 0 < n_low <= len(feat)
    assert len(low_flags) == n_low and len(low_idx) == n_low
    assert np.all((np.asarray(low_idx) >= 0) & (np.asarray(low_idx) < len(feat)))
    low_faces = np.asarray(low_faces)
    assert low_faces.size == 0 or (low_faces.min() >= 0 and low_faces.max() < n_low)


# --- (4) inlier weights in [0, 1] -------------------------------------------


@given(
    shift=st.tuples(*[st.floats(-2, 2)] * 3),
    scale=st.floats(0.5, 2.0),
    kappa=st.floats(1.0, 8.0),
)
def test_inlier_weights_within_unit_interval(shift, scale, kappa):
    target = _CUBE_FEAT.copy()
    target[:, :3] = target[:, :3] * scale + np.array(shift, dtype="float32")
    corr, corr_flags = meshmonk.compute_correspondences(
        _CUBE_FEAT, target, _FLAGS, _FLAGS
    )
    w = np.asarray(meshmonk.compute_inlier_weights(_CUBE_FEAT, corr, corr_flags))
    assert w.shape == (len(_CUBE_FEAT),)
    assert np.all(np.isfinite(w))
    assert w.min() >= 0.0 and w.max() <= 1.0
