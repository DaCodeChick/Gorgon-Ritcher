# R6 — Baseline Freeze Record and Change-Control Policy

## 1. Freeze record

| Field | Recorded value |
|---|---|
| Baseline identifier | `GR-REQ-BASELINE-01` |
| Status | **ACCEPTED — FROZEN** |
| Owner authorization | R6 Final Baseline Review, Freeze and Implementation-Entry Preparation |
| Acceptance date | 2027-01-01 |
| Source candidate revision | `65a0d1dea9bd5d20eaf228df77d4151c41dd12c2` |
| Accepted consolidated requirements | 62 (`REQ-GR-001`–`REQ-GR-062`) |
| Historical identifier dispositions | 451 total: 449 defined historical requirements plus 2 historical reference-only identifiers |
| Accepted ADR set | 30: `ADR-R4-001`–`ADR-R4-014` (14) and `ADR-R5-001`–`ADR-R5-016` (16), all accepted as conceptual directions |
| Binding qualifications | Qualification A and Qualification B remain binding |
| Logical architecture | [R6-logical-architecture.md](R6-logical-architecture.md) accepted as the logical responsibility model; it defines no final C++ classes, APIs or formats |
| Deferred decision register | [R6-deferred-decisions.md](R6-deferred-decisions.md): 43 decisions; F1 = 0, F2 = 2, F3 = 19, F4 = 9, F5 = 3, F6 = 10 |
| Outstanding evidence obligations | [R6-evidence-obligations.md](R6-evidence-obligations.md): `E-R6-01`–`E-R6-15` (15 obligations) |
| Implementation roadmap | [R6-implementation-roadmap.md](R6-implementation-roadmap.md): 13 milestones M1–M13 with corrected dependency classification |
| Verification and acceptance strategy | [R6-verification-strategy.md](R6-verification-strategy.md): 14 R5 scenarios S1–S14, 10 integrated scenarios I1–I10, gates G1–G13 |
| Requirements baseline | [R6-requirements-baseline.md](R6-requirements-baseline.md) |
| Machine traceability | `verification/research-integrity/R6-traceability.json` |
| Remaining implementation-entry prerequisites | At freeze: `R6-DEC-001` (D1.1–D1.6 owner selections) and `R6-DEC-002` (explicit M1 authorization) were prepared and unaccepted. Post-freeze on 2027-01-01 the owner accepted `R6-DEC-001` with Option 1 for D1.1–D1.6 and then accepted `R6-DEC-002` — M1 Implementation Authorization. No F2 prerequisite remains open; M1 is authorized and M2–M13 are not authorized. |

The 62 accepted requirements have dispositions: 43 ready, 15 conditional, 3 deferred and
1 blocked. Their scope classes are 13 universal, 10 ct-profile, 3 conversion, 5 ecosystem,
4 gameplay, 4 scripting-security, 5 presentation-audio, 3 persistence, 3 authoring,
4 verification, 3 optional-future and 5 excluded-nonrequirement.

This freeze establishes the authoritative prospective engineering requirements. It does
not imply that any requirement has been implemented, every assumption verified, or any
original-game fidelity claim established. It does not authorize M1 or any other
implementation work. Accepted ADRs and Qualifications A/B are preserved without amendment.
The post-freeze acceptance of R6-DEC-001 records foundational engineering conventions
within the frozen baseline and does not change the baseline, ADRs or freeze status.

## 2. Bounded final baseline review

Review was limited to the five authorized acceptance concerns and did not repeat R0–R6
research. **Result: PASS — no material contradiction, missing normative obligation or
other genuine baseline blocker was found.** No accepted ADR was reopened.

### A. Requirements consolidation and semantic preservation — PASS with clarification

The 62 consolidated requirements preserve the intended normative meaning of the 449
defined historical requirements. The candidate risk was implicit reliance on the
traceability file alone. The baseline now states explicit normative incorporation by
reference: historical requirements mapped in `R6-traceability.json` are binding
subordinate semantic detail, with the top-level statement controlling scope, disposition,
ADR linkage and evidence classification. The rules preserve original polarity,
classification and evidence status, so conditional or unresolved findings do not become
unconditional requirements, `HW-MECH`/negative items remain prohibitions or incidental
notes, and `excluded-nonrequirement` rows remain non-deliverables. Package-family mapping
is explicitly a navigation/disposition mapping, not a claim that all family requirements
are identical. Conflicts or uncaptured obligations must be escalated under change control.

### B. Historical identifier dispositions — PASS

The counts are confirmed: 359 defined package requirements across 26 package documents
(24 R2 packages plus PKG-CEVT and PKG-CFMT), 42 R4 requirements and 48 R5 requirements =
449 defined identifiers; plus two historical reference-only identifiers = 451 total
dispositions.

- `REQ-BARRIER-006A` is recorded as retired and superseded by `REQ-BARRIER-014`. Its
  traceability targets were aligned with the BARRIER package mapping (`REQ-GR-004`,
  `REQ-GR-016`, `REQ-GR-026`). It is not represented as an active requirement.
- `REQ-EVENT-022` remains a historical documentation anomaly with no package definition
  and no manufactured definition. Its unsupported `REQ-GR-018` target was removed. The
  underlying effect recorded in the verification register (engine preemption resets the
  scheduler countdown; content preemption does not) is documented in PKG-EVENT §1 and
  PKG-TIMING and is represented only as supported subordinate detail of `REQ-GR-015`.
  `REQ-GR-015` now names `REQ-TIMING-*` and states that countdown behavior explicitly.
  `REQ-EVENT-022` is not claimed as a recovered or independently established requirement.

### C. Accepted architecture preservation — PASS

All 30 accepted ADRs remain authoritative and unmodified in substance. The baseline and
reconciliation preserve all R4/R5 owner decisions, Qualifications A and B, the distinction
between conceptual acceptance and deferred implementation design, the native engine
mandate, original-profile versus universal-engine responsibility boundaries, first-class
converted and independently authored content, meaningful gameplay-rule extensibility,
modern presentation capabilities without lowest-common-denominator restrictions,
ROM-independent runtime execution, and deterministic, capability-scoped, validated
execution. No material contradiction or missing obligation warranted reopening an ADR.

### D. Milestone dependencies and acceptance review — PASS with roadmap corrections

The candidate roadmap over-serialized dependencies by treating listed order as a single
hard chain. The roadmap now distinguishes hard implementation dependencies from
integration and verification dependencies, recommended order and parallel opportunities.

- Hard implementation prerequisites: M1 —; M2 M1; M3 M1, M2; M4 M2, M3; M5 M2, M4;
  M6 M4; M7 M4; M8 M2, M5; M9 M2, M3; M10 M3; M11 M6, M7, M8, M9, M10; M12 M4, M5;
  M13 (release-gate prerequisites) M5, M7, M8, M9, M11, M12.
- Corrected hard critical path: `M1 → M2 → M3 → M4 → M5 → M8 → M11 → M13`.
- Parallel branches: M6 generic field/world can begin after M4 without waiting for M5;
  M7 logical presentation can begin after M4 without waiting for M6; M8 does not require
  M6; M9 persistence can begin before M8/gameplay completion; M10 conversion can proceed
  incrementally after M3; M12 shared authoring can begin before all CT features integrate.
- Integration dependencies are stated separately (for example M6 with M5/M7 consumers,
  M8 with M6 field entry, M9 with M8 battle state, M12 with M9/M10).
- M4 now requires a meaningful headless ROM-free demonstration: multiple independently
  authored abstract flow stages/scenes (not M6 field traversal), multiple cross-referenced
  content definitions, at least one state-dependent branch or progression update,
  deterministic trace/replay, campaign isolation, and no CT ROM/content/identifiers/assets.
  M4 excludes M5 Luau host execution, M6 native traversal, M7 presentation, M8 battle,
  M9 save schema, M10 converter and M12 editor.
- Verification and security are continuous within milestones; M13 aggregates and expands
  release verification rather than being the first verification phase.

### E. Evidence and implementation readiness — PASS

All 15 evidence obligations `E-R6-01`–`E-R6-15` remain traceable and unchanged in
classification. E1–E4/S1–S6 and VER entry classifications were not reclassified.

- Missing original-runtime evidence does not block foundational engine work M1–M10;
  original-profile implementation from recovered semantics remains distinct from
  independently demonstrated original equivalence.
- Japanese-version support remains explicitly blocked (REQ-GR-023) pending separately
  authorized JP evidence.
- Original visual and audio fidelity claims remain evidence-dependent; backend
  feasibility remains subject to later authorized investigation (M7).
- Synthetic fixtures and static analysis are not represented as original-runtime
  verification.
- The only F2 implementation-entry prerequisites are correctly classified:
  `R6-DEC-001` (foundational engineering conventions, D1.1–D1.6) and `R6-DEC-002`
  (M1 authorization). No F1 baseline blocker exists. Milestone-local decisions remain
  F3 and were not promoted into baseline blockers.

## 3. Documentation and traceability corrections applied before freeze

These corrections do not change accepted architectural decisions or normative semantics;
they make existing semantics and dependencies explicit and correct unambiguous
traceability/metadata defects.

1. Added normative incorporation-by-reference and package-family mapping rules to the
   baseline and `mapping_policy` to `R6-traceability.json`.
2. Corrected `REQ-BARRIER-006A` disposition (retired, `superseded_by: REQ-BARRIER-014`,
   aligned targets).
3. Corrected `REQ-EVENT-022` disposition (reference-only anomaly, no manufactured
   definition, supported relationship only to `REQ-GR-015`); strengthened `REQ-GR-015`
   scheduler-countdown detail and source reference.
4. Corrected roadmap hard prerequisites, critical path, dependency classification table,
   parallel opportunities and continuous verification/security statement; strengthened
   M4 acceptance scope and exclusions.
5. Updated baseline/freeze status and decision-preparation metadata across the R6 records,
   index, verification register and research-integrity notes.
6. Narrowly extended the research-integrity validator to accept either the proposed
   candidate state or the accepted-frozen state and to validate freeze-record consistency,
   with regression tests.

## 4. Baseline change-control policy

`GR-REQ-BASELINE-01` is the authoritative requirements baseline for implementation. It is
not immutable against new evidence, and implementation convenience must not silently
weaken it. Historical revisions and supersession relationships are preserved; history is
not rewritten. This lightweight policy uses ordinary commit records plus the change log
below rather than a separate requirements-management framework.

| Change class | Examples | Authority and process |
|---|---|---|
| Editorial correction | Typo, formatting, link repair, unambiguous metadata, non-normative wording fix. | Ordinary commit; no owner approval; state that meaning is unchanged. |
| Traceability correction | Correct a mapping, source reference, identifier status, or provenance note without changing normative meaning; align JSON and validator. | Ordinary commit with rationale and checker run; if it exposes an uncaptured or conflicting obligation, escalate as a material change. |
| Implementation-local design decision | Choose a concrete module layout, local class/function design, fixture detail, or milestone-local F3 option within an authorized milestone and consistent with baseline/ADRs. | Milestone owner/implementer records the decision in milestone notes or commit; no baseline change. If it conflicts with baseline/ADRs or requires a F2 decision not yet decided, stop and escalate. |
| Clarification of existing requirement | Make an existing obligation or subordinate semantic reference clearer without changing meaning, scope, disposition or acceptance. | Ordinary commit if demonstrably non-semantic; include rationale and run validator. If it changes interpretation or obligations, treat as a material requirement change. |
| Newly discovered original behavior | New static or authorized runtime evidence about original behavior. | Record as evidence and update the evidence obligation/claim register first. If already covered within accepted scope, record clarification/traceability correction; if it adds, changes or contradicts a requirement or fidelity claim, treat as a material change. Do not alter the baseline merely because discovery occurred. |
| Material requirement change | Add/remove/change a normative obligation, requirement disposition, scope class, fidelity target or acceptance criterion. | Explicit owner authorization before implementation reliance; record affected requirements/ADRs, rationale, evidence, supersession and milestone/verification impact. Preserve prior text/history. |
| Change to accepted architectural direction | Amend, replace or reverse an accepted R4/R5 ADR or a binding qualification. | Explicit owner authorization; new supersession/ADR amendment record; no silent edit of accepted ADR text; reassess impacted requirements, evidence and roadmap. |
| Scope expansion | New platform commitment, profile, optional capability, production dependency or content format family beyond accepted scope. | Explicit owner authorization with engineering justification, classification, impact assessment and milestone boundary; not authorized by milestone convenience or a popular dependency. |

For any material or architectural change, implementation of the affected behavior pauses
until the owner records a decision. Non-material corrections must still keep
`R6-requirements-baseline.md`, `R6-traceability.json`, the roadmap and verification
records consistent. The baseline freeze does not convert evidence-dependent assumptions
into verified facts.

## 5. Freeze change log

| Date | Baseline | Change | Authority |
|---|---|---|---|
| 2027-01-01 | `GR-REQ-BASELINE-01` | Initial acceptance and freeze from candidate revision `65a0d1dea9bd5d20eaf228df77d4151c41dd12c2`, including bounded-review corrections in §3 and the change-control policy in §4. | R6 Final Baseline Review, Freeze and Implementation-Entry Preparation |
| 2027-01-01 | `GR-REQ-BASELINE-01` | Scope/dependency expansion: added **EnTT** as an explicitly owner-authorized foundational production dependency alongside SDL3 and Luau. Updated `REQ-GR-002` to include EnTT as a bounded implementation facility; no ADR changed. | R6-DEC-002 — M1 Implementation Authorization |
| 2027-01-01 | `GR-REQ-BASELINE-01` | Engineering convention amendment: R6-DEC-001 D1.4 dependency policy replaced mandatory project-managed pinned acquisition with a **system-first, cached-source reuse, pinned-fallback** policy selected by `CT_DEPENDENCY_MODE` (`AUTO` default, `SYSTEM`, `PINNED`, `OFFLINE`). Pins, requirements, ADRs and milestone scope unchanged; amendment recorded in `R6-implementation-entry-decisions.md` and `R6-engineering-conventions.md`. | Owner-authorized M2 bounded refinement (2027-01-01) |
| 2027-01-01 | `GR-REQ-BASELINE-01` | Owner acceptance: **M2 — Deterministic Core accepted** at revision `a44720059f0ee0ce4c75ad159f2fb781fb772468`, including refinement commits `1d61baa5`, `089a7da9` and `a4472005`, for the verified primary platform and synthetic scenarios with documented limitations. Not reopened. | Owner M2 acceptance (2027-01-01) |
| 2027-01-01 | `GR-REQ-BASELINE-01` | Engineering convention amendments: mandatory Doxygen-compatible first-party source documentation with repository-root `Doxyfile` and optional `ct_docs` target; mandatory repository-owned `.clang-format` conformance with `ct_format`/non-mutating `ct_format_check` targets; dependency compatibility policy correction separating reproducibility reference pins from compatible-version validation. Recorded in `R6-engineering-conventions.md` and `R6-implementation-entry-decisions.md`; requirements and ADRs unchanged. | Owner engineering convention amendments (2027-01-01) |
| 2027-01-01 | `GR-REQ-BASELINE-01` | Milestone authorization: **M3 — Content Identity, Resolution and Composition** authorized within the accepted roadmap and baseline; R6-DEC-005–R6-DEC-008 resolved as M3-local decisions in the M3 engineering report. M4–M13 and R7 remain unauthorized. | Owner M3 implementation authorization (2027-01-01) |
| 2027-01-01 | `GR-REQ-BASELINE-01` | Owner acceptance: **M3 — Content Identity, Resolution and Composition accepted** at revision `2f570ecbd6e7c3ae2ab5172a9989b79e3a758dde` with the accepted implementation/correction commit set, reported verification evidence and documented limitations for the verified primary platform and synthetic scenarios. Not reopened. | Owner M3 acceptance (2027-01-01) |
| 2027-01-01 | `GR-REQ-BASELINE-01` | Milestone authorization: **M4 — Campaign Lifecycle and ROM-Free Authored Campaign** authorized within the accepted roadmap and baseline; `R6-DEC-009`/`R6-DEC-010` and other applicable M4-local decisions resolved in the M4 engineering report. M5–M13 and R7 remain unauthorized. | Owner M4 implementation authorization (2027-01-01) |
| 2027-01-01 | `GR-REQ-BASELINE-01` | Owner acceptance: **M4 — Campaign Lifecycle and ROM-Free Authored Campaign accepted** at revision `a170f6dfd48313eb6db3a79f6174f5f34e04a4b1` with the accepted implementation commit set, reported verification evidence and documented limitations for the verified primary platform and Apple Silicon macOS scope. The current editable representation is accepted for M4 without mandating it for all future production content families. Not reopened. | Owner M4 acceptance (2027-01-01) |
| 2027-01-01 | `GR-REQ-BASELINE-01` | Milestone authorization: **M5 — Host-Managed Event Execution and Luau Integration** authorized within the accepted roadmap and baseline; `R6-DEC-011`/`R6-DEC-021` and applicable M5-local decisions to be recorded in the M5 engineering report. M6–M13 and R7 remain unauthorized. | Owner M5 implementation authorization (2027-01-01) |
| 2027-01-01 | `GR-REQ-BASELINE-01` | Owner acceptance: **M5 — Host-Managed Event Execution and Luau Integration accepted**, including its engineering refinement, at revision `afacace256c8ee6aa1818160b219d93413738ed7` with the reported verification evidence and documented limitations, including shared-session VM heap isolation, empirical budget calibration, third-party sanitizer coverage and cross-platform verification. M1–M5 are accepted for their verified scope and are not reopened without a demonstrated defect or explicit owner authorization. | Owner M5 acceptance (2027-01-01) |
| 2027-01-01 | `GR-REQ-BASELINE-01` | Milestone authorization and engineering convention authorization: **M6 — Native Field, World, Actor and Interaction Systems** authorized after source-tree organization refinement, comprehensive C++23 engineering refinement and their verification. Standing centralized `include/`/`src/` organization and C++23 engineering requirements authorized for record in `AGENTS.md` and applicable engineering conventions. M7–M13 and R7 remain unauthorized. | Owner M6 implementation and engineering modernization authorization (2027-01-01) |
| 2027-01-01 | `GR-REQ-BASELINE-01` | Standing engineering convention amendment recorded: centralized repository-root `include/ct/<area>/` public headers and `src/<module>/` private headers preserving logical modules, targets and boundary allowlists; C++23 constant-evaluation, standard-library-first, deterministic ASCII classification, contract/ownership, include-hygiene, approved-dependency reuse and evidence-based optimization practices. Recorded in `AGENTS.md` and `R6-engineering-conventions.md`; requirements and ADRs unchanged. | Owner M6 implementation and engineering modernization authorization (2027-01-01) |
| 2027-01-01 | `GR-REQ-BASELINE-01` | Owner acceptance: **M6 — Native Field, World, Actor and Interaction Systems accepted**, including its preimplementation engineering refinement, at revision `888385342b8cec7bdd52289292ee2077afdfeaeb` with the reported verification evidence and documented limitations, including Apple Silicon macOS verification only, third-party sanitizer coverage limitations, disabled leak detection in the reported macOS sanitizer run, existing M5 scripting and shared-VM resource limitations, the preliminary field-world spatial representation and deferred original-game compatibility and fidelity verification. M1–M6 are accepted for their verified scope and are not reopened without a demonstrated defect or explicit owner authorization. | Owner M6 acceptance (2027-01-01) |
| 2027-01-01 | `GR-REQ-BASELINE-01` | Milestone authorization: **M7 — Logical presentation, text, UI and audio service integration** authorized within the accepted roadmap and baseline; `R6-DEC-012`, `R6-DEC-013` and `R6-DEC-014` and applicable M7-local decisions to be recorded in the M7 engineering records. M8–M13 and R7 remain unauthorized. | Owner M7 implementation authorization (2027-01-01) |
| 2027-01-01 | `GR-REQ-BASELINE-01` | R6-DEC-001 D1.4 compatibility correction implemented: reference pins SDL3 3.4.22, EnTT 4.0.0 and Luau 0.751 remain reproducibility/fallback references only; compatibility boundaries are SDL3 3.x at `>= 3.2.0`, EnTT 4.x at `>= 4.0.0` and capability-verified Luau compiler/VM target and API sets, enforced by compile/link/representation probes. Exact pins remain required only in `PINNED` mode; resolution modes and lock pins unchanged. Amendment recorded in `R6-implementation-entry-decisions.md`, `R6-engineering-conventions.md` and `third_party/README.md`. | Owner-authorized engineering convention amendment (2027-01-01) |
| 2027-01-01 | `GR-REQ-BASELINE-01` | Owner acceptance: **M7 — Logical Presentation, Text, UI and Audio Service Integration accepted** at revision `6c98e7665a4aca4da1b55e0c2e981294c4badae3` with the reported verification evidence and documented limitations, including logical and synthetic verification rather than perceptual fidelity, deferred final rendering and audio backend selection, preliminary logical schemas, presentation-session snapshot/restore restrictions, Apple Silicon macOS verification only, third-party sanitizer coverage limitations, disabled leak detection in the reported macOS sanitizer run and existing scripting resource-isolation limitations. M1–M7 are accepted for their verified scope and are not reopened without a demonstrated defect or explicit owner authorization. | Owner M7 acceptance (2027-01-01) |
| 2027-01-01 | `GR-REQ-BASELINE-01` | Milestone authorization: **M8 — Battle simulation and replaceable gameplay rules** authorized within the accepted roadmap and baseline; `R6-DEC-015` and applicable M8-local decisions to be recorded in the M8 engineering records. M9–M13 and R7 remain unauthorized. | Owner M8 implementation authorization (2027-01-01) |
