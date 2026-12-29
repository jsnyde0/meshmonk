"""inlier_sigma_min / inlier_sigma_max and the units warning (mm-ml8)."""

import numpy as np
import pytest

import meshmonk

trimesh = pytest.importorskip("trimesh")

WARNING = "beyond the inlier cut-off"


def _pair(scale: float):
    """An icosphere and a slightly deformed copy, both scaled."""
    floating = trimesh.creation.icosphere(subdivisions=2)
    target = floating.copy()
    target.vertices = target.vertices * [1.05, 1.0, 0.97] + [0.02, 0.0, 0.01]
    floating.apply_scale(scale)
    target.apply_scale(scale)
    return floating, target


REGISTER = {
    "nonrigid": (meshmonk.nonrigid_register, {"num_iterations": 10}),
    "pyramid": (
        meshmonk.pyramid_register,
        {"num_iterations": 6, "num_pyramid_layers": 2},
    ),
}


@pytest.mark.parametrize("kind", REGISTER)
def test_large_units_need_scaled_bounds(kind, capfd):
    register, kwargs = REGISTER[kind]
    floating, target = _pair(1e5)
    with pytest.raises(meshmonk.MeshMonkError, match="InsufficientInliers"):
        register(floating=floating, target=target, **kwargs)
    assert WARNING in capfd.readouterr().err

    k = 1e4  # this pair is 1e4 times a radius-10 one
    result = register(
        floating=floating,
        target=target,
        inlier_sigma_min=0.1 * k,
        inlier_sigma_max=10 * k,
        transform_sigma=3 * k,
        **kwargs,
    )
    assert WARNING not in capfd.readouterr().err
    assert (result.final_inlier_weights > 0).sum() >= 4

    assert np.isfinite(result.aligned_vertices).all()


@pytest.mark.parametrize(
    "far_count, far, warns", [(10, 400.0, False), (55, 150.0, True)]
)
def test_warning_follows_the_majority_not_the_average(far_count, far, warns, capfd):
    """Cut-off is 120. A few very far points raise the average; they must not warn."""
    floating = np.zeros((100, 6), np.float32)
    floating[:, 5] = 1.0
    corresponding = floating.copy()
    corresponding[:, 0] = 2.0
    corresponding[:far_count, 0] = far
    weights = meshmonk.compute_inlier_weights(
        floating, corresponding, np.ones(100, np.float32)
    )
    assert (WARNING in capfd.readouterr().err) is warns
    assert (weights[:far_count] < 1e-6).all()


def test_explicit_defaults_are_bit_identical_and_silent(capfd):
    floating, target = _pair(50.0)
    for register in (
        meshmonk.rigid_register,
        meshmonk.nonrigid_register,
    ):
        a = register(floating=floating, target=target, num_iterations=5)
        b = register(
            floating=floating,
            target=target,
            num_iterations=5,
            inlier_sigma_min=0.1,
            inlier_sigma_max=10.0,
        )
        np.testing.assert_array_equal(a.aligned_features, b.aligned_features)
    assert WARNING not in capfd.readouterr().err


def test_rigid_uses_the_bounds():
    floating, target = _pair(50.0)
    kwargs = dict(floating=floating, target=target, num_iterations=3)
    a = meshmonk.rigid_register(**kwargs)
    b = meshmonk.rigid_register(
        **kwargs, inlier_kappa=2.0, inlier_sigma_min=0.01, inlier_sigma_max=0.5
    )
    assert not np.array_equal(a.aligned_vertices, b.aligned_vertices)


@pytest.mark.parametrize(
    "lo, hi", [(0.0, 10.0), (-1.0, 10.0), (5.0, 1.0), (np.nan, 1.0), (0.1, np.inf)]
)
def test_bad_bounds_raise_value_error(lo, hi):
    floating, target = _pair(50.0)
    for register in (
        meshmonk.rigid_register,
        meshmonk.nonrigid_register,
        meshmonk.pyramid_register,
    ):
        with pytest.raises(ValueError, match="sigma_min"):
            register(
                floating=floating,
                target=target,
                inlier_sigma_min=lo,
                inlier_sigma_max=hi,
            )
    feat = np.ones((8, 6), np.float32)
    with pytest.raises(ValueError, match="sigma_min"):
        meshmonk.compute_inlier_weights(
            feat, feat, np.ones(8, np.float32), sigma_min=lo, sigma_max=hi
        )
