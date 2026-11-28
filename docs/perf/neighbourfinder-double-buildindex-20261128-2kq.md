# NeighbourFinder::build_kdtree — drop the second buildIndex (bead mm-2kq)

Follows `neighbourfinder-build-kdtree-20261128-1f8.md`.

## Change

- `rebuild_kdtree()` no longer calls `_kdTree->index->buildIndex()` after constructing
  `KDTreeEigenMatrixAdaptor`: the adaptor constructor already builds the index
  (`vendor/nanoflann.hpp`, `KDTreeEigenMatrixAdaptor` ctor). Every rebuild built the
  identical tree twice.
- `rebuild_kdtree()` sets `_kdTreeValid = false` before freeing the old tree, so a
  `bad_alloc` from the new allocation cannot leave a valid flag over a null tree.
- `rebuild_kdtree()` is a no-op while no source is bound (this guards
  `CorrespondenceFilter::rebuild_target_index()` on an unbound filter);
  `update()` returns early instead of querying a null tree.

## Method

Profiling build (`-C cmake.define.MESHMONK_PROFILING=ON`), same session, same host
(load average ~11-12 on a shared machine). 10K tier
(`data/Template_10K.obj` -> `data/DemoFace_10K.obj`), `nonrigid_register`,
`num_iterations=40`, default params, `OMP_NUM_THREADS=1`. Three runs per side;
`NeighbourFinder::build_kdtree` from `meshmonk.profiling_dump()` after `profiling_reset()`.
Before = `deeccdd` (stashed change); after = this change.

## Result

| Side | Calls/run | total_us per run | ms/call |
|---|---|---|---|
| Before | 44 | 149181, 152163, 152577 | 3.45 |
| After (session 1) | 44 | 84072, 81390, 84875 | 1.89 |
| After (session 2) | 44 | 88542, 86296, 88043 | 1.99 |

`build_kdtree` ms/call drops ~43% (3.45 -> ~1.94 ms). The remainder is the
adaptor allocation plus the one required build.

Bit-identity: `MESHMONK_BIT_IDENTICAL=1 uv run pytest tests/test_neighbour_rebuild_1f8.py tests/test_neighbour_caching_729.py -q` passes.
