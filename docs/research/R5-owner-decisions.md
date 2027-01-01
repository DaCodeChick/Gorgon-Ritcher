# R5 Owner Decision Review Preparation

| Field | Value |
|---|---|
| Status | **Owner decision process complete.** Decision Groups D1–D5 were decided on 2026-12-31 (all sub-decisions option 1); ADR-R5-001–016 are accepted as conceptual directions. All deferred decisions, qualifications and standing restrictions remain in force. No implementation or final format/API is authorized. |
| ADR status | 16 ADRs accepted as conceptual directions (ADR-R5-001–016, Groups D1–D5); 0 ADRs remain pending. No R5 ADR authorizes implementation, final format/API, prototype or expanded scope. |
| Presentation state | **D1–D5 decided (all sub-decisions option 1); owner decision process complete.** |
| Basis | R5 authorization, provisional CONDITIONAL PASS acceptance, targeted qualifications A/B, R5 owner decision review authorization and D1–D5 owner decisions (owner, 2026-12-31); [R5-research.md](R5-research.md), [R5-ADR-register.md](R5-ADR-register.md), accepted R4 architecture ADR-R4-001–014, R0–R4 records |

This record holds five owner decision groups for R5. The owner provisionally
accepted R5 research as CONDITIONAL PASS and authorized the R5 owner decision
process on 2026-12-31. **All five decision groups were decided on 2026-12-31:
D1.1–D1.4, D2.1–D2.3, D3.1–D3.4, D4.1–D4.4 and D5.1 option 1, with no
additional owner qualifications. ADR-R5-001–016 are accepted as conceptual
directions; no R5 ADR remains proposed.** The R5 owner decision process is
complete. Acceptance of a conceptual direction must never automatically accept
another group or sub-decision, and must never authorize implementation, final
APIs/schemas/formats/package formats, editor development, prototypes, captures,
converter work or R6. All accepted R5 decisions retain their deferred
implementation decisions and evidence boundaries.

## 1. Review preparation

### 1.1 Accepted inputs and boundary

R5 builds on R4 final acceptance (CONDITIONAL PASS, owner decisions complete at
commit `033717a`) and all accepted R4 ADRs (ADR-R4-001–014), with their
qualifications, evidence boundaries and deferred decisions retained. The
standing constraints remain unchanged. R5 derives new project-level
extensibility requirements; these are not recovered Chrono Trigger behavior.
Any R5 proposal that goes beyond accepted R4 seams (campaign bootstrap/selection,
rules-provider contracts, editable family operation models, authoring-core
boundaries) is recorded as a new R5 gap/proposal for owner decision, not as a
silent revision of an accepted R4 decision.

**Governing engine mandate (owner, 2026-12-31).** Gorgon Ritcher is a modern,
hardware-independent, PC-class 2D JRPG engine; it is not a SNES compatibility
engine, emulator, source port or Chrono Trigger-specific runtime. **Chrono
Trigger establishes the fidelity baseline, not the capability ceiling.**
Preserve observable original gameplay semantics where required, but do not
reproduce historical hardware limitations as universal engine constraints.
Every proposed engine-wide restriction must have an independent modern
engineering justification; historical precedent alone is insufficient.
Converted original content and independently authored content remain
first-class participants in the same engine and authoring ecosystem. This
mandate governs every R5 owner decision.

**Targeted qualifications applied (owner, 2026-12-31).** Qualification A
updates ADR-R5-012/Domain F and the D4.1 brief: retain the five-way separation;
dynamically scalable capacities instead of unlimited-capacity claims; meaningful
author-level gameplay rules extensibility (native reusable providers,
declarative definitions, sandboxed Luau rules or combinations) without C++
engine modification or recompilation for ordinary extensions; explicit deferred
native-versus-Luau boundary; deterministic, capability-scoped, budgeted and
mod-aware execution retained. Qualification B updates ADR-R5-015/Domain J and
the D4.4 brief: retain backend-neutral logical presentation (ADR-R4-009) and
qualified audio (ADR-R4-010), but permit modern logical capabilities beyond
SNES limits with explicit capability negotiation, permitted fallback and
diagnostics/refusal, and no lowest-common-denominator restriction; all backend,
shader, effects, audio-engine, format, capability-syntax and fallback-policy
choices remain deferred. Neither qualification materially conflicts with an
accepted R4 decision, and neither creates a new requirement or ADR identifier.

### 1.2 Reference corpus status

Both reference corpora were inspected read-only before R5 research. `CT` is
clean at `21d4d3d294a559fdac7b7f01661db0d1b462fdd7` (`v1.5-1-g21d4d3d`) and
`NSHVC` is clean at `4bd88999197840fb145c3bacb028a2e7639bbf5d`
(`exact-console-3.0-177-g4bd8899`); both match the active recorded pins. No
corpus advanced, so no delta audit was needed. Historical citations remain at
their original revisions.

### 1.3 Evidence, gaps and deferred decisions

R5 has no new S4 runtime evidence and no new ROM-backed measurement. Synthetic
or static reasoning cannot establish original-game equivalence. Original-game
execution, upstream converter execution, JP ROM use and visual/audio capture
remain unauthorized. R5 open questions and deferred implementation decisions
are listed in [R5-research.md](R5-research.md) §19; the largest explicit R4 gaps
are campaign bootstrap/selection (ADR-R5-013), rules-provider boundaries
(ADR-R5-012), family-aware editable content models (ADR-R5-010) and authoring
core/preview boundaries (ADR-R5-011).

### 1.4 R5 research-integrity coverage

The validator preserves all prior checks and adds narrow R5 checks for the 48
`REQ-R5-*` definitions/classes/uniqueness/references, the 16 `ADR-R5-*`
identifiers/required fields/requirement references/accepted-R4-ADR references,
D1–D5 group membership and headings/sub-decisions, proposed-versus-accepted
status consistency, A–L domain coverage, S1–S14 capability-scenario coverage
and closure disposition consistency. The validator now runs 503 checks (277
prior R3/R4 checks + 226 narrow R5 checks); the research-integrity suite has
100 tests (68 prior + 32 new R5 regression tests), all passing. The R5
closure audit records the exact observed results.

**Mechanically validated:** requirement IDs/classes/references; ADR IDs,
fields, REQ-R5 and ADR-R4 references; group/sub-decision membership; pending
status consistency across register, owner status table and ADR status lines;
domain and scenario tables; closure disposition and ADR coverage. **Manual
review remains required for:** semantic quality, correctness of derived
requirements, sufficiency of alternatives/risks/consequences, evidence labels,
and whether any recommendation implies unauthorized scope.

### 1.5 Owner review procedure (complete — D1–D5 decided)

Decision Groups D1–D5 were decided on 2026-12-31 (all sub-decisions option 1).
All 16 R5 ADRs are accepted as conceptual directions only. No group remains
open and no R5 ADR remains proposed. For each decision group, the owner
received the affected ADR, requirements, accepted R4 dependencies,
alternatives, recommendation and rationale, risks, fidelity and authored-content
implications, security and determinism, verification, assumptions and deferred
decisions. Each decision was recorded with its exact qualifications, status,
checks and local commit before the next group was presented. Acceptance of a
conceptual direction does not authorize implementation, final interfaces,
schemas, formats, prototypes or expanded scope. The process stops after the
completion report.

## 2. Decision status register

`pending owner review` here would mean an ADR remains proposed and has no
owner decision. D1–D5 rows record the 2026-12-31 owner decisions; no R5 ADR
remains pending. Accepted rows record the exact authorized decision and match
the ADR status.

| ADR | Group | Status | Owner decision |
|---|---|---|---|
| ADR-R5-001 | D1 | accepted — option 1 | 2026-12-31 owner accepted D1.1 option 1 (scoped semantic content identities and resolution); conceptual direction only; deferred decisions and evidence boundaries retained; no implementation or format authorization. |
| ADR-R5-002 | D1 | accepted — option 1 | 2026-12-31 owner accepted D1.2 option 1 (conversion provenance and original content traceability); conceptual direction only; deferred decisions and evidence boundaries retained; no implementation or format authorization. |
| ADR-R5-003 | D1 | accepted — option 1 | 2026-12-31 owner accepted D1.3 option 1 (content composition, replacement and conflict resolution); conceptual direction only; deferred decisions and evidence boundaries retained; no implementation or format authorization. |
| ADR-R5-004 | D1 | accepted — option 1 | 2026-12-31 owner accepted D1.4 option 1 (resolved-content traceability and reproducibility); conceptual direction only; deferred decisions and evidence boundaries retained; no implementation or format authorization. |
| ADR-R5-005 | D2 | accepted — option 1 | 2026-12-31 owner accepted D2.1 option 1 (package model, manifests and local-versus-distributed delivery); conceptual direction only; deferred decisions and evidence boundaries retained; no implementation or format authorization. |
| ADR-R5-006 | D2 | accepted — option 1 | 2026-12-31 owner accepted D2.2 option 1 (dependency resolution, mod profiles and lifecycle); conceptual direction only; deferred decisions and evidence boundaries retained; no implementation or format authorization. |
| ADR-R5-007 | D2 | accepted — option 1 | 2026-12-31 owner accepted D2.3 option 1 (untrusted content, trust boundaries and safe package ingestion); conceptual direction only; deferred decisions and evidence boundaries retained; no implementation or format authorization. |
| ADR-R5-008 | D3 | accepted — option 1 | 2026-12-31 owner accepted D3.1 option 1 (Luau host contexts, actor-scoped execution and semantic access); conceptual direction only; deferred decisions and evidence boundaries retained; no implementation or format authorization. |
| ADR-R5-009 | D3 | accepted — option 1 | 2026-12-31 owner accepted D3.2 option 1 (sandbox isolation, capability enforcement and execution budgets); conceptual direction only; deferred decisions and evidence boundaries retained; no implementation or format authorization. |
| ADR-R5-010 | D3 | accepted — option 1 | 2026-12-31 owner accepted D3.3 option 1 (editable converted content and shared authoring semantics); conceptual direction only; deferred decisions and evidence boundaries retained; no implementation or format authorization. |
| ADR-R5-011 | D3 | accepted — option 1 | 2026-12-31 owner accepted D3.4 option 1 (authoring environment and editor architecture); conceptual direction only; deferred decisions and evidence boundaries retained; no implementation or format authorization. |
| ADR-R5-012 | D4 | accepted — option 1 | 2026-12-31 owner accepted D4.1 option 1 (gameplay rules, profiles and engine-service boundaries, with qualification A); conceptual direction only; deferred decisions and evidence boundaries retained; no implementation or format authorization. |
| ADR-R5-013 | D4 | accepted — option 1 | 2026-12-31 owner accepted D4.2 option 1 (original campaigns and total conversions); conceptual direction only; deferred decisions and evidence boundaries retained; no implementation or format authorization. |
| ADR-R5-014 | D4 | accepted — option 1 | 2026-12-31 owner accepted D4.3 option 1 (mod-aware persistence and migration); conceptual direction only; deferred decisions and evidence boundaries retained; no implementation or format authorization. |
| ADR-R5-015 | D4 | accepted — option 1 | 2026-12-31 owner accepted D4.4 option 1 (presentation, audio and localization extensibility, with qualification B); conceptual direction only; deferred decisions and evidence boundaries retained; no implementation or format authorization. |
| ADR-R5-016 | D5 | accepted — option 1 | 2026-12-31 owner accepted D5.1 option 1 (modding verification and validation); conceptual direction only; deferred decisions and evidence boundaries retained; no implementation, harness or format authorization. |

## D1 — Content identity, provenance and composition

**Presentation status:** Decided 2026-12-31 — D1.1 option 1, D1.2 option 1, D1.3 option 1 and D1.4 option 1 accepted as conceptual architecture directions. No additional owner qualifications were supplied. All deferred decisions and evidence boundaries are retained; no implementation, final schema/format/API, converter, editor, prototype or R6 work is authorized.

**Scope:** Four independently consequential directions for content identity and composition: D1.1 scoped semantic IDs and resolution, D1.2 provenance/original traceability, D1.3 composition/replacement/conflict handling, D1.4 resolved-content traceability/reproducibility.

**Affected ADRs:** ADR-R5-001 (D1.1), ADR-R5-002 (D1.2), ADR-R5-003 (D1.3), ADR-R5-004 (D1.4).

**Relevant R5 requirements:** REQ-R5-001–004, REQ-R5-008–012, REQ-R5-041.

**Accepted R4 inputs and constraints:** ADR-R4-003, ADR-R4-004, ADR-R4-011, ADR-R4-013, ADR-R4-014. Content identity is semantic, storage-independent and ROM-free; no original addresses/indices/converter section names become universal IDs; no implicit last-loaded-wins; no implementation or final format authorization. The governing engine mandate applies; qualifications A/B directly strengthen D4.1/D4.4 and do not change D1.1–D1.4 recommendations or identifiers.

### D1.1 — Scoped semantic content identities and resolution (ADR-R5-001)

**Decision status:** Accepted 2026-12-31 — option 1 (conceptual direction only).

**What accepting commits the project to:** stable typed semantic IDs owned by content sets and namespaces, resolved through declared dependencies/visibility, with collision/ambiguity/reference diagnostics and declared aliases, independent of storage or original cartridge layout.

**Established requirements and accepted R4 dependencies:** REQ-R5-001, REQ-R5-002, REQ-R5-004; accepted ADR-R4-003, ADR-R4-011, ADR-R4-013.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | Typed namespaced semantic IDs owned by content sets + deterministic resolver (recommended) | Stable authored/converted identity; inspectable cross-set references; collision/reference diagnostics; storage and conversion freedom | Namespace governance, alias rules and syntax deferred |
| 2 | ROM addresses, numeric indices, converter section names or file paths as IDs | Familiar legacy mapping | Breaks authored content/renaming/storage changes; collisions; hardware-bound identity |
| 3 | Opaque UUIDs only | Rename-safe uniqueness | Poor diffs/inspectability; still needs namespaces/provenance; opaque conflicts |
| 4 | Flat unqualified names | Easy small projects | Global collisions/ambiguity; poor modularity |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must preserve stable semantic identity and ROM-free authoring |

**Recommended alternative and rationale:** Option 1 (ADR-R5-001). It separates logical identity from storage, lets independently authored content sets coexist, and keeps converted original mapping as traceable metadata rather than a public identity constraint. Exact syntax is not chosen.

**Significant risks:** namespace registration/discovery and alias precedence; cross-set reference validation complexity; unresolved questions Q-R5-01.

**Consequences:** *Original fidelity:* converted semantic IDs stay independent of cartridge addresses/indices; provenance carries mapping. *Authored/modding:* campaigns/mods define their own namespaces/IDs without original numeric conventions or limits. *Security:* deterministic resolution, collision/impersonation diagnostics; no ambient lookup.

**Verification implications:** structural validation of ID syntax/namespace/ownership, deterministic reference resolution, collision/ambiguity tests, alias/migration tests and synthetic cross-set reference scenarios. No runtime claim.

**Dependencies and outstanding assumptions:** consumes accepted R4-003/011/013; provides identity/resolution for D1.2–D1.4, D2 packaging, D3 authoring, D4 persistence and D5 verification; assumes A-R5-01 and A-R5-04 (declared ownership/dependencies can be unambiguous without a central service).

**Deferred implementation decisions:** ID/namespace syntax, visibility, aliases, generated IDs, storage binding and resolver implementation.

### D1.2 — Conversion provenance and original content traceability (ADR-R5-002)

**Decision status:** Accepted 2026-12-31 — option 1 (conceptual direction only).

**What accepting commits the project to:** preserving provenance records for converted content as metadata linked to semantic IDs, separate from identity, with no required original mapping for authored content.

**Established requirements and accepted R4 dependencies:** REQ-R5-003, REQ-R5-004; accepted ADR-R4-004, ADR-R4-011, ADR-R4-013, ADR-R4-014.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | Provenance metadata keyed by semantic ID (recommended) | Traceability to original source/evidence while IDs remain authored-independent; inspectable edit lineage | Record conventions/upkeep; schema deferred |
| 2 | Put original source address/offset in every ID | Direct source trace | Ties authored content to machine layout; breaks edits/renames |
| 3 | Drop provenance after conversion | Simplest payload | Loses evidence lineage, diagnostics and regression traceability |
| 4 | One opaque blob digest | Small metadata | Useless for item-level provenance/evidence mapping |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must keep provenance distinct from runtime behavior evidence |

**Recommended alternative and rationale:** Option 1 (ADR-R5-002). It preserves traceability without constraining authored content, and labels converted origin without claiming original execution.

**Significant risks:** provenance retention across edits; schema/churn; provenance must not be mistaken for runtime equivalence evidence.

**Consequences:** *Original fidelity:* audit trail to recovered evidence/static content; provenance is advisory metadata. *Authored/modding:* no original mappings required; optional attribution. *Security:* provenance is untrusted content where user-supplied and parsed/validated with limits.

**Verification implications:** structural provenance presence/format checks on converted fixtures, evidence/semantic-ID reference checks, edit-retention tests and inspection checks. Provenance never counts as runtime equivalence evidence.

**Dependencies and outstanding assumptions:** consumes D1.1 identities; used by D3.3 editing/provenance retention and D5 verification; assumes A-R5-02 and that original mapping can stay metadata without ROM-address public IDs.

**Deferred implementation decisions:** provenance record schema, edit-history representation, converter metadata/evidence-reference syntax, storage placement and UI presentation.

### D1.3 — Content composition, replacement and conflict resolution (ADR-R5-003)

**Decision status:** Accepted 2026-12-31 — option 1 (conceptual direction only).

**What accepting commits the project to:** explicit dependency-aware typed operations (add, replace, extend, patch, disable/remove, declared hooks) with conflict detection and explicit precedence; no universal last-loaded-wins.

**Established requirements and accepted R4 dependencies:** REQ-R5-009, REQ-R5-010, REQ-R5-011; accepted ADR-R4-004, ADR-R4-011, ADR-R4-013, ADR-R4-014.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | Explicit typed operations + dependency-aware resolution + declared conflicts/precedence (recommended) | Deterministic, inspectable composition; small edits and compatibility patches; no silent conflicts | Operation/extension-point vocabulary and patch model deferred |
| 2 | Whole-resource replacement only | Simple | Coarse/duplicating; weak conflict explanation; poor small-edit workflow |
| 3 | Last-loaded-wins overlay stack | Simple/familiar | Order-dependent, silent conflicts, non-reproducible; unfair independent mods |
| 4 | Unrestricted script/code replacement only | Expressive | Opaque/unsafe default; hard validation/conflict analysis |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must avoid arbitrary last-wins and preserve inspectability |

**Recommended alternative and rationale:** Option 1 (ADR-R5-003), combining explicit semantic operations with scoped sandboxed behavior hooks where targets declare composition points. Compatibility patches are first-class content sets; private definitions cannot be silently mutated; conditions are declared predicates only.

**Significant risks:** operation/extension-point vocabulary fragmentation; conflict-precedence complexity; conditional mods can hide intent if overused.

**Consequences:** *Original fidelity:* original content is a base set; edits are explicit and never silently correct original behavior. *Authored/modding:* same operations for adds/extends/overrides in campaigns/mods. *Security:* deterministic conflict rejection, untrusted hooks bounded, validation before live state.

**Verification implications:** structural operation/manifest validation, semantic target/extension-point/precondition/conflict tests, resolved-graph determinism/trace checks and compatibility-patch conflict tests.

**Dependencies and outstanding assumptions:** consumes D1.1/D1.2; D2 resolves profiles; D3 scripts use declared hooks; assumes A-R5-01 and A-R5-04 (target kinds expose public extension points and operation schemas).

**Deferred implementation decisions:** operation/extension-point vocabulary, patch language, precedence declaration syntax, conflict diagnostics format and hook declarations.

### D1.4 — Resolved-content traceability and reproducibility (ADR-R5-004)

**Decision status:** Accepted 2026-12-31 — option 1 (conceptual direction only).

**What accepting commits the project to:** an immutable deterministic resolved-content graph per profile with per-node contributor/operation trace, reproducible from profile inputs and explainable to authors/tools/saves.

**Established requirements and accepted R4 dependencies:** REQ-R5-008, REQ-R5-010, REQ-R5-012; accepted ADR-R4-002, ADR-R4-011, ADR-R4-013, ADR-R4-014.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | Immutable resolved graph + per-node contributor/operation trace (recommended) | Reproducible, explainable, inspectable, supports validation/saves/debugging | Graph/trace model and ordering design; format deferred |
| 2 | Mutable in-place overlay, current value only | Simple memory model | Loses provenance/explanation/rollback/reproducibility |
| 3 | Log resolved file paths only | Cheap trace | Storage-specific paths; misses semantic contributors/owners/provenance |
| 4 | Re-resolve ad hoc at each use | No snapshot | Nondeterministic if inputs change; ambiguous saves/validation |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must keep resolution deterministic and inspectable |

**Recommended alternative and rationale:** Option 1 (ADR-R5-004). Pre-resolution into a reproducible graph makes composition, saves, diagnostics and tests deterministic and gives every final definition an ownership trail.

**Significant risks:** trace storage/serialization overhead; caching/invalidation design; requires complete declared inputs.

**Consequences:** *Original fidelity:* original profile resolves deterministically; no behavior change from tracing. *Authored/modding:* every campaign/mod profile gets identical resolution guarantees. *Security:* deterministic order, immutable graph, trace diagnostics; trace does not grant privilege.

**Verification implications:** repeated-resolution and ordering determinism checks, conflict rejection tests, trace-completeness checks that every effective node names contributors, and synthetic profile-reproduction tests.

**Dependencies and outstanding assumptions:** consumes D1.1–D1.3; D2 pins profiles; D4 saves and D5 verification reference the resolved graph; assumes A-R5-01 (resolution is a pure function of declared profile/content inputs).

**Deferred implementation decisions:** graph representation, trace/serialization format, hashing, caching/invalidation, inspection tooling and save-reference format.

### D1 — group summary, dependencies and deferred items

**Recommended combination:** D1.1 option 1 + D1.2 option 1 + D1.3 option 1 + D1.4 option 1. Each is a separate choice; selecting one does not accept the others.

**Significant disadvantages and risks across the group:** namespace/alias governance; operation/extension-point vocabulary; trace/graph representation; risk of over-engineering composition; syntax/formats deliberately deferred.

**Dependencies on other groups:** D1 follows accepted ADR-R4-003/004/011/013/014; D2 packaging/dependencies consumes D1 IDs/resolution; D3 scripting/editing consumes IDs/provenance/composition; D4 persistence/rules/campaigns consumes resolved profiles/trace; D5 verification consumes resolved graph and diagnostics. Acceptance of D1 must not accept D2–D5.

**Decisions deferred after acceptance:** syntax/namespaces/visibility/aliases, provenance schema, operation/patch/extension vocabulary, conflict precedence syntax, resolved-graph format/hashing/tooling, implementation, all final formats/APIs and R6.

### D1 owner decision (2026-12-31)

The owner selected **option 1 for D1.1, D1.2, D1.3 and D1.4**. No additional
qualifications were supplied. ADR-R5-001 (D1.1), ADR-R5-002 (D1.2),
ADR-R5-003 (D1.3) and ADR-R5-004 (D1.4) are accepted as conceptual
architecture directions only. All deferred implementation decisions, evidence
boundaries and standing restrictions remain in force. Acceptance does not
authorize implementation, final APIs/schemas/formats/package formats,
converter or editor construction, prototypes, captures, R6 or any expansion of
scope.

## D2 — Packaging, dependencies and trust

**Presentation status:** Decided 2026-12-31 — D2.1 option 1, D2.2 option 1 and D2.3 option 1 accepted as conceptual architecture directions. No additional owner qualifications were supplied. All deferred decisions and evidence boundaries are retained; no implementation, final schema/format/API, converter, editor, prototype or R6 work is authorized.

**Scope:** Three independently consequential directions for how content sets are packaged, resolved and trusted: D2.1 logical package/manifest model across local development and distributed artifacts, D2.2 deterministic dependency resolution/profiles/lifecycle, D2.3 untrusted-content trust boundary/safe ingestion/mandatory protections.

**Affected ADRs:** ADR-R5-005 (D2.1), ADR-R5-006 (D2.2), ADR-R5-007 (D2.3).

**Relevant R5 requirements:** REQ-R5-005–008, REQ-R5-036, REQ-R5-041–044.

**Accepted R4 inputs and constraints:** ADR-R4-001, ADR-R4-004, ADR-R4-011, ADR-R4-012, ADR-R4-013, ADR-R4-014. No central distribution service assumed; no final archive/manifest format; no unrestricted native-code mods; signing is not safety; no security subsystem implementation in R5.

### D2.1 — Package model, manifests and local-versus-distributed delivery (ADR-R5-005)

**Decision status:** Accepted 2026-12-31 — option 1 (conceptual direction only).

**What accepting commits the project to:** one logical package/content-set model over local development directories and distributed artifacts, with a manifest declaring identity/version/compatibility/dependencies; no final format.

**Established requirements and accepted R4 dependencies:** REQ-R5-005, REQ-R5-007, REQ-R5-041; accepted ADR-R4-001, ADR-R4-011, ADR-R4-012, ADR-R4-013.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | One logical package model with manifest over local directory or distributed bundle (recommended) | Same validation/resolution in development and play; source-control-friendly; offline/local-first; no service required | Manifest contract and dev/distribution parity work; format deferred |
| 2 | Packaged archive/bundle only | Simple distribution | Opaque/hard to edit/review; poor development/source-control workflow |
| 3 | Central service/workshop required | Discovery/update convenience | Mandates infrastructure; conflicts with offline/local-first project |
| 4 | Loose directory overlay without manifest | Bare initial effort | No identity/version/dependency/conflict contract; non-reproducible; unsafe defaults |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must avoid premature format selection and service dependency |

**Recommended alternative and rationale:** Option 1 (ADR-R5-005). A manifest is the shared contract for identity, namespaces, compatibility, dependencies/conflicts and provenance/integrity; local directories and distributed bundles carry the same logical package and pass the same validation/resolution boundary. Manifest/archive/store formats are deferred.

**Significant risks:** contract churn; development integrity relaxation needs explicit dev-profile policy; distribution convenience still needs future tooling.

**Original-content fidelity implications:** Original content is a versioned content set under the same model; no runtime ROM dependency; conversion provenance stays attached.

**Authored-content and total-conversion implications:** Campaigns and mods distribute standalone; local projects remain first-class; authoring, import and export can use the same package model.

**Security and determinism implications:** Manifest and package validation is the first untrusted-content boundary. Identity and namespace declarations feed collision and impersonation checks. Deterministic loading uses the resolved package model, not directory scan order.

**Verification implications:** Structural manifest and package validation; path and size safety tests; development-versus-bundle resolution parity tests; provenance and integrity diagnostics; synthetic standalone campaign/mod package tests.

**Dependencies and outstanding assumptions:** Consumes D1 identity/composition and ADR-R4-001/011/012/013; D2.2/D2.3 use the package and manifest contract; D3 authoring and D4 campaigns use packages; D5 verifies package behavior. Assumes A-R5-04: logical manifests can be expressed in both local and distributed carriers.

**Deferred implementation decisions:** Manifest, archive and store formats; version syntax; integrity/signature algorithms; package install/update workflows; distribution tooling and UI. No format is selected.

### D2.2 — Dependency resolution, mod profiles and lifecycle (ADR-R5-006)

**Decision status:** Accepted 2026-12-31 — option 1 (conceptual direction only).

**What accepting commits the project to:** deterministic resolution of required/optional/incompatible dependencies with transitive closure, ordering/cycle detection and diagnostics; reproducible profiles pinning resolved sets/versions/order/integrity; explicit upgrade/downgrade/removal transitions.

**Established requirements and accepted R4 dependencies:** REQ-R5-006, REQ-R5-008, REQ-R5-005, REQ-R5-036; accepted ADR-R4-011, ADR-R4-012, ADR-R4-013, ADR-R4-014.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | Deterministic constraint resolver + explicit reproducible profiles + lifecycle transitions (recommended) | Reproducible launches; transitive/optional/incompat/cycle diagnostics; migration-impact analysis | Version/constraint model and solver policy deferred |
| 2 | Manual load order without dependency metadata | No resolver work | Fragile/order-dependent; silent missing/conflicting deps; non-reproducible |
| 3 | Latest-version greedy resolution | Simple updates | Breaks profiles/saves unpredictably; non-reproducible; poor conflict diagnosis |
| 4 | One hard-locked global set | Simple | Multiple campaigns/profiles conflict; poor experimentation/lifecycle |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must keep reproducibility and deterministic conflict diagnostics |

**Recommended alternative and rationale:** Option 1 (ADR-R5-006). Profiles make launches and saves reproducible; dependencies are declarations, not accidental directory order. Upgrade/downgrade/removal are explicit transitions with conflict/migration reports; no implicit hot install during simulation.

**Significant risks:** constraint-language complexity; ambiguous solver policy; optional-dependency UX; update discovery deferred.

**Original-content fidelity implications:** The original profile pins expected converted content versions; mod changes are explicit profile changes, not silent original drift.

**Authored-content and total-conversion implications:** Standalone campaigns define their own dependency graphs without a Chrono Trigger base; optional content and compatibility patches are expressible as content-set dependencies.

**Security and determinism implications:** Deterministic resolution rejects cycles and conflicts; profile integrity detects changed packages; identity and ownership checks prevent substitution; selection order is not load order.

**Verification implications:** Structural manifest and constraint validation; resolver determinism, cycle, missing, incompatible, transitive and optional tests; profile reproduction tests; upgrade/downgrade/removal impact diagnostics; synthetic multi-mod resolution.

**Dependencies and outstanding assumptions:** Consumes D1 identity/composition and D2.1 package manifests; D3 sandbox and D4 profiles/campaigns use resolved profiles; D5 verifies resolution and lifecycle behavior. Assumes A-R5-01 and that versions/constraints can express required ranges without solvable ambiguity, with one selected version per identity per profile.

**Deferred implementation decisions:** Version and constraint syntax, solver policy, profile serialization, update discovery, multi-version coexistence, optional-dependency UX and integrity algorithm.

### D2.3 — Untrusted content, trust boundaries and safe package ingestion (ADR-R5-007)

**Decision status:** Accepted 2026-12-31 — option 1 (conceptual direction only).

**What accepting commits the project to:** untrusted-by-default packages/scripts with mandatory engine protections (safe ingestion, least-privilege capabilities, budgets, mediated interfaces, integrity/validation, isolated failures), separated from optional distribution-platform policies; signing is not safety.

**Established requirements and accepted R4 dependencies:** REQ-R5-041, REQ-R5-042, REQ-R5-043, REQ-R5-044; accepted ADR-R4-001, ADR-R4-004, ADR-R4-013, ADR-R4-014.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | Layered untrusted-by-default protections + optional signing/platform policy (recommended) | Defense in depth independent of distribution channel; bounded deterministic failures; supports local/independent content | Design/validation effort; threat model/capability/budget details deferred |
| 2 | Signed packages treated as trusted/safe | Simple trust signal | Signing proves integrity/key possession, not benign behavior; excludes local content |
| 3 | Blanket user trust prompt with full access | Minimal sandbox work | Users cannot assess capabilities; ambient access/escalation; unacceptable default |
| 4 | No sandbox; rely on curated repositories | Less engine work | Excludes local/independent content; curation misses accidents/supply-chain compromise |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must preserve mandatory engine protections and avoid signature-as-safety |

**Recommended alternative and rationale:** Option 1 (ADR-R5-007), with mandatory protections: validate paths/links/sizes/counts before extraction, reject traversal/unsafe links/oversized malformed packages, validate resources/references/limits, prevent namespace/dependency impersonation, enforce declared least-privilege capabilities, deterministic budgets, isolate failures and recover safely. Optional platform signing/curation/OS sandboxing may layer on top but are not required trust proofs. No security implementation in R5.

**Significant risks:** threat-model completeness; capability grant UX; budget calibration; parser/extraction bugs; social engineering cannot be solved by engine alone.

**Original-content fidelity implications:** None to original semantics; original content passes the same untrusted-content pipeline with profile provenance.

**Authored-content and total-conversion implications:** Independent authors and campaigns distribute locally without a signing gate or central service; users receive explicit capability and validation diagnostics.

**Security and determinism implications:** Core security boundary; deterministic failure, quarantine and rollback; no partial unvalidated application to live state; trusted engine versus untrusted content is explicit; identity/capability escalation is prevented at the host.

**Verification implications:** Negative structural tests (path traversal, unsafe links, oversized/malformed packages, decompression bombs); identity and impersonation conflict tests; capability-escalation and ambient-access denial tests; budget, isolation and deterministic failure/recovery tests. No production harness or implementation in R5; evidence is synthetic only.

**Dependencies and outstanding assumptions:** Consumes D1 identity/namespace rules and D2.1 package ingestion; provides the trust boundary for D3 Luau sandbox and D5 security suites. Assumes host mediation and validation can enforce the boundaries, the capability/budget model is feasible without unacceptable authoring burden, and platform layers may assist but are not required.

**Deferred implementation decisions:** Threat model, capability catalog and grant policy, budget calibration/accounting algorithms, archive extraction implementation, signing/reputation formats, platform-policy interface and recovery tooling. No security subsystem is implemented or authorized.

### D2 — group summary, dependencies and deferred items

**Recommended combination:** D2.1 option 1 + D2.2 option 1 + D2.3 option 1. Each is a separate choice; selecting one does not accept the others.

**Significant disadvantages and risks across the group:** manifest/profile format choices deferred; constraint/lifecycle complexity; security design effort; no centralized service or signing trust shortcut.

**Dependencies on other groups:** D2 consumes D1 identities/composition and R4-011/012/013; D3 sandbox uses D2.3 trust boundary and D2.1/2.2 package resolution; D4 persistence/rules/campaigns consumes profiles; D5 verifies package/dependency/security behavior. Acceptance of D2 must not accept D1 or D3–D5.

**Decisions deferred after acceptance:** manifest/archive/profile formats, version/constraint syntax, integrity/signature algorithms, update discovery, capability/budget catalogs, threat model, distribution tooling, implementation, all final formats/APIs and R6.

### D2 owner decision (2026-12-31)

The owner selected **option 1 for D2.1, D2.2 and D2.3**. No additional
qualifications were supplied. ADR-R5-005 (D2.1), ADR-R5-006 (D2.2) and
ADR-R5-007 (D2.3) are accepted as conceptual architecture directions only. All
deferred implementation decisions, evidence boundaries and standing restrictions
remain in force. Acceptance does not authorize implementation, final
APIs/schemas/formats/package formats, converter or editor construction,
security subsystem implementation, prototypes, captures, R6 or any expansion of
scope.

## D3 — Scripting, editable content and authoring

**Presentation status:** Decided 2026-12-31 — D3.1 option 1, D3.2 option 1, D3.3 option 1 and D3.4 option 1 accepted as conceptual architecture directions. No additional owner qualifications were supplied. All deferred decisions and evidence boundaries are retained; no implementation, final schema/format/API, converter, editor, prototype or R6 work is authorized.

**Scope:** Four independently consequential directions: D3.1 host-owned capability-scoped Luau contexts/actor execution, D3.2 sandbox isolation/budgets/mediated cross-mod interfaces, D3.3 editable family-aware converted semantic content/shared authoring semantics, D3.4 hybrid authoring core/headless tools/editor architecture.

**Affected ADRs:** ADR-R5-008 (D3.1), ADR-R5-009 (D3.2), ADR-R5-010 (D3.3), ADR-R5-011 (D3.4).

**Relevant R5 requirements:** REQ-R5-013–020, REQ-R5-029–032, REQ-R5-041–044.

**Accepted R4 inputs and constraints:** ADR-R4-002, R4-003, R4-004, R4-006, R4-011, R4-013, R4-014. No final Luau API/IR/sandbox implementation; a Luau coroutine is not assumed equivalent to a recovered original interpreter continuation; converted events are not opaque bytecode and direct Luau translation is not assumed equivalent; editor development/UI framework/language/file format not authorized or chosen.

### D3.1 — Luau host contexts, actor-scoped execution and semantic access (ADR-R5-008)

**Decision status:** Accepted 2026-12-31 — option 1 (conceptual direction only).

**What accepting commits the project to:** host-owned, capability-scoped Luau contexts owned by content sets/sessions, actor-scoped functions via host continuations, declared events, deterministic RNG via host stream handles, mediated semantic state access, source mapping/debugging and versioning; Luau coroutines are not original continuations.

**Established requirements and accepted R4 dependencies:** REQ-R5-013, REQ-R5-014, REQ-R5-016; accepted ADR-R4-002, ADR-R4-003, ADR-R4-004, ADR-R4-006, ADR-R4-013.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | Host-owned capability-scoped Luau contexts owned by content set/session, actor-bound via host continuations (recommended) | Least privilege; deterministic host scheduling/state/RNG; isolated mods; composes with native family content | API/context design effort; final API/IR deferred |
| 2 | Global Luau state with unrestricted engine API | Easiest start/full access | No isolation/collisions/capability escalation/nondeterminism; unacceptable default |
| 3 | One full VM per actor | Strong per-actor separation | Overhead; conflicts with content-set ownership/lifetimes; still needs mediation; cross-actor semantics extra |
| 4 | Luau as universal converted-event representation | One language | No equivalence evidence; risks altering family/timing/continuation semantics; conflicts with accepted D2.1 option 2 |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must preserve host determinism, capability mediation and continuation distinctions |

**Recommended alternative and rationale:** Option 1 (ADR-R5-008), building directly on ADR-R4-004 and ADR-R4-013. Trusted engine functionality stays native; scripts are untrusted content in isolated logical environments. Actor-scoped functions use host-owned continuation services; coroutines are only script scheduling. Events/RNG/state pass through declared mediated interfaces; scripts compose/replace only declared hooks/public interfaces.

**Significant risks:** host API/mediation complexity; performance/debugging unknown; inheritance of original continuation semantics must stay in native family executors.

**Original-content fidelity implications:** Original-profile timing and continuation semantics remain with family-aware native executors and host continuations. Luau does not redefine them. No original behavior is silently corrected.

**Authored-content and total-conversion implications:** Campaigns and mods use Luau hooks without privileged classes or Chrono Trigger-specific scripting. Authored behavior composes with native family content.

**Security and determinism implications:** Deterministic event, RNG and state mediation; context isolation; no ambient handles; host-owned scheduling and continuations. Enforcement detail is in D3.2 and ADR-R5-009. A Luau coroutine is not treated as an original interpreter continuation.

**Verification implications:** Structural capability/context manifest validation; semantic host-contract tests; synthetic actor binding, wait, preemption, cancellation and invalidation tests; deterministic RNG/state access, event ordering, source-map diagnostics and composition tests. No original-runtime equivalence claim.

**Dependencies and outstanding assumptions:** Consumes D1 identity/composition, D2 trust boundary and ADR-R4-002/003/004/006/013; D3.2 enforces the sandbox; D3.3 uses declared hooks; D4 rules/campaigns consume script hooks; D5 verifies capabilities. Assumes A-R5-05: host continuations can express script and actor waits deterministically and contextual capability mediation is sufficient for isolation.

**Deferred implementation decisions:** Luau host API and IR; context pooling/VM architecture; capability names and handles; event subscription syntax; scheduling binding; debugger/source-map protocol; RNG and state-view APIs; serialization. No API, IR or implementation is authorized.

### D3.2 — Sandbox isolation, capability enforcement and execution budgets (ADR-R5-009)

**Decision status:** Accepted 2026-12-31 — option 1 (conceptual direction only).

**What accepting commits the project to:** host-enforced declared capabilities, no ambient filesystem/network/engine handles, deterministic execution/memory/object/message budgets, isolated deterministic failures/diagnostics, cross-mod communication only via declared mediated interfaces.

**Established requirements and accepted R4 dependencies:** REQ-R5-013, REQ-R5-015, REQ-R5-044, REQ-R5-041; accepted ADR-R4-002, ADR-R4-003, ADR-R4-004, ADR-R4-013, ADR-R4-014.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | Host-enforced capability least privilege + deterministic budgets + isolated contexts + mediated cross-mod interfaces (recommended) | Failure isolation; bounded misuse; works for local/distributed mods; deterministic diagnostics | Accounting/mediation overhead; catalog/budget tuning needed |
| 2 | Trust Luau sandbox alone with full engine API | Minimal host work | Ambient access/escalation; no budgets; cross-mod corruption; unsafe default |
| 3 | Per-mod OS process sandbox only | Strong OS isolation option | Not uniformly available/embedded; still needs semantic capability control/determinism; optional layer |
| 4 | No budgets; user removes bad mods | No enforcement work | Excessive consumption/freezes; nondeterministic failures; poor recovery |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must keep untrusted boundary, bounded deterministic failures and mediation |

**Recommended alternative and rationale:** Option 1 (ADR-R5-009). Scripts get no ambient FS/network/OS/engine-memory/private-state access; capabilities are declared/granted/enforced. Deterministic step/instruction, memory/object, event/message/wakeup quotas bound execution; wall-time guards are diagnostic only and never change simulation outcomes. Failures isolate to the script/context with deterministic diagnostics; cross-mod interaction only via declared public events/interfaces/messages.

**Significant risks:** budget accounting correctness; capability grant usability; platform differences; no sandbox implementation authorized.

**Original-content fidelity implications:** Trusted original-profile native behavior is unaffected. Scripts cannot alter host state or timing or gain a special escape. Original content gets no privileged script path.

**Authored-content and total-conversion implications:** Independently authored mods and campaigns run under the same capability and budget model. Optional platform policies may layer on top but are not required.

**Security and determinism implications:** Core untrusted-script boundary: least privilege, no ambient access, deterministic budgets, deterministic failure and isolation, mediated cross-mod interaction. Wall-time guards are diagnostic only and never change simulation outcomes. Signing and OS sandboxing remain optional platform layers.

**Verification implications:** Capability negative and escalation tests; ambient-access denial tests; budget exhaustion and isolation tests; deterministic failure and diagnostic tests; sandbox-isolation and cross-mod mediation tests. No runtime prototype or harness is authorized in R5.

**Dependencies and outstanding assumptions:** Consumes D1 identity/ownership, D2.3 trust boundary and ADR-R4-002/003/004/013/014; D3.1 provides script contexts; D3.3 uses sandboxed hooks; D4 and D5 consume enforcement and verification. Assumes A-R5-05 and that native rules/provider components are trusted engine code.

**Deferred implementation decisions:** Capability catalog and grant flow; budget quantities and accounting algorithm; context pool/runtime design; cross-mod message API; error/diagnostic schema; platform-policy interface; security implementation. None is implemented or authorized.

### D3.3 — Editable converted content and shared authoring semantics (ADR-R5-010)

**Decision status:** Accepted 2026-12-31 — option 1 (conceptual direction only).

**What accepting commits the project to:** converted original events as family-aware editable native semantic content with stable IDs, provenance/evidence mapping, shared validation/authoring participation and no opaque-bytecode lock-in or direct-Luau-equivalence claim.

**Established requirements and accepted R4 dependencies:** REQ-R5-017, REQ-R5-018, REQ-R5-019, REQ-R5-020; accepted ADR-R4-004, ADR-R4-005, ADR-R4-006, ADR-R4-011, ADR-R4-013, ADR-R4-014.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | Family-aware editable native semantic content + human-readable/structured views; Luau only at declared composition hooks (recommended) | Preserves family semantics; inspectable/editable; provenance/evidence mapping; shared validation; no ROM reconstruction | Family operation models/schema/tooling work; some constructs awkward textually |
| 2 | Opaque converted bytecode with script replacement only | Cheap converter path | Violates first-class editable/inspectable direction; poor diagnostics/editing |
| 3 | Translate all converted events directly to Luau | One familiar language | No semantic-equivalence evidence; hides family timing/continuation/scheduling differences; incompatible with accepted D2.1 option 2 |
| 4 | One generic neutral IR/script for every family | Potential common editor model | Loses meaningful differences or over-generalizes; premature IR |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must preserve family semantics, editability, provenance and no ROM reconstruction |

**Recommended alternative and rationale:** Option 1 (ADR-R5-010). Family-aware semantic operations/definitions are the editable source of truth for converted content; human-readable text and structured editors are views. Unknown constructs are explicit/diagnosable. Edits validate against family semantics, retain stable identity/provenance with edit markers, and round-trip native semantic content—not a ROM. Converted and authored content share validation/provenance/authoring where semantics overlap; Luau composes at hooks.

**Significant risks:** semantic schema coverage per family; unknown/low-level construct policy; round-trip normalization; tooling effort.

**Original-content fidelity implications:** Family-aware native executors remain authoritative for original-profile semantics. Evidence mapping and provenance are retained. Edits are explicit with edit markers and do not silently correct original behavior.

**Authored-content and total-conversion implications:** Authors and campaigns can create new events using the same family-aware semantic ecosystem and compose with converted events. Authored campaigns need no original-family content unless chosen.

**Security and determinism implications:** Converted and authored content is untrusted input during parsing and validation. Semantic operations are deterministic. Inspection requires no executable bytecode. Script hooks use sandbox capabilities from D3.2.

**Verification implications:** Structural family-schema validation; semantic precondition and operation checks; round-trip native-content tests; provenance-retention and edit-diagnostic tests; synthetic execution and trace with provenance labels. No original-runtime equivalence claim.

**Dependencies and outstanding assumptions:** Consumes D1 identity/provenance/composition, D2 trust boundary and ADR-R4-004/005/006/011/013/014; D3.4 authoring/editor uses the model; D4 campaigns and D5 verification consume editable content. Assumes A-R5-02: materially needed converted constructs can be represented in editable family-aware models or marked explicitly unknown.

**Deferred implementation decisions:** Family semantic schemas and operation catalogs; unknown-construct/opaque policy; canonical textual/serialization format; round-trip normalization; source-map depth; editing rules and UI representation. No final IR or format is chosen.

### D3.4 — Authoring environment and editor architecture (ADR-R5-011)

**Decision status:** Accepted 2026-12-31 — option 1 (conceptual direction only).

**What accepting commits the project to:** a hybrid authoring architecture—shared authoring libraries/core over runtime content/validation/simulation semantics, headless tools/validation, replaceable editor front end—covering the full capability list; no UI framework, layout, language or file format selected; editor development not authorized.

**Established requirements and accepted R4 dependencies:** REQ-R5-029, REQ-R5-030, REQ-R5-031, REQ-R5-032; accepted ADR-R4-001, ADR-R4-003, ADR-R4-004, ADR-R4-011, ADR-R4-014.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | Shared authoring core/libraries + headless tools/validation + replaceable editor front end (recommended) | One content model across editor/tools/runtime; testable headless; UI evolves independently; supports external tools | Authoring-core boundary/API design; UI work deferred |
| 2 | Monolithic separate desktop editor owning all logic | Clear product surface | Duplicates content/validation/simulation; hard headless automation; divergence risk |
| 3 | Integrated in-engine editor only | Reuses running engine/preview | Couples UI to runtime; weak batch/source-control workflows; harder external tooling |
| 4 | Plain-text + external tools only, no authoring architecture | Minimal upfront work | No coherent validation/undo/inspection/migration model; duplicates logic; accessibility gaps |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must preserve headless validation, shared semantics and no premature UI/format choice |

**Recommended alternative and rationale:** Option 1 (ADR-R5-011). Authoring is a separate concern over shared libraries/services; preview uses the same deterministic headless path and presentation provider contract, no privileged content semantics. Support transactional undo/redo, autosave/recovery, validation/diagnostics, source-control-friendly human-readable content, import/export/external editing/interoperability, extensible tooling and keyboard/mouse accessibility. No framework/language/layout/file format commitment; editor development unauthorized.

**Significant risks:** authoring-core API design; preview/debug protocol; canonical format deferred; accessibility and extension model need future work; scope risk if implementation creeps in.

**Original-content fidelity implications:** Editing and inspecting converted content uses the same family-aware validation and provenance. Preview is modeled or synthetic evidence, not original-runtime verification. No editor-only shortcut changes original semantics.

**Authored-content and total-conversion implications:** Campaigns and mods are first-class projects with dependencies, overlays, standalone validation and export. No Chrono Trigger-specific editor assumptions.

**Security and determinism implications:** The editor handles untrusted content through validated boundaries. Preview gives no capability bypass. Preview is deterministic. Transactional edits and autosave protect against partial state. External tooling uses declared interfaces, not privileged hooks.

**Verification implications:** Authoring-core structural and semantic validation tests; transactional undo/redo and autosave-recovery checks; headless preview determinism and same-semantics tests; import/export round-trip native-content checks; dependency and overlay diagnostics. No editor implementation or UI test in R5.

**Dependencies and outstanding assumptions:** Consumes D1 content model, D2 packaging/trust, D3.3 editable content and ADR-R4-001/003/004/011/014; D4 campaigns/rules consume authoring and preview; D5 verifies authoring behavior. Assumes A-R5-02 and A-R5-08: the authoring core can be shared without committing to a UI framework or serialization format, and headless simulation is sufficient for preview/validation semantics.

**Deferred implementation decisions:** Editor framework, layout and language; process/plugin architecture; authoring-core API; preview/debug protocol; canonical text/content format; undo granularity; asset import pipeline; accessibility details; extension API; editor implementation. Editor development is unauthorized.

### D3 — group summary, dependencies and deferred items

**Recommended combination:** D3.1 option 1 + D3.2 option 1 + D3.3 option 1 + D3.4 option 1. Each is a separate choice; selecting one does not accept the others.

**Significant disadvantages and risks across the group:** API/IR/sandbox/format design deferred; capability/budget calibration; family semantic modeling effort; authoring core/UI effort; risk of implementation creep must be blocked.

**Dependencies on other groups:** D3 depends on D2 packaging/trust boundary, D1 identity/provenance/composition, and accepted R4-004/006/011/013/014; D4 rules/campaigns/persistence consume script hooks, editable content and authoring model; D5 verifies capabilities/editing/security. Acceptance of D3 must not accept D1, D2, D4 or D5.

**Decisions deferred after acceptance:** Luau API/IR/context/sandbox, capability/budget catalogs, family schemas, canonical text/IR, authoring-core/editor API/UI framework/language/layout/format, preview/debug protocol, editor implementation and all final formats/APIs, R6.

### D3 owner decision (2026-12-31)

The owner selected **option 1 for D3.1, D3.2, D3.3 and D3.4**. No additional
qualifications were supplied. ADR-R5-008 (D3.1), ADR-R5-009 (D3.2),
ADR-R5-010 (D3.3) and ADR-R5-011 (D3.4) are accepted as conceptual
architecture directions only. All deferred implementation decisions, evidence
boundaries and standing restrictions remain in force. Acceptance does not
authorize implementation, final APIs/schemas/formats/package formats, converter
or editor construction, security subsystem implementation, prototypes,
captures, R6 or any expansion of scope.

## D4 — Rules, campaigns, persistence and presentation

**Presentation status:** Decided 2026-12-31 — D4.1 option 1, D4.2 option 1, D4.3 option 1 and D4.4 option 1 accepted as conceptual architecture directions. Qualifications A and B remain in force. No additional owner qualifications were supplied. All deferred decisions and evidence boundaries are retained; no implementation, final schema/format/API, converter, editor, prototype or R6 work is authorized.

**Scope:** Four independently consequential directions: D4.1 gameplay rules/profiles vs engine services with dynamically scalable capacities, meaningful author-level rules extensibility without C++ forks (native-versus-Luau boundary deferred) and no universal combat schema, D4.2 first-class campaigns/total conversions with explicit R4 gaps, D4.3 mod-aware persistence/migration without silent loss, D4.4 presentation/audio/localization with modern logical capabilities, explicit capability negotiation/fallback/refusal and no lowest-common-denominator restriction, preserving R4-009/010.

**Affected ADRs:** ADR-R5-012 (D4.1), ADR-R5-013 (D4.2), ADR-R5-014 (D4.3), ADR-R5-015 (D4.4).

**Relevant R5 requirements:** REQ-R5-021–028, REQ-R5-033–040.

**Accepted R4 inputs and constraints:** ADR-R4-002, R4-003, R4-005, R4-007–013. Governing engine mandate and qualifications A/B (2026-12-31) apply: Chrono Trigger is the fidelity baseline, not the capability ceiling; original limitations belong to the original profile; authored content uses dynamically scalable capacities and does not inherit original limits; ordinary gameplay extensions need no C++ engine fork; native-versus-Luau boundary deferred; no silent behavior correction; original-save import deferred; backend-neutral rendering and qualified audio direction preserved but not as lowest-common-denominator restrictions; modern logical presentation capabilities and explicit capability negotiation/fallback/refusal required; no premature backend/shader/effects/audio-engine/format selection; no implementation/R6.

### D4.1 — Gameplay rules, profiles and engine-service boundaries (ADR-R5-012)

**Decision status:** Accepted 2026-12-31 — option 1 (conceptual direction only; qualification A retained).

**What accepting commits the project to:** the retained five-way separation—fundamental engine services, replaceable gameplay rules/providers, content-defined behavior, original-profile compatibility policies and future engine-extension capabilities—with dynamically scalable capacities and meaningful author-level rules extensibility (native reusable providers, declarative definitions, sandboxed Luau rules or combinations) without modifying or recompiling the C++ engine for ordinary extensions; CT is one rules/content profile and authored games can differ substantially; the native-versus-Luau rules boundary remains an explicit deferred decision; no universal CT combat schema.

**Established requirements and accepted R4 dependencies:** REQ-R5-021–024; accepted ADR-R4-002, ADR-R4-003, ADR-R4-008, ADR-R4-011, ADR-R4-013; owner qualification A and governing engine mandate (2026-12-31).

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | Engine services + replaceable gameplay providers (native reusable providers, declarative definitions, sandboxed Luau rules and combinations) + content-defined behavior + declared extension hooks; CT as one profile (recommended) | Supports CT fidelity and very different authored games; avoids universal schema; keeps trusted deterministic core; ordinary extensions need no C++ fork; dynamically scalable capacities | Provider/hook interfaces, native-versus-Luau boundary, capacity/resource-budget justification and validation deferred; upfront separation work |
| 2 | One universal flexible combat/rules schema | Common tooling/editor model | Leaks CT assumptions or becomes a programming language; hard validation; limits novel mechanics |
| 3 | Fixed CT battle engine with tunable parameter tables | Direct CT fidelity; simpler | Authored games cannot change rules; original limits leak; fails general engine goal |
| 4 | Content scripts own full battle loop/scheduling | Maximum flexibility | Moves deterministic clock/scheduling/state into untrusted content; harder verification/security; duplicates engine services; unequal content classes |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must preserve service/rules/profile/content separation, meaningful author-level extensibility, scalable capacities and no universal CT schema |

**Recommended alternative and rationale:** Option 1 (ADR-R5-012), qualified by owner Qualification A (2026-12-31). Retain the five-way separation. Engine services own deterministic timing/scheduling phases, identity/state, event/continuation execution, content resolution, validation, persistence and presentation/audio event transport. Replaceable rules/providers may be native reusable providers, declarative definitions, sandboxed Luau-authored rules or combinations; they define or vary attributes, progression/experience, equipment/inventory, abilities/status effects, damage/healing/combat calculations, target selection, party composition/participants, encounter construction, action scheduling/turn policies, enemy decision-making, movement/traversal, victory/defeat/rewards and campaign-specific mechanics through declared contracts. Ordinary gameplay innovation within the declared JRPG capability scope must not require C++ engine modification or recompilation; extensibility is not reduced to configuring predefined CT formulas or a fixed CT schema. Content defines specific data/scripts/encounters/maps. Original quirks/observable limits live in the original profile as compatibility policy, never engine-wide limits; authored content uses dynamically scalable capacities subject to justified modern engineering, safety, performance and resource constraints and does not inherit original limits on playable characters, active party members, battle participants, enemy types, items/equipment, abilities/techniques, status effects, maps/world regions, event objects, script instances, campaign progression or presentation/audio resources. Any engine-wide limit needs independent modern justification; original-profile policy is distinct from engine capacity/resource-budget policy; no arbitrary replacement limits are selected. The native-versus-Luau rules boundary remains an explicit deferred architectural decision whose eventual resolution must preserve meaningful author-level gameplay extensibility. The project does not promise every conceivable mechanic without new native capability; genuinely new primitives are explicit future extensions for owner authorization. Qualification A.3 retains deterministic simulation, domain-owned semantic state, host-mediated scheduling/continuations, capability-scoped script access, explicit RNG ownership, resource/execution budgets, validation/diagnostics, failure isolation, reproducible content resolution and mod-aware persistence. No final rules-provider API, combat schema, Luau interface or implementation is authorized.

**Significant risks:** boundary between scheduling services and replaceable scheduling policies; provider interface granularity; deferred native-versus-Luau boundary; validation contract; capacity/resource-budget justification and performance; scope creep into engine implementation.

**Original-content fidelity implications:** original profile preserves recovered rules, quirks and observable limits; original caps are profile-scoped compatibility policies, not engine capacity; no engine hardcoding or silent correction; original battle/timing/state behavior remains governed by accepted ADR-R4-002/003/008.

**Authored-content and total-conversion implications:** campaigns can define substantially different attributes, progression, equipment/inventory, abilities/statuses, damage/healing, targeting, party/participants, encounters, scheduling/turn policy, enemy decisions, movement/traversal, victory/defeat/rewards and campaign mechanics via native reusable providers, declarative definitions, sandboxed Luau or combinations; dynamically scalable capacities avoid original limits; ordinary extensions need no C++ fork; new engine primitives require future native development and owner authorization; not every conceivable mechanic is promised; no CT characters/formulas required.

**Security and determinism implications:** trusted host services remain deterministic and privileged; untrusted rule hooks are capability-scoped/budgeted; no script-owned scheduling loop; security and determinism are not weakened for scripting flexibility; Qualification A.3's full retention list applies.

**Verification implications:** rules-contract structural/semantic validation, deterministic scheduling/formula/profile tests under synthetic content, capability/budget tests for rule hooks, capacity-policy distinction checks (original-profile policy versus engine capacity/resource budget), provider-form/profile-difference tests against modeled expectations. No original-game equivalence claim.

**Dependencies on other decisions and outstanding assumptions:** depends on D1 identities/composition, D2 profiles/trust, D3.1/D3.2 Luau host/sandbox, D4.2 rules-profile/campaign integration and D4.3 persistence; provides the rules/provider contract for D5; assumes A-R5-03, that most authored gameplay fits provider layers without new primitives, and that the native-versus-Luau boundary can be resolved later without losing meaningful author-level extensibility.

**Deferred implementation decisions:** rule-provider interfaces, scheduling-policy boundary, participant/targeting/status/encounter/movement contracts, the explicit native-versus-Luau rules boundary/decision, capacity/resource-budget policy and justified numbers, validation schemas, hook catalog and future engine-extension process; no final API, combat schema or Luau interface is authorized.

### D4.2 — Original campaigns and total conversions (ADR-R5-013)

**Decision status:** Accepted 2026-12-31 — option 1 (conceptual direction only).

**What accepting commits the project to:** campaigns as first-class content sets/profiles with independent identity, bootstrap, rules profile, resources, launch and saves; no CT ROM/assets/characters/maps/encounters/story/IDs/limits required; CT is one optional content set. New R5 proposals beyond R4 (campaign bootstrap/selection/profile registry) are explicitly flagged, not silent R4 expansion.

**Established requirements and accepted R4 dependencies:** REQ-R5-025, REQ-R5-026, REQ-R5-027, REQ-R5-028; accepted ADR-R4-001, ADR-R4-004, ADR-R4-005, ADR-R4-007, ADR-R4-008, ADR-R4-009, ADR-R4-010, ADR-R4-011, ADR-R4-012, ADR-R4-013.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | Campaign as first-class content set/profile/bundle with own namespace/bootstrap/profile/resources/launch; CT optional peer (recommended) | True ROM-independent authoring; isolation/direct distribution; uniform ecosystem | Requires new campaign bootstrap/selection/profile contracts beyond R4; gaps flagged |
| 2 | Total conversion as mod over required CT base | Reuses base for CT-adjacent mods | Violates no-ROM/no-original-dependency requirement; inherits IDs/limits; fragile removal |
| 3 | Fork engine or campaign-specific build | Short-term freedom | Fragmentation/maintenance; contradicts general-purpose engine goal |
| 4 | One global default campaign namespace | Simple startup | Collisions; cannot isolate campaigns/mods/saves or distribute standalone games |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must preserve ROM-independent total conversions and explicit R4 gap accounting |

**Recommended alternative and rationale:** Option 1 (ADR-R5-013). A campaign declares identity/version, initialization record (starting characters/party/state/flags), rules profile, world/maps, story/event graph, scenes/endings, localization bundles, presentation/audio resources and launch metadata. Launch resolves an explicit campaign profile and creates campaign-scoped state; no hidden default CT content root. Saves include campaign/profile identity and are campaign-isolated. Campaigns may mix converted/authored content when declared; standalone distribution uses the package/profile model. Campaign bootstrap/selection, profile registry and story/progression model are new R5 proposals/gaps beyond accepted R4.

**Significant risks:** new lifecycle/bootstrap design; profile registry/launch workflow deferred; campaign-specific mechanics may need future engine extensions; distribution tooling.

**Original-content fidelity implications:** The CT campaign is one content set and profile that preserves original behavior. Engine code has no Chrono Trigger assumption. Authored campaigns cannot inherit original limits or IDs by accident.

**Authored-content and total-conversion implications:** Enables original games with custom rules, scenes, endings, localization, presentation and audio. Campaigns have selection, launch, isolated saves and standalone distribution. No Chrono Trigger content, identifiers, characters or limits are required.

**Security and determinism implications:** Campaign content and packages are untrusted. Launch and profile resolution are validated and deterministic. Campaign isolation prevents cross-campaign save and state access. No campaign gets an implicit Chrono Trigger dependency or privileged profile.

**Verification implications:** Structural campaign and profile validation; zero-Chrono-Trigger-reference resolution tests; synthetic standalone launch, progression and save-isolation tests; mixed converted and authored campaign tests; dependency and conflict checks. Evidence is structural and synthetic only.

**Dependencies and outstanding assumptions:** Consumes D1 identity and composition, D2 package and profile model, D3 editable content and authoring, and ADR-R4-001/004/005/007–013. D4.1, D4.3 and D5 consume campaign profiles and launch. New campaign bootstrap, selection, profile registry and story/progression contracts are explicit R5 gaps beyond R4. Assumes A-R5-06: a campaign can be represented as a content set and profile without engine forks, and the R4 seams suffice once the new contracts are added.

**Deferred implementation decisions:** Campaign manifest, bootstrap, selection and profile registry; campaign-specific mechanics hooks; story and progression schema; ending and credits conventions; launch UI and workflow; save compatibility across campaign versions; standalone distribution format; launch implementation. No format or implementation is authorized.

### D4.3 — Mod-aware persistence and migration (ADR-R5-014)

**Decision status:** Accepted 2026-12-31 — option 1 (conceptual direction only).

**What accepting commits the project to:** namespaced versioned mod/campaign state with explicit migrations, declared compatibility ranges, strict validation, atomic commit and diagnostic recovery; no silent state loss or corruption.

**Established requirements and accepted R4 dependencies:** REQ-R5-033, REQ-R5-034, REQ-R5-035, REQ-R5-036; accepted ADR-R4-003, ADR-R4-012, ADR-R4-013.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | Strict validation + explicit ordered migrations + declared compatibility ranges + namespaced state + refusal/recovery (recommended) | Protects user state; auditable/deterministic; supports updates/removal with explicit policy; matches R4-012 | Migration authoring discipline; content changes may require explicit user action |
| 2 | Best-effort load, drop unknown/missing state | Never blocks loading | Silent state loss/corruption; hides incompatibility; violates requirement |
| 3 | Single un-namespaced mod extension blob | Simple save extension | Collisions/ownership ambiguity; independent mods interfere; hard migration |
| 4 | Restart/re-save on any content change | Simple invariant | Unacceptable progress loss; poor mod lifecycle |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must forbid silent state loss/corruption and preserve campaign isolation |

**Recommended alternative and rationale:** Option 1 (ADR-R5-014), extending ADR-R4-012. Saves record campaign identity, rules/content profile, resolved content-set references (identities/versions/integrity/profile), engine/save version and ordered state sections. Each content set owns namespaced, versioned state; absent section never permits silent drop of present state. Compatibility combines strict validation, declared ranges and explicit ordered migrations; validate preconditions/chain, transform deterministically, validate result, commit atomically. Missing/incompatible/renamed/removed content produces diagnostics and explicit migration/disposition or refusal; aliases resolve renames. Mod install/update/removal/downgrade during a campaign is an explicit profile transition, never silent hot change. Deterministic restore includes declared RNG/state plus transient reconstruction per R4-003; original-save import stays deferred.

**Significant risks:** migration language/ownership; compatibility-range model; removal/rename policy; recovery UX; atomic storage implementation deferred.

**Original-content fidelity implications:** Original-profile semantic state preservation remains. The native save format is semantic, not SRAM layout. Original-save import is not implied.

**Authored-content and total-conversion implications:** Campaigns and mods own namespaced state and migrations. Standalone campaign saves are isolated. Mixed campaigns reference all contributing content sets explicitly.

**Security and determinism implications:** Untrusted state and migrations are validated and bounded. They cannot touch another namespace or campaign. Transforms are deterministic and commit is atomic. Failure leaves the prior save intact. No silent loss or corruption is allowed.

**Verification implications:** Structural save, section and reference validation; semantic migration-chain and compatibility tests; missing, incompatible, renamed and removed content diagnostics; atomic interruption tests; synthetic save, migration and restore determinism and campaign-isolation tests.

**Dependencies and outstanding assumptions:** Consumes D1 identities and composition, D2 profiles and trust, D3 content and hooks, and ADR-R4-003/012/013. D4.1, D4.2 and D4.4 supply persisted state references. D5 verifies migration and restore. Assumes A-R5-07: content sets can supply or delegate migrations reliably, compatibility ranges express supported version transitions, and atomic persistence primitives are available later.

**Deferred implementation decisions:** Save schema and format; migration definition language and ownership; compatibility-range syntax; removal and rename policy; rollback and backup policy; diagnostic and recovery tooling; original-save import, which stays deferred unless separately authorized.

### D4.4 — Presentation, audio and localization extensibility (ADR-R5-015)

**Decision status:** Accepted 2026-12-31 — option 1 (conceptual direction only; qualification B retained).

**What accepting commits the project to:** logical content-scoped visual/animation/effect/UI/font/glyph/localization/audio resources, cues, sync metadata and campaign presentation policies realized by backend-neutral providers, permitting modern logical capabilities beyond SNES limits, with explicit capability negotiation and permitted fallback or diagnostics/refusal; R4-009/010 retained; no lowest-common-denominator restriction; backend/shader/effects/audio-engine/original-music/format choices remain deferred.

**Established requirements and accepted R4 dependencies:** REQ-R5-037–040; accepted ADR-R4-007, ADR-R4-009, ADR-R4-010, ADR-R4-013; owner qualification B and governing engine mandate (2026-12-31).

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | Logical presentation/audio/localization definitions + provider-neutral contracts + declared capability negotiation permitting modern capabilities beyond SNES (recommended) | Backend-independent authored content; can exceed original capabilities; supports mods/campaigns/localization; matches R4-009/010; explicit validation/fallback/refusal | Capability/layout/effect vocabulary, declaration syntax and fallback rules needed; backend feasibility unproven without prototypes |
| 2 | Fixed engine resource types/layouts approximating original hardware | Direct CT path | Limits authored content/UI/effects; leaks old constraints |
| 3 | Content directly loads backend assets/APIs | Few abstractions | Couples content to backend; breaks portability/modularity; unsafe/unverifiable |
| 4 | One global visual/audio/localization policy | Simple | Campaigns/mods cannot vary policies safely; conflicts with composition/campaign identity |
| 5 | Backend-neutral contract restricted to the lowest common capability subset every backend can implement | Simple uniform contract; broad backend support | Prohibits advanced capabilities merely because a simpler backend lacks them; blocks modern authored presentation; turns neutrality into a capability ceiling |
| 6 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must preserve R4-009/010, modern capability expression, explicit negotiation/fallback/refusal and deferred backend choices |

**Recommended alternative and rationale:** Option 1 (ADR-R5-015), qualified by owner Qualification B (2026-12-31). Retain R4-009 backend-neutral logical presentation and R4-010 qualified audio; backend neutrality must not become a lowest-common-denominator restriction. Content declares logical presentation resources, animations, effects, UI definitions/layouts, font/glyph resources, localization bundles, music/SFX, audio cues/sync metadata and campaign policies. The logical model permits modern presentation capabilities beyond SNES limits—conceptually high-resolution rendering, widescreen and configurable aspect ratios, full-color resources, resolution-independent UI/text, additional visual layers, flexible animation systems, advanced blending/masking, programmable visual effects, 2D-appropriate dynamic lighting, particle effects, richer scene transitions, modern camera behavior, higher-resolution assets, independently paced presentation and modern audio resources/playback capabilities; these examples are not a final feature list or implementation authorization. Original palette behavior, screen effects, layering semantics and other observable presentation characteristics remain supported where required by the original content profile without defining the engine maximum. Capability negotiation distinguishes core engine-required, additional standardized, optional provider-supported, content-required, explicitly permitted fallback and unsupported capabilities requiring diagnostics or refusal to load; it gives predictable validation/diagnostics, does not require every backend to implement every advanced capability identically, and does not prohibit advanced capabilities merely because a simpler backend lacks them. Authored campaigns/mods can declare modern requirements; fallback is explicit and permitted by applicable content/presentation policy, never silent degradation as a universal default. Backend-specific handles, APIs and hardware state are not exposed as the ordinary authoring interface. Localization stays separable/moddable with distinct menu/world/help semantics where used. Audio preserves R4-010 cue/policy/backend/resource separation and sequence-capable model. R5 does not select SDL_Renderer versus SDL_GPU, a final rendering backend, a shader language/interface, a final effects architecture, an audio engine, an original-music playback representation, final visual/audio resource formats, a capability declaration syntax or a final fallback policy; no rendering/audio/runtime prototype is authorized.

**Significant risks:** capability vocabulary/declaration syntax and layout/effect/font/cue schemas; fallback policy semantics; backend feasibility and audio fidelity unproven; prototypes/captures blocked; risk of silent degradation or accidental lowest-common-denominator restriction.

**Original-content fidelity implications:** original profile declares original-like policies through the same logical model, retaining original palette/color behavior, screen effects, layering semantics and other observable presentation characteristics where required; R4-009/010 preserved; original characteristics do not define the engine maximum; no visual/audio equivalence claim.

**Authored-content and total-conversion implications:** campaigns/mods can replace/extend all listed resources, declare modern presentation requirements (high resolution, widescreen/aspect ratios, full color, resolution-independent UI/text, extra layers, flexible animation, blending/masking, programmable effects, 2D-appropriate lighting, particles, richer transitions, modern camera behavior, higher-resolution assets, independently paced presentation, modern audio), define campaign-specific policies and select permitted fallback or require diagnostics/refusal; no CT asset/resolution/audio-format dependency.

**Security and determinism implications:** untrusted resources/fonts/audio parsed/validated with limits; providers mediate access; no backend-specific handles/APIs/hardware state in the ordinary authoring interface; presentation cannot affect simulation outcomes; capability negotiation, permitted fallback and unsupported-capability refusal are deterministic and diagnosable; silent degradation is not a universal default.

**Verification implications:** structural resource/capability/localization validation; semantic layout/animation/cue/policy checks; capability-negotiation tests across core/standardized/optional/content-required requirements with explicit fallback or diagnostics/refusal; synthetic presentation/audio-event contract tests; localization coverage/format checks; backend/audio fidelity verification blocked/deferred; no prototype authorized.

**Dependencies on other decisions and outstanding assumptions:** depends on D1 identity/composition, D2 packaging/trust, D3 authoring/preview, D4.2 campaign presentation policies and D4.3 persistence of content references; provides the presentation contract for D5; assumes A-R5-08 and that logical capability negotiation can express authored needs across future backends without exposing handles.

**Deferred implementation decisions:** capability vocabulary and declaration syntax, effect/layout contract, font/glyph pipeline, audio cue/sync schema, localization format, final fallback policy, SDL_Renderer versus SDL_GPU, final rendering backend, shader language/interface, final effects architecture, audio engine, original-music playback representation, final visual/audio resource formats, prototypes and original-music fidelity. No backend, shader, audio engine, format or prototype is selected or authorized.

### D4 — group summary, dependencies and deferred items

**Recommended combination:** D4.1 option 1 + D4.2 option 1 + D4.3 option 1 + D4.4 option 1. Each is a separate choice; selecting one does not accept the others.

**Significant disadvantages and risks across the group:** provider/hook design effort and deferred native-versus-Luau boundary; capacity/resource-budget justification; campaign lifecycle gaps beyond R4; migration discipline/burden; capability negotiation/fallback design; backend/audio/shader/effects feasibility unproven; broad scope requires strict deferral discipline.

**Dependencies on other groups:** D4 consumes D1 identity/resolved content, D2 profiles/trust, D3 scripts/editing/authoring, and accepted R4-002/003/005/007–013; D5 verifies rules/campaigns/migrations/presentation extensions. Acceptance of D4 must not accept D1–D3 or D5.

**Decisions deferred after acceptance:** rules-provider contracts and the explicit native-versus-Luau rules boundary, concrete engine capacity limits and resource-budget policy/justification, campaign bootstrap/selection/registry/distribution, save/migration formats and policies, presentation capability vocabulary/declaration syntax/final fallback policy/layout/effect/font/cue schemas, SDL_Renderer versus SDL_GPU, final rendering backend, shader language/interface, final effects architecture, audio engine, original-music playback representation, final visual/audio resource formats, prototypes, original-music fidelity, original-save import, implementation, R6.

### D4 owner decision (2026-12-31)

The owner selected **option 1 for D4.1, D4.2, D4.3 and D4.4**. No additional
qualifications were supplied. Qualifications A and B remain in force.
ADR-R5-012 (D4.1), ADR-R5-013 (D4.2), ADR-R5-014 (D4.3) and ADR-R5-015
(D4.4) are accepted as conceptual architecture directions only. All deferred
implementation decisions, evidence boundaries and standing restrictions remain
in force. Acceptance does not authorize implementation, final APIs/schemas/
formats/package formats, rules-provider or campaign implementation, converter
or editor construction, security subsystem implementation, backend, shader,
engine, format or prototype selection, captures, R6 or any expansion of scope.

## D5 — Modding verification and validation

**Presentation status:** Decided 2026-12-31 — D5.1 option 1 accepted as a conceptual architecture direction. No additional owner qualifications were supplied. All deferred decisions and evidence boundaries are retained; no implementation, final schema/format/API, converter, editor, test harness, runtime prototype or R6 work is authorized.

**Scope:** One direction D5.1: layered modding verification/compatibility testing building on ADR-R4-014, with explicit evidence-class separation and future runtime evidence blocked.

**Affected ADR:** ADR-R5-016 (D5.1).

**Relevant R5 requirements:** REQ-R5-045–048.

**Accepted R4 inputs and constraints:** ADR-R4-002, R4-003, R4-011–014. No production test harness or runtime prototype is authorized in R5; synthetic/static analysis cannot claim original-game equivalence; original execution/JP/captures remain unauthorized.

### D5.1 — Modding verification and compatibility testing (ADR-R5-016)

**Decision status:** Accepted 2026-12-31 — option 1 (conceptual direction only).

**What accepting commits the project to:** a layered verification approach for mods/campaigns/content: structural validation, semantic validation, deterministic synthetic execution, compatibility/security suites and future independently observed runtime evidence seams, all built on ADR-R4-014 with provenance-tagged evidence classes.

**Established requirements and accepted R4 dependencies:** REQ-R5-045, REQ-R5-046, REQ-R5-047, REQ-R5-048; accepted ADR-R4-002, ADR-R4-003, ADR-R4-011, ADR-R4-012, ADR-R4-013, ADR-R4-014.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | Layered verification: structural → semantic → synthetic execution → compatibility/security → future runtime evidence (recommended) | Matches R4-014; catches defects cheaply; works now under current authorization; separates evidence classes; covers mods/campaigns/total conversions | Cannot prove unobserved original behavior; fixture/provenance discipline and future runtime authorization needed |
| 2 | Only structural schema validation | Cheap; catches malformed data | Misses semantic conflicts, dependency/override bugs, capability escapes, migration errors, runtime scheduling interactions |
| 3 | Only end-to-end synthetic game runs | High-level confidence | Slow/fragile diagnosis; weak negative/malformed security coverage; still not original-runtime evidence |
| 4 | Infer compatibility/equivalence from static analysis/provenance | No execution needed | Unsupported claim; misses dynamic composition/migration/script failures; violates evidence discipline |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must preserve evidence separation and no equivalence claim from synthetic/static methods |

**Recommended alternative and rationale:** Option 1 (ADR-R5-016), extending ADR-R4-014. Structural validation checks manifests, identities/references/collisions, dependency constraints/cycles, resource schema/path/size safety, save/section schema and provenance presence. Semantic validation checks family/operation validity, extension/patch preconditions, conflict rules, capability declarations, rules-profile contracts, migration chains and resolution/trace invariants. Synthetic execution runs deterministic headless authored/mixed/total-conversion campaigns/mods under profiles with trace/snapshot/replay hooks for dependency selection, overlays, script dispatch/waits/RNG/state/budgets/failure isolation and save/migration/restore, checking provenance-labelled synthetic/recovered-semantics expectations. Compatibility/security suites cover cross-version profiles, mod interactions, missing/incompatible content, capability negatives, malformed/traversal/oversized/impersonation inputs and deterministic failure/recovery. Future independently observed runtime/differential evidence seams are defined but blocked. Fixtures label structural/semantic/synthetic/recovered-expectation/runtime classes; synthetic/static results never claim original-game equivalence. No harness or runtime prototype is authorized.

**Significant risks:** validation rule catalogs/fixture metadata/harness design deferred; synthetic fixtures may embed modeling errors; original fidelity remains unproven.

**Original-content fidelity implications:** Original-content mods check regression against modeled expectations only. No original-runtime, visual, audio or Japanese-version equivalence claim is made.

**Authored-content and total-conversion implications:** Standalone, mixed and total-conversion campaigns use the same resolved-content and synthetic pipeline with no Chrono Trigger dependency. Cross-mod, version, migration and security suites apply uniformly.

**Security and determinism implications:** Includes capability-enforcement, sandbox-isolation, budget-exhaustion, malformed-package, traversal, impersonation and deterministic-failure negative tests. Fixtures are deterministic and provenance-tagged. No security claim is made beyond tested boundaries.

**Verification implications:** Layered structural and semantic validators with diagnostics; synthetic headless profiles, campaigns and mods with trace, snapshot and replay hooks; capability, budget, migration and security negative suites; deterministic reproducibility checks. Future runtime evidence seams are defined but blocked. R5 validator checks are research-integrity tooling, not a production harness.

**Dependencies and outstanding assumptions:** Consumes D1 identity and resolution, D2 packages, dependencies and security, D3 scripts, editing and authoring, D4 rules, campaigns, persistence and presentation, and ADR-R4-002/003/011–014. Assumes A-R5-01, A-R5-02, A-R5-03, A-R5-05 and A-R5-07: synthetic fixtures can exercise declared content and profile contracts, and fixture provenance can distinguish evidence classes.

**Deferred implementation decisions:** Validation rule catalogs; fixture provenance format; test harness design; capability negative-test suite; cross-version matrix policy; migration fixture rules; runtime and differential capture authorization; verification implementation. No harness, runtime prototype or implementation is authorized.

### D5 — group summary, dependencies and deferred items

**Recommended combination:** D5.1 option 1. It is a separate choice; selecting it must not accept D1–D4.

**Significant disadvantages and risks across the group:** synthetic expectations can repeat modeling errors; evidence class discipline must be maintained; future runtime verification remains blocked; harness implementation deferred.

**Dependencies on other groups:** D5 depends on D1 resolved content/identity, D2 dependencies/packages/security, D3 scripts/editing/authoring, D4 rules/campaigns/persistence/presentation, and accepted ADR-R4-014; acceptance of D5 must not accept other groups or authorize harness/runtime prototypes.

**Decisions deferred after acceptance:** validation rule catalogs, fixture provenance format, test harness design, capability/security negative suites, cross-version matrix, migration fixtures, runtime/differential capture authorization, implementation, R6.

### D5 owner decision (2026-12-31)

The owner selected **option 1 for D5.1**. No additional owner qualifications were
supplied. ADR-R5-016 is accepted as a conceptual architecture direction only.
All 16 R5 ADRs are now accepted as conceptual architecture directions; none
remains proposed. The R5 owner decision process is complete. All deferred
implementation decisions, evidence boundaries and standing restrictions remain
in force. Acceptance does not authorize implementation, final
APIs/schemas/formats/package formats, a production test harness, runtime
prototypes, captures, R6 or any expansion of scope.

**Stop point.** The R5 owner decision process is complete: D1–D5 were decided on
2026-12-31 (all sub-decisions option 1) and all 16 ADRs are accepted as
conceptual directions only. Do not proceed to R6, implementation, engine
scaffolding, converter construction, editor development, test-harness or
runtime prototypes, final APIs/schemas/serialization/mod package formats,
security implementation, backend/shader/audio-engine selection or captures
without explicit owner authorization. The process stops here with the R5 owner
decision completion report.
