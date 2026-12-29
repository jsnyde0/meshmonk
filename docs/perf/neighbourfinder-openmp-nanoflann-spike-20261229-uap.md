# Spike: OpenMP over kNN queries, and nanoflann 2.0.2 (bead mm-uap)

Question: at 100K nonrigid, what do (a) OpenMP over the query loop in `NeighbourFinder::update` and (b) nanoflann 2.0.2 each save, and is the output bit-identical? Measurement only; no probe code is in the tree.

Follows `neighbourfinder-query-order-20261128-u0v.md`. Source: `63df38b`. Host: i7-12650H (6P+4E, 16 threads), GCC 16.2.1, **shared, load average 19-29 throughout**, so read ratios before raw ms.

## Answer

| | `NeighbourFinder::update` | Whole nonrigid run | Output vs today |
|---|---|---|---|
| OpenMP, 4 threads | **-70%** (load-normalised) | **about -33%** (load-normalised) | **bit-identical** |
| nanoflann 2.0.2, 1 thread | **not faster**: +23% in the one full run, slower on average in every short comparison | slower | **not bit-identical** (last-bit rounding; up to 0.22 mm at 100K after 8 iterations) |

## Probe

Two builds of the same source with `MESHMONK_PROFILING=ON`, `-fopenmp -DEIGEN_DONT_PARALLELIZE`, one per nanoflann version. Thread count came from an environment variable; "base" is the 1.2.3 build at 1 thread. Buffers and the result set were made per thread, the loop used `schedule(dynamic,1024)` over the Morton order, and the per-query `tree_query` timer was removed from every variant because `g_profiler` is not thread-safe.

## Full profile (Verification target)

`profiling/run_profile.py --tiers 100k --modes nonrigid --runs 1 --warmup 0`, in the order run. "Rest" is the whole run minus `NeighbourFinder::update` (403 calls).

| Run | NF::update ms/call | NF s | rest s | NF / rest | whole s |
|---|---|---|---|---|---|
| base 1 | 152.9 | 61.6 | 62.2 | 0.99 | 123.8 |
| OpenMP 4 threads, 1 | 60.6 | 24.4 | 90.5 | 0.27 | 114.9 |
| nanoflann 2.0.2 (`RKNNResultSet`) | 232.3 | 93.6 | 84.3 | 1.11 | 177.9 |
| base 2 | 142.5 | 57.4 | 65.0 | 0.88 | 122.5 |
| OpenMP 4 threads, 2 | 41.7 | 16.8 | 63.5 | 0.26 | 80.3 |
| base 3 | 163.1 | 65.7 | 79.7 | 0.83 | 145.4 |

Mean NF / rest: base 0.90, OpenMP 0.27. The "rest" of the first OpenMP run was slow (90 s). Idle OpenMP threads spinning were a suspect; `OMP_WAIT_POLICY` active, passive and default, 3 runs each, showed no consistent difference, and the second run did not repeat it. Host load is the likely cause.

## Threads and mesh size

100K, first 5 iterations, two passes (up, then down):

| Threads | NF::update ms/call | Speedup (mean) |
|---|---|---|
| 1 | 269, 241 | 1.0x |
| 2 | 148, 167 | 1.6x |
| 4 | 79, 90 | 3.0x |
| 8 | 55, 57 | 4.6x |
| 16 | 49, 49 | 5.2x |

Smaller meshes, range over 6 runs (two passes of 3), ms/call:

| Threads | 1K | 10K |
|---|---|---|
| 1 | 0.48-0.85 | 12.5-17.2 |
| 2 | 0.52-0.72 | 5.7-8.8 |
| 4 | 0.60-0.68 | 5.2-6.0 |
| 8 | 0.65-0.98 | 3.9-4.5 |

No gain at 1K, about 2.6x at 10K with 4 threads. So the size gate can sit well below the 100K in the bead title; the crossover between 1K and 10K was not located. Only `NeighbourFinder::update` was timed at these sizes. The older 7K regression (bead `9f5`) was in whole-benchmark time and was not re-tested.

## nanoflann 2.0.2: what changes

- **The warm start stops working silently on a plain port.** ADR-007 D1 (FIRM) writes the distance ceiling into the last slot of `KNNResultSet`. In 2.0.2 `KNNResultSet::worstDist()` returns the maximum float until the set is full, so that slot is ignored. Output stays the same as the correct port and nothing fails. The correct port passes the ceiling to `RKNNResultSet`, which is built for it.
- **The output differences come from summation order only.** 2.0.2 adds the squared differences in `L2_Adaptor::evalMetric` in another order. With the 1.2.3 order put back into 2.0.2, the 100K output hash equals today's.
- **Speed.** 4 iterations, pinned to one P-core, order alternated; NF::update ms/call: 1.2.3 301, 312, 333; 2.0.2 with `RKNNResultSet` 325, 416, 391; 2.0.2 with plain `KNNResultSet` 405, 373; 2.0.2 with the old sum order 427, 453. Why it is slower was not investigated. Tree build is slower too (25-28 ms to 39 ms in the full runs).
- API: `index` is now `index_`, the constructor takes the dimension first, `SearchParams` is `SearchParameters`. The descend test `mindist * epsError <= worstDist()` is unchanged, so ADR-007 D2 still holds.

## Identity checks

| Check | 1.2.3, 1 thread | 1.2.3, OpenMP 4 threads | 2.0.2, 1 thread |
|---|---|---|---|
| `MESHMONK_BIT_IDENTICAL=1` on `test_neighbour_rebuild_1f8.py` + `test_neighbour_caching_729.py` | pass | pass | **6 of 6 rebuild cases fail** |
| `test_neighbour_rebuild_1f8.py` at its normal 0.05 mm tolerance | not run | not run | pass |
| `test_golden.py -m "not advisory"` | not run | pass | pass |
| 100K output hash equal to base | - | yes, at 2, 4, 8 and 16 threads | no |

The OpenMP identity runs used `schedule(dynamic,64)` so that small meshes are really split across threads.

## Not covered

- Clang, MSVC and macOS. macOS wheels would need `libomp`; no wheel was built.
- A thread sanitizer run.
- An idle host. All numbers carry load noise.
- nanoflann 2.1.x.

## What a build has to handle

- Compiling with OpenMP also switches on Eigen's own threading unless `EIGEN_DONT_PARALLELIZE` is defined. This probe defined it.
- `run_profile.py` sets `OMP_NUM_THREADS=1`, so a build that reads that variable profiles single-threaded.
- `g_profiler` needs the `tree_query` scope moved out of the parallel loop or made thread-safe.
