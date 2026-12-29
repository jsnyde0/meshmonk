# Verification inventory — meshmonk

Canonical per-repo inventory of verification mechanisms, rungs of reach, and fit profiles. Successor to the earlier harness inventory (seeded 2026-08-09, dotpi-aut6.8); rewritten 2026-11-28 from `docs/verification-audit-2026-11-28.md` (mm-fr7). Times marked "loaded" were measured on a shared host (load ~34) and run 3-5x above an idle machine.

## CI state

Since 2026-11-28 (commits `997ceaa..524289c`) the PR CI matrix reaches pytest: the stub check runs outside the checkout, and tests that spawn `python -c` subprocesses run them with `cwd=tmp_path`, so the source `meshmonk/` directory no longer shadows the installed package. Ubuntu cells are green, macOS moved to `macos-15`, and Windows is fixed via `.gitattributes` (`*.obj` and `*.csv` marked `-text`).

Observed 2026-11-28, run 46130454857 on `16d2685`: every job green (17 build-and-test cells incl. windows + macos-15, typecheck, C++ unit tests, integration, cibuildwheel, docs) except **pre-commit**, red only on clang-format of `library/src/CorrespondenceFilter.cpp` and `SymmetricCorrespondenceFilter.cpp` from `0a76ac6` (mm-rx9). Run `uvx pre-commit install` in every worktree so this is caught at commit time.

Main has no required checks. The guardrail is the CI check the stamping seat runs before closing a bead: `AGENTS.md`, "CI check before closing a bead".

## Mechanisms

- **Gate command (local)** — `uv run pytest tests/ -q --ignore=tests/test_golden.py && uv run pytest tests/test_golden.py -v -m "not advisory"` (full manifest below).
  - Speed: ~48s idle; ~4.5 min loaded.
  - Catches: binding, API and CLI regressions; numeric drift on the real face scan.
  - Useful when: any change to `library/src`, `bindings/`, `meshmonk/`.
  - Less useful when: perf, profiling-ON code, installed-wheel layout, unpinned-dependency drift (`uv.lock` masks it).
- **Golden Tier 3** (`tests/test_golden.py -m "not advisory"`, nightly and in the gate) — the only loop comparing real nonrigid/pyramid output numerically (RMSE tolerance vs committed `tests/golden/*.npz`).
  - Speed: ~24s idle; 2m07s loaded.
  - Catches: numeric drift in the algorithms.
  - Useful when: C++ algorithm changes.
  - Less useful when: cross-platform comparisons. Tier 3.5 legacy-baseline stays advisory (FP drift, `continue-on-error`).
- **Python suite** (`pytest tests/ --ignore=tests/test_golden.py`) — Tier 1 analytical and Tier 2 cube fixtures, CLI via CliRunner, type hints.
  - Speed: ~24s idle; 2m19s loaded.
  - Catches: API/CLI behaviour regressions.
  - Less useful when: C++ classes need per-class failure signals (tested only through Python until gtest, mm-0bs, lands).
- **Demo smoke** (`tests/test_demo_scripts.py`) — runs the demo scripts end to end.
  - Speed: ~50-75s. Needs `uv sync --extra dev --extra io` (matplotlib).
  - Catches: demo scripts rotting; `demo/Template.obj` drift from `data/`.
  - Useful when: changes to the public API, demo assets, or `meshmonk/io`.
- **Property tests** (`tests/test_properties.py`, hypothesis) — registration invariants (SE(3) recovery, malformed input raises `MeshMonkError`, `downsample_mesh` never grows and keeps faces valid).
  - Speed: ~2s.
  - Catches: edge cases example tests miss.
  - Useful when: input validation, downsampling, rigid registration changes.
- **Typecheck** (`uv run pyright meshmonk/`) — ~10s. Catches Python typing and stub-consumer breakage. Less useful when: C++ behaviour.
- **Lint/format** (`uvx pre-commit run --all-files`) — ruff (pinned v0.15.11 to match `uv.lock`), ruff-format, clang-format, cmake-format, eof fixer. ~17s. Passes at HEAD. Hooks run with `--fix` and rewrite files, so run it in a throwaway worktree or on a clean tree you can inspect.
- **Stub check** (CI step) — regenerate `meshmonk/_meshmonk_core.pyi` via nanobind stubgen and AST-compare with the tracked stub. Catches binding signature drift with no C++ test. Run it from outside the source tree.
  - Useful when: any `bindings/bindings.cpp` change.
- **CLI smoke** — `uv run meshmonk rigid data/Template.obj data/demoFace.obj --out <file>`; ~41s loaded; expect `Saved result to ...` and a non-empty file. CI runs it as integration-test against real demo meshes.
- **Benchmarks** (`OMP_NUM_THREADS=1 uv run pytest benchmarks/ --benchmark-only --benchmark-min-rounds=2 -k 1K`) — 69s loaded.
  - Useful when: same-host before/after on an idle machine (ADR-002 D4).
  - CI gate (`benchmarks-nightly.yml`, ADR-002 D6): builds the pushed branch and `origin/main` in one job and fails on >20% slower (pyramid 30%). Runs on branch pushes that touch compiled code or benchmarks. The nightly run on main compares main with itself, so it says nothing about main's speed.
- **Profiling** (`profiling/run_profile.py`) — needs a `-DMESHMONK_PROFILING=ON` build; see Opt-in build legs.
- **Installed-layout tests** (cibuildwheel dry-run, release sdist leg) — the only loops testing the package as a user installs it. No local equivalent documented; approximate with a fresh-venv non-editable install without the lockfile, running tests from outside the source tree.
- **Docs build** (`uv run --extra docs mkdocs build --strict`) — ~10s; CI deploy aborts on any broken link. Useful for docs and ADR edits.
- **CI** (`.github/workflows/ci.yml`) — pre-commit, pyright, pytest matrix (`--ignore=tests/test_golden.py`), CLI integration smoke, cibuildwheel dry-run. **Nightly** (`nightly.yml`) — golden characterization (Tier 3 gating, Tier 3.5 advisory) and benchmarks. Golden is excluded from PR CI because it is slow, not flaky.

## Rungs

Cheapest first; what this repo has.

| Rung | Present? | Mechanism |
|---|---|---|
| Static checks | yes, partly | pyright, ruff, clang-format, cmake-format via pre-commit (green at HEAD). No C++ warning flags or sanitizers yet (mm-63v). |
| Unit and property tests | yes, partly | pytest Tier 1/2, hypothesis (`tests/test_properties.py`). C++ classes tested only through Python; gtest is mm-0bs. |
| The app's CLI | yes | `meshmonk rigid/pyramid/demo` via `tests/test_cli.py` (CliRunner) and CI integration-test. |
| Scripted headless runs | yes | golden characterization (nightly and gate), demo smoke (`tests/test_demo_scripts.py`), benchmarks, `profiling/run_profile.py` (ON build). |
| The real thing as its user would | no | No `.agents/skills/verify-*`. `scripts/linux_e2e_smoke.sh` is docker + PNGs, manual (mm-sao). |
| Real world / human | yes, by design | Tier 3 visual sign-off in Blender/MeshLab (ADR-001 D7). |
| Mutation testing (beside the ladder) | no | none (mm-e1n, needs design). |

## Opt-in build legs

### Profiling-ON leg (mm-17k)

This leg covers the `ScopedTimer`/`g_profiler` path, which the default OFF build skips (8 tests). ADR-004 D3 holds: the default build and CI stay OFF. Build into a throwaway venv with a separate build dir:

```bash
uv venv -p 3.12 /tmp/mmprof
CMAKE_BUILD_PARALLEL_LEVEL=4 VIRTUAL_ENV=/tmp/mmprof uv pip install ".[dev,io]" \
  -Ccmake.define.MESHMONK_PROFILING=ON -Cbuild-dir=/tmp/mmprof/build
/tmp/mmprof/bin/pytest tests/test_profiling_bindings_748_2.py tests/test_profiling_driver_748_4.py -rs
```

- Measured 2026-11-28 at 2baea86, loaded host: build 2m03s at -j4; tests **74 passed, 4 skipped in 4.8s**.
- All 8 ON-only tests run and pass. The 4 skips are the mirror-image tests marked "only applies to OFF builds" (`test_profiling_bindings_748_2.py:160-175`). They are covered by the default gate.
- Run the console-script `pytest` from the checkout, not `python -m pytest`, which would import the source `meshmonk/`.

### Sanitizer leg (mm-63v)

ASan + UBSan over the non-golden suite, Linux + GCC/Clang only. Off by default (`MESHMONK_SANITIZE` is empty), so the default build is unchanged. Build into a throwaway venv with a separate build dir, then run with the console-script `pytest` from the checkout (not `python -m pytest`, which puts the source `meshmonk/` on `sys.path`):

```bash
uv venv -p 3.12 /tmp/mmasan
CMAKE_BUILD_PARALLEL_LEVEL=4 VIRTUAL_ENV=/tmp/mmasan uv pip install ".[dev,io]" \
  -Ccmake.define.MESHMONK_SANITIZE=address,undefined -Cbuild-dir=/tmp/mmasan/build
LD_PRELOAD=$(gcc -print-file-name=libasan.so) ASAN_OPTIONS=detect_leaks=0 \
  /tmp/mmasan/bin/pytest tests/ --ignore=tests/test_golden.py
# probe: proves the build is instrumented (see its docstring for the expected outcome)
cd /tmp && LD_PRELOAD=$(gcc -print-file-name=libasan.so) ASAN_OPTIONS=detect_leaks=0 \
  /tmp/mmasan/bin/python -I "$OLDPWD/scripts/asan_oob_probe.py"
```

- Measured 2026-11-28 at 524289c, loaded host: build ~10 min at -j4; suite **384 passed, 8 skipped, 2 xfailed in 15m17s, 0 sanitizer reports**.
- Probe on the same build (before 8cb650a's face-index validation): `ERROR: AddressSanitizer: heap-buffer-overflow` in `registration::convert_matrices_to_mesh`.
- The stub is not regenerated in sanitizer builds (the import needs `LD_PRELOAD`); the tracked `.pyi` is used.
- `-Wall -Wextra` is on for `meshmonk_lib` and `_meshmonk_core` in every GCC/Clang build. That is warnings only, with no `-Werror`. About 48 of them come from meshmonk sources: unused parameters in `BaseCorrespondenceFilter.hpp`, sign-compare in `helper_functions.cpp`, and deprecated OpenMesh iterator casts.

## Fit profiles

- **C++ algorithm changes (`library/src`)** — run both gate legs: the golden leg is the only check on real-mesh numeric output (~1 min idle). Add `tests/test_properties.py`. Add the mm-0bs gtest target once it lands, for per-class failures before the Python layer. Add the sanitizer leg when it exists.
- **Binding or signature changes (`bindings/bindings.cpp`)** — run the stub check (regenerate `.pyi`, AST-compare, from outside the source tree) plus `tests/test_type_hints_h31.py` and `uv run pyright meshmonk/`; pytest alone misses a stale tracked stub that pyright users consume. Then the Python suite.
- **CLI changes (`meshmonk/cli.py`) and dependency changes** — run `tests/test_cli.py` and the CLI smoke, then a fresh-venv non-editable install with no lockfile and the cibuildwheel test command from outside the source tree: the lockfile and the editable install both mask this class of failure (observed: undeclared `click`, demo data dir). A release or any epic touching `cli.py` should get a non-author journey walk.
- **Perf work (mm-1f8, mm-bv3, mm-yln)** — same-host A/B with `benchmarks/` at `OMP_NUM_THREADS=1` on an idle machine, plus `profiling/run_profile.py` on an ON build; ADR-002 D1 (FIRM) requires a measured win. Then the gate command for numeric parity. Then read the benchmark gate on the pushed branch.
- **Packaging changes (`pyproject.toml`, CMake install rules, `.gitattributes`, cibuildwheel config)** — build and test as installed: non-editable install in a fresh venv, run tests from outside the checkout, check cibuildwheel and sdist legs in CI across the OS matrix (line-ending and path issues only show on Windows/macOS). Editable `uv sync` is not evidence.
- **Docs and ADR edits** — `uv run --extra docs mkdocs build --strict`.
- **Demo or public-API changes** — `tests/test_demo_scripts.py` (needs `--extra io`), then the gate command.

## Refactoring fit profile (gate manifest — dotpi-aut6.8, 2026-08-09)

Per the ratified agent-first refactoring principles (dotpi-2114 notes; charter amendment V2 on dotpi-aut6.5). The files named below are GATE FILES — a refactor diff must not touch them; a needed gate edit raises to the granting brain.

- **Gate command (VERIFIED 2026-08-09, dotpi-g0uu — the combined command is ADOPTED):** `uv run pytest tests/ -q --ignore=tests/test_golden.py && uv run pytest tests/test_golden.py -v -m "not advisory"`. Measured on this machine after `uv sync --extra dev --extra io`: leg 1 exit 0 in **24s** (372 collected, 17 skipped, 0 failed); leg 2 exit 0 in **24s** (3 passed, 1 deselected). **Total ~48s**, comfortably inside the ~2–5min budget — so the golden Tier-3 layer costs far less at dispatch time than its exclusion from PR CI suggests, and there is no reason to fall back to CI's command. The `golden-not-verified-this-dispatch` flag is retired.
  - Note when reading leg 1's output: `[tool.pytest.ini_options]` already sets `addopts = "-q ..."`, so the `-q` above makes it `-qq`, which suppresses the trailing `N passed` summary line. Exit code is the signal; add `-v` if you want the count on screen.
- **Gate files (fail-closed):** ALL of `tests/` (incl. `tests/golden/*.npz`, `tests/golden/legacy_baseline/`, `tests/conftest.py`), `.github/workflows/*.yml`, `pyproject.toml` `[tool.pytest.ini_options]`.
- **D3 conformance:** the golden layer is exactly characterization-at-the-stable-seam (D3.4) — deterministic tolerance, hermetic committed fixtures; the PR-CI suite alone omits it, which is why the dispatch-time gate includes it (verified cheap, above).
- **Prerequisite:** the gate needs dev deps present — `uv sync --extra dev --extra io` (~8s warm, needs network ONCE). A sandbox without network cannot run this gate at all; that is what left the command unverified until 2026-08-09.
- **Green-at-dispatch:** checked by the dispatching brain; result recorded on the dispatched bead.
