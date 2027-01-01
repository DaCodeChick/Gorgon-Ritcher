# R6 — Owner Decision Record

**Baseline identifier:** `GR-REQ-BASELINE-01`
**Status:** **ACCEPTED — FROZEN**
**Owner authorization:** R6 Final Baseline Review, Freeze and Implementation-Entry Preparation
**Acceptance date:** 2027-01-01
**Source candidate revision:** `65a0d1dea9bd5d20eaf228df77d4151c41dd12c2`
**Freeze record:** [R6-baseline-freeze.md](R6-baseline-freeze.md)

## 1. Owner-review status

- **Baseline:** `GR-REQ-BASELINE-01` accepted and frozen 2027-01-01 after the bounded
  final baseline review recorded in `R6-baseline-freeze.md`. No material
  baseline-blocking defect remains (F1 = 0).
- **R5 acceptance:** R5 is accepted as CONDITIONAL PASS — OWNER DECISION PROCESS COMPLETE
  at commit `c6603f6`; decisions D1.1–D1.4, D2.1–D2.3, D3.1–D3.4, D4.1–D4.4 and D5.1
  are all option 1; all 16 R5 ADRs are accepted as conceptual directions;
  Qualifications A and B remain binding.
- **R4 acceptance:** all 14 R4 ADRs remain accepted conceptual directions with their
  recorded qualifications and deferred decisions.
- **Total accepted ADRs preserved:** 30 (`ADR-R4-001`–`ADR-R4-014`,
  `ADR-R5-001`–`ADR-R5-016`), unmodified in substance.
- **New ADRs proposed by R6:** none. R6 does not manufacture decision groups to repeat
  R4/R5 acceptances and does not silently amend any accepted ADR.
- **Qualification A and Qualification B:** remain binding under the frozen baseline.

## 2. Baseline-blocking decisions

**No baseline-blocking architectural decision remains.** No decision is classified F1 in
`R6-deferred-decisions.md`. The accepted R4/R5 directions, Qualifications A and B, and
the R6 reconciliation were sufficient to accept and freeze `GR-REQ-BASELINE-01`.

The frozen baseline is the authoritative prospective implementation reference while
historical research remains supporting evidence. Freezing the baseline does not by
itself authorize implementation; M1 requires the separate authorization in
`R6-DEC-002`.

## 3. Implementation-entry prerequisites (F2)

The two F2 prerequisites in `R6-deferred-decisions.md` remain correctly classified and
prepared:

| ID | Prerequisite | State | Prepared record |
|---|---|---|---|
| R6-DEC-001 | Foundational engineering conventions: D1.1 build system, D1.2 project organization, D1.3 compiler/diagnostics, D1.4 dependency ownership/acquisition, D1.5 reference platforms, D1.6 foundational verification/build acceptance. | **Prepared — awaiting owner option selections; unaccepted.** Owner may respond with concise option numbers. | [R6-implementation-entry-decisions.md](R6-implementation-entry-decisions.md) |
| R6-DEC-002 | M1 Project Foundations authorization and bounded scope. | **Prepared — unaccepted and unexecuted.** M1 is not authorized. | [R6-M1-authorization.md](R6-M1-authorization.md) |

Everything else that remains open is classified F3–F6 and does not block baseline
entry: milestone-local design decisions (F3), evidence-dependent fidelity decisions
(F4), optional future capabilities (F5) and superseded/rejected questions (F6). Counts
in `R6-deferred-decisions.md` remain F1 = 0, F2 = 2, F3 = 19, F4 = 9, F5 = 3, F6 = 10
(total 43).

## 4. Pending owner decision group — R6-DEC-001

The owner must be able to respond with concise option numbers. Recommended options are
not automatically accepted. The sub-decisions are independently presented in
`R6-implementation-entry-decisions.md`:

- **D1.1 — Build System:** 1 CMake with CMakePresets/CTest (recommended); 2 Meson;
  3 Bazel/Buck-style custom build.
- **D1.2 — Project Organization:** 1 coarse architecture-aligned targets with internal
  logical modules (recommended); 2 many small per-subsystem libraries; 3 single
  monolithic target with folder-only separation.
- **D1.3 — Compiler and Diagnostic Baseline:** 1 validated portable C++23 subset with
  current reference toolchains and strict first-party diagnostics (recommended);
  2 bleeding-edge compiler floor; 3 broad older-compiler floor with reduced subset.
- **D1.4 — Dependency Ownership and Acquisition:** 1 project-managed pinned acquisition
  with provenance and offline rebuild after acquisition (recommended); 2 git
  submodules; 3 system-installed/package-manager dependencies.
- **D1.5 — Reference Platforms:** 1 staged three-platform policy with Apple Silicon
  macOS primary (recommended); 2 macOS-only initial target; 3 immediate broad matrix.
- **D1.6 — Foundational Verification:** 1 minimal layered CMake/CTest foundation gate
  (recommended); 2 full production verification harness upfront; 3 manual build-only
  check.

## 5. Non-decisions preserved

The freeze and this decision record do not reopen: acceptance of R4/R5 ADRs, all
R4/R5 owner decisions, Qualifications A/B, US ROM identity and authorization
boundaries, corpus pins (`CT@21d4d3d294a559fdac7b7f01661db0d1b462fdd7`,
`NSHVC@4bd88999197840fb145c3bacb028a2e7639bbf5d`), historical evidence classifications
and verification-register entries, or standing restrictions on implementation,
scaffolding, original-game execution, upstream converter/corpus execution, JP ROM use,
captures, pushes and history rewriting. No R6-DEC-001 option is selected and
R6-DEC-002 remains unaccepted.
