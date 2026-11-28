# NeighbourFinder::build_kdtree — redundant rebuild removal (bead mm-1f8)

Follows `neighbourfinder-build-kdtree-20260424-zar.md` (807 calls, 10.7% of nonrigid wall-time at 100K).

## Change (option A)

- `NeighbourFinder::set_source_points` no longer builds the tree; explicit `rebuild_kdtree()`.
  A rebound pointer / changed row count marks the tree invalid and `update()` rebuilds lazily (safety net).
- `SymmetricCorrespondenceFilter`: push source (target mesh, static) is built once in `set_target_input`;
  pull source (floating mesh, mutated in place each ICP iteration) is rebuilt once per `update()`.
- `RigidRegistration` / `NonrigidRegistration` loops no longer re-call `set_target_input` per iteration.
- `ViscoElasticTransformer`, `ScaleShifter` call `rebuild_kdtree()` explicitly (sources mutate).

Premise check: the pre-change code did 4 builds per symmetric iteration, not 2 — push 2 (loop `set_target_input` + `update()`) and
pull 2 (loop `set_floating_input` + `update()`, identical data). The pull duplicate was also redundant, so the reduction exceeds
the bead's ~50% estimate; one pull build per iteration remains and is required.

## Method

Profiling build (`-C cmake.define.MESHMONK_PROFILING=ON`), 1K meshes (`data/Template_1K.obj` -> `data/DemoFace_1K.obj`), default params,
`NeighbourFinder::build_kdtree` count from `meshmonk.profiling_dump()` after `profiling_reset()`.
Before = HEAD `547e65f`; after = this change. Bit-identity: `tests/test_neighbour_rebuild_1f8.py`.

## build_kdtree call counts

| Run | Before | After | Reduction |
|---|---|---|---|
| nonrigid, symmetric, 201 iterations | 811 | 205 | 74.7% |
| nonrigid, asymmetric, 201 iterations | 204 | 3 | 98.5% |
| rigid, symmetric, 10 iterations | 46 | 13 | 71.7% |
| pyramid, symmetric, defaults | 376 | 101 | 73.1% |

Wall-time (build_kdtree total, 1K): nonrigid sym 463756 us -> 95119 us; nonrigid asym 92517 us -> 1132 us.
The 100K wall-time figure is not re-measured here; at the zar rate (25.09 ms/call) 811 -> 205 calls projects to ~15 s saved per 100K nonrigid run.
