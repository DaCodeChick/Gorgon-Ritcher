# R6 — Implementation Dependency Graph and Milestone Roadmap

**Baseline:** `GR-REQ-BASELINE-01` — **ACCEPTED — FROZEN**
**Date:** 2027-01-01

This is a dependency-driven, capability-progression roadmap. The R6 starting progression
was illustrative; the sequence below is derived from architectural dependencies, risk and
the need for early vertical slices. No milestone is authorized by this document, no dates or
effort estimates are assigned, and planning a milestone is not permission to execute it.

The hard implementation critical path is `M1 → M2 → M3 → M4 → M5 → M8 → M11 → M13`.
Presentation, persistence, conversion, authoring, generic field/world work and verification
branches run in parallel where their contracts allow. Continuous verification and security
work proceed within every milestone; M13 aggregates release verification rather than being
the first verification point.

## 1. Milestone overview

| Milestone | Title | Prerequisites | Primary outcome |
|---|---|---|---|
| M1 | Project foundations, build infrastructure and platform boundaries | — | Conventional C++23/SDL3/EnTT/Luau project foundations and dependency rules |
| M2 | Deterministic core services, semantic state and headless execution | M1 | Deterministic tick/state/trace/replay core with headless runner |
| M3 | Content identity, validation, package resolution and composition | M1, M2 | Validated packages, deterministic resolution, composition and trace |
| M4 | Campaign lifecycle and ROM-free authored campaign demonstration | M2, M3 | Independently authored campaign launches and runs with no CT content |
| M5 | Host-managed event execution and Luau integration | M2, M4 | Host-owned continuation model, sandbox and capability enforcement |
| M6 | Native field, world, actor and interaction systems | M4 | Generic field/world/actor interaction slice on authored content |
| M7 | Logical presentation, text, UI and audio service integration | M4 | Backend-neutral presentation/text/UI/audio contracts and modern capabilities |
| M8 | Battle simulation and replaceable gameplay rules | M2, M5 | Deterministic battle slice and replaceable rules providers |
| M9 | Semantic persistence, profile compatibility and migration | M2, M3 | Versioned semantic saves, mod state and explicit migration |
| M10 | Offline ROM conversion and native content production | M3 | Authorized offline converter path producing validated editable native content |
| M11 | Chrono Trigger profile integration and fidelity verification | M6, M7, M8, M9, M10 | CT profile slice with evidence-labeled fidelity and explicit JP boundary |
| M12 | Shared authoring services, tools and editor capabilities | M4, M5 | Headless authoring core, preview/debug tools and replaceable front end |
| M13 | Expanded modding, security, compatibility and release verification | M5, M7, M8, M9, M11, M12 | Release verification aggregation, cross-version compatibility, hardening and optional-layer review |

## 2. Milestone definitions

### M1 — Project foundations, build infrastructure and platform boundaries

- **Purpose:** Establish conventional project organization, build and diagnostic baseline, dependency boundaries and platform lifecycle before simulation work begins.
- **Prerequisite milestones:** —
- **Requirements covered:** REQ-GR-001, REQ-GR-002, REQ-GR-007, REQ-GR-012, REQ-GR-013, REQ-GR-058, REQ-GR-059, REQ-GR-060, REQ-GR-061, REQ-GR-062
- **Accepted ADRs exercised:** ADR-R4-001, ADR-R4-009, ADR-R4-010, ADR-R4-011, ADR-R4-013, ADR-R4-014, ADR-R5-013
- **Decisions requiring resolution:** R6-DEC-001, R6-DEC-002, R6-DEC-003
- **Deliverables:** Buildable project foundation and platform lifecycle boundary; pinned SDL3, EnTT and Luau dependency integration with provenance/license records; dependency-direction checks; conventional module/resource/error conventions; target/compiler policy note; baseline scope and non-goal checks.
- **Explicit exclusions:** No deterministic runtime, content loader, converter, editor, renderer, audio engine, production harness or final APIs.
- **Acceptance criteria:** Clean build and diagnostic baseline on the agreed reference platform; dependency checks reject CT identifiers, SNES maps, upstream code, nativeshvc, editor and distribution-service dependencies; headless process boundary starts without presentation; non-requirement boundaries are recorded.
- **Verification approach:** Build/compile checks, static dependency-direction review, platform lifecycle smoke test without original content.
- **Evidence limitations:** Build and boundary checks establish foundations only; they do not establish simulation semantics or fidelity.
- **Risks:** Choosing a toolchain or platform matrix too narrowly; letting upstream layout or historical mechanisms leak into module boundaries; premature final interface choices.
- **Exit conditions:** R6-DEC-003 resolved; foundation builds and headless lifecycle smoke test pass; dependency and non-goal checks pass; owner authorization exists for M1 execution.

### M2 — Deterministic core services, semantic state and headless execution

- **Purpose:** Prove deterministic logical time, state ownership, fixed-width arithmetic where required, pause/snapshot/trace/replay and headless execution without presentation.
- **Prerequisite milestones:** M1
- **Requirements covered:** REQ-GR-003, REQ-GR-004, REQ-GR-005, REQ-GR-009, REQ-GR-010, REQ-GR-011, REQ-GR-012
- **Accepted ADRs exercised:** ADR-R4-001, ADR-R4-002, ADR-R4-003, ADR-R4-006, ADR-R4-014
- **Decisions requiring resolution:** R6-DEC-004
- **Deliverables:** Deterministic logical tick and sub-phase contract; semantic state ownership domains and handover contracts; immutable resolved-graph boundary; fixed-width arithmetic helpers where required; headless runner; snapshot/trace/replay fixture format; structured diagnostics baseline.
- **Explicit exclusions:** No finalized game content, CT profile rules, renderer, audio playback, save schema or production test framework.
- **Acceptance criteria:** Identical inputs yield identical state/trace across repeated runs and presentation-disabled runs; pause and snapshot/replay reproduce traces; state ownership and stale-reference tests pass; invalid transitions produce diagnostics without partial mutation.
- **Verification approach:** Deterministic headless execution tests, trace comparison, snapshot/replay round-trip, arithmetic boundary tests and handover invariant checks.
- **Evidence limitations:** Synthetic and model-based tests demonstrate internal determinism only; they do not prove original-game behavior.
- **Risks:** Tick/sub-phase contract drifted toward render frames; state model becoming an address map; snapshot/replay semantics leaking presentation concerns.
- **Exit conditions:** R6-DEC-004 resolved; deterministic and replay checks pass across supported reference platforms; no simulation dependency on SDL presentation.

### M3 — Content identity, validation, package resolution and composition

- **Purpose:** Establish semantic content identity, package ingestion, deterministic dependency resolution, explicit composition and reproducible resolved-content traces.
- **Prerequisite milestones:** M1, M2
- **Requirements covered:** REQ-GR-008, REQ-GR-027, REQ-GR-028, REQ-GR-029, REQ-GR-030
- **Accepted ADRs exercised:** ADR-R4-011, ADR-R4-013, ADR-R5-001, ADR-R5-002, ADR-R5-003, ADR-R5-004, ADR-R5-005, ADR-R5-006, ADR-R5-007
- **Decisions requiring resolution:** R6-DEC-005, R6-DEC-006, R6-DEC-007, R6-DEC-008
- **Deliverables:** Namespace/alias resolver; manifest/package validation; deterministic dependency solver; explicit composition operations and conflict diagnostics; resolved-content trace and reproducibility manifest; safe local loading without central service.
- **Explicit exclusions:** No converter, editor UI, Lua sandbox, original CT identifiers as universal IDs, or final archive/distribution service.
- **Acceptance criteria:** Reference and alias diagnostics reject ambiguity; dependency cycles and unsatisfied constraints fail deterministically; overlapping composition is rejected or explicitly resolved with contributor attribution; resolved trace reproduces the same graph; malformed path/identity inputs fail safely.
- **Verification approach:** Structural/semantic validation fixtures, resolver determinism tests, composition conflict and reproduction tests, malformed-input negative suite.
- **Evidence limitations:** Fixtures exercise internal consistency only; no original-content equivalence or production security audit is claimed.
- **Risks:** Format decisions outpacing logical model; implicit last-wins behavior; trace insufficient to reproduce composition; identity syntax becoming backend-coupled.
- **Exit conditions:** R6-DEC-005–008 resolved; deterministic resolution/composition/trace tests pass; no CT-specific identifiers required for authored content.

### M4 — Campaign lifecycle and ROM-free authored campaign demonstration

- **Purpose:** Validate genuine engine independence with an independently authored, ROM-free campaign demonstration exercising campaign bootstrap, profile resolution, core execution, cross-referenced content and state progression.
- **Prerequisite milestones:** M2, M3
- **Requirements covered:** REQ-GR-006, REQ-GR-007, REQ-GR-031
- **Accepted ADRs exercised:** ADR-R4-001, ADR-R4-003, ADR-R4-005, ADR-R4-011, ADR-R5-001, ADR-R5-005, ADR-R5-006, ADR-R5-011, ADR-R5-013, ADR-R5-014, ADR-R5-015
- **Decisions requiring resolution:** R6-DEC-009, R6-DEC-010
- **Deliverables:** Campaign manifest/bootstrap and profile selection; independently authored ROM-free demonstration campaign with multiple abstract flow stages/scenes (not M6 native field/world traversal), multiple cross-referenced content definitions, at least one state-dependent branch or progression update, deterministic trace/replay and campaign-isolated state; minimal headless/console interaction slice; authored-content validation and save/restore smoke path; early architecture findings report.
- **Explicit exclusions:** R6 does not authorize or implement this demonstration. M4 excludes CT content, original ROM, CT identifiers, characters or assets; M5 Luau/host event execution; M6 native field/world traversal; M7 logical presentation/rendering; M8 battle simulation; M9 save schema/migration; M10 converter; M12 editor/authoring front end; modern backend selection; release quality.
- **Acceptance criteria:** A headless/console run launches an independently authored, ROM-free campaign and progresses through at least two distinct abstract flow stages/scenes with multiple cross-referenced content definitions and at least one state-dependent branch or progression update; it produces deterministic trace/replay with identical results across runs and preserves campaign isolation. Content validates and resolves deterministically; no CT ROM, converted content, CT identifiers, characters, assets or hidden CT defaults are required; no M5–M12 feature is required.
- **Verification approach:** Automated ROM-free multi-stage launch and state-dependent branch fixture, deterministic trace/replay comparison, campaign isolation checks and reference-closure scan for CT identifiers/assets.
- **Evidence limitations:** Demonstrates architectural independence and internal consistency on a bounded authored slice, not Chrono Trigger behavior, production save/rendering or full-game readiness.
- **Risks:** Hidden CT defaults or identifiers; demonstration content becoming a de facto universal schema; campaign bootstrap gaps; scope creep toward M5–M12 features.
- **Exit conditions:** R6-DEC-009/010 resolved for the slice; multi-stage ROM-free branch/trace/replay/isolation checks pass; no hidden CT dependency; architecture findings fed back without silently amending accepted ADRs.
### M5 — Host-managed event execution and Luau integration

- **Purpose:** Integrate host-managed event dispatch, actor-scoped continuations, Luau embedding and mandatory sandbox/capability enforcement without equating scripts to original interpreter internals.
- **Prerequisite milestones:** M2, M4
- **Requirements covered:** REQ-GR-036, REQ-GR-037, REQ-GR-038, REQ-GR-039
- **Accepted ADRs exercised:** ADR-R4-004, ADR-R4-013, ADR-R4-014, ADR-R5-007, ADR-R5-008, ADR-R5-009, ADR-R5-016
- **Decisions requiring resolution:** R6-DEC-011, R6-DEC-021
- **Deliverables:** Host-owned event/continuation boundary; content-set/session-scoped Luau contexts; capability declarations, grants and negative tests; deterministic instruction/memory/object budget enforcement; source-map diagnostics; safe package ingestion checks.
- **Explicit exclusions:** No final Luau API, final capability catalog, production security certification, original interpreter translation, or native-code mod loading.
- **Acceptance criteria:** Declared actor continuations yield/resume deterministically; undeclared filesystem/network/OS/private-state access is denied; budget exhaustion fails deterministically and isolates other state; signed and unsigned inputs pass the same mandatory checks; no editor/debug bypass exists.
- **Verification approach:** Host-continuation fixtures, capability escalation negatives, budget-exhaustion tests, malformed/impersonating package tests and deterministic failure/recovery checks.
- **Evidence limitations:** Synthetic and adversarial fixtures establish enforcement behavior for modeled cases only; they are not a complete security proof or original-game behavior evidence.
- **Risks:** API scope growing into engine services; Luau scheduling diverging from host clock; budget counting nondeterministic; signing mistaken for trust; capability catalog too broad.
- **Exit conditions:** R6-DEC-011/021 resolved for the slice; capability, budget, ingestion and failure-isolation tests pass; host services remain authoritative for timing, RNG and state.

### M6 — Native field, world, actor and interaction systems

- **Purpose:** Demonstrate generic native field/world traversal, actor and object state, interaction and scene handover on the ROM-free authored campaign without CT hardware assumptions.
- **Prerequisite milestones:** M4
- **Integration note:** M5 host-managed event execution can be integrated after its scripts boundary exists; M6 must not block on M5.
- **Requirements covered:** REQ-GR-014, REQ-GR-015
- **Accepted ADRs exercised:** ADR-R4-002, ADR-R4-003, ADR-R4-005, ADR-R4-006, ADR-R4-011, ADR-R4-013, ADR-R5-003, ADR-R5-012, ADR-R5-013
- **Decisions requiring resolution:** —
- **Deliverables:** Generic place/map traversal and collision abstraction; actor/object identity and lifetime; field turn scheduling and interaction hooks; scene/place handover with explicit state contracts; authored-campaign traversal vertical slice.
- **Explicit exclusions:** No original CT map data, CT-specific scripts, final map schema, editor UI, or battle system.
- **Acceptance criteria:** Authored campaign traverses multiple places, interacts with actors/objects, yields and resumes field turns deterministically, handles object leave-play/invalidation and hands over scenes without hidden storage overlap; traces label ordering and state handovers.
- **Verification approach:** Authored traversal/interaction fixtures, deterministic scheduling traces, actor lifetime tests and scene handover snapshot checks.
- **Evidence limitations:** Validates generic field/world architecture; CT profile family semantics are verified in M11 and runtime fidelity remains F4.
- **Risks:** Accidentally encoding CT family specifics as universal field rules; actor identity lifetime ambiguity; scene handover leaking presentation state.
- **Exit conditions:** Authored field/world slice passes deterministic and handover checks; no CT content or hardware-map dependency; accepted boundaries unchanged or escalated for explicit review.

### M7 — Logical presentation, text, UI and audio service integration

- **Purpose:** Prove backend-neutral logical presentation, text/UI/localization and audio policy with explicit capability negotiation, permitted fallback/refusal and modern capabilities beyond SNES constraints.
- **Prerequisite milestones:** M4
- **Integration note:** M6 field/world integration and presentation backend work follow once their contracts exist; M7 must not block on M6.
- **Requirements covered:** REQ-GR-019, REQ-GR-020, REQ-GR-021, REQ-GR-040, REQ-GR-041, REQ-GR-042, REQ-GR-043, REQ-GR-044
- **Accepted ADRs exercised:** ADR-R4-007, ADR-R4-009, ADR-R4-010, ADR-R5-015
- **Decisions requiring resolution:** R6-DEC-012, R6-DEC-013, R6-DEC-014
- **Deliverables:** Logical visual/animation/effect/UI/font/localization resource contracts; backend-neutral display-list and audio cue timelines; capability classes and negotiation diagnostics; declared fallback/refusal policy; authored modern-capability demonstration; replaceable provider seam.
- **Explicit exclusions:** No final rendering or audio backend selection, no shader/effects architecture, no original visual/audio captures, no perceptual fidelity claim.
- **Acceptance criteria:** Authored content declares capabilities beyond SNES limits and negotiates them with a provider; unsupported requirements diagnose/refuse per declared policy without silent degradation; capability negotiation never alters simulation trace; logical timelines are deterministic; text/locale/glyph/modding fixtures pass.
- **Verification approach:** Negotiation matrix tests, display-list and cue-timeline contract tests, simulation-invariance checks across providers, locale/font fallback fixtures.
- **Evidence limitations:** Logical contracts and synthetic timelines do not establish original visual or audio fidelity; backend feasibility evidence is separate.
- **Risks:** Backend handles leaking into content; choosing a backend prematurely; fallback becoming silent degradation; CT layout/strings becoming universal.
- **Exit conditions:** R6-DEC-012–014 resolved for the milestone; capability and contract tests pass; no CT profile restriction on modern authored capabilities.

### M8 — Battle simulation and replaceable gameplay rules

- **Purpose:** Prove generic deterministic battle simulation and replaceable rules providers covering the declared gameplay areas without a universal CT combat schema or C++ engine forks.
- **Prerequisite milestones:** M2, M5
- **Integration note:** M6 is not a hard prerequisite; battle simulation consumes deterministic state and host rules boundaries and integrates later with field/scene entry.
- **Requirements covered:** REQ-GR-016, REQ-GR-017, REQ-GR-032, REQ-GR-033, REQ-GR-034, REQ-GR-035
- **Accepted ADRs exercised:** ADR-R4-002, ADR-R4-003, ADR-R4-008, ADR-R4-013, ADR-R5-006, ADR-R5-008, ADR-R5-012, ADR-R5-013
- **Decisions requiring resolution:** R6-DEC-015
- **Deliverables:** Deterministic battle simulation services; battle handover/state boundary; rules-provider contract covering attributes, progression, party, equipment, abilities, statuses, damage/healing, targeting, encounters, turn/scheduling policies, enemy decisions, movement, victory/rewards and campaign mechanics; dynamically scalable capacity tests; CT-compatible rule configuration and substantially different authored rules as separate providers.
- **Explicit exclusions:** No universal combat schema, no final rules-provider API or native-versus-Luau split, no CT fidelity claims, no arbitrary capacity ceiling.
- **Acceptance criteria:** Two rule profiles with materially different mechanics run without engine rebuild; deterministic battle traces, RNG ownership and ordering checks pass; capacities scale beyond CT limits or any engine limit carries explicit independent justification; rule hooks are declarations, not private engine access.
- **Verification approach:** Synthetic battle fixtures under multiple rules providers, deterministic outcome traces, RNG stream isolation tests, capacity-growth tests and provider-negative contract tests.
- **Evidence limitations:** Synthetic battles validate architecture and internal determinism; battle edge-case reachability and exact fidelity remain labeled F4/evidence obligations.
- **Risks:** Rules contract drifting toward CT schema; native-versus-Luau boundary deferred too far; RNG or scheduling leaking into scripts; capacity policy ambiguity.
- **Exit conditions:** R6-DEC-015 resolved; alternative rules providers and deterministic battle/capacity fixtures pass; no engine fork required for ordinary extension.
### M9 — Semantic persistence, profile compatibility and migration

- **Purpose:** Deliver semantic campaign persistence, namespaced mod state, explicit compatibility/migrations and safe recovery across profile changes.
- **Prerequisite milestones:** M2, M3
- **Integration note:** Persistence design can begin before gameplay systems complete; full battle/RNG state integration follows M8.
- **Requirements covered:** REQ-GR-018, REQ-GR-045, REQ-GR-046, REQ-GR-047
- **Accepted ADRs exercised:** ADR-R4-003, ADR-R4-012, ADR-R5-006, ADR-R5-013, ADR-R5-014
- **Decisions requiring resolution:** R6-DEC-016
- **Deliverables:** Semantic save/load model; versioned campaign and namespaced content-set sections; compatibility ranges and migration chain execution; pre/post validation and atomic commit; interrupted-failure recovery; install/update/remove/replace transition diagnostics.
- **Explicit exclusions:** No original SRAM format, final serialization format, original-save import, migration authoring UI or untrusted arbitrary code migration.
- **Acceptance criteria:** Save/restore round-trips semantic campaign/roster/flags/settings/progression/RNG state; migrations validate before/after and commit atomically; failures preserve prior save; missing/renamed/removed content produces diagnostics with no silent state loss; campaign isolation holds across transitions.
- **Verification approach:** Save round-trip and version fixtures, interrupted-commit fault injection, missing/incompatible content cases, transition and recovery tests, deterministic restore traces.
- **Evidence limitations:** Synthetic and authored save fixtures validate semantics and migration machinery; original save equivalence and JP behavior remain out of scope and optional.
- **Risks:** Save schema becoming SRAM map; incomplete compatibility ranges; migration running untrusted code without bounds; partial writes; loss of namespaced state on removal.
- **Exit conditions:** R6-DEC-016 resolved; migration/recovery/isolation tests pass; no silent loss path remains in tested transitions.

### M10 — Offline ROM conversion and native content production

- **Purpose:** Build the authorized offline converter path that turns an authorized original ROM revision into validated, editable native content with provenance while the runtime remains ROM-free.
- **Prerequisite milestones:** M3
- **Integration note:** Offline conversion work may proceed incrementally once native content contracts exist; M6 field/world is an integration consumer, not a design prerequisite.
- **Requirements covered:** REQ-GR-024, REQ-GR-025, REQ-GR-026
- **Accepted ADRs exercised:** ADR-R4-004, ADR-R4-011, ADR-R4-014, ADR-R5-002, ADR-R5-004, ADR-R5-005, ADR-R5-010, ADR-R5-016
- **Decisions requiring resolution:** R6-DEC-017
- **Deliverables:** Offline converter design and revision identification; extraction/validation pipeline for supported content families; native semantic output with provenance; family-aware editable representation and round-trip validation; unknown-construct diagnostics; offline conversion artifact consumed by runtime without ROM access.
- **Explicit exclusions:** R6 does not implement or execute a converter; M10 excludes runtime ROM loading, opaque bytecode output, original-game execution, upstream converter execution, JP ROM use and unauthorized bundled original content.
- **Acceptance criteria:** Authorized conversion input is revision-identified and produces structurally/semantically valid native content with provenance; runtime consumes output with no ROM present; unsupported constructs fail explicitly; supported converted content round-trips through authoring validation; converter internals are not runtime dependencies.
- **Verification approach:** Converter-side structural/semantic/reference validation, provenance coverage checks, native-content round-trip, runtime ROM-absence test and diagnostic fixtures for unknown constructs.
- **Evidence limitations:** Static conversion validates modeled content and provenance only; original-runtime equivalence and unexamined families remain F4/evidence obligations. Execution requires separate authorization.
- **Risks:** Guessing unsupported semantics; leaking converter structures into runtime; provenance gaps; opaque payload exceptions; scope expanding into comprehensive reverse-engineering.
- **Exit conditions:** R6-DEC-017 resolved; converter validation/round-trip/ROM-absence gates pass for the scoped families; no runtime ROM dependency; evidence limits recorded.

### M11 — Chrono Trigger profile integration and fidelity verification

- **Purpose:** Integrate the Chrono Trigger content profile and vertical narrative/gameplay slice against recovered semantics, with evidence-labeled verification and an explicit boundary for JP and runtime-only fidelity claims.
- **Prerequisite milestones:** M6, M7, M8, M9, M10
- **Requirements covered:** REQ-GR-014, REQ-GR-015, REQ-GR-016, REQ-GR-017, REQ-GR-018, REQ-GR-019, REQ-GR-020, REQ-GR-021, REQ-GR-022, REQ-GR-023, REQ-GR-043, REQ-GR-053
- **Accepted ADRs exercised:** ADR-R4-002, ADR-R4-003, ADR-R4-005, ADR-R4-006, ADR-R4-007, ADR-R4-008, ADR-R4-009, ADR-R4-010, ADR-R4-014, ADR-R5-012, ADR-R5-013, ADR-R5-014, ADR-R5-015, ADR-R5-016
- **Decisions requiring resolution:** R6-DEC-018, R6-DEC-022, R6-DEC-023, R6-DEC-024, R6-DEC-025, R6-DEC-026, R6-DEC-027, R6-DEC-028, R6-DEC-029, R6-DEC-030
- **Deliverables:** CT profile configuration and compatibility policy catalog; converted-profile vertical slice across field/world/event/battle/text/visual/audio logical models; modeled-semantics trace and fixture suite; explicit fidelity-claim matrix distinguishing static, synthetic and future observed evidence; JP boundary statement; prioritized F4 evidence plan.
- **Explicit exclusions:** No original-game execution, original visual/audio captures, JP ROM use, upstream converter/corpus execution, claim of complete equivalence, or newer phase without authorization.
- **Acceptance criteria:** Original-profile slice runs across converted native content with recovered family semantics, deterministic traces and evidence-labeled expectations; profile policies preserve required observable quirks without leaking into other campaigns; every fidelity claim maps to adequate evidence; unobserved/JP claims remain explicitly conditional or blocked.
- **Verification approach:** Profile conformance fixtures, semantic trace/snapshot comparisons against modeled expectations, evidence-provenance audits and explicit non-claim checks; future observed-runtime differential work only after separate authorization.
- **Evidence limitations:** Static analysis and synthetic fixtures do not prove complete behavioral equivalence; audio/visual/timing/JP and runtime-reachability obligations stay visible as F4 and E-R6 items.
- **Risks:** Over-claiming fidelity; CT quirks leaking into universal engine; insufficient extracted content; unresolved profile boundary decisions; pressure to start unauthorized original-runtime capture.
- **Exit conditions:** R6-DEC-018 resolved; profile slice passes modeled conformance gates; fidelity-claim matrix has no unsupported equivalence statement; F4 evidence plan approved or explicitly deferred; JP remains blocked without evidence.

### M12 — Shared authoring services, tools and editor capabilities

- **Purpose:** Provide the shared authoring core, headless tools and replaceable editor front end using the same semantic content, validation and preview pipeline as runtime.
- **Prerequisite milestones:** M4, M5
- **Integration note:** Shared authoring infrastructure can begin before all CT or later features exist; M9 persistence and M10 conversion integrate when available.
- **Requirements covered:** REQ-GR-013, REQ-GR-025, REQ-GR-048, REQ-GR-049, REQ-GR-050
- **Accepted ADRs exercised:** ADR-R4-004, ADR-R4-011, ADR-R4-014, ADR-R5-002, ADR-R5-004, ADR-R5-010, ADR-R5-011, ADR-R5-014, ADR-R5-016
- **Decisions requiring resolution:** R6-DEC-020
- **Deliverables:** Shared authoring core and headless operation surface; transactional inspect/edit/validate/preview/package workflows; import/export and source-control-friendly representation; diagnostic reporting; accessibility metadata; replaceable editor front end over the same core; converted-content edit/round-trip/preview demonstration; debug/source-map presentation.
- **Explicit exclusions:** No final editor framework/language/layout, final file format, privileged editor runtime path, opaque bytecode editing or unauthorized UI prototypes in R6.
- **Acceptance criteria:** Headless tools and editor operations produce identical validation results to runtime; converted and authored content use the same semantic model; edits are transactional with rollback; preview uses resolution/simulation and is labeled synthetic; editor cannot bypass capabilities or trigger hidden runtime privileges.
- **Verification approach:** Headless-vs-runtime semantic consistency tests, edit rollback/round-trip fixtures, preview trace provenance and editor capability-boundary tests.
- **Evidence limitations:** Authoring preview demonstrates internal consistency and editability, not that edited content matches the original ROM or original runtime.
- **Risks:** Editor-centric formats diverging from runtime; preview semantics differing from runtime; provenance loss; UI work outrunning shared core; accessibility/extension work becoming final-format lock-in.
- **Exit conditions:** R6-DEC-020 resolved; shared-core and headless/runtime consistency checks pass; converted-content edit round-trip passes; editor remains replaceable and non-privileged.

### M13 — Expanded modding, security, compatibility and release verification

- **Purpose:** Close release-quality verification for modding, security, compatibility, recovery and cross-platform behavior, and review optional future layers without making them baseline dependencies.
- **Prerequisite milestones:** M5, M7, M8, M9, M11, M12
- **Requirements covered:** REQ-GR-051, REQ-GR-052, REQ-GR-053, REQ-GR-054, REQ-GR-055, REQ-GR-056, REQ-GR-057
- **Accepted ADRs exercised:** ADR-R4-009, ADR-R4-010, ADR-R4-012, ADR-R4-014, ADR-R5-006, ADR-R5-007, ADR-R5-008, ADR-R5-009, ADR-R5-011, ADR-R5-012, ADR-R5-015, ADR-R5-016
- **Decisions requiring resolution:** R6-DEC-019
- **Deliverables:** Release-quality layered verification suites and provenance-tagged results; expanded hostile/malformed content, capability and budget negative suites; cross-version mod/profile compatibility matrix; save migration/recovery and campaign-isolation matrix; cross-platform behavior and presentation/audio contract verification; authoring/runtime consistency suite; optional-layer review (signing/curation/reputation/OS sandboxing, future capabilities/extensions, original-save import) with no mandatory dependency.
- **Explicit exclusions:** No production verification harness construction in R6, no selected final test framework, no mandatory distribution service/signing layer, no original-save import, no unauthorized original-runtime capture or JP evidence.
- **Acceptance criteria:** All mandatory security, budget, malformed-input, migration, compatibility and isolation suites pass on the supported reference matrix; every release claim is tied to a provenance-labeled test class; optional layers remain additive and unrequired; research-integrity tools are clearly separated from production verification; unresolved fidelity claims remain labeled.
- **Verification approach:** Full layered verification matrix, cross-platform trace comparison, reproducibility audit, fixture-provenance audit, failure/recovery injection and boundary checks for optional layers.
- **Evidence limitations:** Even complete synthetic/security/compatibility suites do not establish original-game runtime/visual/audio equivalence; F4 obligations remain visible and require separate authorization.
- **Risks:** Verification matrix treating synthetic results as fidelity proof; optional layers becoming hidden dependencies; security coverage gaps; release gate scope expanding into unauthorized original-game work.
- **Exit conditions:** R6-DEC-019 resolved; mandatory release gates pass with labeled evidence; optional future items explicitly deferred and not required; residual fidelity obligations and F4 decisions remain visible.
## 3. Dependency graph, critical path and parallel work

Dependency edges are the prerequisite links in each milestone definition. The graph is
acyclic. Prerequisites below are **hard implementation dependencies** unless classified as
integration or verification dependencies. Recommended order never creates a hard blocker.

The hard implementation critical path is:

`M1 → M2 → M3 → M4 → M5 → M8 → M11 → M13`

M6 (native field/world), M7 (logical presentation), M9 (persistence), M10 (offline
conversion, after M3) and M12 (shared authoring) are parallel branches feeding M11/M13 or
their own consumers. M13 is the release verification aggregation and optional-layer review
gate; it is not the first point at which verification or security is performed.

| Milestone | Hard implementation prerequisites | Integration prerequisites (not hard blockers) | Verification dependencies / parallel notes |
|---|---|---|---|
| M1 | — | — | Build/diagnostic/lifecycle foundation; authoring and backend work must not start here. |
| M2 | M1 | — | Determinism, trace/replay and state ownership fixtures begin here and are reused continuously. |
| M3 | M1, M2 | — | Content validation/resolution traces reuse M2 diagnostics and replay. |
| M4 | M2, M3 | — | Multi-stage ROM-free branch/replay/isolation checks are a gate, not deferred to M13. |
| M5 | M2, M4 | M4 campaign hooks | Capability/budget negative tests are continuous from this milestone onward. |
| M6 | M4 | M5 event/script hooks when available; M7 presentation later | Can start in parallel with M5, M7, M8, M9 and M10 once M4 contracts exist. |
| M7 | M4 | M6 field/world consumers; M5 UI hooks if needed | Presentation contract tests and capability negatives run independently of M6 completion. |
| M8 | M2, M5 | M6 only for later field-to-battle entry; M11 for CT rules | Starts after deterministic core and host rules boundary; does not wait for M6/M7/M9/M10. |
| M9 | M2, M3 | M8 battle/RNG state when available; M10 converted content | Persistence/migration design may proceed before all gameplay systems finish. |
| M10 | M3 | M6/M11 consumers; separate authorization | Incremental offline conversion research/implementation may proceed once native content contracts exist; never gates generic engine work. |
| M11 | M6, M7, M8, M9, M10 | All of them | Profile fidelity fixtures and evidence-label checks aggregate here; JP remains blocked. |
| M12 | M4, M5 | M9 save tooling; M10 converted content | Shared authoring/headless work can begin before every CT feature is integrated; verification runs continuously. |
| M13 | M5, M7, M8, M9, M11, M12 (release-gate prerequisites) | All upstream milestones | Aggregates release-quality verification, security/compatibility matrices and optional-layer review; it is not the sole verification phase. |

Meaningful parallel opportunities:

- M6 generic field/world work can begin after M4 while M5 event execution, M7 logical
  presentation, M8 battle/rules, M9 persistence and M10 conversion proceed in parallel.
- M7 logical presentation can develop alongside simulation branches once M4 content
  contracts exist; backend selection remains M7-local and does not block simulation.
- M9 persistence design can begin before all gameplay systems complete, integrating M8
  state when available; M10 conversion can proceed incrementally once native content
  contracts from M3 exist, subject to separate authorization for converter execution.
- M12 shared authoring infrastructure can begin before every Chrono Trigger feature is
  integrated, then add M9/M10 integrations as they become available.
- Security, validation, diagnostics and synthetic verification are developed within each
  milestone; M13 aggregates and expands them into release verification rather than
  postponing verification and security until the end.
- F4 evidence planning can proceed in parallel; actual original-runtime observation/captures
  require separate authorization and do not block M1–M10.
- Optional platform trust layers, original-save import and future capabilities remain outside
  the critical path and do not block baseline approval or initial milestones.

Critical risks are concentrated at M3 (identity/composition correctness), M4 (proving genuine
ROM-free independence), M5/M8 (host mediation and rules-provider boundaries) and M11
(separating modeled fidelity from unsupported equivalence claims). Each milestone includes
early vertical-slice verification rather than postponing integration to M13.

