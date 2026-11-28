# NeighbourFinder::update at 100K nonrigid: timer artifact, pull/push gap, Morton query order (bead mm-u0v)

Follows `symcorrfilter-breakdown-20261128-bv3.md`. Host: i7-12650H (6P+4E), shared with other agents (load avg 5–15 during runs).

## Result

- **NeighbourFinder::update is about 19% faster at 100K nonrigid (load-normalised), with output bit-identical.** The change visits queries in Morton (Z-order) of their positions instead of mesh-vertex order. Each query is still answered independently and written to its own row.
- **The ~168 ms/iter "outside tree_query" in bv3 was mostly a timer artifact.** Each ~1 µs `tree_query` scope was truncated to whole µs. With nanosecond accumulation, `tree_query` is ~85–90% of `NeighbourFinder::update`. Real non-traversal work (query copy, warm-start ceiling, copy-out) is ~3%.
- **The pull/push gap is the tree traversal itself.** Pull queries cost 2.6 µs each, push queries 1.0 µs. Pull queries are the target scan's points, and the scan covers far more than the template (bbox ±300 vs ±75 mm). Most target points sit far from the floating mesh, so their k-NN search goes wider. Target vertex order is also less spatially coherent than the template's, which is why reordering helps pull and not push.

## Step 1: timer truncation (commit `51d3212`)

`ScopedTimer` truncated each scope to whole microseconds (`duration_cast<microseconds>`) before accumulating. Test `tests/test_profiling_precision_u0v.py` (profiling build only) failed on the old code. At 1K, `tree_query` showed as **8.6%** of `NeighbourFinder::update`. The fix accumulates `total_ns` and derives `total_us` from it. The exported `{total_us, count}` shape (ADR-004 D2) is unchanged.

One 100K nonrigid run with ns timers, plus diagnostic-only per-direction labels and a per-query `warm_start_ceiling` label. These labels are not committed (ADR-006 D4). Patch: `diag-direction-tags.patch`, scratch only.

| Label (per call / per query) | pull | push |
|---|---|---|
| `NeighbourFinder::update` ms/call | 297.9 | 128.8 |
| `tree_query` µs/query | 2.624 | 0.973 |
| `tree_query` share of NF::update | 88% | 76% |
| `warm_start_ceiling` µs/query | 0.087 | 0.066 |

The non-diagnostic run (ns timers, no extra labels) gives 173.5 ms/call `NeighbourFinder::update` and 1.607 µs/query `tree_query`. That leaves 0.13 µs/query outside the tree, of which ~0.08 µs is the nested timer's own overhead.

Nearest-neighbour geometry at the initial pose (scipy, k=3, 6-D features):

| direction | k-th dist median | p90 | max |
|---|---|---|---|
| push (tree = target, queries = floating) | 32.8 | 55.4 | 70.8 |
| pull (tree = floating, queries = target) | 61.4 | 200 | 315 |

## Step 2: candidates tried

Bench: symmetric `compute_correspondences` on a 100K pose after 60 nonrigid iterations (a fresh filter each call, so no warm start). Pinned to one P-core with `taskset -c 2`, 15 reps, base and new alternated 3x.

| Candidate | base NF::update min ms/call | new min ms/call | Verdict |
|---|---|---|---|
| Row-major snapshot of tree points (1 cache line per point) | 132–143 | 131–144 | **null**, not landed |
| Morton query order (natural vs Z-order of queries, per direction, tree unchanged) | pull 234–238 / push 74–82 | pull 187–196 / push 81–83 | pull −20%, push none |
| Morton order inside `NeighbourFinder::update` (landed) | 132.2–137.0 | 107.8–111.3 | **−19%** |

Random query order is ~30% slower than natural order. So locality of consecutive queries matters, and the template's vertex order is already coherent.

## Step 3: same-session profile A/B (Verification target)

`taskset -c 2 .venv-<v>/bin/python profiling/run_profile.py --tiers 100k --modes nonrigid --runs 3 --warmup 1` (median of 3). Run order: base, new, base again. Base = `51d3212` (ns timers), new = `51d3212` + Morton order.

| Label (ms/call) | base (1st) | new | base (2nd) |
|---|---|---|---|
| `NeighbourFinder::update` | 146.77 | **103.02** | 173.92 |
| `SymmetricCorrespondenceFilter::update` | 346.52 | **251.76** | 411.45 |
| `SymCorr::pull_filter_update` | 221.91 | 151.50 | 263.57 |
| `SymCorr::push_filter_update` | 88.48 | 69.60 | 105.27 |
| `NonrigidRegistration::update` (whole run, ms) | 103527 | 80435 | 123654 |

Host load drifted between runs, so the raw ms (−30% vs the 1st base) overstate the win. A load-robust ratio divides NF time by the rest of the run, which this change does not touch. NF::update × 403 calls / (whole run − NF):

| | base (1st) | new | base (2nd) |
|---|---|---|---|
| NF / non-NF | 1.333 | **1.067** | 1.308 |

That is **−19 to −20%** NF::update time, matching the bench. Pull/push ratio falls from 2.5x to 2.2x.

## Bit-identity gate (default build, `MESHMONK_PROFILING` off)

- `pytest tests/ -q --ignore=tests/test_golden.py`: exit 0 (427 collected, 10 skipped, 0 failed)
- `pytest tests/test_golden.py -v -m 'not advisory'`: 3 passed, 1 deselected
- `MESHMONK_BIT_IDENTICAL=1 pytest tests/test_neighbour_rebuild_1f8.py tests/test_neighbour_caching_729.py -q`: 8 passed (exact match to the fixture)

## Follow-ups (not done here)

- `tree_query` is still ~10–11% of the profile total, ~85% of NF::update. Further gains need fewer node visits or parallelism: size-gated OpenMP over queries at ≥100K, or a nanoflann bump. Both are design forks for the driver.
- Pull's far queries (target regions the template never covers) dominate. Skipping or capping queries for flag-0 target points would change output, so it is not a bit-identical option.
