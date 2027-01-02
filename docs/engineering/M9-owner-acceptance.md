# M9 Owner Acceptance Record

**Status:** M9 formally accepted by the owner. M10 is authorized. M11–M13 and R7 remain
unauthorized.

## Acceptance identity

- Milestone: M9 — Semantic Persistence, Profile Compatibility and Migration, including the
  targeted package-version provenance correction, structured publication outcomes,
  lifecycle/fault-injection verification and closure verification.
- Accepted repository revision: `a2a36478091cc4247577e20f16cdf294a0471405`.
- Acceptance date: 2027-01-02.
- Owner decision: M1–M9 are accepted. M10 is authorized within the frozen R6 requirements
  baseline. M11–M13 and R7 are not authorized.

## Accepted M9 records

The following historical completion, deferred-decision and closure reports remain unchanged
as historical evidence:

- [M9 semantic persistence](M9-semantic-persistence.md)
- [M9 deferred decisions](M9-deferred-decisions.md)
- [M9 targeted persistence correction and closure verification](M9-persistence-closure.md)

This acceptance record confirms that the verified M9 scope is accepted at the revision
above. It does not revise any historical report or extend M9 claims beyond their recorded
verification scope.

## Accepted verification baseline carried into M10

- Apple Silicon macOS Debug, Release, ASan+UBSan and fresh pinned offline Release builds
  and CTest results recorded for the accepted revision.
- Nine accepted M2–M8 deterministic reference hashes preserved in
  [README.md](../../README.md) and the M8 reports.
- Complete accepted M9 reference set at `a2a36478091cc4247577e20f16cdf294a0471405`:
  thirteen deterministic stdout hashes and three save-artifact hashes recorded by
  `tests/m9_demo_check.cmake`.
- Architectural boundary checks, naming check and naming verifier tests, Doxygen,
  clang-format, research-integrity validation, ROM synthetic regression tests, M8 and M9
  budget verification and DRY semantic review recorded for the accepted revision.
- M9 owner acceptance does not authorize original-game execution, emulation, upstream
  runtime integration, Japanese ROM use, original SRAM import or any M11–M13/R7 work.

## M10 authorization boundary

M10 implements offline ROM conversion and native content production for `REQ-GR-024`,
`REQ-GR-025` and `REQ-GR-026`, exercising accepted ADRs `ADR-R4-004`, `ADR-R4-011`,
`ADR-R4-014`, `ADR-R5-002`, `ADR-R5-004`, `ADR-R5-005`, `ADR-R5-010` and `ADR-R5-016`.
The concrete milestone-local resolution of `R6-DEC-017` is recorded in
[M10 deferred decisions](M10-deferred-decisions.md). M10 formal acceptance remains an owner
decision after implementation, verification and completion documentation.
