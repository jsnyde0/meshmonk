# Fork survey: gfacchi-dev/meshmonk

Surveyed 2026-11-02 against origin/main (0af8809). Read-only; remote `gfacchi` added then removed.

## Who / what / why
- Giuseppe Facchi, PhD student (Univ. Milan, 3D face analysis / medical imaging). Public repos: `AutoFaceMonker` (downstream: MVMP landmark detection + Procrustes + meshmonk nonrigid; its v0.3.0 hard-depends on this fork >= 0.4.0), `mvmp`, `MICCAI-MFS-MeshVAE`, `CVIU-2S-SGCN`.
- No issues or PRs by gfacchi-dev on jsnyde0/meshmonk (PR list authors: jsnyde0, perrykipkerrie, prophecy, lukin0110 only). No upstream contact.
- Why the fork: wants registration results independent of target mesh tessellation (smartphone photogrammetry vs structured-light scans). Their numbers (1016 scans, 5 scanners): blended-vertex correspondences move the result 0.63 mm (1.04 mm on photogrammetry) on re-tessellation; point-to-surface 0.15 mm. Fork ships GitHub-release wheels only (no PyPI; the name is ours).
- Branch relationships: fork `main` (v0.4.0, 2026-09-15) = merge of fix/pin-nanobind + point-to-surface + release/doc/test edits, so it is a superset of those two. `point-to-surface-symmetric` is stacked on `point-to-surface` (+1 commit) and is NOT in fork main. Fork base is 4099543 (our v0.3.0 era); we are 59 commits ahead, with many refactors of the same files.

## Commits (8 distinct SHAs; every unique commit on every branch)
08e66d2, b4b69b2, 304a6fc, 9c6deae (merge), 3a2c646 (merge), 6ec56ac, 7edc834 on fork main; 2f28927 only on point-to-surface-symmetric. Branch point-to-surface = 08e66d2, b4b69b2. Branch fix/pin-nanobind = 304a6fc.

### 1. 304a6fc (fix/pin-nanobind): cap nanobind <3
- What: `nanobind>=2.0,<3` in build-system.requires, with comment (3.x changed nb::detail::exception_new signature; 3.0.1 fails, 2.4.0 builds). 6+/1- in pyproject.toml.
- Quality: good; clear, verified.
- Status: ALREADY HAVE. Our e4aa4ff pins `nanobind>=2.0,<3`.
- Recommendation: reject (nothing to adopt). Effort: none.

### 2. 08e66d2: area-weighted affinity (self-labelled negative result)
- What: per-vertex surface areas (`compute_vertex_areas`, `scale_sparse_matrix_rows` in helper_functions) multiply the neighbour affinity (non-symmetric) or scale pull rows (symmetric). Optional `set_target_faces` / `set_areas` plumbing. About 170 lines across CorrespondenceFilter, SymmetricCorrespondenceFilter, NonrigidRegistration, helper_functions, meshmonk.cpp.
- Quality: commented and reasonable, but the author's own data (see 2f28927) show it only partly helps (0.42 -> 0.29 mm) and worsens the coarsest mesh. On fork main it is dead code (`useAreaWeighting = false`).
- Status: MISSING in our main, not wanted.
- Recommendation: reject. Warrant: no configuration dominates in the author's measurements; adds dead-code surface. Effort: none.

### 3. b4b69b2: point-to-surface correspondences (non-symmetric path)
- What: when target faces are supplied and `correspondences_symmetric=False`, after the blended affinity step each floating vertex is re-projected onto the closest point of target triangles incident to its k nearest target vertices (Ericson closest-point-on-triangle, CSR vertex-to-face adjacency); normal interpolated barycentrically; flag = min over the triangle's 3 vertices. Wired via `NonrigidRegistration::set_target_faces` and one line in meshmonk.cpp. About 250 lines, mostly CorrespondenceFilter.cpp.
- Quality: clean, well commented, sound (the k-NN-incident-triangles candidate set is a heuristic). Weaknesses: only the non-symmetric path, so pull is lost and the template slides off thin structures (author: LAFAS ears off by 3.5-9.9 mm in 99/99 subjects); serial per-vertex loop (no OpenMP, cf. ADR-005/007); adjacency rebuilt per run; no unit tests in the diff (validated offline on their study data); activates implicitly for every `symmetric=False` call, a silent behaviour change. git merge-tree against our main CONFLICTS in NonrigidRegistration.cpp (our correspondence-filter factory, dotpi-kcjb.26, and other refactors).
- Status: MISSING. No ADR or bead covers it (ADR-001..007 are modernization/perf/API/profiling; `bd list` shows nothing on tessellation/sampling/surface), so no design conflict.
- Recommendation: adopt reworked, as an explicit opt-in. Warrant: measured, algorithmically uncontroversial benefit (sampling invariance) but needs an explicit parameter, integration into our factory, synthetic re-tessellation tests, ideally OpenMP. Effort: ~1-2 days.

### 4. 2f28927 (point-to-surface-symmetric only): point-to-surface in the symmetric filter (self-labelled negative result)
- What: fixes the symmetric filter discarding the projection (it fuses push/pull via affinity, ignoring features) by also writing the projection into the affinity as barycentric weights (exact, since closest point = u*a+v*b+w*c); adds a MESHMONK_AREA_WEIGHTING runtime switch. About +110/-33 lines. Their table: symmetric P2S 0.42 mm tessellation sensitivity (production 0.63, asymmetric P2S 0.15) with ears intact (0.94 mm vs 6.58 asymmetric); with area weighting 0.29 mm. Conclusion: trade-off is structural, since the pull sums one contribution per target vertex.
- Quality: sharp diagnosis; barycentric-affinity trick is neat. The runtime switch is poor API. Unmerged even by the author.
- Status: MISSING.
- Recommendation: adopt reworked only if item 3 is taken and symmetric support is wanted (idea of barycentric weights in affinity; drop the switch and area weighting). Otherwise reject. Effort: ~1 day on top of item 3.

### 5. 9c6deae, 3a2c646: merge commits
- Merges of fix/pin-nanobind and point-to-surface into release/0.4.0; no own content. Reject.

### 6. 6ec56ac: release 0.4.0
- What: version 0.4.0, README fork banner and clone URL, CHANGELOG 0.4.0 entry, release.yml stripped of PyPI/TestPyPI publish (GitHub Release only), nightly.yml tweak.
- Status: fork-specific. Reject (would break our PyPI trusted-publisher pipeline). CHANGELOG wording may be borrowed for our own note if we ship P2S.

### 7. 7edc834: tests aligned with fork release policy
- What: loosens our release-guard tests (version >= 0.3, asserts no PyPI publish job). Reject: fork-only, inverts guards we want.

## Fold-back summary
- Already have: nanobind cap.
- Adopt reworked (opt-in): point-to-surface (b4b69b2); optionally the symmetric barycentric part of 2f28927.
- Reject: area weighting, release/test/README edits, merges.
- Cherry-picks will not apply cleanly; re-implement against our filter factory.

## What would make this user stop needing the fork
There is one real delta: point-to-surface correspondences as a public option. If upstream ships it (documented kwarg, ideally working in symmetric mode too) in a PyPI release, AutoFaceMonker can drop the git dependency and return to `pip install meshmonk`. The nanobind build break is already fixed on our side. They have never filed an issue; worth inviting them to validate our reworked implementation with their AppValidation/LAFAS harness, which is the evidence base.
