# M8 Owner Acceptance Record

**Status:** M8 formally accepted by the owner. M9 is authorized. M10–M13 and R7 remain
unauthorized.

## Acceptance identity

- Milestone: M8 — Battle Simulation and Replaceable Gameplay Rules, including engineering
  consolidation, standing DRY verification, comprehensive first-party C++ naming migration,
  elimination of first-party `detail`/`Detail` namespaces, PascalCase CMake namespaced
  targets, updated `AGENTS.md` and mechanical naming verification.
- Accepted repository revision: `7a1348f7436f7de24a12a879a2783c0e80a1c1a5`.
- Acceptance date: 2027-01-02.
- Owner decision: M1–M8 are accepted. M9 is authorized within the frozen R6 requirements
  baseline. M10–M13 and R7 are not authorized.

## Accepted M8 records

The following historical completion and refinement reports remain unchanged as historical
evidence:

- [M8 battle gameplay and rules](M8-battle-gameplay-rules.md)
- [M8 deferred decisions](M8-deferred-decisions.md)
- [M8 engineering consolidation](M8-engineering-consolidation.md)
- [M8 C++ naming migration](M8-cpp-naming-migration.md)

This acceptance record confirms that the verified M8 scope, including the authorized
engineering consolidation and naming migration, is accepted at the revision above. It does
not revise any historical report or extend M8 claims beyond their recorded verification
scope.

## Accepted verification baseline carried into M9

- Apple Silicon macOS Debug, Release, ASan+UBSan and fresh pinned offline Release builds
  and CTest results recorded for the accepted revision.
- Nine accepted deterministic reference hashes preserved in
  [README.md](../../README.md) and the M8 reports.
- Architectural boundary checks, naming check and naming verifier tests, Doxygen,
  clang-format, research-integrity validation, ROM synthetic regression tests, battle
  budget verification and DRY semantic review recorded for the accepted revision.
- M8 owner acceptance does not authorize original-game ROM use, SRAM import, original
  execution or any M10–M13/R7 work.

## M9 authorization boundary

M9 implements semantic persistence, profile compatibility and migration for
`REQ-GR-018`, `REQ-GR-045`, `REQ-GR-046` and `REQ-GR-047`, exercising accepted ADRs
`ADR-R4-003`, `ADR-R4-012`, `ADR-R5-006`, `ADR-R5-013` and `ADR-R5-014`. The concrete
milestone-local resolution of `R6-DEC-016` is recorded in
[M9 deferred decisions](M9-deferred-decisions.md). M9 formal acceptance remains an owner
decision after implementation, verification and completion documentation.
