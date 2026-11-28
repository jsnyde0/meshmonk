# Verification audit — 2026-11-28

`/verify audit` over meshmonk's feedback loops: tests (Python, C++), benchmarks/profiling, bindings build, CI, demo assets. Findings are filed as beads labelled `verify-audit` (list at the end). Every result below was **observed** unless marked *inferred*.

- Local runs: clean `git worktree` of `1485a35` at `/tmp/mm-verify-wt2` (out-of-tree from the driver's checkout), `CMAKE_BUILD_PARALLEL_LEVEL=8`, Python 3.13.15 via `uv`. The machine was shared with a concurrent build (load average ~34), so wall times here run 3–5x above an idle machine.
- CI evidence: `gh run list` / `gh run view --log-failed` on `main`; reference run `39832513917` (CI, `0af8809`, 2026-10-22) and the latest nightly-benchmarks run (2026-11-27).
- Not re-filed (in flight): mm-0bs (gtest harness), mm-1f8, mm-bv3, mm-yln, mm-2yw.1/.2/.3.

## Headline

**Local loops are green; CI is red end to end and has been since at least 2026-04-24.** No PR-CI cell has reached `pytest` in that window, and the nightly benchmark gate has failed on 40 of 40 nights. The repo's working gate is the local command in `.claude/verification.md`, and that gate still passes.

## What ran

| Loop | Command | Result (verbatim) | Wall time |
|---|---|---|---|
| Build + bindings | `uv sync --extra dev --extra io` | `SYNC_EXIT=0` | 4m06s (cold, loaded host) |
| Python suite (gate leg 1) | `uv run pytest tests/ --ignore=tests/test_golden.py -rfEs` | `365 passed, 8 skipped, 23 warnings in 136.57s` | 2m19s |
| Golden Tier 3 (gate leg 2) | `uv run pytest tests/test_golden.py -v -m "not advisory"` | `3 passed, 1 deselected in 126.00s` | 2m07s |
| Typecheck | `uv run pyright meshmonk/` | exit 0 (plus a "new pyright version" notice) | 10s |
| CLI smoke | `uv run meshmonk rigid data/Template.obj data/demoFace.obj --out …` | `Saved result to …`, file non-empty | 41s |
| Benchmarks smoke | `OMP_NUM_THREADS=1 uv run pytest benchmarks/ --benchmark-only --benchmark-min-rounds=2 -k 1K` | `3 passed, 6 deselected in 68.77s` | 69s |
| Lint/format | `uvx pre-commit run --all-files` (clean tree) | `ruff…Failed (Found 13 errors.)`, `ruff-format…Failed (18 files reformatted)`, `cmake-format…Failed`, `fix end of files…Failed`; clang-format, check-yaml Passed | 17s |
| Docs | `uv run --extra docs mkdocs build --strict` | 10 × `WARNING - Doc file 'decisions/ADR-00x…' contains a link '../../history/…'` → aborts | ~10s |

All 8 skips are `tests/test_profiling_bindings_748_2.py` "This test only applies to ON builds". The `-DMESHMONK_PROFILING=ON` path runs in no loop (mm-17k).

## CI state (observed via `gh`)

| Workflow / job | State | Failing step and error |
|---|---|---|
| CI › build-and-test (17 cells: ubuntu 22.04/24.04 gcc+clang, macOS-14, Windows; py3.10–3.13) | **failure, all 17** | "Verify tracked type stub matches the built module": `ModuleNotFoundError: No module named 'meshmonk._meshmonk_core'`. The "Run tests" step is therefore **skipped** in every cell (mm-bes) |
| CI › integration-test | skipped (needs build-and-test) | — |
| CI › cibuildwheel dry-run | failure | 5 tests fail in the wheel test: 4 × `ModuleNotFoundError: No module named 'click'`, plus `test_demo_runs_rigid_mode - AssertionError: Demo meshes not found.` (mm-9cw) |
| CI › pre-commit | failure | same as the local run (mm-rx9) |
| CI › deploy docs | failure | `Aborted with 10 warnings in strict mode!` (mm-pfk) |
| CI › typecheck | success | — |
| Nightly golden | success, daily | — |
| Nightly benchmarks | **failure, 40/40** | `test_bench_rigid[7K] … PercentageRegressionCheck: 224.946024748 > 20.000000000` (every scenario +177–225%; pyramid leg skipped) (mm-f2v) |
| Release | not run in window | its sdist test uses the same unpinned install, so it will hit the click failure (mm-9cw) |

Why local is green while CI is red:
- `uv.lock` pins typer 0.24.1, which still depends on click. CI installs unpinned (`uv pip install --system ".[dev,io]"`) and gets typer 0.29.3, which no longer depends on click, so the lockfile hides the failure.
- Locally `uv sync` makes an editable install, whose loader finds the `.so` even from the repo root. CI installs non-editable and runs `python -c` from the checkout root, where the source `meshmonk/` directory shadows the installed package. *Inferred* from the error plus the observed editable-loader `find_spec` result; not reproduced with a non-editable install.

## Rungs of reach (what this repo has)

| Rung | Present? | Mechanism |
|---|---|---|
| Static checks | partly | pyright on `meshmonk/` (green); ruff, clang-format, cmake-format via pre-commit (red at HEAD); **no C++ warning flags, no sanitizers** (mm-63v) |
| Unit + property tests | partly | pytest Tier 1 analytical/Tier 2 cube fixture (`tests/test_rigid_analytical.py`, `test_primitives.py`). C++ classes are tested only through Python; gtest is mm-0bs (in flight). **No property-based tool** (mm-q3y) |
| The app's CLI | yes | `meshmonk rigid/pyramid/demo` via `tests/test_cli.py` (CliRunner) plus CI integration-test (currently skipped) |
| Scripted headless runs | partly | golden characterization (`tests/test_golden.py`, nightly, green); benchmarks (red in CI); `profiling/run_profile.py` (needs an ON build). Demo scripts are exercised by nothing (mm-fzg) |
| The real thing used as its user would | **no** | no `.agents/skills/verify-*`. `scripts/linux_e2e_smoke.sh` is docker + PNGs for human eyes, manual (mm-sao) |
| Real world / human | yes, by design | Tier 3 visual sign-off in Blender/MeshLab (ADR-001 D7) |
| Mutation testing (beside the ladder) | **no** | none (mm-e1n) |

## Mechanism notes (for the inventory rewrite, mm-fr7)

- **Gate command** (`.claude/verification.md`): `uv run pytest tests/ -q --ignore=tests/test_golden.py && uv run pytest tests/test_golden.py -v -m "not advisory"`. Catches binding/API/CLI regressions plus numeric drift on the real face scan. Less useful for: perf, profiling-ON code, installed-wheel layout, unpinned-dependency drift (the lockfile masks it). The documented ~48s total held on an idle host; today it took ~4.5 min on a loaded one.
- **Golden Tier 3** is the only loop that compares real nonrigid/pyramid output numerically. Keep it in the dispatch gate. Tier 3.5 legacy-baseline stays advisory (cross-platform FP drift).
- **Stub check**: CI-only (nanobind stubgen plus AST compare against tracked `meshmonk/_meshmonk_core.pyi`). It catches binding signature drift without a C++ test. Run it from outside the source tree.
- **Benchmarks**: useful locally only as before/after on the same idle host (ADR-002 D4). The committed baseline is meaningless off its capture machine.
- **Installed-layout tests** (cibuildwheel and release sdist legs) are the only loops that test the package as a user installs it. They currently fail, and no local equivalent is documented.

## Fit profiles

- For **C++ algorithm changes in `library/src`**, prefer the gate command (both legs) because the golden leg is the only check on real-mesh numeric output and costs about 1 min idle. Add mm-0bs's gtest target once it lands, for per-class failures before the Python layer.
- For **binding or signature changes in `bindings/bindings.cpp`**, prefer the stub check (regenerate `.pyi`, AST-compare) plus `tests/test_type_hints_h31.py`, because pytest alone misses a stale tracked stub that pyright users consume.
- For **CLI or dependency changes**, prefer a fresh-venv non-editable install with no lockfile, then the cibuildwheel test command run from outside the source tree, because the lockfile and the editable install both mask exactly this class of failure (observed: click, demo data dir).
- For **perf work (mm-1f8, mm-bv3, mm-yln)**, prefer same-host A/B with `benchmarks/` at `OMP_NUM_THREADS=1` on an idle machine, plus `profiling/run_profile.py` on an ON build, because the nightly gate is currently uninformative (mm-f2v) and ADR-002 D1 (FIRM) requires a measured win.
- For **docs and ADR edits**, prefer `uv run --extra docs mkdocs build --strict` because CI's deploy aborts on any broken link.

## Property-based and mutation testing (build-it options)

- **Property**: no tool in the repo, so per the methodology add Hegel (hypothesis as fallback). Highest-value invariants: SE(3) recovery by `rigid_register`; malformed input always raises `MeshMonkError` and never crashes; `downsample_mesh` never grows and keeps faces valid. mm-q3y, design-free.
- **Mutation**: none. The Python layer is thin, so `mutmut` there measures little; real value is mutating `library/src` (Mull/dextool), which costs one extension rebuild per mutant. That becomes cheap only after mm-0bs gives a gtest target. mm-e1n, needs-design.

## Where QA (a fresh non-author journey walk) applies

The builder's rungs here stop at pytest + CliRunner on the repo checkout. A builder is blind to three things: (1) **the installed package** (wheel layout, unpinned deps, release-asset download, as the click and demo-data failures show), (2) **error journeys as a researcher reads them** (missing trimesh, offline `--download`, degenerate meshes, size-mismatched meshes from issue #17), and (3) **visual plausibility of nonrigid output**. QA kinds: *Use it* for the CLI/API quickstart and install path; *Break it* for bad input and offline download; *Measure it* for golden RMSE; *Hand to the human* for the nonrigid visual check (ADR-001 D7 Tier 3). A release, and any epic that touches `cli.py` or packaging, should get a journey walk. The skill that would carry it (`/verify scaffold`) does not exist yet: mm-sao.

## Findings filed

| Bead | P | Kind | Summary |
|---|---|---|---|
| mm-bes | 1 | design-free | CI stub step fails in all 17 cells; pytest never runs in CI |
| mm-9cw | 1 | design-free | Installed-package test legs fail 5 tests (undeclared `click`, repo-layout demo test) |
| mm-rx9 | 2 | design-free | pre-commit fails on 4 hooks at HEAD |
| mm-pfk | 2 | design-free | mkdocs `--strict` aborts on 10 broken ADR links |
| mm-f2v | 2 | needs-design | Nightly benchmark gate red 40/40: baseline not from the runner profile (ADR-002 D6) |
| mm-dky | 2 | needs-design | CI red ~7 months unnoticed: no required checks or alerting |
| mm-q3y | 3 | design-free | Property-based tests for registration invariants |
| mm-63v | 3 | design-free | C++ warnings + ASan/UBSan leg |
| mm-fzg | 3 | design-free | Demo scripts unexercised; `demo/Template.obj` drifts from `data/` |
| mm-17k | 3 | design-free | 8 profiling-ON tests skip everywhere; no ON build leg |
| mm-fr7 | 3 | design-free | Move `.claude/verification.md` to canonical `.claude/verification.md` with rungs + fit profiles |
| mm-sao | 3 | needs-design | Scaffold `verify-meshmonk` skill for non-author journey walks |
| mm-e1n | 4 | needs-design | Mutation testing: layer and tool choice |

Suggested order: mm-bes, then mm-9cw (together these unblock the whole PR matrix), then mm-rx9 and mm-pfk (CI fully green), then mm-dky so it stays green.

## Audit-process note

Running `pre-commit run --all-files` applies `--fix` and rewrites files. Run it only in a throwaway worktree; it rewrote 27 files in the first scratch worktree used here. The driver's checkout was not touched.
