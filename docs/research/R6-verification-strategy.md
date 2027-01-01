# R6 — Verification and Acceptance Strategy

**Baseline:** `GR-REQ-BASELINE-01` (proposed candidate — not accepted or frozen)
**Date:** 2027-01-01

This document consolidates the accepted R4 and R5 verification directions into a unified
implementation verification plan. It defines conceptual layers, acceptance gates and evidence
boundaries. No production test harness is constructed in R6, no final test framework is
selected, and research-integrity tooling is not production verification infrastructure.

## 1. Verification layers and evidence classes

Every verification artifact carries an explicit evidence label separating:

1. **Structural validation** — schema/format parsing, identity/reference resolution,
   collisions, dependency constraints/cycles, resource size/path safety, save/section schema
   and provenance presence.
2. **Semantic validation** — family/operation validity, extension-point and patch
   applicability, conflict preconditions, capability declarations, rules-profile contracts,
   migration chains and resolution/trace invariants.
3. **Deterministic synthetic execution** — headless campaigns/mods under profiles with
   reproducible traces of resolution, dispatch, waits, RNG, state, budgets, migration and
   recovery; expected results come from synthetic or recovered-semantics model fixtures.
4. **Compatibility and security suites** — cross-version profiles, mod interactions,
   missing/incompatible content, capability negative tests, malformed/traversal/oversized/
   impersonation inputs, budget exhaustion, isolation and deterministic recovery.
5. **Future independently observed original-runtime evidence** — comparison against authorized
   original execution/visual/audio/regional observations. Seams are designed conceptually; all
   such activity is blocked in R6 and requires separate authorization.

**Rule:** structural, semantic, synthetic and security results never establish original-game
equivalence. A fixture or report must declare whether its expectation is synthetic, static
content (E4), source-derived (S1/S2), upstream-reported (S3) or independently observed (S4).
No synthetic expectation may be reported as observed original behavior.

## 2. Verification coverage areas

| Area | What is verified | Conceptual method | Governing requirements |
|---|---|---|---|
| Unit verification | Individual services, arithmetic rules, identifiers, parser helpers and diagnostics. | Focused unit fixtures with boundary values and deterministic outputs. | REQ-GR-004, REQ-GR-008, REQ-GR-052 |
| Structural validation | Packages, manifests, content schemas, saves, references, paths, sizes and provenance. | Negative and positive structural fixtures; rejection diagnostics; no partial activation. | REQ-GR-011, REQ-GR-026, REQ-GR-038 |
| Semantic validation | Family/operation validity, composition preconditions, rules contracts, capability declarations and migrations. | Semantic fixtures with conflicting/incompatible/unsupported cases. | REQ-GR-026, REQ-GR-029, REQ-GR-037, REQ-GR-046 |
| Deterministic simulation verification | Tick/sub-phase ordering, waits/yields, pause/snapshot, fixed-width arithmetic, RNG draws and state handovers. | Repeated headless runs and trace comparison across supported platforms. | REQ-GR-003, REQ-GR-004, REQ-GR-005, REQ-GR-010, REQ-GR-012 |
| Property and invariant testing | State ownership, non-mutation of resolved content, no silent state loss, idempotence/reproducibility, capability monotonicity. | Property/invariant suites over generated synthetic inputs and failure injection. | REQ-GR-009, REQ-GR-011, REQ-GR-046, REQ-GR-052 |
| Synthetic content fixtures | Authored campaigns, mods, families, rules profiles, localization, visual/audio logical resources. | Provenance-labeled synthetic fixtures that run through the same resolution/simulation path as content. | REQ-GR-031, REQ-GR-051, REQ-GR-052 |
| Trace, snapshot and replay verification | Tick/sub-phase traces, actor/script IDs, handover summaries, pause/resume, snapshot restore and replay. | Recorded traces/snapshots compared byte-for-byte or structurally under the same contract. | REQ-GR-003, REQ-GR-010, REQ-GR-052 |
| Native content round-trip verification | Converted/authored semantic content inspect, edit, normalize, validate and preview. | Round-trip fixtures across supported families with provenance preservation and unknown-construct rejection. | REQ-GR-025, REQ-GR-026, REQ-GR-049 |
| Dependency and composition verification | Version constraints, cycles, missing dependencies, profiles, explicit operations, conflicts and attribution. | Solver/composition fixture matrix plus reproducibility replay. | REQ-GR-027, REQ-GR-028, REQ-GR-029, REQ-GR-030 |
| Rules-provider verification | Declared rules hooks, alternative progression/party/combat/encounter behavior, deterministic scheduling/RNG boundary. | Provider contract fixtures and multiple rules profiles under identical seeds/traces. | REQ-GR-032, REQ-GR-033, REQ-GR-034, REQ-GR-035 |
| Campaign isolation | No hidden CT base, independent campaign identity/state, no cross-campaign state leakage. | ROM-free campaign launch/play/save tests and cross-campaign isolation checks. | REQ-GR-006, REQ-GR-007, REQ-GR-031, REQ-GR-047 |
| Luau capability enforcement | Declared grants, host mediation, absence of ambient FS/network/OS/private-state access, debug/editor boundary. | Capability negative suites and host-continuation fixture traces. | REQ-GR-036, REQ-GR-037, REQ-GR-039 |
| Resource and execution budgets | Instruction/memory/object limits, deterministic failure, wall-clock diagnostic separation, isolation. | Budget exhaustion fixtures and repeated deterministic-limit runs. | REQ-GR-037, REQ-GR-052 |
| Malformed and hostile input handling | Traversal, malformed structures, oversized resources, impersonation, bombs, conflicting declarations. | Adversarial negative fixtures expecting deterministic rejection/recovery and intact prior state. | REQ-GR-011, REQ-GR-038, REQ-GR-039 |
| Save migration and recovery | Semantic round-trip, version ranges, migration validation, atomic commit, interrupted failure, missing/removed content. | Save fixture matrix, fault injection and recovery assertions. | REQ-GR-018, REQ-GR-045, REQ-GR-046, REQ-GR-047 |
| Cross-platform behavior | Same simulation trace/outcomes on supported platforms; presentation backend differences do not alter simulation. | Reference platform trace comparison and presentation-disabled runs. | REQ-GR-012, REQ-GR-051, REQ-GR-052 |
| Presentation and audio contract verification | Logical resource resolution, display/cue timelines, capability negotiation, explicit fallback/refusal, modern capabilities beyond SNES limits. | Contract fixtures and negotiation matrix; simulation-invariance checks; no perceptual fidelity claim. | REQ-GR-020, REQ-GR-040, REQ-GR-041, REQ-GR-042, REQ-GR-043, REQ-GR-044 |
| Authoring and runtime semantic consistency | Same validation/diagnostics/content model in headless tools, editor front end and runtime; preview labeled synthetic and non-privileged. | Shared-core consistency suite and conversion round-trip/edit/preview checks. | REQ-GR-013, REQ-GR-048, REQ-GR-049, REQ-GR-050 |
| Independently observed original-runtime evidence | Original behavior/visual/audio/regional claims only where separately authorized and observed. | Future bounded observation/differential plan; blocked unless authorized. | REQ-GR-014, REQ-GR-051, REQ-GR-053 |

## 3. Milestone acceptance gates

| Gate | Milestone | Minimum evidence to pass | Explicit limits |
|---|---|---|---|
| G1 — Foundations | M1 | Build/compile/diagnostic checks; dependency-direction and non-goal checks; headless lifecycle smoke. | No runtime or fidelity claim. |
| G2 — Deterministic core | M2 | Headless deterministic trace, snapshot/replay, arithmetic, state-ownership and diagnostic tests. | Internal consistency only. |
| G3 — Content resolution | M3 | Identity, dependency, composition, conflict, reproducible-trace and malformed-input validation tests. | No original-content equivalence. |
| G4 — ROM-free demonstration | M4 | Authored campaign launch/play/replay with no CT content/identifiers; campaign isolation. | Demonstrates independence, not CT fidelity. |
| G5 — Scripting/security | M5 | Host continuation, capability-negative, budget, malformed/impersonation and failure-isolation tests. | Modeled enforcement, not complete security proof. |
| G6 — Field/world slice | M6 | Deterministic traversal/interaction/scheduling/handover fixtures on authored content. | Generic architecture, not CT runtime fidelity. |
| G7 — Presentation/audio | M7 | Capability negotiation, explicit fallback/refusal, logical display/cue timeline tests, simulation invariance. | No original visual/audio fidelity or final backend selection. |
| G8 — Battle/rules | M8 | Multi-provider rules fixtures, deterministic battles/RNG, scalable capacity and provider-negative tests. | CT edge-case fidelity remains F4. |
| G9 — Persistence/migration | M9 | Save round-trip, migration, atomic failure/recovery, missing-content and campaign-isolation tests. | No original-save import or original equivalence. |
| G10 — Conversion | M10 | Authorized converter revision identification, validation/provenance, round-trip and ROM-absence tests. | Static/modeled conversion only; execution requires authorization. |
| G11 — CT profile | M11 | Profile conformance fixtures, semantic trace/snapshot comparisons and fidelity-claim evidence matrix. | Unsupported equivalence claims remain prohibited; JP blocked; M11 does not authorize runtime captures. |
| G12 — Authoring/tools | M12 | Headless/runtime consistency, edit rollback/round-trip, provenance and non-privileged editor tests. | Preview is synthetic, not original-identical. |
| G13 — Release verification | M13 | Full mandatory layered suite, cross-platform matrix, provenance audit, security/recovery matrix and optional-layer boundary checks. | Synthetic/security results do not prove original runtime/visual/audio equivalence. |

## 4. Research-integrity tooling versus production verification

Research-integrity validation (`verification/research-integrity/`) checks record structure,
identifiers, traceability, classifications, dependency graphs and owner-status consistency. It
is **not** production verification infrastructure: it cannot prove architectural soundness,
requirement completeness, semantic correctness, security or original-game fidelity. Its R6
extension validates `GR-REQ-BASELINE-01` records and `R6-traceability.json` only.

Future production verification infrastructure, frameworks, fixture formats, rule catalogs and
harnesses are deferred F3 decisions (R6-DEC-019). Each implementation milestone must define
its concrete test plan before implementation work begins, using this strategy as the conceptual
contract. Any gate requiring original execution, captures, JP ROM or upstream converter/corpus
execution remains blocked until explicitly authorized.
