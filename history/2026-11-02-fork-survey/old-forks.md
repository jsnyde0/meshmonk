# Old fork survey (2026-11-02)

Method: fetched each fork into temporary remotes (since removed), read-only diff against merge-base; no fork code was run.
Our `origin/main` has `library/`, `bindings/`, `meshmonk/cli.py` (typer CLI, trimesh I/O), vendored nanoflann 1.2.3 and Eigen 3.4.

| Fork/branch | Commits | What | Still relevant? | Rec. | Effort |
|---|---|---|---|---|---|
| jiarui-li/master | 9 (2020-06-04, "update") | Adds a top-level CMakeLists (shared lib, C++14, eigen as git submodule), rewrites `matlab/mex_all.m` / `mex_windows_all.m` to loop over `mex/*.cpp` with a prefix arg | No. MATLAB-era; we have a full CMake build (`CMakeLists.txt`, `library/CMakeLists.txt`) and MEX scripts adapted to it (jsnyde0 PR #30). | reject | none |
| alorcas/master | 5 (2018-12-03) | Replaces demo `demoFace.mat/.png`, edits `.mtl`, adds `demo/Template.obj` (28k-line anthropometric-mask template) | No. Demo-asset churn; `demo/Template.obj` and `data/Template*.obj` already exist on main. Only an "updated anthropometric mask" template, unverified. | reject | none |
| openslow/master | 2 (2020-04, 2021-09) | Chinese-language comments in InlierDetector / NonrigidRegistration / ViscoElasticTransformer; `.vscode/` config; a Chinese `CorrespondenceFilter.md` explanatory note | No code change (comments/whitespace only). Doc could be mined for an algorithm explainer, low value. | reject | none |
| prophecy/master | 1 (2019-09-25) | `NeighbourFinder.hpp`: changes nanoflann `KDTreeEigenMatrixAdaptor` ctor call to `(_numDimensions *_inSourcePoints)` (newer-nanoflann ctor signature, dim first) | No. As written it is a multiplication typo (does not compile); it targeted Mac build / newer nanoflann. We vendor nanoflann 1.2.3 (`vendor/nanoflann.hpp`, ctor `(mat, leaf_max_size)`) and `library/src/NeighbourFinder.hpp:136` matches it. Only matters if we ever bump nanoflann to >=1.3 (ctor becomes `(dims, mat, leaf)`). | reject (note for nanoflann bump) | none |
| mgrewe/mag/meshmonk_expreiment_settings | 3 (2021-03..09) | `c71a2b7` CMake build of a C++ CLI + OBJ I/O (see next row), plus hardcoded experiment CLIs `meshmonk_registration_bfm.cpp` (BFM NICP: 5 iters, 5 pyramid layers, downsample 85->75) and `_ssm.cpp`, copy-pasted parameter blocks | No. Our CLI exposes the pyramid parameters; presets are one-off research settings (Basel Face Model / SSM fitting). Could inspire a "presets" doc entry for BFM-style fitting. | reject (optionally mine params for docs) | S |
| mgrewe/meshmonk_cli_cmake_build | 5 (2021-03, 2023-02) | CMake target `meshmonk_registration` (C++ executable: `floating target result nRigid nNonRigid`), re-enables `read_obj_files/write_obj_files` + `import_data/export_data` (OpenMesh OBJ reader/writer), "expose cli parameters" | No, superseded. Our `meshmonk/cli.py` provides rigid/nonrigid/pyramid/demo subcommands via typer + trimesh, tests in `tests/test_cli.py`, docs `docs/cli.md`. mgrewe's is a positional-arg C++ binary with debug dumps and fixed parameters. Only gap: no native C++ (no-Python) executable; `library/` has no OBJ I/O (the helper's OBJReader include is commented out). | reject (adopt only if a Python-free native CLI is wanted) | M (rework) |
| cpp_project @ 40b731f | 1 over its merge-base `4d6fe89` (2017-09-19, jsnyde0) | Our own old upstream branch. Single commit: un-comments OBJ I/O (`read_obj_files`, `write_obj_files`, `load_obj_to_eigen`, `write_eigen_to_obj`, `import_data`, `export_data`) so a command-line app can read/write OBJ; MATLAB incompatibility was the reason it was a separate branch. Ancestors are all in main. 4 files, ~190 lines changed. Same change is what mgrewe's CLI builds on. | No. Same OBJ I/O idea that is now handled in Python by trimesh. Nothing absent from main worth having. | reject | none |

## Issues / PRs on jsnyde0/meshmonk from these owners

- prophecy: PR #11 (closed, merged-in-spirit; the fix above), issues #9 "compile on Mac OS" and #10 "error calling compute_correspondences" (both closed). Their one-commit fork is the PR #11 branch.
- openslow: issue #14 "can you provide the papers referenced in this code?" is OPEN (unanswered; a docs/References pointer would close it).
- alorcas: no authored issues or PRs. Search "involves" hits #2, #3, #4, #6, #21 (all closed; Eigenvector decomposer on Q failed, export mapped mesh, texture info, usage without DemoFaceMapping.m). Authors are marvin521, Patricklv, Liuywmg, rabbitdsy, nirajpandkar, so alorcas likely commented.
- jiarui-li, mgrewe: no issues or PRs found.
- Issue #1 (jsnyde0, closed) is the cpp_project origin PR.

## Affiliation (gh api users/<owner>)

| Owner | Profile |
|---|---|
| jiarui-li | no name/bio |
| alorcas | no name/bio |
| openslow | Wuhan, China (commits as "brisyramshere"; Chinese comments) |
| prophecy | Adawat Chanchua, no affiliation |
| mgrewe | Martin Grewe, Cologne, "Research Engineer in Computer Vision & Graphics" |

None show a KU Leuven or academic-lab affiliation on their profile.

## Notes on still-relevant items

None of the listed refs holds a fix that is absent from main. Residual follow-ups, all optional:
1. nanoflann bump: if upgrading beyond 1.2.3, update `library/src/NeighbourFinder.hpp:136` to the `(dims, mat, leaf)` ctor (prophecy's intent, correctly written).
2. Native C++ CLI: only if a Python-free binary is wanted; start from mgrewe `meshmonk_cli_cmake_build:meshmonk_registration.cpp` and `cpp_project` OBJ I/O, but would need rework (std::cout dumps, no parameter validation, no tests).
3. Docs: issue #14 (paper references); mgrewe BFM NICP parameter preset as a doc example.
