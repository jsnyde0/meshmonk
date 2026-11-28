"""Tests for Python input validation (bead workspace-hqz.1)."""

import numpy as np
import pytest
import meshmonk


# Small synthetic data for validation tests
def _make_features(n=10):
    """Return (features (n,6), faces (1,3): one triangle, flags (n,): all ones)."""
    rng = np.random.RandomState(42)
    verts = rng.randn(n, 3).astype(np.float32)
    normals = rng.randn(n, 3).astype(np.float32)
    features = np.hstack([verts, normals])
    # Minimal triangulation
    faces = np.array([[0, 1, 2]], dtype=np.int32)
    flags = np.ones(n, dtype=np.float32)
    return features, faces, flags


class TestPatternBNoneGuard:
    def test_rigid_none_floating_features_raises(self):
        feat, faces, flags = _make_features()
        with pytest.raises(ValueError, match="Pattern B requires"):
            meshmonk.rigid_register(
                floating_features=None,
                target_features=feat,
                floating_faces=faces,
                target_faces=faces,
                floating_flags=flags,
                target_flags=flags,
            )

    def test_nonrigid_none_target_faces_raises(self):
        feat, faces, flags = _make_features()
        with pytest.raises(ValueError, match="Pattern B requires"):
            meshmonk.nonrigid_register(
                floating_features=feat,
                target_features=feat,
                floating_faces=faces,
                target_faces=None,
                floating_flags=flags,
                target_flags=flags,
            )

    def test_pattern_b_none_flags_defaults_to_ones(self):
        feat, faces, ones = _make_features()
        target = feat.copy()
        target[:, :3] += 0.3  # shifted so flags affect the fit

        def register(floating_flags, target_flags):
            return meshmonk.rigid_register(
                floating_features=feat,
                target_features=target,
                floating_faces=faces,
                target_faces=faces,
                floating_flags=floating_flags,
                target_flags=target_flags,
            )

        defaulted = register(None, None)
        np.testing.assert_array_equal(
            defaulted.aligned_features, register(ones, ones).aligned_features
        )
        # Sensitivity: flags that are not all ones give a different fit.
        partial = ones.copy()
        partial[: len(partial) // 2] = 0.0
        assert not np.array_equal(
            defaulted.aligned_features, register(partial, ones).aligned_features
        )


class TestMixedPatternRejection:
    def test_rigid_mixed_raises(self):
        feat, faces, flags = _make_features()
        with pytest.raises(TypeError, match="Cannot mix Pattern A"):
            meshmonk.rigid_register(
                floating="some_path.obj",
                target="other_path.obj",
                floating_features=feat,
            )

    def test_nonrigid_mixed_raises(self):
        feat, faces, flags = _make_features()
        with pytest.raises(TypeError, match="Cannot mix Pattern A"):
            meshmonk.nonrigid_register(
                floating="some_path.obj",
                target="other_path.obj",
                target_features=feat,
            )


class TestNormalsOverrideValidation:
    def test_wrong_shape_raises(self):
        """normals_override with wrong shape should raise ValueError."""
        pytest.importorskip("trimesh")
        from tests.conftest import DATA_DIR

        template = DATA_DIR / "Template.obj"
        if not template.exists():
            pytest.skip("Template.obj not available")
        bad_normals = np.random.randn(5, 3).astype(np.float32)  # wrong N
        with pytest.raises(ValueError, match="normals_override shape"):
            meshmonk.rigid_register(
                floating=str(template),
                target=str(template),
                normals=bad_normals,
            )


class TestEmptyFacesGuard:
    """Fix: rigid_registration must reject empty face arrays (DegenerateInput).

    nonrigid and pyramid already guard against empty faces; rigid did not.
    """

    def test_rigid_empty_floating_faces_raises(self):
        """rigid_register with 0-row floating_faces must raise MeshMonkError."""
        feat, _, flags = _make_features()
        empty_faces = np.zeros((0, 3), dtype=np.int32)
        real_faces = np.array([[0, 1, 2]], dtype=np.int32)
        with pytest.raises(meshmonk.MeshMonkError, match="DegenerateInput"):
            meshmonk.rigid_register(
                floating_features=feat,
                target_features=feat,
                floating_faces=empty_faces,
                target_faces=real_faces,
                floating_flags=flags,
                target_flags=flags,
            )

    def test_rigid_empty_target_faces_raises(self):
        """rigid_register with 0-row target_faces must raise MeshMonkError."""
        feat, _, flags = _make_features()
        real_faces = np.array([[0, 1, 2]], dtype=np.int32)
        empty_faces = np.zeros((0, 3), dtype=np.int32)
        with pytest.raises(meshmonk.MeshMonkError, match="DegenerateInput"):
            meshmonk.rigid_register(
                floating_features=feat,
                target_features=feat,
                floating_faces=real_faces,
                target_faces=empty_faces,
                floating_flags=flags,
                target_flags=flags,
            )


class TestPatternAFlagsNotSilentlyDropped:
    """Fix: passing floating_flags or target_flags with Pattern A must raise TypeError.

    Previously these were silently ignored (Pattern B detection didn't check flags).
    """

    def test_rigid_pattern_a_with_floating_flags_raises(self):
        """rigid_register: floating_flags with Pattern A should raise TypeError."""
        feat, faces, flags = _make_features()
        with pytest.raises(TypeError, match="Cannot mix Pattern A"):
            meshmonk.rigid_register(
                floating="some_path.obj",
                target="other_path.obj",
                floating_flags=flags,
            )

    def test_rigid_pattern_a_with_target_flags_raises(self):
        """rigid_register: target_flags with Pattern A should raise TypeError."""
        feat, faces, flags = _make_features()
        with pytest.raises(TypeError, match="Cannot mix Pattern A"):
            meshmonk.rigid_register(
                floating="some_path.obj",
                target="other_path.obj",
                target_flags=flags,
            )

    def test_nonrigid_pattern_a_with_floating_flags_raises(self):
        """nonrigid_register: floating_flags with Pattern A should raise TypeError."""
        feat, faces, flags = _make_features()
        with pytest.raises(TypeError, match="Cannot mix Pattern A"):
            meshmonk.nonrigid_register(
                floating="some_path.obj",
                target="other_path.obj",
                floating_flags=flags,
            )

    def test_pyramid_pattern_a_with_target_flags_raises(self):
        """pyramid_register: target_flags with Pattern A should raise TypeError."""
        feat, faces, flags = _make_features()
        with pytest.raises(TypeError, match="Cannot mix Pattern A"):
            meshmonk.pyramid_register(
                floating="some_path.obj",
                target="other_path.obj",
                target_flags=flags,
            )


class TestNonrigidAnnealingGuard:
    """NonrigidRegistration must guard the annealing rate when viscous/elastic start=0.

    Without the guard: exp(log(end/0) / (iters-1)) = Inf, 0 * Inf = NaN is cast
    to int (undefined behaviour); in practice the registration never returns.
    With the guard: rate = 1.0f (no annealing), so start=0,end=3 clamps to 3
    iterations on every step -- identical to start=3,end=3.

    The call runs in a subprocess with a timeout so a regression fails fast
    instead of hanging the suite.
    """

    _SCRIPT = """
import sys
import numpy as np
import meshmonk

kind = sys.argv[1]
rng = np.random.RandomState(42)
feat = np.hstack([rng.randn(10, 3), rng.randn(10, 3)]).astype(np.float32)
faces = np.array([[0, 1, 2]], dtype=np.int32)
flags = np.ones(10, dtype=np.float32)
target = (feat[::-1] * 1.1).copy()


def run(start):
    return meshmonk.nonrigid_register(
        floating_features=feat, target_features=target,
        floating_faces=faces, target_faces=faces,
        floating_flags=flags, target_flags=flags,
        num_iterations=5,
        **{
            f"transform_num_{kind}_iterations_start": start,
            f"transform_num_{kind}_iterations_end": 3,
        },
    )


zero, three = run(0), run(3)
assert np.isfinite(zero.aligned_features).all()
np.testing.assert_array_equal(zero.aligned_features, three.aligned_features)
"""

    @pytest.mark.parametrize("kind", ["viscous", "elastic"])
    def test_zero_start_matches_constant_schedule(self, kind, tmp_path):
        """start=0 behaves as no annealing (== start=end), finite, and terminates."""
        import subprocess
        import sys

        # cwd outside the checkout so the source meshmonk/ cannot shadow the
        # installed package (python -c puts CWD on sys.path)
        proc = subprocess.run(
            [sys.executable, "-c", self._SCRIPT, kind],
            capture_output=True,
            text=True,
            timeout=60,
            cwd=tmp_path,
        )
        assert proc.returncode == 0, proc.stderr[-2000:]


# ---------------------------------------------------------------------------
# New edge-case tests (bead meshmonk-modernization-ald)
# ---------------------------------------------------------------------------


class TestZeroIterations:
    """Document behavior of num_iterations=0 across registration functions.

    Uniform behavior (all three):
    - rigid_register:    returns unchanged input (iterations_run=0)
    - nonrigid_register: returns unchanged input (iterations_run=0, displacement_field=zeros)
    - pyramid_register:  returns unchanged input (iterations_run=0)

    The C++ wrapper performs the pass-through before invoking the loop,
    so allocation / normal-recomputation / round-trip still occurs.
    """

    def test_rigid_zero_iterations_returns_unchanged_input(self):
        """rigid_register with num_iterations=0 returns input unchanged (iterations_run=0)."""
        feat, faces, flags = _make_features()
        result = meshmonk.rigid_register(
            floating_features=feat,
            target_features=feat,
            floating_faces=faces,
            target_faces=faces,
            floating_flags=flags,
            target_flags=flags,
            num_iterations=0,
        )
        assert result.iterations_run == 0
        np.testing.assert_array_equal(result.aligned_features, feat)

    def test_nonrigid_zero_iterations_returns_unchanged_input(self):
        """nonrigid_register with num_iterations=0 returns input unchanged (iterations_run=0)."""
        feat, faces, flags = _make_features()
        result = meshmonk.nonrigid_register(
            floating_features=feat,
            target_features=feat,
            floating_faces=faces,
            target_faces=faces,
            floating_flags=flags,
            target_flags=flags,
            num_iterations=0,
        )
        assert result.iterations_run == 0
        np.testing.assert_array_equal(result.aligned_features, feat)

    def test_nonrigid_zero_iterations_displacement_field_is_zero(self):
        """nonrigid_register with num_iterations=0 returns all-zero displacement_field."""
        feat, faces, flags = _make_features()
        result = meshmonk.nonrigid_register(
            floating_features=feat,
            target_features=feat,
            floating_faces=faces,
            target_faces=faces,
            floating_flags=flags,
            target_flags=flags,
            num_iterations=0,
        )
        assert np.all(result.displacement_field == 0.0)

    def test_pyramid_zero_iterations_returns_unchanged_input(self):
        """pyramid_register with num_iterations=0 returns input unchanged (per_layer_iterations=[0,...])."""
        feat, faces, flags = _make_features()
        result = meshmonk.pyramid_register(
            floating_features=feat,
            target_features=feat,
            floating_faces=faces,
            target_faces=faces,
            floating_flags=flags,
            target_flags=flags,
            num_iterations=0,
        )
        np.testing.assert_array_equal(result.aligned_features, feat)
        assert all(i == 0 for i in result.per_layer_iterations)


class TestDegenerateMeshes:
    """Document behavior of degenerate mesh inputs.

    All tested via rigid_register (the lightest pipeline).
    """

    def test_single_vertex_raises_degenerate_input(self):
        """A single-vertex floating mesh raises MeshMonkError(DegenerateInput)."""
        feat, faces, flags = _make_features()
        single_vert = np.array([[0.0, 0.0, 0.0, 0.0, 0.0, 1.0]], dtype=np.float32)
        single_flags = np.ones(1, dtype=np.float32)
        # Non-empty faces so the zero-range bounding-box check is the one reached.
        single_faces = np.array([[0, 0, 0]], dtype=np.int32)
        with pytest.raises(meshmonk.MeshMonkError, match="DegenerateInput"):
            meshmonk.rigid_register(
                floating_features=single_vert,
                target_features=feat,
                floating_faces=single_faces,
                target_faces=faces,
                floating_flags=single_flags,
                target_flags=flags,
            )

    def test_empty_vertex_raises_degenerate_input(self, empty_registration_kwargs):
        """A zero-row floating mesh raises MeshMonkError(DegenerateInput)."""
        feat, faces, flags = _make_features()
        empty_feat = empty_registration_kwargs["floating_features"]
        empty_flags = empty_registration_kwargs["floating_flags"]
        empty_faces = empty_registration_kwargs["floating_faces"]
        with pytest.raises(meshmonk.MeshMonkError, match="DegenerateInput"):
            meshmonk.rigid_register(
                floating_features=empty_feat,
                target_features=feat,
                floating_faces=empty_faces,
                target_faces=faces,
                floating_flags=empty_flags,
                target_flags=flags,
            )

    def test_single_face_mesh_raises_insufficient_inliers(self):
        """A 3-vertex / 1-face floating mesh raises MeshMonkError(InsufficientInliers).

        The C++ ICP correspondences require >=4 inlier vertices; 3 is too few.
        """
        feat, faces, flags = _make_features()
        rng = np.random.RandomState(42)
        sv = rng.randn(3, 3).astype(np.float32)
        sn = rng.randn(3, 3).astype(np.float32)
        # Normalize normals so they are non-degenerate
        sn /= np.linalg.norm(sn, axis=1, keepdims=True)
        sf = np.hstack([sv, sn])
        sfac = np.array([[0, 1, 2]], dtype=np.int32)
        sfl = np.ones(3, dtype=np.float32)
        with pytest.raises(meshmonk.MeshMonkError, match="InsufficientInliers"):
            meshmonk.rigid_register(
                floating_features=sf,
                target_features=feat,
                floating_faces=sfac,
                target_faces=faces,
                floating_flags=sfl,
                target_flags=flags,
            )


class TestNonFiniteFeatures:
    """Non-finite values (NaN / inf) in features are rejected at the Python boundary.

    Without this validation, NaN/inf causes the C++ eigenvector decomposer to fail
    once per iteration before eventually raising MeshMonkError(DecompositionFailed).
    _prepare_arrays intercepts and raises a clear ValueError instead.
    """

    @pytest.mark.parametrize(
        "nonfinite_value, label",
        [
            (np.nan, "NaN"),
            (np.inf, "inf"),
        ],
    )
    def test_nonfinite_floating_normals_raises_value_error(
        self, nonfinite_value, label
    ):
        feat, faces, flags = _make_features()
        bad_feat = feat.copy()
        bad_feat[:, 3:] = nonfinite_value  # corrupt normals columns only
        with pytest.raises(ValueError, match="floating features contain non-finite"):
            meshmonk.rigid_register(
                floating_features=bad_feat,
                target_features=feat,
                floating_faces=faces,
                target_faces=faces,
                floating_flags=flags,
                target_flags=flags,
            )

    def test_nonfinite_floating_positions_raises_value_error(self):
        feat, faces, flags = _make_features()
        bad_feat = feat.copy()
        bad_feat[0, 0] = np.nan  # corrupt a position value
        with pytest.raises(ValueError, match="floating features contain non-finite"):
            meshmonk.rigid_register(
                floating_features=bad_feat,
                target_features=feat,
                floating_faces=faces,
                target_faces=faces,
                floating_flags=flags,
                target_flags=flags,
            )

    def test_nonfinite_target_raises_value_error(self):
        feat, faces, flags = _make_features()
        bad_feat = feat.copy()
        bad_feat[:, 3:] = np.inf
        with pytest.raises(ValueError, match="target features contain non-finite"):
            meshmonk.rigid_register(
                floating_features=feat,
                target_features=bad_feat,
                floating_faces=faces,
                target_faces=faces,
                floating_flags=flags,
                target_flags=flags,
            )


class TestDtypeCoercion:
    """Document silent dtype coercion in _prepare_arrays (Pattern B).

    Current behavior: float64 features/flags and int64 faces are silently coerced
    to float32/int32 via np.asarray(..., dtype=...) with no warning emitted.
    The output is always float32 regardless of input dtype.
    """

    @pytest.mark.parametrize(
        "feat_dtype, faces_dtype, flags_dtype",
        [
            (np.float64, np.int32, np.float32),  # float64 features only
            (np.float32, np.int64, np.float32),  # int64 faces only
            (np.float32, np.int32, np.float64),  # float64 flags only
            (np.float64, np.int64, np.float64),  # all wider dtypes
        ],
    )
    def test_dtype_coercion_succeeds_silently(
        self, feat_dtype, faces_dtype, flags_dtype
    ):
        """Wider dtypes are silently coerced to float32/int32 without warning or error.

        Current behavior: np.asarray(x, dtype=float32/int32) coerces silently —
        no DeprecationWarning, no TypeError raised.
        """
        import warnings

        feat, faces, flags = _make_features()
        feat_in = feat.astype(feat_dtype)
        faces_in = faces.astype(faces_dtype)
        flags_in = flags.astype(flags_dtype)

        with warnings.catch_warnings(record=True) as w:
            warnings.simplefilter("always")
            result = meshmonk.rigid_register(
                floating_features=feat_in,
                target_features=feat_in,
                floating_faces=faces_in,
                target_faces=faces_in,
                floating_flags=flags_in,
                target_flags=flags_in,
            )

        # No warnings should be emitted for dtype coercion
        dtype_warnings = [x for x in w if "dtype" in str(x.message).lower()]
        assert dtype_warnings == [], f"Unexpected dtype warnings: {dtype_warnings}"

        # Output is always float32 regardless of input dtype
        assert result.aligned_features.dtype == np.float32


class TestFaceIndexRange:
    """Out-of-range or negative face indices raise MeshMonkError(DegenerateInput) (mm-jsp, mm-svi)."""

    @pytest.mark.parametrize("bad", [-1, 10, 1000])
    @pytest.mark.parametrize("which", ["floating_faces", "target_faces"])
    @pytest.mark.parametrize(
        "register",
        [
            meshmonk.rigid_register,
            meshmonk.nonrigid_register,
            meshmonk.pyramid_register,
        ],
    )
    def test_register_names_bad_face_array(self, register, which, bad):
        feat, faces, flags = _make_features()
        bad_faces = faces.copy()
        bad_faces[0, 2] = bad
        kwargs = dict(
            floating_features=feat,
            target_features=feat,
            floating_faces=faces,
            target_faces=faces,
            floating_flags=flags,
            target_flags=flags,
        )
        kwargs[which] = bad_faces
        with pytest.raises(meshmonk.MeshMonkError, match=which) as exc:
            register(**kwargs)
        assert exc.value.code == meshmonk.RegistrationError.DegenerateInput

    def test_zero_row_features_with_faces_raises(self):
        feat, faces, flags = _make_features()
        with pytest.raises(meshmonk.MeshMonkError, match="floating_faces"):
            meshmonk.rigid_register(
                floating_features=np.zeros((0, 6), dtype=np.float32),
                target_features=feat,
                floating_faces=faces,
                target_faces=faces,
                floating_flags=np.zeros(0, dtype=np.float32),
                target_flags=flags,
            )

    def test_primitives_reject_bad_faces(self):
        """The C++ guard covers primitives called without the Python wrapper."""
        feat, faces, flags = _make_features()
        bad = np.array([[0, 1, 99]], dtype=np.int32)
        calls = [
            lambda: meshmonk.compute_normals(feat[:, :3].copy(), bad),
            lambda: meshmonk.features_from_vertices(feat[:, :3], bad),
            lambda: meshmonk.downsample_mesh(feat, bad, flags, downsample_ratio=0.5),
            lambda: meshmonk.compute_nonrigid_transform(
                feat, feat, bad, flags, np.ones(len(feat), dtype=np.float32)
            ),
        ]
        for call in calls:
            with pytest.raises(meshmonk.MeshMonkError, match="DegenerateInput"):
                call()


class TestDecompositionFailureSurfaced:
    """Finite but overflow-prone features raise a clear MeshMonkError, never NaN output (mm-2yw.2.1, upstream #16).

    Only the rigid path builds the Horn Q matrix; nonrigid and pyramid reach it
    only through ``rigid_params`` pre-alignment. Without pre-alignment those two
    fail earlier and differently: InlierDetector clamps sigma to [0.1, 10]
    (absolute units), so every weight is 0 and InsufficientInliers is raised.
    A NaN aligned mesh cannot slip through either path, because the final
    inlier pass gives NaN vertices weight NaN, which never counts as > 0.
    """

    @staticmethod
    def _huge_pair(scale=1e18):
        feat, faces, flags = _make_features(n=30)
        floating = feat.copy()
        floating[:, :3] *= np.float32(scale)
        target = floating.copy()
        target[:, :3] += np.float32(0.05 * scale)
        return dict(
            floating_features=floating,
            target_features=target,
            floating_faces=faces,
            target_faces=faces,
            floating_flags=flags,
            target_flags=flags,
        )

    @pytest.mark.parametrize(
        "register, kwargs",
        [
            (meshmonk.rigid_register, {}),
            (meshmonk.nonrigid_register, {"rigid_params": {}}),
            (meshmonk.pyramid_register, {"rigid_params": {}}),
        ],
        ids=["rigid", "nonrigid+prealign", "pyramid+prealign"],
    )
    def test_decomposition_failure_raises(self, register, kwargs):
        with pytest.raises(meshmonk.MeshMonkError) as exc:
            register(**self._huge_pair(), **kwargs)
        assert exc.value.code == meshmonk.RegistrationError.DecompositionFailed

    @pytest.mark.parametrize(
        "register", [meshmonk.nonrigid_register, meshmonk.pyramid_register]
    )
    @pytest.mark.parametrize("scale", [1e10, 1e18])
    def test_nonrigid_paths_raise_not_nan(self, register, scale):
        try:
            result = register(**self._huge_pair(scale))
        except (meshmonk.MeshMonkError, ValueError):
            return
        assert np.isfinite(result.aligned_features).all()


class TestRepeatedVertexFaces:
    """A face that repeats a vertex is skipped, not fed to OpenMesh (mm-svi.1).

    OpenMesh add_face with duplicate vertex handles corrupted the heap. Such a
    face has zero area, so skipping it equals removing it from the input.
    """

    @staticmethod
    def _mesh():
        trimesh = pytest.importorskip("trimesh")
        m = trimesh.creation.icosphere(subdivisions=2)
        feat = meshmonk.features_from_vertices(
            m.vertices.astype(np.float32), m.faces.astype(np.int32)
        )
        faces = np.asarray(m.faces, dtype=np.int32)
        bad = np.vstack([faces, [[3, 3, 4], [5, 6, 5]]]).astype(np.int32)
        return feat, faces, bad, np.ones(len(feat), dtype=np.float32)

    def test_compute_normals_equals_dropping_the_face(self):
        feat, faces, bad, _ = self._mesh()
        pos = np.ascontiguousarray(feat[:, :3])
        np.testing.assert_array_equal(
            meshmonk.compute_normals(pos, bad), meshmonk.compute_normals(pos, faces)
        )

    def test_primitives_do_not_crash(self):
        feat, _, bad, flags = self._mesh()
        meshmonk.downsample_mesh(feat, bad, flags, downsample_ratio=0.5)
        meshmonk.compute_nonrigid_transform(feat, feat, bad, flags, flags)

    @pytest.mark.parametrize(
        "register", [meshmonk.nonrigid_register, meshmonk.pyramid_register]
    )
    def test_register_does_not_crash(self, register):
        feat, _, bad, flags = self._mesh()
        result = register(
            floating_features=feat,
            target_features=feat,
            floating_faces=bad,
            target_faces=bad,
            floating_flags=flags,
            target_flags=flags,
            num_iterations=8,
        )
        assert np.isfinite(result.aligned_features).all()
