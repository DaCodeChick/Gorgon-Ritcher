# R6 — Prospective M1 Authorization Brief: R6-DEC-002

## M1 Project Foundations

**Status:** PREPARED — UNAUTHORIZED AND UNEXECUTED
**Prerequisite decisions:** R6-DEC-001 accepted 2027-01-01 (all D1.1–D1.6 Option 1); R6-DEC-002 unaccepted
**Baseline:** `GR-REQ-BASELINE-01` — **ACCEPTED — FROZEN** (2027-01-01)
**Source candidate revision:** `65a0d1dea9bd5d20eaf228df77d4151c41dd12c2`
**Decision class:** F2 implementation-entry prerequisite
**Date:** 2027-01-01

This brief is preparatory only. **R6-DEC-002 is not accepted and M1 is not
authorized.** No project scaffolding, source file, build file, dependency acquisition
or implementation activity is performed by this document. The owner recorded the
`R6-DEC-001` selections (D1.1–D1.6, all Option 1) on 2027-01-01. M1 starts only after
explicit acceptance of this `R6-DEC-002` authorization.

## 1. M1 purpose

Establish a minimal, maintainable native C++23 project foundation for Gorgon Ritcher
that proves the selected build, diagnostic, dependency, platform-boundary and
foundational verification conventions work. M1 is a narrow engineering foundation, not
an early implementation of the logical architecture and not a playable engine slice.

## 2. Prerequisite engineering decisions

M1 execution requires these recorded prerequisites:

- `GR-REQ-BASELINE-01` accepted and frozen (completed 2027-01-01).
- `R6-DEC-001` D1.1 build system selected: Option 1, CMake with CMakePresets and CTest (accepted 2027-01-01).
- `R6-DEC-001` D1.2 project organization selected: Option 1, coarse architecture-aligned targets with internal logical modules (accepted 2027-01-01).
- `R6-DEC-001` D1.3 compiler/diagnostic baseline selected: Option 1, validated portable C++23 subset with strict first-party diagnostics (accepted 2027-01-01).
- `R6-DEC-001` D1.4 dependency ownership selected: Option 1, project-managed pinned acquisition (accepted 2027-01-01).
- `R6-DEC-001` D1.5 reference platforms selected: Option 1, staged three-platform policy with Apple Silicon macOS primary (accepted 2027-01-01).
- `R6-DEC-001` D1.6 foundational verification selected: Option 1, minimal layered CMake/CTest foundation gate (accepted 2027-01-01).
- `R6-DEC-002` (this authorization) explicitly accepted for the scope below — **not yet accepted**.

Milestone-local decisions needed to implement M1 (for example exact target names,
preset names, pin versions or small directory details) remain M1-local and must stay
within the selected D1 choices, the frozen baseline and accepted ADRs. Any proposed
variance or baseline/ADR conflict must stop and be escalated.

## 3. Authorized implementation scope

Only the infrastructure necessary to establish a sound foundation for subsequent
milestones may be created:

- A minimal conventional C++23 project skeleton implementing the selected D1.1 build
  system and D1.2 organization principles.
- Build presets/configurations for debug and release (and a diagnostic/sanitizer
  configuration where supported by the selected compiler baseline).
- A small set of coarse CMake targets aligned with the accepted logical responsibility
  boundaries; no speculative class hierarchy or empty placeholder subsystem per
  future responsibility.
- Platform lifecycle adapter boundary sufficient to initialize/use SDL3 at a minimal
  level and shut down cleanly, with headless operation possible without presentation.
- Minimal dependency integration for accepted dependencies SDL3 and Luau under the
  selected D1.4 acquisition/version-pinning policy, including provenance and license
  records; only the shortest compile/link/embed smoke path needed to check integration.
- Minimal executable/headless process entry point(s) that start, perform a trivial
  foundation smoke action, and exit cleanly.
- CTest registration with a minimal native foundation test entry point and smoke tests.
- Dependency-direction, non-goal and boundary checks appropriate to M1 (for example
  checks that core/headless code has no SDL presentation/platform dependency and that
  CT identifiers, SNES memory maps, upstream reconstructed code, nativeshvc, editor and
  distribution-service dependencies are not introduced).
- Concise diagnostic/error conventions and debug assertion policy where needed by M1
  code and tests.
- Reproducible build/test instructions, including clean-checkout setup and offline
  rebuild after authorized dependencies are acquired.

## 4. Requirements covered

- `REQ-GR-001` — modern native C++23 engine foundation.
- `REQ-GR-002` — C++23/SDL3/Luau/AGPL-3.0 technology baseline.
- `REQ-GR-007` — ROM-independent execution boundary (foundation smoke uses no ROM).
- `REQ-GR-012` — deterministic, capability-scoped, validated execution boundary
  foundation only (no simulation implementation in M1).
- `REQ-GR-013` — shared semantic authoring/runtime organization boundary.
- `REQ-GR-058`–`REQ-GR-062` — scope, non-goal and boundary checks.

No other baseline requirement is implemented by M1; later milestones cover their
respective requirements as mapped in the roadmap.

## 5. Accepted ADRs exercised

- `ADR-R4-001` — accepted modern native architecture boundaries (foundation-level
  layout only).
- `ADR-R4-009` — logical presentation boundary (SDLR/platform isolation only; no
  presentation implementation).
- `ADR-R4-010` — logical audio boundary (no audio implementation).
- `ADR-R4-011` — conversion/runtime separation boundary (dependency and tool boundary
  only).
- `ADR-R4-013` — module, platform and resource dependency boundaries.
- `ADR-R4-014` — verification architecture foundations (diagnostics, test entry,
  reproducible build checks only).
- `ADR-R5-013` — validation/capability boundary discipline in project structure.

M1 does not exercise gameplay, content, scripting API, persistence, editor or fidelity
ADR features. All 30 accepted ADRs remain unmodified.

## 6. Proposed deliverables

1. Build configuration and presets for the selected D1.1 system, with debug/release
   configurations and minimal compile diagnostics.
2. Conventional source-tree and coarse target organization per D1.2, with private
   implementation headers by default and only deliberate interface headers exposed.
3. Minimal platform integration boundary and headless-capable executable(s) per D1.5.
4. Dependency acquisition manifest/pins, license notices and offline rebuild support
   per D1.4 (actual acquisition only after authorization).
5. CTest-registered foundation tests covering build/lifecycle/dependency/boundary smoke
   behavior per D1.6.
6. Dependency-direction and non-goal checks that run as part of M1 verification.
7. Reproducible build/test instructions and a short M1 foundation report recording
   observed checks, toolchain/dependency pins and any deferred platform gaps.
8. Recorded M1-local decisions and any deviation/escalation notes (if none, state none).

## 7. Explicit exclusions

M1 must not include or create:

- Empty scaffolding for every future subsystem, speculative class hierarchies,
  premature plugin frameworks or placeholder implementations of gameplay systems.
- Deterministic simulation/tick/state/replay core (M2) or content schemas/loaders,
  package validation or composition (M3).
- Campaign lifecycle or demonstration content (M4); host event execution, Luau
  gameplay APIs or sandbox/capability catalog (M5).
- Native field/world/actor systems (M6); logical presentation implementation, renderer
  selection, shaders, UI or audio backend (M7).
- Battle simulation or rules-provider contract (M8); persistence/save schema or
  migration (M9); offline converter implementation or execution (M10).
- Chrono Trigger profile integration, fidelity work, original-game execution, ROM
  acquisition/use or captures (M11 and standing restrictions).
- Shared authoring services, editor front end or final content/package/save schemas
  (M12 and standing restrictions).
- Final public APIs, final Luau interfaces, production verification harness, full test
  framework selection, production security implementation, or distribution service.
- Additional production dependencies beyond SDL3 and Luau without concrete
  justification and separate milestone authorization.
- Git pushes, force-pushes or history rewriting.

## 8. Acceptance criteria

M1 is accepted only when all selected D1.1–D1.6 conventions are implemented and all
applicable checks pass:

1. The owner-recorded D1.1–D1.6 selections are reflected in the build, layout,
   diagnostics, dependency ownership, platform policy and verification setup.
2. Debug and release configure/build succeed on the agreed primary reference platform
   under the selected compiler/diagnostic baseline.
3. The minimal executable/lifecycle boundary starts and shuts down cleanly; headless
   mode runs without requiring presentation initialization or a display.
4. Minimal dependency integration checks for SDL3 and Luau succeed (only the bounded
   smoke level justified for M1), with versions/hashes, provenance and license notices
   recorded.
5. CTest discovers and passes the minimal foundation tests; first-party warning policy
   is clean; third-party warnings remain isolated.
6. Dependency-direction and non-goal checks pass, demonstrating no core dependency on
   CT identifiers, SNES maps, upstream reconstructed code, nativeshvc, editor or
   distribution services, and no presentation/platform dependency in headless/core
   foundation targets.
7. Sanitizer configuration feasibility is verified where supported and any
   platform/toolchain gap is explicitly recorded rather than hidden.
8. Reproducible build/test instructions work from a clean checkout after authorized
   dependency acquisition; offline rebuild after acquisition is verified.
9. No excluded feature, premature schema/API, placeholder subsystem, original content,
   ROM or unauthorized dependency is present.
10. M1 foundation report records observed results, limitations and any M2-entry
    recommendations without claiming implementation fidelity or production readiness.

## 9. Verification commands and procedures (conceptual)

Actual commands are created during M1 under the selected build system and are recorded
in the reproducible build instructions. At an appropriate conceptual level M1 must
provide and run:

- Configure and build debug and release presets (for example a CMake
  `--preset`/`--build --preset` workflow if D1.1 Option 1 is selected).
- Run the CTest preset/suite and require all registered foundation tests to pass with
  correct exit status.
- Run the minimal executable start/stop and headless smoke checks directly and through
  CTest.
- Run dependency-direction/boundary/non-goal checks as automated scripts or build-time
  checks with failing exit status on violation.
- Run a sanitizer diagnostic configuration where supported and record results/toolchain
  gaps.
- Perform a clean-checkout documented setup, then rebuild offline from the acquired
  dependency cache/source area.

These are M1 acceptance procedures, not production verification harnesses. They do not
establish deterministic simulation behavior, content correctness, security guarantees
or original-game fidelity.

## 10. Exit conditions

- All M1 acceptance criteria above are met and observed results are recorded.
- Selected engineering conventions are in place and reviewed; any M1-local decisions
  are documented within authorized scope.
- No unresolved foundation-blocking issue remains; any needed baseline/ADR change or
  scope expansion has been escalated under change control and not silently applied.
- Owner/architect accepts the M1 closure report and recorded evidence.
- Work stops. M2 and later milestones remain unauthorized until separately authorized.

## 11. Remaining risks

- **Overbuilding M1:** creating speculative abstractions, placeholder subsystems or
  premature public APIs. Mitigation: strict scope/exclusions and coarse organization.
- **Toolchain/feature mismatch:** selected C++23 subset or compiler floors may need
  adjustment after SDL3/Luau validation. Mitigation: M1 records validated floors and
  limitations; changes follow D1.3/change control.
- **Dependency integration:** pinned acquisition, licenses, transitive requirements or
  platform options may introduce friction. Mitigation: minimal pins manifest, notice
  records, offline rebuild verification and explicit update process.
- **Platform bias:** developing on Apple Silicon macOS could leak Apple-specific
  assumptions. Mitigation: headless/core boundary checks and portable design rules;
  stage additional platform validation without claiming release quality prematurely.
- **Warning/tooling fragility:** strict warnings or sanitizers may conflict with
  third-party code/toolchain gaps. Mitigation: isolate third-party include settings,
  curate first-party warning set, record sanitizer gaps explicitly.
- **Scope creep:** foundation work drifting into simulation, content, presentation or
  verification harness construction. Mitigation: explicit exclusions, exit conditions
  and stop condition.

## 12. Stop condition

M1 ends after delivering the bounded foundation, recording all verification evidence
and the closure report, and stopping for owner review. M1 must not begin M2,
implementation of future systems, converter/editor work, original-game execution,
captures, additional research or git pushes. If this brief is accepted, the owner must
record the authorization date and any conditions; until then, M1 is unauthorized and
no implementation may start.
