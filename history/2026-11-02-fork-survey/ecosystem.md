# MeshMonk non-fork ecosystem survey (2026-11-02)

Read-only sweep. Marked [UNVERIFIED] = inferred, not confirmed by reading source. GitHub API rate limit was hit mid-sweep, so code-search results are partial (see Gaps).

## 1. Non-fork repos and downstream users (GitHub)

Repo search (`gh search repos meshmonk`) returned only: our repo (98 stars), unrelated `layer5io/meshmonkey`, `Meshmonkey/Meshmonkey.github.io`, and the items below.

| Project | Last push | How it uses meshmonk | Local patches / pain |
|---|---|---|---|
| https://github.com/panacea-cooperative/meshmonk (isFork=false, no parent shown) | 2022-09-30 | Copy of KU Leuven meshmonk adding Meson + Conan build | Local patch: Meson/Conan build, osx.md edits. Evidence of CMake/dependency pain. Diff vs ours not done [UNVERIFIED content]. |
| https://github.com/rumc3dlab/3dlandmarkdetection (29 stars; Radboud; paper doi 10.1038/s41598-024-56956-9) | 2023-10-23 | MATLAB `meshmonk_script/MeshMonkFolder.m` calls an external MeshMonk install for facial segmentation; `prepare_demo.py` references `meshmonk/demo/demoFace.obj` | Needs MATLAB MEX; our repo REMOVED MATLAB (points to gitlab.kuleuven.be/mirc/meshmonk). Their issue #1 (diffusion_net_cuda) is unrelated to us. |
| https://github.com/koda86/SSMArma | 2025-08-06 | MATLAB batch `correspondence_meshmonk_batch.m`, vendors `shape3D.m` helpers; foot shape SSM / GPA | MATLAB-only user. |
| https://github.com/gfacchi-dev/AutoFaceMonker | 2026-09-15 (active, 1 star) | Only hit for `import meshmonk` in all GitHub: Python user, most likely pip/our bindings [UNVERIFIED] | Worth reading; not inspected (rate limit). |
| https://github.com/VasLem/brain-shape-asymmetry-genetics | 2022-06-26 | References `compute_nonrigid_transformation` (MATLAB MEX API), KU Leuven work | MATLAB MEX user. |
| https://github.com/juliedwhite/MeshMonkValidation (5 stars) | 2019-04-18 | Validation manuscript/stats for the Sci Rep paper | Not code reuse. Issue #1 is data typo. |
| https://github.com/xuhongxu96/bazel-repos | 2025-11-04 | Only a crawler index of a "TheWebMonks/meshmonk" mirror (search_repos JSON) | Pointer to another mirror TheWebMonks/meshmonk [UNVERIFIED, not fetched]. |
| https://github.com/meshmonk/status | 2025-01-30 | Upptime monitor for meshmonk.com / bridge.meshmonk.com (a hosted product, apparently unrelated or commercial) | Name collision; "MeshMonk Bridge" is down. Not our codebase [UNVERIFIED]. |
| https://github.com/zarquon42b/Rvcg/issues/13 | 2019-06 | Question in R Rvcg (Morpho author) about MeshMonk-like functionality | Related R ecosystem; content not read. |

Code search for `pip install meshmonk`, `libmeshmonk`: nothing outside our repo. No vendored C++ copies with `#include <meshmonk...>` found outside our repo (search limited, see Gaps). Vendored-diff comparison: not performed (only panacea copy plausible; skipped for rate limit).

## 2. Our own issues and PRs (jsnyde0/meshmonk)

Open issues, all stale (2019-2023), none triaged since modernisation (v0.3, PR #31 merged 2026-04-19):
- Build/link, Linux/ARM: #26 undefined ref `compute_nonrigid_transformation_mex` Ubuntu 22.04; #20 ARM64 / M1; #19 nanoflann.hpp location; #15 C++ example won't compile; #12 MEX undefined symbol OpenMesh BaseProperty; #8 bundle 3rd-party libs.
- MATLAB MEX runtime: #25, #22 `compute_correspondences` undefined for single; #13 missing `parseMTL`.
- Algorithm errors: #16 "Eigenvector decomposer on Q failed" (also #2, #21 closed) -- recurring, 3 reports.
- Usage questions: #23 accuracy on facial scans; #17 rigid registration with different-size template; #14 request for referenced papers; #24 shape colour.
- PRs: all merged/closed; #11 closed (compute_correspondences fix, 2019) and #1 closed (CLI/cpp project, 2017).
Likely already addressed by modernisation [UNVERIFIED, should be checked against v0.3+]: #26, #19, #15, #20 (CMake/wheels), #16 (commit ccfbbe2/kcjb.9.3 touches inlier check). Not addressed: all MATLAB items (#25, #22, #13, #12) since MEX was removed; #14 papers; #17 scale handling; #23 accuracy guidance.

## 3. PyPI / conda

- PyPI `meshmonk` exists: version 0.3.0 only, uploaded 2026-05-07, author jsnyde0 (ours). https://pypi.org/project/meshmonk/
- pypistats (recent): last day 4, last week 26, last month 166 (mirrors included; CI/bots likely a share) [UNVERIFIED breakdown].
- conda-forge `meshmonk`: not found (anaconda.org API: not found). Bioconda/other channels not checked.
- No competing PyPI publisher found.

## 4. Academic use

- White et al. 2019 Sci Rep, doi 10.1038/s41598-019-42533-y: 161 citations (OpenAlex).
- Derived pipelines (OpenAlex search "meshmonk"): mandible dense phenotyping (10.1038/s41598-021-88095-w, 21 cites); skull landmarking (10.1038/s41598-024-63137-1; bioRxiv 10.1101/2024.02.09.579642); facial segmentation (10.1038/s41598-024-56956-9, rumc3dlab); 3dMDface vs Vectra variation (10.1038/s41598-020-61333-3); photogrammetry (10.1016/j.ajodo.2020.01.016); nasal prosthesis / defect reconstruction via nonrigid registration (10.1016/j.prosdent.2025.02.056, 10.3390/diagnostics14060603, 10.3390/diagnostics13061086); orthodontic/facial growth studies (10.1111/ocr.12623, 10.1016/j.compbiomed.2022.106325, 10.7717/peerj.18739); face prediction from SNPs (10.20330/anthropkozl.2026.67s.67); 2026 identity-in-dense-registered-face (10.2312/3dor20261003); 2026 J Craniomaxillofac Surg MeshMonk+AI workflow (10.1016/j.jcms.2026.109660). Typical pipeline: scan -> landmarks -> rigid -> nonrigid to template -> PCA/GWAS/clinical measures. Mostly MATLAB users (clinical/dental groups).
- R/other wrappers or reimplementations: none found (Rvcg/Morpho is adjacent, not a wrapper) [UNVERIFIED, no exhaustive search].
- Google Scholar not queried directly (no API); OpenAlex/Crossref used instead.

## 5. Forums / Stack Overflow

- Stack Overflow search "meshmonk": 0 results.
- Build problems appear only in our own tracker (Section 2). Other-repo mentions: GitHub issue search found nothing build-related beyond the above.
- Nothing found on other forums (web search not performed beyond APIs).

## Ranked needs / pain points

1. MATLAB support gone while most academic users are MATLAB (evidence: rumc3dlab, SSMArma, brain-shape repos; our issues #12 #13 #22 #25; README redirects to KU Leuven GitLab).
2. Build/install friction (#26 #20 #19 #15 #8; panacea Meson/Conan fork) -- largely solved by wheels if wheels cover Linux/macOS-arm64/Windows [UNVERIFIED].
3. "Eigenvector decomposer on Q failed" (#2 #16 #21).
4. Usage guidance: scaling/rigid with different sizes (#17), accuracy (#23), citations (#14).
5. Discoverability: only 166 PyPI downloads/month, no conda-forge.

## Candidate actions

| Action | Type | Effort |
|---|---|---|
| Triage/close stale issues with v0.3 status; label MATLAB ones wontfix w/ pointer | docs | S (hours) |
| Verify wheels cover Linux/macOS arm64/Windows; close #20/#26 | packaging | S |
| conda-forge feedstock | packaging | M (days) |
| Docs page "MATLAB migration" mapping MEX calls to Python, incl. file formats | docs | M |
| Regression test + clearer error for Q eigen failure (degenerate inputs) | feature | M |
| Docs: scaling in rigid (`use_scaling`?) and accuracy guidance | docs | S |
| Read panacea Meson/Conan diff and gfacchi AutoFaceMonker for needs | research | S |
| Outreach (not done; needs human): notify rumc3dlab/panacea/AutoFaceMonker that a Python path exists; add CITATION.cff | outreach | S |
| Optional thin MATLAB wrapper calling Python/CLI | feature | L |

## Gaps

GitHub rate limit stopped fuller code-search inspection (AutoFaceMonker contents, panacea diff, TheWebMonks mirror). Re-run after reset: `gh search code "import meshmonk"` and compare panacea-cooperative/meshmonk.
