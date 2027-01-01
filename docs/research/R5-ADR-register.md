# R5 Proposed Architecture Decision Register

| Field | Value |
|---|---|
| Status | **R5 decisions:** All 16 ADRs (ADR-R5-001–016, Groups D1–D5) are **ACCEPTED — OWNER AUTHORIZED** as conceptual directions (D1.1–D1.4, D2.1–D2.3, D3.1–D3.4, D4.1–D4.4 and D5.1 option 1, 2026-12-31), with all deferred decisions and evidence boundaries retained. No ADR remains pending and the owner decision process is complete. No accepted ADR authorizes implementation or final formats. |
| Basis | [R5-research.md](R5-research.md), accepted R4 architecture (ADR-R4-001–014), R0–R4 records, owner R5 authorization, R5 conditional acceptance and qualifications A/B, and D1–D5 owner decisions (2026-12-31) |
| Requirement source | `REQ-R5-*` in the R5 research record (48 requirements) |
| Scope limit | Research and architectural planning only. No implementation, engine scaffolding, converter construction, editor development, backend/runtime prototypes, final public APIs, schemas, serialization formats, mod package formats, R6 work or push is authorized. |
| Owner review | Owner decision review is complete in [R5-owner-decisions.md](R5-owner-decisions.md): D1–D5 decided on 2026-12-31 (all sub-decisions option 1; ADR-R5-001–016 accepted as conceptual directions); no ADR remains pending. |

Each ADR lists its decision subject, status, requirements, evidence/basis,
dependencies on accepted R4 ADRs, viable alternatives, provisional
recommendation, advantages/disadvantages, original-content fidelity, authored/
total-conversion, security/determinism, verification, assumptions, deferred
implementation decisions and owner authorization status. Recommendations are
provisional and are not binding until the owner accepts them. Acceptance of a
conceptual direction would never authorize implementation or final formats.
ADR-R5-012 (Domain F) and ADR-R5-015 (Domain J) include the owner's targeted
qualifications A and B (2026-12-31): dynamically scalable capacities and
meaningful author-level rules extensibility without C++ engine forks, with the
native-versus-Luau boundary deferred; and modern logical presentation
capabilities with explicit capability negotiation, permitted fallback or
refusal, and no lowest-common-denominator restriction. These qualifications do
not materially conflict with accepted R4 decisions; they reinforce
ADR-R4-008/011/013 and ADR-R4-009/010.

## 1. Proposed ADRs

### ADR-R5-001 — Scoped semantic content identities and resolution

- **Status:** Accepted — owner authorized (Group D1), 2026-12-31; option 1 accepted as a conceptual architecture direction. All documented qualifications and deferred decisions retained; no implementation or R5 authorization.
- **Decision subject:** Stable, typed, namespaced semantic content identifiers, ownership boundaries and deterministic reference resolution.
- **Relevant requirements:** REQ-R5-001, REQ-R5-002, REQ-R5-004.
- **Evidence and basis:** Accepted ADR-R4-011 (scoped IDs, versioned native content sets resolved by a content layer), ADR-R4-003 (semantic identity), ADR-R4-013 (provider seams); project goal of editable, composable, ROM-independent content; Domain A. This is a derived R5 design, not recovered CT behavior.
- **Dependencies on accepted R4 ADRs:** ADR-R4-003, ADR-R4-011, ADR-R4-013.
- **Viable alternatives and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| A1 Typed namespaced semantic IDs owned by content sets + resolver (recommended) | Stable across storage/format changes; explicit ownership/visibility; supports independent sets; inspectable | Requires namespace/ownership rules and resolver; syntax deferred |
| A2 ROM addresses, numeric indices, converter section names or storage paths as IDs | Familiar legacy mapping; simple lookup | Ties authored content to original layout/storage; rename/reorder breakage; collisions; ROM-bound authoring |
| A3 Opaque UUIDs only | Rename-safe uniqueness | Poor diffs/inspectability; still needs namespaces/provenance; opaque merge conflicts |
| A4 Flat unqualified names | Easy for small content | Collisions, global namespace ambiguity, poor modularity |

- **Recommendation (provisional):** A1. Define stable semantic IDs scoped by owning content set and declared namespace, with kind-aware typed references; resolve through declared dependencies/visibility, not storage scanning; report collisions/ambiguity/unresolved targets as diagnostics; support declared aliases for rename/migrate; keep logical identity separate from physical storage. Exact syntax, namespace registration and alias precedence are deferred.
- **Advantages and disadvantages:** Clear ownership and ROM-free authoring; inspectable stable references. Costs: namespace governance, alias/migration rules and resolver design.
- **Original-content fidelity implications:** Converted content keeps semantic identity independent of cartridge addresses/indices; provenance carries original mapping separately. No original behavior changes.
- **Authored-content and total-conversion implications:** Authored campaigns define their own namespaces/IDs without original numeric conventions or limits; independent content sets can reference public IDs via declared dependencies.
- **Security and determinism implications:** Ownership and collision checks prevent namespace takeover/impersonation; resolution is deterministic and validated before use; no ambient lookup.
- **Verification strategy:** Structural validation of ID syntax/namespace/ownership, reference resolution and collision/ambiguity tests, alias/migration tests, synthetic cross-set reference scenarios. No runtime claim.
- **Outstanding assumptions:** A-R5-01, A-R5-04; namespace registration/visibility can be declared without a central service; declared dependencies capture cross-set references.
- **Deferred implementation decisions:** ID syntax, namespace registration/discovery, visibility model, alias precedence, generated IDs, provenance/storage binding, resolver implementation.
- **Owner authorization status:** Accepted — owner authorized 2026-12-31 (D1.1 option 1, conceptual architecture direction only). All documented qualifications and deferred decisions retained; no implementation, format, API, prototype or R6 authorization. See [R5-owner-decisions.md](R5-owner-decisions.md) D1.1.

### ADR-R5-002 — Conversion provenance and original content traceability

- **Status:** Accepted — owner authorized (Group D1), 2026-12-31; option 1 accepted as a conceptual architecture direction. All documented qualifications and deferred decisions retained; no implementation or R5 authorization.
- **Decision subject:** Retaining conversion provenance and original-source mapping as metadata for converted content without constraining authored identities.
- **Relevant requirements:** REQ-R5-003, REQ-R5-004.
- **Evidence and basis:** Accepted ADR-R4-004 (editable semantic converted content, family-aware executors), ADR-R4-011 (offline conversion, versioned native content sets, scoped IDs), ADR-R4-014 (provenance-tagged fixtures); Domain A. Derived R5 design, not new CT recovery.
- **Dependencies on accepted R4 ADRs:** ADR-R4-004, ADR-R4-011, ADR-R4-013, ADR-R4-014.
- **Viable alternatives and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| P1 Provenance sidecar/metadata keyed by semantic ID, with source-revision/converter/mapping fields (recommended) | Keeps IDs authored-independent; preserves traceability and evidence labels; supports inspection/diagnostics | Requires record conventions and maintenance across edits; schema deferred |
| P2 Encode original source address/offset inside every semantic ID | Direct trace from ID | Constrains authored IDs and renames; leaks machine layout; breaks when content is edited |
| P3 Drop provenance after conversion | Simplest payload | Loses evidence lineage, tooling explanations and regression traceability; cannot distinguish converted vs authored origin |
| P4 Store only a single opaque blob digest | Small metadata | Useless for item-level provenance, validation, editing and evidence mapping |

- **Recommendation (provisional):** P1. Attach versioned, inspectable provenance records to converted content linking semantic identities to original-profile source mapping, converter version and evidence references (for example recovered finding/static data identity). Keep provenance outside the semantic ID and separate from runtime semantics. Authored content has no required original mapping; optional annotations are allowed. Preserve provenance across edits with an indication when edited; do not claim reconstructed ROM output.
- **Advantages and disadvantages:** Traceability, evidence labeling and diagnostics remain possible while authored content stays unconstrained. Costs: metadata upkeep and edit-history policy.
- **Original-content fidelity implications:** Supports auditing converted semantics against recovered evidence; provenance is advisory metadata, not runtime behavior evidence.
- **Authored-content and total-conversion implications:** Authored content/campaigns need no original mappings or source records; optional notes and independent provenance can support community attribution/versioning without CT identifiers.
- **Security and determinism implications:** Provenance metadata is untrusted content where user-supplied; parser/validation limits apply; does not grant privileges or affect deterministic resolution except through declared identity/aliases.
- **Verification strategy:** Structural provenance presence/format checks on converted fixtures, semantic checks that mappings reference defined evidence/semantic IDs when claimed, edit-retention tests, inspection checks. Provenance never counts as runtime equivalence evidence.
- **Outstanding assumptions:** A-R5-02; original-profile mapping granularity can be defined without requiring ROM addresses as public IDs.
- **Deferred implementation decisions:** Provenance record schema, edit-history representation, converter metadata format, evidence-reference syntax, storage placement and UI presentation.
- **Owner authorization status:** Accepted — owner authorized 2026-12-31 (D1.2 option 1, conceptual architecture direction only). All documented qualifications and deferred decisions retained; no implementation, format, API, prototype or R6 authorization. See [R5-owner-decisions.md](R5-owner-decisions.md) D1.2.

### ADR-R5-003 — Content composition, replacement and conflict resolution

- **Status:** Accepted — owner authorized (Group D1), 2026-12-31; option 1 accepted as a conceptual architecture direction. All documented qualifications and deferred decisions retained; no implementation or R5 authorization.
- **Decision subject:** Explicit typed content operations, dependency-aware composition and conflict handling without universal last-loaded-wins precedence.
- **Relevant requirements:** REQ-R5-009, REQ-R5-010, REQ-R5-011.
- **Evidence and basis:** Accepted ADR-R4-004 (editable semantic converted content/Luau composition), ADR-R4-011 (content set composition/replacement readiness), ADR-R4-013 (provider seams), ADR-R4-014 (verification/trace hooks); Domain C. Derived R5 design.
- **Dependencies on accepted R4 ADRs:** ADR-R4-004, ADR-R4-011, ADR-R4-013, ADR-R4-014.
- **Viable alternatives and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| C1 Explicit dependency-aware operations (`add`/`replace`/`extend`/`patch`/`disable`/`remove`) + declared conflicts/precedence (recommended) | Deterministic, inspectable, supports small edits and compatibility patches; no silent conflicts | Needs operation vocabulary/extension points; more design work |
| C2 Whole-resource replacement only | Simple | Coarse/duplicating; cannot express semantic edits; weak conflict explanation |
| C3 Last-loaded-wins overlay stack | Superficially simple; familiar | Order-dependent, silent conflicts, non-reproducible across tools; unfair to independent mods |
| C4 Unrestricted script/code replacement only | Expressive | Opaque, unsafe default, hard validation/conflict analysis, turns mods into code execution |
| C5 Hybrid explicit semantic operations + scoped sandboxed behavior hooks (recommended combination) | Covers data and behavior composition; fits R4 event/Luau direction; keeps precedence explicit | Hook surfaces must be scoped/validated; no universal hook language in R5 |

- **Recommendation (provisional):** C5/C1. Content sets declare typed operations against public/composable targets: add, explicit replace, extend through declared extension points, structured semantic patch, disable/remove and behavior hooks at declared composition points. Resolve by dependency graph and ownership, not discovery order. Conflicting operations or unmet preconditions fail with both contributors, source locations and target identity. Compatibility patches are first-class content sets with declared target versions/operations. Conditional operations are limited to declared predicates (profile/version/capability/explicit variables), not ambient runtime/filesystem state. No implicit universal last-wins.
- **Advantages and disadvantages:** Composition is explainable, reproducible and safe for independent mods; compatibility patches are normal content. Costs: extension-point and patch-language design; more upfront validation.
- **Original-content fidelity implications:** Original content is a base content set; mods modify editable semantic content explicitly. Original behavior is preserved unless an explicit operation changes it; no silent correction.
- **Authored-content and total-conversion implications:** Campaigns and mods use the same operations for additions, extensions and overrides; authored content declares its own extension points; no dependence on CT structure.
- **Security and determinism implications:** Private definitions cannot be silently mutated; conflict handling deterministic; untrusted operations/hooks validated and capability-bounded; failure occurs before live state changes.
- **Verification strategy:** Structural operation/manifest validation; semantic target/extension-point/precondition/conflict tests; synthetic resolved-graph determinism and trace checks; compatibility-patch conflict tests.
- **Outstanding assumptions:** A-R5-01, A-R5-04; target kinds can declare public extension points and operation schemas.
- **Deferred implementation decisions:** Operation/extension-point vocabulary, patch language, precedence declaration syntax, conflict diagnostics format, hook declarations and resolved-graph serialization.
- **Owner authorization status:** Accepted — owner authorized 2026-12-31 (D1.3 option 1, conceptual architecture direction only). All documented qualifications and deferred decisions retained; no implementation, format, API, prototype or R6 authorization. See [R5-owner-decisions.md](R5-owner-decisions.md) D1.3.

### ADR-R5-004 — Resolved-content traceability and reproducibility

- **Status:** Accepted — owner authorized (Group D1), 2026-12-31; option 1 accepted as a conceptual architecture direction. All documented qualifications and deferred decisions retained; no implementation or R5 authorization.
- **Decision subject:** Immutable, inspectable resolved-content graph tied to a profile, with contribution trace and deterministic reproduction.
- **Relevant requirements:** REQ-R5-008, REQ-R5-010, REQ-R5-012.
- **Evidence and basis:** Accepted ADR-R4-011 (versioned content sets resolved by a content layer), ADR-R4-014 (deterministic seeds/trace/snapshot hooks, provenance), ADR-R4-002 (determinism); Domain C, Domain B; owner R5 authorization scenario/inspection goals. Derived R5 design.
- **Dependencies on accepted R4 ADRs:** ADR-R4-002, ADR-R4-011, ADR-R4-013, ADR-R4-014.
- **Viable alternatives and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| R1 Immutable resolved graph + per-node contributor/operation trace, reproducible from profile inputs (recommended) | Reproducible, inspectable, supports validation/debugging/recovery and save references | Requires resolution trace model and deterministic ordering; storage format deferred |
| R2 Mutable overlay applied in place, inspect current value only | Simple memory model | Loses provenance/explanation, rollback and reproducibility; hard to validate conflicts |
| R3 Log resolved file paths only | Cheap trace | Paths are storage-specific; misses semantic operations/owners and provenance; poor diagnostics |
| R4 Re-resolve ad hoc at each use | No snapshot storage | Nondeterministic if inputs change; expensive; save references/validation ambiguous |

- **Recommendation (provisional):** R1. Materialize a deterministic, immutable resolved-content graph for a profile before simulation/authoring preview; each node records owner, contributing sets/operations, effective version and provenance references. The same profile and content inputs reproduce the same graph and explain why a value/definition exists. Validation and saves reference the resolved profile, not mutable storage paths. Diagnostics identify the chain of operations and owners. Serialization format, caching and invalidation are deferred.
- **Advantages and disadvantages:** Reproducibility, inspectability and explainable diagnostics; underpins safe saves and tests. Costs: graph/trace complexity and memory/design discipline.
- **Original-content fidelity implications:** Original profile resolves its content set deterministically and preserves profile policies; no behavior change from tracing.
- **Authored-content and total-conversion implications:** Any campaign/mod profile gets identical resolution guarantees without CT base content; inspection shows authored and converted contributors uniformly.
- **Security and determinism implications:** Order-independent resolution with explicit precedence; immutable resolved graph prevents runtime mutation; trace data is validated and does not grant privileges.
- **Verification strategy:** Determinism checks across repeated resolutions/orderings, resolved-graph conflict-rejection tests, trace-completeness tests ensuring every effective node names contributors, synthetic profile reproduction tests.
- **Outstanding assumptions:** A-R5-01; resolution is a pure function of declared profile/content inputs.
- **Deferred implementation decisions:** Graph representation, trace/serialization format, hashing, caching/invalidation, inspection tooling and save-reference format.
- **Owner authorization status:** Accepted — owner authorized 2026-12-31 (D1.4 option 1, conceptual architecture direction only). All documented qualifications and deferred decisions retained; no implementation, format, API, prototype or R6 authorization. See [R5-owner-decisions.md](R5-owner-decisions.md) D1.4.

### ADR-R5-005 — Package model, manifests and local-versus-distributed delivery

- **Status:** Accepted — owner authorized 2026-12-31 (Group D2). D2.1 option 1, conceptual architecture direction only; all documented qualifications and deferred decisions retained; no implementation, format, API, prototype or R6 authorization.
- **Decision subject:** One logical package/content-set model over local development directories and distributed artifacts, with an explicit manifest; no format finalized.
- **Relevant requirements:** REQ-R5-005, REQ-R5-007, REQ-R5-041.
- **Evidence and basis:** Accepted ADR-R4-011 (versioned content sets), ADR-R4-013 (extension/provider seams; R5 owns mod surface), ADR-R4-012 (content versioning); standing constraint against requiring a service; Domain B, Domain K. Derived R5 design.
- **Dependencies on accepted R4 ADRs:** ADR-R4-001, ADR-R4-011, ADR-R4-012, ADR-R4-013.
- **Viable alternatives and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| B1 One logical package model with manifest; local directory or distributed bundle carriers (recommended) | Same rules in development/play; source-control-friendly; offline/local first; no service required | Needs manifest/identity contract and dev/distribution parity; format deferred |
| B2 Packaged archive/bundle only | Simple distribution | Opaque/hard to edit and review; poor development/source-control workflow |
| B3 Central service/workshop required | Discovery/update convenience | Mandates infrastructure; conflicts with offline/local-first project; not required |
| B4 Loose directory overlay without manifest | Lowest initial effort | No identity/version/dependency/conflict contract; non-reproducible; unsafe defaults |

- **Recommendation (provisional):** B1. Every content set/mod/campaign bundle is a logical package with a manifest declaring identity, namespace(s), version, engine/capability compatibility, dependencies/conflicts and provenance/integrity metadata where available. A local development directory and a distributed artifact carry the same logical model; both go through the same validation/resolution boundary. No central distribution service is required. Archive layout, manifest syntax, signing/hash algorithms and store layout are deferred.
- **Advantages and disadvantages:** Uniform dev/distribution semantics and inspectability; no infrastructure lock-in. Costs: manifest/package contract design; development integrity relaxation needs explicit policy.
- **Original-content fidelity implications:** Original content is delivered as a versioned content set under the same model; no runtime ROM dependency; conversion provenance stays attached.
- **Authored-content and total-conversion implications:** Campaigns and mods distribute standalone with no CT base requirement; local projects remain first-class; authoring/import/export can operate on the same model.
- **Security and determinism implications:** Manifest/package validation is the first untrusted-content boundary; identity/namespace declarations feed collision/impersonation checks; deterministic loading uses the resolved package model, not directory scan order.
- **Verification strategy:** Structural manifest/package validation, path/size safety tests, dev-versus-bundle resolution parity tests, provenance/integrity diagnostics, synthetic standalone campaign/mod package tests.
- **Outstanding assumptions:** A-R5-04; logical manifests can be expressed in both local and distributed carriers.
- **Deferred implementation decisions:** Manifest/archive/store formats, version syntax, integrity/signature algorithms, package install/update workflows, distribution tooling and UI.
- **Owner authorization status:** Accepted — owner authorized 2026-12-31 (D2.1 option 1, conceptual architecture direction only). All documented qualifications and deferred decisions retained; no implementation, format, API, prototype or R6 authorization. See [R5-owner-decisions.md](R5-owner-decisions.md) D2.1.

### ADR-R5-006 — Dependency resolution, mod profiles and lifecycle

- **Status:** Accepted — owner authorized 2026-12-31 (Group D2). D2.2 option 1, conceptual architecture direction only; all documented qualifications and deferred decisions retained; no implementation, format, API, prototype or R6 authorization.
- **Decision subject:** Deterministic dependency resolution, reproducible mod profiles and explicit upgrade/downgrade/removal behavior.
- **Relevant requirements:** REQ-R5-006, REQ-R5-008, REQ-R5-005, REQ-R5-036.
- **Evidence and basis:** Accepted ADR-R4-011/012/013 (content versioning, provider seams, mod surface), ADR-R4-014 (deterministic verification); Domain B, Domain I. Derived R5 design.
- **Dependencies on accepted R4 ADRs:** ADR-R4-011, ADR-R4-012, ADR-R4-013, ADR-R4-014.
- **Viable alternatives and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| D1 Deterministic constraint resolver + explicit profiles pinning sets/versions/order/integrity (recommended) | Reproducible launches; handles transitive/optional/incompatible deps and cycles with diagnostics; enables migration analysis | Requires constraint/version model; must define conflict selection policy |
| D2 Manual load order with no dependency metadata | No resolver development | Fragile, order-dependent, silent missing/conflicting deps, non-reproducible |
| D3 Latest-version greedy resolution | Simple update behavior | Non-reproducible, breaks profiles/saves unpredictably, cannot diagnose conflicts cleanly |
| D4 Hard-lock one global installed set | Simple | Cannot maintain multiple campaigns/profiles; poor mod experimentation; update/removal brittle |

- **Recommendation (provisional):** D1. Resolve from an explicit profile with declared dependencies (required, optional, incompatible), engine compatibility and constraints; compute deterministic transitive closure, order by dependencies, detect cycles, missing/incompatible constraints and identity conflicts; produce a pinned resolved profile plus diagnostics. Optional dependencies activate only when declared/selected-and-present. Profiles are reproducible and inspectable. Upgrade/downgrade/removal are explicit profile transitions with dependency/conflict and migration-impact reports (Domain I); no implicit hot install during simulation. Multiple profiles/campaigns may coexist with isolated resolved sets. No format finalized.
- **Advantages and disadvantages:** Reproducibility, diagnosis and lifecycle safety. Costs: constraint-solving semantics, version-range design and user-facing update/removal workflows deferred.
- **Original-content fidelity implications:** Original profile pins the converted content set versions it expects; mod changes are explicit profile changes, not silent original drift.
- **Authored-content and total-conversion implications:** Standalone campaigns define their own dependency graphs without CT base packages; optional DLC-like content and compatibility patches expressible as content-set dependencies.
- **Security and determinism implications:** Deterministic resolution and rejection of cycles/conflicts; identity/ownership checks prevent substitution; profile integrity catches changed packages. Selection order is not load order.
- **Verification strategy:** Structural manifest/constraint validation, resolver determinism/cycle/missing/incompatible/transitive/optional tests, profile reproduction tests, upgrade/downgrade/removal impact diagnostics, synthetic multi-mod resolution.
- **Outstanding assumptions:** A-R5-01; versions/constraints can express required compatibility ranges without solvable ambiguity; one selected version per identity per profile.
- **Deferred implementation decisions:** Version/constraint syntax and solver policy, profile serialization, update discovery, multi-version coexistence, optional-dependency UX and integrity algorithm.
- **Owner authorization status:** Accepted — owner authorized 2026-12-31 (D2.2 option 1, conceptual architecture direction only). All documented qualifications and deferred decisions retained; no implementation, format, API, prototype or R6 authorization. See [R5-owner-decisions.md](R5-owner-decisions.md) D2.2.

### ADR-R5-007 — Untrusted content, trust boundaries and safe package ingestion

- **Status:** Accepted — owner authorized 2026-12-31 (Group D2). D2.3 option 1, conceptual architecture direction only; all documented qualifications and deferred decisions retained; no implementation, format, API, prototype or R6 authorization.
- **Decision subject:** Mandatory engine security/failure isolation for untrusted packages and scripts, separated from optional distribution-platform policies; signing is not safety.
- **Relevant requirements:** REQ-R5-041, REQ-R5-042, REQ-R5-043, REQ-R5-044.
- **Evidence and basis:** Accepted ADR-R4-004/013 (untrusted authored/Luau tier), ADR-R4-014 (deterministic failure/validation hooks); standing constraint against unrestricted native mods; Domain K; owner R5 authorization. Derived R5 security architecture concept, not a recovered behavior.
- **Dependencies on accepted R4 ADRs:** ADR-R4-001, ADR-R4-004, ADR-R4-013, ADR-R4-014.
- **Viable alternatives and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| K1 Layered untrusted-by-default model: safe ingestion, least-privilege capabilities, budgets, mediated interfaces, validation/integrity; optional signing/platform policy (recommended) | Defense in depth independent of distribution channel; deterministic bounded failures; supports local and independent content | Design/validation effort; budget/capability policy tuning; cannot eliminate malicious content quality issues |
| K2 Treat signed packages as trusted/safe | Simple trust signal | Signing proves key possession/integrity, not safe behavior; compromised signed mods still dangerous; excludes unsigned local content |
| K3 Blanket user trust prompt granting full access | Minimal sandbox work | Users cannot assess capabilities; ambient access; easy escalation; unacceptable default |
| K4 No sandbox; rely on curated repositories | Less engine work | Excludes local/independent content; curation does not stop accidents/supply-chain compromise; violates constraint |

- **Recommendation (provisional):** K1. Treat all user-supplied packages/scripts as untrusted. Mandatory engine protections: validate package structure/member paths/links/sizes/counts before extraction (reject traversal, absolute paths, unsafe links/devices, oversized/decompression bombs, malformed manifests/resources); validate resources/references/limits; detect namespace/ownership conflicts and dependency impersonation; declare and enforce least-privilege capabilities with no ambient filesystem/network/engine handles; deterministic execution/memory/object/message budgets; isolate script/package failures and recover safely; validate integrity/provenance metadata. Signing/curation/reputation/OS sandboxing are optional platform layers, not trust proofs. No security subsystem is implemented in R5.
- **Advantages and disadvantages:** Strong default against malicious and defective content independent of distribution channel; supports untrusted local content. Costs: threat-model/capability/budget design and platform-policy interfaces remain deferred.
- **Original-content fidelity implications:** None to original semantics; applies to untrusted user packages; original content is delivered and validated through the same untrusted-content pipeline, with profile provenance.
- **Authored-content and total-conversion implications:** Independent authors/campaigns can distribute locally without signing gate or central service, while users receive explicit capability/validation diagnostics.
- **Security and determinism implications:** Core security boundary; deterministic failure/quarantine/rollback; no partial unvalidated application to live state; identity/capability escalation prevented at host; trusted engine vs untrusted content explicit.
- **Verification strategy:** Negative structural tests (traversal, links, oversized/malformed, bombs), identity/impersonation conflict tests, capability-escalation and ambient-access tests, budget/isolation and deterministic failure/recovery tests. No production harness in R5; evidence is synthetic only.
- **Outstanding assumptions:** Boundaries can be enforced by host mediation and validation; capability/budget model is feasible without unacceptable authoring burden; platform layers may assist but are not required.
- **Deferred implementation decisions:** Threat model, capability catalog/grant policy, budget calibration/accounting algorithms, archive extraction implementation, signing/reputation formats, platform-policy interface and recovery tooling.
- **Owner authorization status:** Accepted — owner authorized 2026-12-31 (D2.3 option 1, conceptual architecture direction only). All documented qualifications and deferred decisions retained; no implementation, format, API, prototype or R6 authorization. See [R5-owner-decisions.md](R5-owner-decisions.md) D2.3.

### ADR-R5-008 — Luau host contexts, actor-scoped execution and semantic access

- **Status:** Accepted — owner authorized 2026-12-31 (Group D3). D3.1 option 1, conceptual architecture direction only; all documented qualifications and deferred decisions retained; no implementation, format, API, prototype or R6 authorization.
- **Decision subject:** Host-owned, capability-scoped Luau contexts tied to content-set ownership, actor-scoped functions and host continuations, deterministic RNG/state mediation, events and source mapping.
- **Relevant requirements:** REQ-R5-013, REQ-R5-014, REQ-R5-016.
- **Evidence and basis:** Accepted ADR-R4-004 (shared semantic execution foundation, family-aware native executors, Luau composition), ADR-R4-006 (actor-scoped functions, explicit host continuation frames, wait/preemption/invalidation), ADR-R4-002/003 (deterministic timing/state), ADR-R4-013 (sandboxed Luau tier; R5 mod surface); Domain D. Builds directly on accepted ADR-R4-004 and ADR-R4-013; derived R5 design.
- **Dependencies on accepted R4 ADRs:** ADR-R4-002, ADR-R4-003, ADR-R4-004, ADR-R4-006, ADR-R4-013.
- **Viable alternatives and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| L1 Host-owned capability-scoped Luau contexts owned by content set/session, actor-bound execution via host services/continuations (recommended) | Least privilege; deterministic host scheduling/state/RNG; isolates mods; supports composition with native family content | Capability/context/API design effort; final API/IR deferred |
| L2 Global Luau state with unrestricted engine API | Easiest start; full access | No isolation, collisions, capability escalation, nondeterminism, cross-mod corruption; unacceptable default |
| L3 One full VM per actor | Strong per-actor separation | High overhead; conflicts with content-set ownership/lifetimes; still needs capability mediation; cross-actor semantics extra |
| L4 Use Luau as the universal converted-event representation | One authoring language | No equivalence evidence; risks altering recovered family/timing/continuation semantics; conflicts with accepted D2.1 option 2; rejected |

- **Recommendation (provisional):** L1. Luau runs only inside host-owned contexts owned by a content set (campaign/mod/session), with isolated environments/globals and identity. Trusted engine functionality is native; authored/mod scripts are untrusted. Actor-scoped functions bind to engine actors through host services; scheduling, yield, wait, preemption, cancellation and invalidation are host-owned continuation interactions. A Luau coroutine is not assumed equivalent to a recovered original interpreter continuation. Scripts access events through declared subscriptions, RNG through host-owned deterministic stream handles, and semantic state only through capability-mediated typed views of domain-owned state. Composition/replacement targets declared behavior hooks/public interfaces. Source maps/debugging and capability/API versioning are required concepts. Final API, IR and implementation are deferred.
- **Advantages and disadvantages:** Clear deterministic host boundary, composable scripts and one execution foundation for native family content and Luau. Costs: mediation/API design; debugging and performance unknown.
- **Original-content fidelity implications:** Original-profile execution remains governed by family-aware native executors and host continuations; Luau does not redefine original timing/continuation semantics. No original behavior silently corrected.
- **Authored-content and total-conversion implications:** Authored content/mod campaigns can use Luau behavior hooks and native semantic content without separate privilege classes or CT-specific scripting assumptions.
- **Security and determinism implications:** No ambient filesystem/network/engine handles; capabilities declared and mediated; deterministic event/RNG/state access; failure/context isolation. Detailed enforcement in ADR-R5-009 and ADR-R5-007.
- **Verification strategy:** Structural capability/context manifest validation; semantic host-contract tests; synthetic actor binding/wait/preempt/cancel/invalidation, deterministic RNG/state access, event ordering, source-map diagnostic and composition tests. No original-runtime equivalence claim.
- **Outstanding assumptions:** A-R5-05; host continuations can express script/actor waits deterministically; contextual capability mediation is sufficient for isolation.
- **Deferred implementation decisions:** Luau host API/IR, context pooling/VM architecture, capability names/handles, event subscription syntax, scheduling binding, debugger/source-map protocol, RNG/state view APIs and serialization.
- **Owner authorization status:** Accepted — owner authorized 2026-12-31 (D3.1 option 1, conceptual architecture direction only). All documented qualifications and deferred decisions retained; no implementation, format, API, prototype or R6 authorization. See [R5-owner-decisions.md](R5-owner-decisions.md) D3.1.

### ADR-R5-009 — Sandbox isolation, capability enforcement and execution budgets

- **Status:** Accepted — owner authorized 2026-12-31 (Group D3). D3.2 option 1, conceptual architecture direction only; all documented qualifications and deferred decisions retained; no implementation, format, API, prototype or R6 authorization.
- **Decision subject:** Untrusted script isolation, declared capability enforcement, deterministic resource budgets, cross-mod mediation and diagnostic failure handling.
- **Relevant requirements:** REQ-R5-013, REQ-R5-015, REQ-R5-044, REQ-R5-041.
- **Evidence and basis:** Accepted ADR-R4-004/013 (sandboxed Luau tier, untrusted authoring/script tier), ADR-R4-014 (deterministic failure/verification hooks), ADR-R4-002/003 (timing/state ownership); Domains D and K; standing constraint against unrestricted native mods. Derived R5 security/sandbox design.
- **Dependencies on accepted R4 ADRs:** ADR-R4-002, ADR-R4-003, ADR-R4-004, ADR-R4-013, ADR-R4-014.
- **Viable alternatives and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| S1 Host-enforced capability least privilege + deterministic budgets + isolated contexts + mediated cross-mod interfaces (recommended) | Failure isolation; bounded misuse; works for local/distributed mods; deterministic diagnostics | Accounting/mediation overhead; capability catalog/budget tuning needed |
| S2 Trust Luau sandbox alone with full engine API exposed | Minimal host work | Ambient access/capability escalation; no deterministic budgets; failures can affect other mods; unsafe default |
| S3 Per-mod OS process sandbox only | Strong OS isolation option | Not available uniformly/embedded; still needs semantic capability control/determinism; optional platform layer not mandatory engine model |
| S4 No budgets; rely on user to remove bad mods | No enforcement work | Excessive consumption/freezes; nondeterministic failures; poor recovery; unacceptable |

- **Recommendation (provisional):** S1. The host enforces declared capabilities at every mediated interface; scripts have no ambient filesystem, network, OS handles, engine memory or other content sets' private state. Execution is bounded by deterministic instruction/step quotas, memory/object limits, event/message/wakeup quotas and context wall-time guard as a last-resort diagnostic (wall-time never affects simulation outcomes). Script/context failures are isolated, reported deterministically (package, source location, event/actor/operation when available) and cannot corrupt unrelated content or engine state. Cross-mod communication only through declared public events/interfaces/messages, never shared mutable globals or pointers. All global/source loading is validated before execution. Capability declarations/grants are inspectable and versioned; denied operations produce deterministic diagnostics. No sandbox implementation is authorized in R5.
- **Advantages and disadvantages:** Bounded failure/security and deterministic behavior. Costs: mediation/accounting design; capability UX and budget calibration open.
- **Original-content fidelity implications:** Trusted original-profile native behavior is unaffected; untrusted scripts cannot alter host-owned state or timing. Original content gets no special privileged script escape.
- **Authored-content and total-conversion implications:** Independently authored mods/campaigns run under the same capability/budget model; platform policies may add convenience without being required.
- **Security and determinism implications:** Core untrusted-script boundary; least privilege, no ambient access, deterministic budgets/failure, isolation, mediated cross-mod interaction. Signing/OS sandboxing remain optional platform layers.
- **Verification strategy:** Capability negative/escalation tests, ambient-access denial tests, budget exhaustion/isolation tests, deterministic failure/diagnostic tests, sandbox-isolation and cross-mod mediation tests. Research validation only; no runtime prototype/harness authorized.
- **Outstanding assumptions:** A-R5-05; deterministic instruction/memory accounting can be defined for the chosen Luau host; native rules/provider components are trusted engine code.
- **Deferred implementation decisions:** Capability catalog/grant flow, budget quantities/accounting algorithm, context pool/runtime design, cross-mod message API, error/diagnostic schema, platform-policy interface and security implementation.
- **Owner authorization status:** Accepted — owner authorized 2026-12-31 (D3.2 option 1, conceptual architecture direction only). All documented qualifications and deferred decisions retained; no implementation, format, API, prototype or R6 authorization. See [R5-owner-decisions.md](R5-owner-decisions.md) D3.2.

### ADR-R5-010 — Editable converted content and shared authoring semantics

- **Status:** Accepted — owner authorized 2026-12-31 (Group D3). D3.3 option 1, conceptual architecture direction only; all documented qualifications and deferred decisions retained; no implementation, format, API, prototype or R6 authorization.
- **Decision subject:** Converted original events as family-aware editable native semantic content with provenance, shared validation/authoring participation and no direct-Luau-equivalence assumption.
- **Relevant requirements:** REQ-R5-017, REQ-R5-018, REQ-R5-019, REQ-R5-020.
- **Evidence and basis:** Accepted ADR-R4-004 (D2.1 option 2: editable semantic converted content, family-aware native executors, Luau composition), ADR-R4-011 (offline converter to editable semantic content), ADR-R4-014 (deterministic validation/traces); Domains E and H; project rule that converted and authored content are first-class, editable, inspectable, composable. Derived R5 design.
- **Dependencies on accepted R4 ADRs:** ADR-R4-004, ADR-R4-005, ADR-R4-006, ADR-R4-011, ADR-R4-013, ADR-R4-014.
- **Viable alternatives and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| E1 Family-aware editable native semantic content + human-readable/structured views; Luau only at declared composition hooks (recommended) | Preserves family semantics; editable/inspectable; provenance/evidence mapping; shared validation; no ROM reconstruction | Requires family operation models/schemas and tooling; some constructs awkward textually |
| E2 Keep opaque converted bytecode; allow only script replacement | Cheap converter path; untouched payload | Violates editable/inspectable first-class content; cannot edit original events natively; poor diagnostics |
| E3 Translate all converted events directly to Luau | Single familiar language | No semantic-equivalence evidence; hides family timing/continuation/scheduling differences; incompatible with accepted D2.1 option 2 |
| E4 One generic neutral IR/script for every family | Potential common editor model | Loses meaningful differences or becomes over-general; risks wrong universal semantics; premature |

- **Recommendation (provisional):** E1. Represent converted original programs as editable native semantic content organized by interpreter/content family with stable semantic IDs, operation/definition semantics, validation and provenance/source-mapping. Unknown/low-level constructs remain explicit and diagnosable; no guessed semantics. Human-readable textual and structured editor views are projections over the same model. Editing validates against family rules and keeps stable identity/provenance with edit markers; round-trip is native semantic load/edit/save/load, not original-ROM reconstruction. Converted and authored content share validation/provenance/authoring participation where semantics overlap; Luau composes through declared hooks, not universal translation. No final IR, textual syntax or serialization is chosen. Editor architecture is ADR-R5-011.
- **Advantages and disadvantages:** Directly fulfills editable native content with fidelity and evidence traceability. Costs: per-family semantic schemas, round-trip normalization, unknown-construct policy and tooling deferred.
- **Original-content fidelity implications:** Family-aware executors remain authoritative for original-profile semantics; evidence mapping and provenance are retained; edits are explicit and do not silently correct original behavior.
- **Authored-content and total-conversion implications:** Authors can create new events using the same family-neutral/aware semantic ecosystem and compose with converted events; authored campaigns need no original-family content unless chosen.
- **Security and determinism implications:** Converted/authored content is untrusted input during parsing/validation; deterministic semantic operations; no executable bytecode required for inspection; script hooks use sandbox capabilities.
- **Verification strategy:** Structural family-schema validation, semantic precondition/operation checks, round-trip native-content tests, provenance-retention and edit-diagnostic tests, synthetic execution/trace with fixture provenance labels; no original-runtime equivalence claim.
- **Outstanding assumptions:** A-R5-02; all materially needed converted constructs can be represented in editable family-aware models or explicitly marked unknowns; family semantics can be validated without machine encodings.
- **Deferred implementation decisions:** Family semantic schemas/operation catalogs, unknown-construct/opaque policy, canonical textual/serialization format, round-trip normalization, source-map depth, editing rules and UI representation.
- **Owner authorization status:** Accepted — owner authorized 2026-12-31 (D3.3 option 1, conceptual architecture direction only). All documented qualifications and deferred decisions retained; no implementation, format, API, prototype or R6 authorization. See [R5-owner-decisions.md](R5-owner-decisions.md) D3.3.

### ADR-R5-011 — Authoring environment and editor architecture

- **Status:** Accepted — owner authorized 2026-12-31 (Group D3). D3.4 option 1, conceptual architecture direction only; all documented qualifications and deferred decisions retained; no implementation, format, API, prototype or R6 authorization.
- **Decision subject:** Hybrid shared authoring core/libraries, headless validation/tools and replaceable editor front end; broad authoring capabilities without committing UI framework, language or file format.
- **Relevant requirements:** REQ-R5-029, REQ-R5-030, REQ-R5-031, REQ-R5-032.
- **Evidence and basis:** Accepted ADR-R4-001 (headless/responsibility boundaries), ADR-R4-003 (semantic state), ADR-R4-004 (editable semantic content), ADR-R4-011 (content boundary) and ADR-R4-014 (deterministic validation/trace); Domain H; owner R5 authorization. Editor development is not authorized; no UI/format choice made.
- **Dependencies on accepted R4 ADRs:** ADR-R4-001, ADR-R4-003, ADR-R4-004, ADR-R4-011, ADR-R4-014.
- **Viable alternatives and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| H1 Hybrid: shared authoring core/libraries + headless tools/validation + replaceable editor front end (recommended) | One content model for editor/tools/engine; headless automation/validation; UI evolves independently; supports external tools | Requires clean authoring-core boundary/internal model; UI work deferred |
| H2 Monolithic separate desktop editor owning all logic | Clear product surface | Duplicates content/validation/simulation logic; hard headless automation; divergence from runtime risk |
| H3 Integrated in-engine editor only | Reuses running engine/preview | Couples UI to runtime; weak batch/source-control workflows; harder external tooling |
| H4 Plain-text files + external tools only, no authoring architecture | Minimal upfront work | No coherent validation/undo/inspection/migration model; duplicates logic; poor accessibility for complex content |

- **Recommendation (provisional):** H1. Define authoring as a separate concern over shared authoring libraries/services using the same content model, resolver, validation and deterministic simulation as runtime. A future editor is a replaceable front end; headless validation/import/export/preview are first-class. Capabilities cover projects/content sets, maps/tilesets/collision/traversal, characters/animation, items/equipment/abilities, encounters/enemy behavior, events/scripts, dialogue/localization, scenes/cinematics, audio, gameplay profiles, dependencies/overlays, validation/diagnostics and debugging/simulation inspection. Editing uses transactional command/undo-redo, autosave/recovery, explicit validation and source-control-friendly human-readable content; import/export/external editing/interoperability and extensible tooling are supported. Preview uses the same headless deterministic path, no privileged content semantics. Accessibility and keyboard/mouse usability are requirements. No UI framework, final layout, implementation language, file format or editor implementation is chosen or authorized.
- **Advantages and disadvantages:** Shared semantics across editing/preview/runtime and testable headless workflows. Costs: authoring-core API/boundary and UI/tooling design deferred; significant future implementation effort.
- **Original-content fidelity implications:** Editing/inspecting converted content uses the same family-aware semantic validation and provenance; no editor-only shortcut changes original semantics; preview is synthetic/modeled evidence, not original runtime verification.
- **Authored-content and total-conversion implications:** Campaigns/mods are first-class projects with dependencies/overlays, standalone validation and export; no CT-specific editor assumptions.
- **Security and determinism implications:** Editor operates on untrusted content through validated boundaries; no capability bypass in preview; deterministic preview; undo/autosave safety; external tooling uses declared interfaces, not privileged hooks.
- **Verification strategy:** Authoring-core structural/semantic validation tests, transactional undo/redo/autosave recovery checks, headless preview determinism and same-semantics tests, import/export round-trip native-content checks, dependency/overlay diagnostics. No editor implementation or UI test in R5.
- **Outstanding assumptions:** A-R5-02, A-R5-08; authoring core can be shared without committing to a UI framework/serialization format; headless simulation is sufficient for preview/validation semantics.
- **Deferred implementation decisions:** Editor framework/layout/language, process/plugin architecture, authoring-core API, preview/debug protocol, canonical text/content format, undo granularity, asset import pipeline, accessibility details and extension API. Editor development is unauthorized.
- **Owner authorization status:** Accepted — owner authorized 2026-12-31 (D3.4 option 1, conceptual architecture direction only). All documented qualifications and deferred decisions retained; no implementation, format, API, prototype or R6 authorization. See [R5-owner-decisions.md](R5-owner-decisions.md) D3.4.

### ADR-R5-012 — Gameplay rules, profiles and engine-service boundaries

- **Status:** Accepted — owner authorized 2026-12-31 (Group D4). D4.1 option 1, conceptual architecture direction only; qualification A retained; all documented qualifications and deferred decisions retained; no implementation, format, API, prototype or R6 authorization.
- **Decision subject:** Five-way separation of engine services, replaceable gameplay rules, content-defined behavior, original-profile compatibility policies and future engine-extension capabilities, retained; dynamically scalable capacities and meaningful author-level rules extensibility (native reusable providers, declarative definitions, sandboxed Luau rules or combinations) without C++ engine forks; native-versus-Luau boundary deferred; no universal CT combat schema.
- **Relevant requirements:** REQ-R5-021, REQ-R5-022, REQ-R5-023, REQ-R5-024.
- **Evidence and basis:** Accepted ADR-R4-008 (battle simulation/rules core, event interface to presentation, content/profile data), ADR-R4-002/003 (deterministic clock/state), ADR-R4-011 (content boundary), ADR-R4-013 (provider seams); Domain F; project goal of substantially different authored gameplay; owner qualification A (2026-12-31) and governing engine mandate (Chrono Trigger is the fidelity baseline, not the capability ceiling). Qualification A reinforces accepted ADR-R4-008/011/013 provider and content/profile boundaries and creates no material conflict with R4. Derived R5 design, not recovered CT capability.
- **Dependencies on accepted R4 ADRs:** ADR-R4-002, ADR-R4-003, ADR-R4-008, ADR-R4-011, ADR-R4-013.
- **Viable alternatives and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| F1 Engine services + replaceable gameplay providers (native reusable providers, declarative definitions, sandboxed Luau rules and combinations) + content-defined behavior + declared extension hooks; CT profile is one implementation (recommended) | Supports CT fidelity and very different authored games; avoids universal schema; keeps trusted deterministic core; ordinary extensions need no C++ fork; dynamically scalable capacities | More upfront separation/hook design; provider interfaces, native-versus-Luau boundary and capacity budgets deferred; custom rules validation needed |
| F2 One universal flexible combat/rules schema | Common tooling/editor model | Leaks CT assumptions or becomes a programming language; hard validation; limits novel mechanics |
| F3 Fixed CT battle engine with tunable parameter tables | Direct CT fidelity; simpler | Authored games cannot change fundamental rules; original limits leak; fails general engine goal |
| F4 Content scripts own the full battle loop/scheduling | Maximum flexibility | Moves deterministic clock/scheduling/state into untrusted content; harder verification/security; duplicates engine services; risks unequal content classes |

- **Recommendation (provisional):** F1, with owner Qualification A (2026-12-31). Retain the five-way separation. Engine services own deterministic timing/scheduling phases, state, identity, event/continuation execution, content resolution, validation, persistence and presentation/audio event transport. Replaceable gameplay rules are profile/provider definitions layered on those services and may use native reusable providers, declarative definitions, sandboxed Luau-authored rules or combinations; they define or vary attributes, progression/experience, equipment/inventory, abilities/status effects, damage/healing/combat calculations, target selection, party composition/participants, encounter construction, action scheduling/turn policies, enemy decision-making, movement/traversal, victory/defeat/rewards and campaign-specific mechanics. Ordinary gameplay innovation within the declared JRPG capability scope must not require modifying or recompiling the C++ engine; extensibility is not reduced to configuring predefined CT formulas or a fixed CT schema. Content definitions/scripts express specific characters, items, techniques, enemies, encounters, maps and campaign behavior. Original compatibility policies (including observable caps/quirks) belong to the original profile/content, never engine-wide limits or capacity. Authored content uses dynamically scalable capacities subject to justified modern engineering, safety, performance and resource constraints and does not inherit original limits on playable characters, active party members, battle participants, enemy types, items/equipment, abilities/techniques, status effects, maps/world regions, event objects, script instances, campaign progression or presentation/audio resources; any necessary engine-wide limit requires an independent modern justification, and original-profile policy is distinct from engine capacity/resource-budget policy. No arbitrary replacement capacity limits are selected. The native-versus-Luau rules boundary remains an explicit deferred architectural decision whose eventual resolution must preserve meaningful author-level gameplay extensibility. The project does not promise every conceivable mechanic without new native capability; new engine primitives are explicit future extensions for owner authorization, not hidden in profiles. No final rules-provider API, combat schema, Luau interface or implementation is authorized.
- **Advantages and disadvantages:** Generality without forcing one combat schema, meaningful author-level variation without engine recompilation, dynamically scalable capacities and preserved deterministic host services. Costs: rules/provider boundary, hook granularity, native-versus-Luau boundary, capacity/resource-budget justification, validation and trusted/native-versus-script rules split need later design.
- **Original-content fidelity implications:** Original profile preserves recovered rules/quirks/limits where observable; observable original caps remain profile-scoped compatibility policies, not engine capacities; engine hardcoding minimized; no silent correction. Original battle/timing/state behavior remains governed by accepted ADR-R4-002/003/008.
- **Authored-content and total-conversion implications:** Authored campaigns can define different attribute, progression, equipment/inventory, ability/status, combat, targeting, party, encounter, scheduling, enemy, movement, victory/reward and campaign rules through native providers, declarative definitions, sandboxed Luau or combinations; dynamically scalable capacities subject to justified modern constraints let authored content exceed original counts without inheriting original limits; ordinary extensions within the declared JRPG scope need no C++ fork; not every conceivable mechanic is promised (new primitives require future native development and owner authorization); no CT characters, formulas or caps required.
- **Security and determinism implications:** Trusted host services remain deterministic and privileged; owner Qualification A retains deterministic simulation, domain-owned semantic state, host-mediated scheduling and continuations, capability-scoped script access, explicit RNG ownership, resource and execution budgets, validation/diagnostics, failure isolation, reproducible content resolution and mod-aware persistence. Untrusted rule/content hooks are capability-scoped/budgeted; rules validation rejects nondeterministic contracts. No universal script-controlled scheduling loop; security/determinism is not weakened for flexibility.
- **Verification strategy:** Rules-contract structural/semantic validation, deterministic scheduling/formula/profile tests under synthetic content, capability/budget tests for rule hooks, capacity-policy distinction checks (original-profile policy versus engine capacity/resource budget), provider-form and profile-difference tests against modeled expectations. No original-game equivalence claim.
- **Outstanding assumptions:** A-R5-03; engine service boundaries can be defined independently of rule policies; most authored gameplay fits profile/provider layers without new engine primitives; the native-versus-Luau boundary can be resolved later without losing meaningful author-level extensibility.
- **Deferred implementation decisions:** Rule-provider interfaces, scheduling-policy boundary, participant/targeting/status/encounter/movement contracts, the explicit native-versus-Luau rules boundary/decision, capacity/resource-budget policy and justified numbers, validation schemas, hook catalog and future engine-extension process. No final API, combat schema or Luau interface is authorized.
- **Owner authorization status:** Accepted — owner authorized 2026-12-31 (D4.1 option 1, conceptual architecture direction only; qualification A retained). All documented qualifications and deferred decisions retained; no implementation, format, API, prototype or R6 authorization. See [R5-owner-decisions.md](R5-owner-decisions.md) D4.1.

### ADR-R5-013 — Original campaigns and total conversions

- **Status:** Accepted — owner authorized 2026-12-31 (Group D4). D4.2 option 1, conceptual architecture direction only; all documented qualifications and deferred decisions retained; no implementation, format, API, prototype or R6 authorization.
- **Decision subject:** Campaigns as first-class content sets/profiles with independent identity, bootstrap, profile, resources, launch and saves; Chrono Trigger is one optional content set.
- **Relevant requirements:** REQ-R5-025, REQ-R5-026, REQ-R5-027, REQ-R5-028.
- **Evidence and basis:** Project goal (general-purpose engine; CT as one content set); accepted ADR-R4-001, R4-004, R4-005, R4-007–011 and R4-013; Domain G; owner R5 authorization. New R5 derived campaign capabilities, with R4 gaps stated explicitly; not recovered CT behavior.
- **Dependencies on accepted R4 ADRs:** ADR-R4-001, ADR-R4-004, ADR-R4-005, ADR-R4-007, ADR-R4-008, ADR-R4-009, ADR-R4-010, ADR-R4-011, ADR-R4-012, ADR-R4-013.
- **Viable alternatives and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| G1 Campaign as first-class content set/profile/bundle with own namespace, bootstrap state, rules profile, resources, launch entry; CT content optional peer (recommended) | True ROM-independent authoring; isolation/direct distribution; uniform ecosystem | Requires campaign bootstrap/selection/profile contracts not finalized in R4; gaps flagged |
| G2 Total conversion as mod over required CT base | Reuses base definitions for CT-adjacent mods | Violates no-ROM/no-original-dependency requirement; inherits IDs/limits; fragile removal |
| G3 Engine fork or campaign-specific build | Short-term freedom | Fragmentation/maintenance; contradicts general-purpose engine goal |
| G4 One global default campaign namespace | Simple startup | Collisions; cannot isolate campaigns/mods/saves or distribute standalone games |

- **Recommendation (provisional):** G1. A campaign is a first-class content set/profile with namespace, identity/version, initialization record (starting characters/party/state/flags), rules profile, world/maps, story/event graph, scenes/endings, localization bundles, presentation/audio resources and launch metadata. It requires no CT ROM/assets/character defs/maps/encounters/story/IDs/cartridge or memory limits. Converted CT content is a peer content set/campaign option under the original profile. Launch resolves an explicit campaign profile and creates campaign-scoped state; no hidden default CT content root. Saves include campaign/profile identity and are isolated by campaign. Campaigns may mix converted and authored content when declared; standalone distribution uses the package/profile model (ADR-R5-005/006). Campaign bootstrap/selection, profile registry and story/progression model are **new R5 proposals/gaps beyond accepted R4**, not silent expansion.
- **Advantages and disadvantages:** Delivers standalone authored games without CT dependencies and keeps CT as one content set. Costs: new campaign lifecycle/bootstrap/registry design and distribution workflows deferred.
- **Original-content fidelity implications:** Original CT campaign is one content set/profile preserving original behavior; no engine-level CT assumption; authored campaigns cannot accidentally inherit original limits/IDs.
- **Authored-content and total-conversion implications:** Directly enables original games, custom rules/scenes/endings/localization/presentation/audio and campaign selection/launch with independent saves and distribution.
- **Security and determinism implications:** Campaign content/packages are untrusted; launch/profile resolution validated and deterministic; campaign isolation prevents cross-campaign save/state access; no implicit CT dependency or privileged profile.
- **Verification strategy:** Structural campaign/profile validation, zero-CT-reference resolution tests, synthetic standalone launch/progression/save-isolation tests, mixed converted/authored campaign tests, dependency/conflict checks. Structural/synthetic evidence only.
- **Outstanding assumptions:** A-R5-06; a campaign can be represented as a content-set/profile without engine forks; R4 seams suffice once new bootstrap/selection/profile contracts are added.
- **Deferred implementation decisions:** Campaign manifest/bootstrap/selection/profile registry, campaign-specific mechanics hooks, story/progression schema, ending/credits conventions, launch UI/workflow, save compatibility across campaign versions and standalone distribution format.
- **Owner authorization status:** Accepted — owner authorized 2026-12-31 (D4.2 option 1, conceptual architecture direction only). All documented qualifications and deferred decisions retained; no implementation, format, API, prototype or R6 authorization. See [R5-owner-decisions.md](R5-owner-decisions.md) D4.2.

### ADR-R5-014 — Mod-aware persistence and migration

- **Status:** Accepted — owner authorized 2026-12-31 (Group D4). D4.3 option 1, conceptual architecture direction only; all documented qualifications and deferred decisions retained; no implementation, format, API, prototype or R6 authorization.
- **Decision subject:** Namespaced, versioned mod/campaign state with explicit migrations, declared compatibility ranges, strict validation, atomic commit and diagnostic recovery; no silent state loss.
- **Relevant requirements:** REQ-R5-033, REQ-R5-034, REQ-R5-035, REQ-R5-036.
- **Evidence and basis:** Accepted ADR-R4-012 (versioned semantic snapshot, validation, migrations, content and mod references, atomic slots), ADR-R4-003 (domain-owned state/handovers), ADR-R4-013 (provider seams); Domain I; owner R5 authorization. Extends R4-012 conceptually; original-save import deferred.
- **Dependencies on accepted R4 ADRs:** ADR-R4-003, ADR-R4-012, ADR-R4-013.
- **Viable alternatives and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| I1 Strict validation + explicit ordered migrations + declared compatibility ranges + namespaced state + refusal/recovery (recommended) | Protects user state; auditable/deterministic; supports updates/removal with explicit policy; matches R4-012 | Requires migration discipline/authoring; not transparent on incompatible content |
| I2 Best-effort load, drop unknown/missing state | Never blocks loading | Silent state loss/corruption; hides incompatibility; violates project requirement |
| I3 Single un-namespaced mod extension blob | Simple save extension | Collisions/ownership ambiguity; independent mods interfere; migration/versioning hard |
| I4 Restart/re-save on any content change | Simple invariant | Unacceptable progress loss; poor mod lifecycle; does not solve migration |

- **Recommendation (provisional):** I1. Extend ADR-R4-012: saves are versioned semantic snapshots with campaign identity, rules/content profile, resolved content-set references (identities, versions, integrity/profile), engine/save schema version and ordered state sections. Each content set/mod owns namespaced state with declared section schema version and validation; absent section means no declared state, never permission to drop present state. Validate references/versions before commit/load; campaign isolation mandatory. Compatibility combines strict validation, declared compatibility ranges and explicit ordered migrations owned by the state owner/trusted host; apply deterministically only after precondition/chain validation, validate result, commit atomically to a new slot/version. Missing/incompatible/renamed/removed content produces diagnostics and explicit migration/disposition or refusal, never silent deletion; aliases resolve renames. Mod install/update/removal/downgrade during a campaign is an explicit profile transition with reported dependency/migration consequences; no silent hot profile change. Deterministic restore includes declared RNG/state plus host reconstruction of transient state (R4-003). Original-save import stays deferred. Formats/tools deferred.
- **Advantages and disadvantages:** Protects user state and supports mod lifecycle with auditability. Costs: migration ownership/authoring burden, compatibility-range model and recovery UX deferred.
- **Original-content fidelity implications:** Original-profile saves retain semantic state preservation; native save format remains semantic, not SRAM layout; original-save import not implied.
- **Authored-content and total-conversion implications:** Campaigns/mods own namespaced state and migrations; standalone campaign saves isolated; mixed campaigns reference all contributing sets explicitly.
- **Security and determinism implications:** Untrusted state/migrations are validated/bounded and cannot touch other namespaces/campaigns; deterministic transforms and atomic commit; failure leaves prior save intact; no silent loss/corruption.
- **Verification strategy:** Structural save/section/reference validation, semantic migration-chain/compatibility tests, missing/incompatible/renamed/removed-content diagnostics, atomic interruption tests, synthetic save/migration/restore determinism and campaign-isolation tests.
- **Outstanding assumptions:** A-R5-07; content sets can supply or delegate migrations reliably; compatibility ranges express supported version transitions; atomic persistence primitives are available later.
- **Deferred implementation decisions:** Save schema/format, migration definition language/ownership, compatibility-range syntax, removal/rename policy, rollback/backup policy, diagnostic/recovery tooling and original-save import (deferred unless separately authorized).
- **Owner authorization status:** Accepted — owner authorized 2026-12-31 (D4.3 option 1, conceptual architecture direction only). All documented qualifications and deferred decisions retained; no implementation, format, API, prototype or R6 authorization. See [R5-owner-decisions.md](R5-owner-decisions.md) D4.3.

### ADR-R5-015 — Presentation, audio and localization extensibility

- **Status:** Accepted — owner authorized 2026-12-31 (Group D4). D4.4 option 1, conceptual architecture direction only; qualification B retained; all documented qualifications and deferred decisions retained; no implementation, format, API, prototype or R6 authorization.
- **Decision subject:** Logical, content-scoped presentation, audio and localization resources with backend-neutral providers, modern logical capabilities beyond original hardware, explicit capability negotiation (core/standardized/optional/content-required/fallback/refusal) and no premature backend/shader/effects/audio-engine/format choice.
- **Relevant requirements:** REQ-R5-037, REQ-R5-038, REQ-R5-039, REQ-R5-040.
- **Evidence and basis:** Accepted ADR-R4-007 (menu/world/help text semantics over shared formatting/glyph/locale), ADR-R4-009 (backend-neutral 2D presentation contract; backend deferred), ADR-R4-010 (audio cue/policy/backend/resource separation; sequence-capable; fidelity conditional), ADR-R4-013 (provider seams); Domain J; owner R5 authorization; owner qualification B (2026-12-31) and governing engine mandate. Qualification B reinforces accepted ADR-R4-009/010 and explicitly prevents backend neutrality from becoming a lowest-common-denominator restriction; no material conflict with R4. Derived R5 design; preserves R4-009/010.
- **Dependencies on accepted R4 ADRs:** ADR-R4-007, ADR-R4-009, ADR-R4-010, ADR-R4-013.
- **Viable alternatives and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| J1 Logical presentation/audio/localization definitions + provider-neutral contracts + declared capability negotiation permitting modern capabilities beyond SNES (recommended) | Backend-independent authored content; can exceed original capabilities; supports mods/campaigns/localization; matches R4-009/010; explicit validation/fallback/refusal | Needs capability/layout/effect vocabulary, declaration syntax and fallback rules; backend feasibility unproven without prototypes |
| J2 Fixed engine resource types/layouts approximating original hardware | Direct CT path | Limits authored content/UI/effects; leaks old constraints; poor extensibility |
| J3 Content directly loads backend assets/APIs | Few abstractions | Couples content to backend; breaks portability/modularity; unsafe/unverifiable |
| J4 One global visual/audio/localization policy | Simple | Campaigns/mods cannot vary policies safely; conflicts with composition/campaign identity |
| J5 Backend-neutral contract restricted to the lowest common capability subset every backend can implement | Simple uniform contract; broad backend support | Prohibits advanced capabilities merely because a simpler backend lacks them; blocks modern authored presentation; turns neutrality into a capability ceiling |

- **Recommendation (provisional):** J1, with owner Qualification B (2026-12-31). Retain ADR-R4-009's backend-neutral logical presentation direction and ADR-R4-010's qualified audio direction, but make backend neutrality non-limiting. Content declares logical visual resources, animation definitions, presentation effects, UI resources/layouts, font/glyph resources, dialogue/localization bundles, music/SFX, audio cues with synchronization metadata and campaign presentation policies. The model permits modern presentation capabilities beyond SNES limits, conceptually including high-resolution rendering, widescreen and configurable aspect ratios, full-color resources, resolution-independent UI and text, additional visual layers, flexible animation systems, advanced blending and masking, programmable visual effects, 2D-appropriate dynamic lighting, particle effects, richer scene transitions, modern camera behavior, higher-resolution assets, independently paced presentation, and modern audio resources and playback capabilities; these examples are not a final feature list or implementation authorization. Original palette behavior, screen effects, layering semantics and other observable presentation characteristics remain supported where required by the original content profile without defining the engine maximum. Capability negotiation distinguishes core engine-required, additional standardized, optional provider-supported, content-required, explicitly permitted fallback and unsupported capabilities requiring diagnostics or refusal to load; it provides predictable validation/diagnostics, does not require every backend to implement every advanced capability identically, and does not prohibit advanced capabilities merely because a simpler backend lacks them. Authored campaigns/mods can declare modern requirements; fallback is explicit and permitted by applicable content/presentation policy, never silent degradation as a universal default. Backend-specific handles, APIs and hardware state are not exposed as the ordinary authoring interface. Localization stays separable from content logic and moddable (message keys, locale bundles, formatting/glyph services; distinct menu/world/help semantics where a profile uses them). Audio preserves ADR-R4-010's cue/policy/backend/resource separation and sequence-capable model. Policies are campaign/mod-scoped and composable. R5 does not select SDL_Renderer versus SDL_GPU, a final rendering backend, a shader language or interface, a final effects architecture, an audio engine, an original-music playback representation, final visual or audio resource formats, a capability declaration syntax or a final fallback policy, and authorizes no rendering/audio/runtime prototype.
- **Advantages and disadvantages:** Flexible authored presentation/localization/audio beyond SNES limits without backend lock-in or lowest-common-denominator restriction; predictable validation and explicit fallback/refusal. Costs: capability vocabulary/declaration syntax, layout/effect/font/cue schemas, fallback policy and capacity negotiation deferred; backend feasibility needs future authorized prototypes.
- **Original-content fidelity implications:** Original profile declares original-like presentation/audio/localization policies through the same logical model, retaining palette behavior, screen effects, layering semantics and other observable presentation characteristics where required; R4-009 backend neutrality and R4-010 audio qualification preserved; original characteristics do not define the engine maximum; no original visual/audio equivalence claim.
- **Authored-content and total-conversion implications:** Campaigns/mods can replace/extend all listed resources, declare modern presentation requirements (high resolution, widescreen/aspect ratios, full color, resolution-independent UI/text, extra layers, flexible animation, blending/masking, programmable effects, 2D-appropriate lighting, particles, richer transitions, modern camera behavior, higher-resolution assets, independently paced presentation, modern audio), define campaign-specific policies and select permitted fallback or require diagnostics/refusal; no CT asset/resolution/audio-format dependency.
- **Security and determinism implications:** Untrusted resources/fonts/audio parsed/validated with limits before use; providers mediate access; no backend-specific handles/APIs/hardware state in the ordinary authoring interface; presentation cannot affect simulation outcomes; capability negotiation, permitted fallback and unsupported-capability refusal are deterministic and diagnosable; silent degradation is not a universal default.
- **Verification strategy:** Structural resource/capability/localization validation, semantic layout/animation/cue/policy checks, capability-negotiation tests for core/standardized/optional/content-required requirements with explicit fallback or diagnostics/refusal, synthetic presentation/audio-event contract tests, localization coverage/format checks. Backend/audio fidelity verification blocked/deferred; no prototype authorized.
- **Outstanding assumptions:** A-R5-08; capabilities can be expressed and negotiated logically across future backends without exposing backend handles; providers can report capabilities and permitted fallback deterministically.
- **Deferred implementation decisions:** Capability vocabulary and declaration syntax, effect/layout contract, font/glyph pipeline, audio cue/sync schema, localization format, final fallback policy, SDL_Renderer versus SDL_GPU, final rendering backend, shader language/interface, final effects architecture, audio engine, original-music playback representation, final visual/audio resource formats, prototypes and original-music fidelity. No backend, shader, audio engine, format or prototype is selected or authorized.
- **Owner authorization status:** Accepted — owner authorized 2026-12-31 (D4.4 option 1, conceptual architecture direction only; qualification B retained). All documented qualifications and deferred decisions retained; no implementation, format, API, prototype or R6 authorization. See [R5-owner-decisions.md](R5-owner-decisions.md) D4.4.

### ADR-R5-016 — Modding verification and compatibility testing

- **Status:** Accepted — owner authorized 2026-12-31 (Group D5). D5.1 option 1, conceptual architecture direction only; all documented qualifications and deferred decisions retained; no implementation, harness, format, API, prototype or R6 authorization.
- **Decision subject:** Layered structural, semantic, synthetic-execution, compatibility/security and future independently observed runtime verification built on ADR-R4-014.
- **Relevant requirements:** REQ-R5-045, REQ-R5-046, REQ-R5-047, REQ-R5-048.
- **Evidence and basis:** Accepted ADR-R4-014 (deterministic headless simulation, trace/snapshot/replay hooks, content validation, provenance-tagged golden fixtures, synthetic authored-content tests), R4-002/003/011–013; Domain L; owner R5 authorization. No production harness/runtime prototype is authorized.
- **Dependencies on accepted R4 ADRs:** ADR-R4-002, ADR-R4-003, ADR-R4-011, ADR-R4-012, ADR-R4-013, ADR-R4-014.
- **Viable alternatives and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| L1 Layered verification: structural validation → semantic validation → synthetic execution → compatibility/security suites → future independently observed runtime/differential evidence (recommended) | Matches R4-014; catches defects cheaply; works under current authorization; separates evidence classes; supports mods/campaigns | Cannot prove unobserved original behavior; needs fixture/provenance discipline and future runtime authorization for fidelity evidence |
| L2 Only structural schema validation | Cheap; catches malformed data | Misses semantic conflicts, dependency/override bugs, capability escapes, migration errors, runtime scheduling interactions |
| L3 Only end-to-end synthetic game runs | High-level confidence | Slow/fragile diagnosis; weak negative/malformed security coverage; still not original-runtime evidence |
| L4 Infer compatibility/equivalence from static analysis/provenance | No execution needed | Unsupported claim; misses dynamic composition/migration/script failures; violates evidence discipline |

- **Recommendation (provisional):** L1. Extend ADR-R4-014 with provenance-tagged verification layers: structural validation (manifests, identities/references, collisions, dependency constraints/cycles, resource schema/path/size safety, save/section schema, provenance presence); semantic validation (family/operation validity, extension/patch preconditions, overlay conflict rules, capability declarations, rules-profile contracts, migration chains, resolution/trace invariants); synthetic execution (deterministic headless authored/mixed/total-conversion campaigns and mods under profiles, tracing resolved content, dependency selection, overlay results, script dispatch/waits/RNG/state/budgets/failure isolation, save/migration/restore, checking expected effects from provenance-labelled synthetic or recovered-semantics fixtures); compatibility/security suites (cross-version profiles, mod interactions, missing/incompatible content, capability negative tests, malformed/traversal/oversized/impersonation inputs, deterministic failure/recovery); future independently observed runtime/differential evidence seams (blocked under current authorization). Fixture metadata must distinguish structural, semantic, synthetic, recovered-expectation and runtime classes. Synthetic fixtures/static analysis cannot claim original-game equivalence. No harness, runtime prototype or implementation is authorized.
- **Advantages and disadvantages:** Clear evidence boundaries and layered defect detection; prepares future runtime evidence. Costs: validation rule catalogs, fixture metadata and harness design deferred; original fidelity remains unproven.
- **Original-content fidelity implications:** Original-content mods can be checked against modeled expectations; regressions against recovered semantics detectable only within modeled scope; no original-runtime/visual/audio/JP equivalence claim.
- **Authored-content and total-conversion implications:** Standalone authored/mixed campaigns are validated and synthetically exercised through the same resolved-content pipeline with no CT dependency; cross-mod/version/migration/security suites apply uniformly.
- **Security and determinism implications:** Includes capability-enforcement, sandbox-isolation, budget-exhaustion, malformed-package, traversal/impersonation and deterministic-failure negative tests; fixtures deterministic/provenance-tagged; no security claim beyond tested boundaries.
- **Verification strategy:** Structural and semantic validators with diagnostics; synthetic headless profiles/campaigns/mods with trace/snapshot/replay hooks; capability/budget/migration/security negative suites; deterministic reproducibility checks; future runtime evidence seams explicitly blocked. R5 validator checks are research-integrity tooling, not production harness.
- **Outstanding assumptions:** A-R5-01, A-R5-02, A-R5-03, A-R5-05, A-R5-07; synthetic fixtures can exercise declared content/profile contracts; fixture provenance can distinguish evidence classes.
- **Deferred implementation decisions:** Validation rule catalogs, fixture provenance format, test harness design, capability negative-test suite, cross-version matrix policy, migration fixture rules, runtime/differential capture authorization and implementation.
- **Owner authorization status:** Accepted — owner authorized 2026-12-31 (D5.1 option 1, conceptual architecture direction only). All documented qualifications and deferred decisions retained; no implementation, harness, format, API, prototype or R6 authorization. See [R5-owner-decisions.md](R5-owner-decisions.md) D5.1.

## 2. Owner decision groups (D1–D5 decided — owner decision process complete)

The 16 ADRs are grouped into five coherent owner decision groups. Groups keep
independently consequential choices as separate sub-decisions (D1.1–D1.4,
D2.1–D2.3, D3.1–D3.4, D4.1–D4.4, D5.1). Decision Groups D1 (ADR-R5-001–004),
D2 (ADR-R5-005–007), D3 (ADR-R5-008–011), D4 (ADR-R5-012–015) and D5
(ADR-R5-016) were decided on 2026-12-31: all sub-decisions option 1 accepted as
conceptual directions. No ADR remains proposed. Detailed briefs and alternatives are in
[R5-owner-decisions.md](R5-owner-decisions.md). Each ADR has its own status and
is decided separately; accepting one group or sub-decision must not
automatically accept another.

| Group | ADRs / topics | Consequential choices for owner |
|---|---|---|
| **D1 — Content identity, provenance and composition** (decided 2026-12-31 — D1.1–D1.4 option 1 accepted) | ADR-R5-001, ADR-R5-002, ADR-R5-003, ADR-R5-004 | D1.1 scoped semantic IDs and resolution; D1.2 conversion provenance/original traceability; D1.3 explicit dependency-aware composition/conflict rules; D1.4 immutable resolved-content trace/reproducibility. |
| **D2 — Packaging, dependencies and trust** (decided 2026-12-31 — D2.1–D2.3 option 1 accepted) | ADR-R5-005, ADR-R5-006, ADR-R5-007 | D2.1 logical package/manifest model across local development and distributed artifacts; D2.2 deterministic dependency resolution, profiles and lifecycle; D2.3 untrusted-content trust boundary, safe ingestion and mandatory engine protections. |
| **D3 — Scripting, editable content and authoring** (decided 2026-12-31 — D3.1–D3.4 option 1 accepted) | ADR-R5-008, ADR-R5-009, ADR-R5-010, ADR-R5-011 | D3.1 host-owned capability-scoped Luau contexts and actor-scoped execution; D3.2 sandbox isolation, budgets and mediated cross-mod interfaces; D3.3 editable family-aware converted semantic content and shared authoring semantics; D3.4 hybrid shared authoring core/headless tools/editor architecture (no UI/format choice). |
| **D4 — Rules, campaigns, persistence and presentation** (decided 2026-12-31 — D4.1–D4.4 option 1 accepted) | ADR-R5-012, ADR-R5-013, ADR-R5-014, ADR-R5-015 | D4.1 engine services vs replaceable rules/providers with dynamically scalable capacities and meaningful author-level rules extensibility without C++ forks (native-versus-Luau boundary deferred) and no universal combat schema; D4.2 first-class original campaigns/total conversions and explicitly flagged R4 gaps; D4.3 namespaced mod-aware persistence, explicit migrations and no silent loss; D4.4 logical presentation/audio/localization extension with modern capabilities, explicit capability negotiation/fallback/refusal and no lowest-common-denominator restriction, preserving R4-009/010. |
| **D5 — Modding verification and validation** (decided 2026-12-31 — D5.1 option 1 accepted) | ADR-R5-016 | D5.1 layered structural/semantic/synthetic/compatibility-security verification building on ADR-R4-014, with future runtime evidence blocked. |

## 3. Register status summary

- **16 ADRs**: **all 16 accepted as conceptual directions; 0 proposed / pending owner authorization**. ADR-R5-001–004 (Group D1, D1.1–D1.4 option 1), ADR-R5-005–007 (Group D2, D2.1–D2.3 option 1), ADR-R5-008–011 (Group D3, D3.1–D3.4 option 1), ADR-R5-012–015 (Group D4, D4.1–D4.4 option 1) and ADR-R5-016 (Group D5, D5.1 option 1, all 2026-12-31) are accepted. The owner decision process is complete. No accepted ADR authorizes implementation or final formats.
- Each ADR traces to `REQ-R5-*` requirements, accepted R4 ADRs, evidence/basis, alternatives, provisional recommendation, advantages/disadvantages, original-content fidelity, authored/total-conversion, security/determinism, verification, assumptions, deferred implementation decisions and owner status.
- All 16 ADRs retain deferred implementation decisions: no production implementation, scaffolding, converter, editor, prototypes, final APIs, schemas, formats, mod package formats, security subsystem, harness, captures or R6 work is authorized. Qualification A leaves the native-versus-Luau rules boundary and capacity/resource-budget policy deferred; Qualification B leaves capability declaration syntax, fallback policy and all backend/shader/effects/audio/format choices deferred. Accepted D1 decisions leave syntax, namespace/visibility/alias rules, provenance schema, composition/patch vocabulary and resolved-graph format deferred. Accepted D2 decisions leave manifest/archive/profile formats, version/constraint syntax, solver policy, integrity/signature algorithms, threat model, capability/budget catalogs and distribution tooling deferred. Accepted D3 decisions leave Luau API/IR and sandbox implementation, capability and budget catalogs, family semantic schemas, canonical text/IR, authoring-core and editor API, UI framework/language/layout/format, preview/debug protocol and editor implementation deferred. Accepted D4 decisions leave rules-provider contracts and the native-versus-Luau rules boundary, capacity and resource-budget policy and justified numbers, campaign bootstrap/selection/registry and story/progression schema, save/migration formats and policies, capability vocabulary and declaration syntax and final fallback policy, layout/effect/font/cue schemas, SDL_Renderer versus SDL_GPU, final rendering backend, shader language/interface, effects architecture, audio engine, original-music playback representation and fidelity, visual and audio resource formats and prototypes deferred. Accepted D5.1 leaves validation rule catalogs, fixture provenance format, test harness design, capability and security negative suites, cross-version matrix, migration fixture rules, runtime and differential capture authorization and verification implementation deferred.
- Owner review status: complete in [R5-owner-decisions.md](R5-owner-decisions.md); D1–D5 decided on 2026-12-31 and 0 ADRs pending. All 16 accepted decisions are conceptual only and do not authorize implementation, formats/APIs, converter/editor construction, security subsystem implementation, test harness, backend/shader/audio-engine/prototype selection, captures or R6.

