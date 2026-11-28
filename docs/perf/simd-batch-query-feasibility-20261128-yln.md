# SIMD batch k-NN query feasibility (bead mm-yln) - 2026-11-28

## Question

Should meshmonk implement SIMD batch k-NN queries (several query points per
kd-tree traversal, AVX2 / NEON) in `NeighbourFinder::update()`, given that the
5jf #1 item (warm-start cache, ADR-007) has shipped? Pure study; no code changed
and nothing built.

## Recommendation

**Close as not worth it** (do not vendor-patch nanoflann for SIMD). The ceiling
is ~1.05x wall, upstream offers nothing, and a patch against a 2017 vendored
header is the most expensive way to attack a bucket that is already small.
The measured data points to a different, cheaper target: the ~83% of
`NeighbourFinder::update` that is *not* tree traversal, plus OpenMP at 100K+
(follow-up outline at the end; filing is the caller's call).

## Upstream survey (jlblancoc/nanoflann)

- Latest release 2.0.2 (2026-11-14); 2.0.0 / 2.0.1 / 1.14.0 / 1.13.0 are all
  2026. Source: https://github.com/jlblancoc/nanoflann/releases
- Vendored copy is **1.2.3** (`NANOFLANN_VERSION 0x123`, vendor/nanoflann.hpp:74;
  last touched 2017-09-14, commit 9034ee6). It is ~9 years behind.
- Current upstream `nanoflann.hpp` (fetched 2026-11-28) contains no SIMD
  intrinsics (no `immintrin`/`_mm_`/NEON) and no batch-query API. Query entry
  points remain per-point: `findNeighbors`, `knnSearch`, `radiusSearch`,
  `rknnSearch`. The only SIMD mentions are node-alignment hints
  (`NANOFLANN_NODE_ALIGNMENT`, "16 for SSE, 32 for AVX/AVX2").
- Issue/PR searches for SIMD / AVX / SSE / batch / vectorization / parallel:
  - PR #277 "Optimizations of L1 & L2 distance functors" (merged 2025-12-04):
    unrolled scalar loops, `__restrict`, relies on compiler auto-vec. Not
    batch. https://github.com/jlblancoc/nanoflann/pull/277
  - Issue #237 "parallel query ?" (closed): maintainer says queries are
    reentrant/thread-safe and parallel multi-query is the *client's* job
    (OpenMP/TBB/std::thread); doubts intra-query parallelism pays except for
    very large sets. https://github.com/jlblancoc/nanoflann/issues/237
  - PR #318 (concurrent index *build*), #302 (incremental tree), issue #165
    (parallel build): build-side, not query-side.
  - No open or closed issue/PR proposing SIMD batch/packet queries was found.
    (Search via GitHub API; absence is as of 2026-11-28 and keyword-limited.)
- Conclusion: upstream will not supply a batch API; any SIMD path is a local
  fork.

## What the code already does

library/src/NeighbourFinder.hpp `update()`:
- Serial loop over queries, one `findNeighbors` per query with
  `SearchParams(32, 0.0001f, true)` (sorted).
- ADR-007 warm-start: seeds `worstDist` from previous-iteration neighbours
  (~200 ns -> ~100 ns per `tree_query`, docs/perf/neighbourfinder-caching-20260424.md).
  This already captured the pruning win a batch traversal would partly share.
- Per query it copies the query row into a `std::vector`, re-constructs
  `KNNResultSet`, and copies results back into Eigen matrices; with cache on it
  also does k x dims random gathers into the source matrix (the ceiling).
- No OpenMP: CMakeLists.txt:45 notes OpenMP is not linked. ADR-005 (OpenMP) was
  **not implemented** because bead 9f5 measured 0.93-0.99x at 7K; ADR-005 says
  revisit "only if production workload shifts solidly to 100K+".
- Per-query output order and exact-boundary semantics are FIRM (ADR-007 D1/D2:
  bit-identical cached vs uncached). Any batch kernel must reproduce
  nanoflann's `mindistsq * epsError <= worstDist` prune rule exactly.

## Current hot-bucket composition (100K nonrigid, Apple arm, OMP=1)

Source: docs/perf/hotspot-profile-20260424-729-postcache.md (call counts and
ms/call), docs/perf/neighbourfinder-caching-20260424.md (before/after),
docs/perf/neighbourfinder-build-kdtree-20260424-zar.md.

| Quantity | Value | Source |
|---|---|---|
| `NonrigidRegistration::update` wall | 62,468 ms | postcache |
| `NeighbourFinder::update` | 59.09 ms x 403 calls = ~23.8 s (~38% of wall) | postcache |
| queries | 40.3M (403 calls x 100K) | postcache |
| `NF::update` per query | ~590 ns | derived |
| `tree_query` per query | ~100 ns (after cache; was ~200) | caching doc |
| `tree_query` total | ~4.0 s = **~6.4% of wall**; ~17% of `NF::update` | derived |
| Profile "share" of `tree_query` | 2.2% (UNRELIABLE, below 5x timer floor) | postcache |
| `build_kdtree` | 10.7% share, 25 ms/call x 807 | zar doc |

Caveats: the profile "share" column uses a double-counting denominator
(composition stack), so wall fractions above are computed from ms/call and
call counts. The ~100 ns figure carries ScopedTimer overhead (33 ns/scope), so
true traversal is somewhat lower. Both biases make the SIMD target *smaller*,
not larger. Pre-cache, `tree_query` was ~27% of `NF::update` (caching doc).

Implication: roughly 490 ns of the ~590 ns per query (~83% of `NF::update`,
~31% of wall) is **not** kd-tree traversal: vector resize/copies, result-set
re-construction, strided Eigen access, cache-ceiling gathers, timer overhead in
profiling builds. That is where the larger, patch-free win sits. This is an
inference from subtraction; it needs a perf/line-level check before acting.

## Speedup ceiling (Amdahl)

Let p = fraction of wall in traversal = ~0.064.
- Traversal made 2x faster: 1 / (1 - 0.064 + 0.032) = **1.03x**.
- 4x (optimistic AVX2/NEON packet traversal): 1 / (1 - 0.064*0.75) = **1.05x**.
- Infinite: 1 / (1 - 0.064) = 1.07x.
- Hard bound if all of `NF::update` vanished: 1 / (1 - 0.38) = 1.6x.
Realistic SIMD gain on a branchy kd-tree is well under 4x: queries diverge on
different subtrees, and k=3 with warm-started pruning already visits few nodes
(general knowledge on packet traversal; not measured here). Expect ~1.02-1.04x
wall. For scale: the caching win, which halved traversal, bought 6% wall.

## Maintenance cost of a vendor patch

- Vendored header is 1.2.3 (2017) vs upstream 2.0.2; ADR-007 already declined to
  patch nanoflann ("risks diverging from upstream", D1 alternatives).
- Batch kernel needs: new packet traversal reimplementing `searchLevel` with
  per-lane `worstDist`, divergence masks, per-lane result sets; exact parity with
  the eps prune rule and sentinel trick (ADR-007 D1/D2) and bit-identical
  output (test_cached_matches_uncached_nonrigid).
- Two ISAs (AVX2, NEON) plus scalar fallback, dispatch at compile or run time.
  Python wheels target baseline x86-64 (SSE2 only), so AVX2 needs runtime
  dispatch or per-function target attributes; MSVC/clang/gcc differ. NEON is
  baseline on arm64 (Apple Silicon), so the arm side is simpler.
- Every future nanoflann bump re-applies the patch. Test surface roughly doubles.
- Estimated scope: ~500-800 lines of intrinsics + tests + CI matrix, for ~3%.

## Platforms

- AVX2 (x86-64 Linux/Windows wheels): 8 floats; needs runtime dispatch.
- NEON (arm64 macOS, profiled platform): 4 floats; baseline, no dispatch.
- Data is 3-D (Vec3Mat) or NUM_FEATURES-wide (FeatureMat); 3-D points do not
  fill lanes along the feature axis, so vectorization must be across queries
  (gather/transposed layout), which adds shuffle cost against ~100 ns budgets.

## Alternatives without vendor patching

1. **Trim non-traversal overhead in `update()`** (highest value, no vendor
   change): write directly into output rows, avoid per-query vector copies and
   `KNNResultSet` re-construction, raw-pointer query access, cheaper ceiling
   gather. Targets the ~83% non-tree share. Must keep ADR-007 D1/D2 bit-identity.
2. **OpenMP parallel-for over queries** (ADR-005 revisited): upstream confirms
   queries are reentrant (issue #237). At 100K, 59 ms/call vs ~15 us fork-join
   makes overhead negligible; the 9f5 regression was at 7K. Bound is the 1.6x
   `NF::update` ceiling scaled by core count (profile host had 14). Costs:
   OpenMP packaging in wheels (macOS libomp), thread-oversubscription with
   Eigen/user code, `ScopedTimer` thread safety. Gate it on size (e.g. rows
   >= ~50K) to avoid the 7K regression.
3. **Query reordering (Morton/kd order) for cache locality**: kd-tree nodes
   for 100K points mostly fit in cache; mesh vertex order is usually already
   spatially coherent; the warm start already exploits temporal coherence. Low
   expected gain; try only if perf shows cache-miss stalls.
4. **nanoflann bump 1.2.3 -> 2.0.2**: gets PR #277 distance-functor unrolling
   (merged 2025-12-04) and years of fixes at near-zero maintenance (no fork).
   Risks: ADR-007 relies on 1.2.3 `searchLevel` prune semantics and the
   `KNNResultSet` sentinel slot; `KDTreeEigenMatrixAdaptor` API changed in 2.0
   (owns index via `unique_ptr`; `->index` use at NeighbourFinder.hpp:138,251
   must be rechecked); 2.0 manifold code is C++17-gated (opt-out macro). Must
   re-run the cached-vs-uncached bit-identity test. Not benchmarked here.

## Follow-up bead outline (if the caller wants one; not filed)

Title: "NeighbourFinder::update non-traversal overhead + 100K OpenMP".
1. Line-level perf of `update()` at 100K nonrigid with profiling OFF (perf or
   Instruments) to confirm the ~490 ns/query non-traversal share.
   Done when: per-line breakdown table committed under docs/perf/.
2. Remove per-query copies/allocs (alternative 1). Done when: bit-identical
   nonrigid output and measured ms/call for `NF::update`.
3. Size-gated OpenMP spike (alternative 2) at 100K. Done when: speedup vs
   threads table; ADR-005 updated either way.
4. Optional: nanoflann 2.0.2 bump spike on a branch. Done when: bit-identity
   test passes and 100K `NF::update` ms/call compared.
Do not start SIMD unless steps 1-3 leave `tree_query` above ~25% of wall.
