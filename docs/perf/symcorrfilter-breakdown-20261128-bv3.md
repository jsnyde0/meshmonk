# SymmetricCorrespondenceFilter::update breakdown at 100K nonrigid (bead mm-bv3)

Baseline: post-mm-1f8 (`1d9615a`) plus the diagnostic-only ScopedTimers added by this bead.
Follows `neighbourfinder-build-kdtree-20261128-1f8.md` and `hotspot-profile-20260424-729-postcache.md`.

## Result

**Dominant sub-bucket: the push/pull `NeighbourFinder::update` queries, not the post-NF affinity work.**
`SymCorr::pull_filter_update` alone is **60.9%** of `SymmetricCorrespondenceFilter::update` (352.9 of 579.6 ms/call);
push + pull filter updates together are **85.2%**, and `NeighbourFinder::update` inside them accounts for **80.9%** of the parent
(233.77 ms x 403 calls / 201 iterations = 468.7 ms per iteration). The bead's premise (triplet assembly and sparse construct
dominate the remainder) is contradicted: affinity assembly + `setFromTriplets` + `fuse_affinities` total about 4%.

## Method

- Profiling build: `CMAKE_BUILD_PARALLEL_LEVEL=4 uv pip install -C cmake.define.MESHMONK_PROFILING=ON --reinstall .` (non-editable;
  an editable install is silently rebuilt as default by `uv run`, so run the driver with `uv run --no-sync python profiling/run_profile.py ...`,
  script path rather than `-m`, so the repo-local `meshmonk/` package does not shadow the installed extension).
- Driver: `profiling/run_profile.py --tiers 100k --modes nonrigid --runs 3 --warmup 1` (median of 3), symmetric default params, 201 ICP iterations.
- New labels (compile to nothing without `MESHMONK_PROFILING`): `SymCorr::{push_filter_update, pull_filter_update, pull_rebuild_kdtree,
  get_affinity_copies, normalize_equalize, fuse_affinities, pull_flags_spmv, affinity_to_correspondences}` in
  `SymmetricCorrespondenceFilter.cpp`; `CorrespondenceFilter::{_update_affinity, affinity_triplet_loop, setFromTriplets, affinity_to_correspondences}`
  in `CorrespondenceFilter.cpp` (these aggregate push + pull: 402 calls). `normalize_equalize` never fired (`equalizePushPull` is off by default).
- Host was under load during the run (absolute ms/call is about 3x the 188 ms/call recorded post-cache in mm-729); read the **shares**, which are
  within-run ratios, not the absolute ms. Timer overhead 113 ns/scope; `tree_query` has 40.3M scopes (about 4.6 s of timer cost in 3 x ~100 s).

## Breakdown of SymmetricCorrespondenceFilter::update (579.6 ms/call, 201 calls)

| Sub-bucket | ms/call | Share of SymCorr::update |
|---|---|---|
| `SymCorr::pull_filter_update` (NF query + affinity, pull dir) | 352.9 | 60.9% |
| `SymCorr::push_filter_update` (NF query + affinity, push dir) | 140.7 | 24.3% |
| `SymCorr::pull_rebuild_kdtree` (required per mm-1f8) | 62.0 | 10.7% |
| `SymCorr::fuse_affinities` | 11.75 | 2.0% |
| `SymCorr::affinity_to_correspondences` | 8.76 | 1.5% |
| `SymCorr::get_affinity_copies` | 1.47 | 0.3% |
| `SymCorr::pull_flags_spmv` | 1.07 | 0.2% |
| unattributed (flag binarise, rebinds, set_output allocs) | ~0.9 | 0.2% |

### Inside the push + pull filter updates (493.6 ms per iteration = 2 x `CorrespondenceFilter::update` at 246.8 ms)

| Label | per-iteration ms | Share of SymCorr::update |
|---|---|---|
| `NeighbourFinder::update` (403 calls, 233.77 ms each) | 468.7 | 80.9% |
| of which `NeighbourFinder::tree_query` (40.3M queries, 1.5 us each) | 301.0 | 51.9% |
| of which NF::update outside tree_query (warm-start ceiling gather, result copy-out, per-query timer overhead) | ~167.7 | ~28.9% |
| `CorrespondenceFilter::_update_affinity` (2 x 6.80 ms) | 13.6 | 2.3% |
| of which `affinity_triplet_loop` (2 x 1.71) | 3.4 | 0.6% |
| of which `setFromTriplets` (2 x 4.17) | 8.3 | 1.4% |
| `CorrespondenceFilter::affinity_to_correspondences` (201 calls, pull only) | 11.65 | 2.0% |

Whole-run context: `SymmetricCorrespondenceFilter::update` is 15.9% of the profile total in this run's table (`NonrigidRegistration::update` is 23.4%;
its single call is the whole run). `NeighbourFinder::build_kdtree` fell to 204 calls (62.1 ms each, 1.7%), confirming mm-1f8.

## Findings that shape the follow-up

1. Pull costs 2.5x push (352.9 vs 140.7 ms) for the same row counts. Push queries a static tree built once; pull queries a tree rebuilt each iteration
   over the moving floating mesh. Cause not isolated here (candidates: warm-start ceiling less effective or cache-colder traversal on the freshly built tree;
   `rebuild_kdtree` re-orders storage).
2. About 168 ms/iter of `NeighbourFinder::update` sits outside `tree_query`. `NeighbourFinder.hpp` was outside this bead's file scope, so it is not subdivided.
   Per-query timer overhead is a small part (about 23 ms/iter); the remainder is the warm-start gather over k cached neighbours (cache-missing reads into the source matrix)
   and per-query copy-out, both candidates for a cheaper query loop.
3. Triplet assembly, sparse construct, and fuse (the bead's original targets) total about 4%: not worth optimising ahead of the NF loop.
