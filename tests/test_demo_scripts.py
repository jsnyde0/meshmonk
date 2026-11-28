"""Smoke-run demo/*_demo.py headless and guard demo/ mesh copies against drift (mm-fzg)."""

from __future__ import annotations

import filecmp
import os
import subprocess
import sys
from pathlib import Path

import pytest
import trimesh

REPO = Path(__file__).resolve().parent.parent
DEMO = REPO / "demo"
DATA = REPO / "data"

# demo/ keeps its own copies so scripts/linux_e2e_smoke.sh can mount demo/ alone.
SHARED_FILES = [
    "Template.obj",
    "demoFace.obj",
    "TemplateLandmarks.csv",
    "DemoFaceLandmarks.csv",
]

DEMOS = {
    "rigid_demo.py": ["rigid_output.obj"],
    "nonrigid_demo.py": ["nonrigid_input_rigid.obj", "nonrigid_output.obj"],
    "pyramid_demo.py": ["pyramid_input_rigid.obj", "pyramid_output.obj"],
    "e2e_demo.py": ["e2e_rigid.obj", "e2e_nonrigid.obj", "e2e_pyramid.obj"],
}


@pytest.mark.parametrize("name", SHARED_FILES)
def test_demo_copy_matches_data(name):
    assert filecmp.cmp(DEMO / name, DATA / name, shallow=False), (
        f"demo/{name} differs from data/{name}; re-sync with: cp data/{name} demo/{name}"
    )


@pytest.mark.parametrize("script", DEMOS)
def test_demo_script_runs(script, tmp_path):
    pytest.importorskip("matplotlib")  # demo plots; absent from minimal test envs
    env = {
        **os.environ,
        "MPLBACKEND": "Agg",
        "MESHMONK_DEMO_OUT": str(tmp_path),
        "PYTHONIOENCODING": "utf-8",  # demos print non-ASCII; Windows pipes default to cp1252
    }
    proc = subprocess.run(
        [sys.executable, str(DEMO / script)],
        cwd=tmp_path,
        env=env,
        capture_output=True,
        text=True,
        encoding="utf-8",
        timeout=600,
    )
    assert proc.returncode == 0, proc.stdout[-2000:] + proc.stderr[-2000:]
    for out in DEMOS[script]:
        path = tmp_path / out
        assert path.is_file(), f"{script} did not write {out}"
        mesh = trimesh.load(str(path), process=False)
        assert len(mesh.vertices) > 0 and len(mesh.faces) > 0, f"{out} loaded empty"
    assert list(tmp_path.glob("*.png")), f"{script} wrote no plots"
