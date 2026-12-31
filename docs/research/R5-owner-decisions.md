# R5 Owner Decision Review Preparation

| Field | Value |
|---|---|
| Status | **Prepared only.** The R5 owner decision process has not begun. No group has been presented and no R5 ADR is accepted. |
| ADR status | All 16 ADRs (ADR-R5-001–016) are **proposed — pending owner authorization**. No R5 ADR is accepted; no implementation or final format/API is authorized. |
| Presentation state | **None presented.** Decision groups D1–D5 are prepared here for a later owner process, subject to explicit owner review authorization. |
| Basis | R5 authorization (2026-12-31); [R5-research.md](R5-research.md), [R5-ADR-register.md](R5-ADR-register.md), accepted R4 architecture ADR-R4-001–014, R0–R4 records |

This record prepares five proposed owner decision groups for R5. The owner has
authorized R5 research and preparation of proposed groups, but has **not**
started the R5 owner decision process. Nothing here is presented for decision,
and no R5 ADR is accepted. If the owner later opens the process, each group can
be handled one at a time with the same alternatives as R4: accept the
recommendation, select another candidate, accept with qualifications, request
investigation, supply a custom decision, or defer. Acceptance of one conceptual
direction must never automatically accept another group or sub-decision, and
must never authorize implementation, final APIs/schemas/formats/package formats,
editor development, prototypes, captures, converter work or R6.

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
and closure disposition consistency. The validator now runs 487 checks (277
prior R3/R4 checks + 210 narrow R5 checks); the research-integrity suite has
100 tests (68 prior + 32 new R5 regression tests), all passing. The R5
closure audit records the exact observed results.

**Mechanically validated:** requirement IDs/classes/references; ADR IDs,
fields, REQ-R5 and ADR-R4 references; group/sub-decision membership; pending
status consistency across register, owner status table and ADR status lines;
domain and scenario tables; closure disposition and ADR coverage. **Manual
review remains required for:** semantic quality, correctness of derived
requirements, sufficiency of alternatives/risks/consequences, evidence labels,
and whether any recommendation implies unauthorized scope.

### 1.5 Owner review procedure (not started)

For each group when authorized: the owner may accept a recommendation, select
another candidate, qualify, request investigation, supply a custom decision or
defer. After any owner response, record the exact decision, preserve
qualifications, update ADR status, reconcile requirements/dependencies, commit
locally and only then present the next group. This preparation record does not
start that procedure and keeps every R5 ADR proposed/pending.

## 2. Decision status register

`pending owner review` here means the ADR remains proposed and no owner review
has begun. No row records a decision. Any future accepted row must record the
exact authorized decision and qualifications and match the ADR status.

| ADR | Group | Status | Owner decision |
|---|---|---|---|
| ADR-R5-001 | D1 | pending owner review | — |
| ADR-R5-002 | D1 | pending owner review | — |
| ADR-R5-003 | D1 | pending owner review | — |
| ADR-R5-004 | D1 | pending owner review | — |
| ADR-R5-005 | D2 | pending owner review | — |
| ADR-R5-006 | D2 | pending owner review | — |
| ADR-R5-007 | D2 | pending owner review | — |
| ADR-R5-008 | D3 | pending owner review | — |
| ADR-R5-009 | D3 | pending owner review | — |
| ADR-R5-010 | D3 | pending owner review | — |
| ADR-R5-011 | D3 | pending owner review | — |
| ADR-R5-012 | D4 | pending owner review | — |
| ADR-R5-013 | D4 | pending owner review | — |
| ADR-R5-014 | D4 | pending owner review | — |
| ADR-R5-015 | D4 | pending owner review | — |
| ADR-R5-016 | D5 | pending owner review | — |

## D1 — Content identity, provenance and composition

**Presentation status:** Prepared only — not presented; pending owner authorization. No decision is requested by this preparation record.

**Scope:** Four independently consequential directions for content identity and composition: D1.1 scoped semantic IDs and resolution, D1.2 provenance/original traceability, D1.3 composition/replacement/conflict handling, D1.4 resolved-content traceability/reproducibility.

**Affected ADRs:** ADR-R5-001 (D1.1), ADR-R5-002 (D1.2), ADR-R5-003 (D1.3), ADR-R5-004 (D1.4).

**Relevant R5 requirements:** REQ-R5-001–004, REQ-R5-008–012, REQ-R5-041.

**Accepted R4 inputs and constraints:** ADR-R4-003, ADR-R4-004, ADR-R4-011, ADR-R4-013, ADR-R4-014. Content identity is semantic, storage-independent and ROM-free; no original addresses/indices/converter section names become universal IDs; no implicit last-loaded-wins; no implementation or final format authorization.

### D1.1 — Scoped semantic content identities and resolution (ADR-R5-001)

**What accepting commits the project to:** stable typed semantic IDs owned by content sets and namespaces, resolved through declared dependencies/visibility, with collision/ambiguity/reference diagnostics and declared aliases, independent of storage or original cartridge layout.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | Typed namespaced semantic IDs owned by content sets + deterministic resolver (recommended) | Stable authored/converted identity; inspectable cross-set references; collision/reference diagnostics; storage and conversion freedom | Namespace governance, alias rules and syntax deferred |
| 2 | ROM addresses, numeric indices, converter section names or file paths as IDs | Familiar legacy mapping | Breaks authored content/renaming/storage changes; collisions; hardware-bound identity |
| 3 | Opaque UUIDs only | Rename-safe uniqueness | Poor diffs/inspectability; still needs namespaces/provenance; opaque conflicts |
| 4 | Flat unqualified names | Easy small projects | Global collisions/ambiguity; poor modularity |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must preserve stable semantic identity and ROM-free authoring |

**Recommended alternative and rationale:** Option 1 (ADR-R5-001). It separates logical identity from storage, lets independently authored content sets coexist, and keeps converted original mapping as traceable metadata rather than a public identity constraint. Exact syntax is not chosen.

**Significant risks:** namespace registration/discovery and alias precedence; cross-set reference validation complexity; unresolved questions Q-R5-01.

**Consequences:** *Original fidelity:* converted semantic IDs stay independent of cartridge addresses/indices; provenance carries mapping. *Authored/modding:* campaigns/mods define their own namespaces/IDs without original numeric limits. *Verification/security:* deterministic resolution, collision/impersonation diagnostics; no ambient lookup. *Deferred:* ID/namespace syntax, visibility, aliases, generated IDs, storage binding, resolver implementation.

### D1.2 — Conversion provenance and original content traceability (ADR-R5-002)

**What accepting commits the project to:** preserving provenance records for converted content as metadata linked to semantic IDs, separate from identity, with no required original mapping for authored content.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | Provenance metadata keyed by semantic ID (recommended) | Traceability to original source/evidence while IDs remain authored-independent; inspectable edit lineage | Record conventions/upkeep; schema deferred |
| 2 | Put original source address/offset in every ID | Direct source trace | Ties authored content to machine layout; breaks edits/renames |
| 3 | Drop provenance after conversion | Simplest payload | Loses evidence lineage, diagnostics and regression traceability |
| 4 | One opaque blob digest | Small metadata | Useless for item-level provenance/evidence mapping |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must keep provenance distinct from runtime behavior evidence |

**Recommended alternative and rationale:** Option 1 (ADR-R5-002). It preserves traceability without constraining authored content, and labels converted origin without claiming original execution.

**Significant risks:** provenance retention across edits; schema/churn; provenance must not be mistaken for runtime equivalence evidence.

**Consequences:** *Original fidelity:* audit trail to recovered evidence/static content; provenance is advisory metadata. *Authored/modding:* no original mappings required; optional attribution. *Verification/security:* provenance is untrusted content where user-supplied and parsed/validated with limits. *Deferred:* record schema, edit-history representation, converter metadata/evidence-reference syntax.

### D1.3 — Content composition, replacement and conflict resolution (ADR-R5-003)

**What accepting commits the project to:** explicit dependency-aware typed operations (add, replace, extend, patch, disable/remove, declared hooks) with conflict detection and explicit precedence; no universal last-loaded-wins.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | Explicit typed operations + dependency-aware resolution + declared conflicts/precedence (recommended) | Deterministic, inspectable composition; small edits and compatibility patches; no silent conflicts | Operation/extension-point vocabulary and patch model deferred |
| 2 | Whole-resource replacement only | Simple | Coarse/duplicating; weak conflict explanation; poor small-edit workflow |
| 3 | Last-loaded-wins overlay stack | Simple/familiar | Order-dependent, silent conflicts, non-reproducible; unfair independent mods |
| 4 | Unrestricted script/code replacement only | Expressive | Opaque/unsafe default; hard validation/conflict analysis |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must avoid arbitrary last-wins and preserve inspectability |

**Recommended alternative and rationale:** Option 1 (ADR-R5-003), combining explicit semantic operations with scoped sandboxed behavior hooks where targets declare composition points. Compatibility patches are first-class content sets; private definitions cannot be silently mutated; conditions are declared predicates only.

**Significant risks:** operation/extension-point vocabulary fragmentation; conflict-precedence complexity; conditional mods can hide intent if overused.

**Consequences:** *Original fidelity:* original content is a base set; edits are explicit and never silently correct original behavior. *Authored/modding:* same operations for adds/extends/overrides in campaigns/mods. *Verification/security:* deterministic conflict rejection, untrusted hooks bounded, validation before live state. *Deferred:* operation/extension catalog, patch language, precedence/diagnostics syntax, hook declarations.

### D1.4 — Resolved-content traceability and reproducibility (ADR-R5-004)

**What accepting commits the project to:** an immutable deterministic resolved-content graph per profile with per-node contributor/operation trace, reproducible from profile inputs and explainable to authors/tools/saves.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | Immutable resolved graph + per-node contributor/operation trace (recommended) | Reproducible, explainable, inspectable, supports validation/saves/debugging | Graph/trace model and ordering design; format deferred |
| 2 | Mutable in-place overlay, current value only | Simple memory model | Loses provenance/explanation/rollback/reproducibility |
| 3 | Log resolved file paths only | Cheap trace | Storage-specific paths; misses semantic contributors/owners/provenance |
| 4 | Re-resolve ad hoc at each use | No snapshot | Nondeterministic if inputs change; ambiguous saves/validation |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must keep resolution deterministic and inspectable |

**Recommended alternative and rationale:** Option 1 (ADR-R5-004). Pre-resolution into a reproducible graph makes composition, saves, diagnostics and tests deterministic and gives every final definition an ownership trail.

**Significant risks:** trace storage/serialization overhead; caching/invalidation design; requires complete declared inputs.

**Consequences:** *Original fidelity:* original profile resolves deterministically; no behavior change from tracing. *Authored/modding:* every campaign/mod profile gets identical resolution guarantees. *Verification/security:* deterministic order, immutable graph, trace diagnostics; trace does not grant privilege. *Deferred:* graph/trace format, hashing, caching, inspection tooling, save references.

### D1 — group summary, dependencies and deferred items

**Recommended combination:** D1.1 option 1 + D1.2 option 1 + D1.3 option 1 + D1.4 option 1. Each is a separate choice; selecting one does not accept the others.

**Significant disadvantages and risks across the group:** namespace/alias governance; operation/extension-point vocabulary; trace/graph representation; risk of over-engineering composition; syntax/formats deliberately deferred.

**Dependencies on other groups:** D1 follows accepted ADR-R4-003/004/011/013/014; D2 packaging/dependencies consumes D1 IDs/resolution; D3 scripting/editing consumes IDs/provenance/composition; D4 persistence/rules/campaigns consumes resolved profiles/trace; D5 verification consumes resolved graph and diagnostics. Acceptance of D1 must not accept D2–D5.

**Decisions deferred after acceptance:** syntax/namespaces/visibility/aliases, provenance schema, operation/patch/extension vocabulary, conflict precedence syntax, resolved-graph format/hashing/tooling, implementation, all final formats/APIs and R6.

## D2 — Packaging, dependencies and trust

**Presentation status:** Prepared only — not presented; pending owner authorization. No decision is requested by this preparation record.

**Scope:** Three independently consequential directions for how content sets are packaged, resolved and trusted: D2.1 logical package/manifest model across local development and distributed artifacts, D2.2 deterministic dependency resolution/profiles/lifecycle, D2.3 untrusted-content trust boundary/safe ingestion/mandatory protections.

**Affected ADRs:** ADR-R5-005 (D2.1), ADR-R5-006 (D2.2), ADR-R5-007 (D2.3).

**Relevant R5 requirements:** REQ-R5-005–008, REQ-R5-036, REQ-R5-041–044.

**Accepted R4 inputs and constraints:** ADR-R4-001, ADR-R4-004, ADR-R4-011, ADR-R4-012, ADR-R4-013, ADR-R4-014. No central distribution service assumed; no final archive/manifest format; no unrestricted native-code mods; signing is not safety; no security subsystem implementation in R5.

### D2.1 — Package model, manifests and local-versus-distributed delivery (ADR-R5-005)

**What accepting commits the project to:** one logical package/content-set model over local development directories and distributed artifacts, with a manifest declaring identity/version/compatibility/dependencies; no final format.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | One logical package model with manifest over local directory or distributed bundle (recommended) | Same validation/resolution in development and play; source-control-friendly; offline/local-first; no service required | Manifest contract and dev/distribution parity work; format deferred |
| 2 | Packaged archive/bundle only | Simple distribution | Opaque/hard to edit/review; poor development/source-control workflow |
| 3 | Central service/workshop required | Discovery/update convenience | Mandates infrastructure; conflicts with offline/local-first project |
| 4 | Loose directory overlay without manifest | Bare initial effort | No identity/version/dependency/conflict contract; non-reproducible; unsafe defaults |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must avoid premature format selection and service dependency |

**Recommended alternative and rationale:** Option 1 (ADR-R5-005). A manifest is the shared contract for identity, namespaces, compatibility, dependencies/conflicts and provenance/integrity; local directories and distributed bundles carry the same logical package and pass the same validation/resolution boundary. Manifest/archive/store formats are deferred.

**Significant risks:** contract churn; development integrity relaxation needs explicit dev-profile policy; distribution convenience still needs future tooling.

**Consequences:** *Original fidelity:* original content is a versioned content set under the same model, no runtime ROM dependency. *Authored/modding:* campaigns/mods distribute standalone, local projects remain first-class. *Verification/security:* manifest/package validation is the first untrusted boundary; deterministic profile loading, not directory scan order. *Deferred:* manifest/archive/store formats, version syntax, integrity/signature algorithms, install/update workflows.

### D2.2 — Dependency resolution, mod profiles and lifecycle (ADR-R5-006)

**What accepting commits the project to:** deterministic resolution of required/optional/incompatible dependencies with transitive closure, ordering/cycle detection and diagnostics; reproducible profiles pinning resolved sets/versions/order/integrity; explicit upgrade/downgrade/removal transitions.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | Deterministic constraint resolver + explicit reproducible profiles + lifecycle transitions (recommended) | Reproducible launches; transitive/optional/incompat/cycle diagnostics; migration-impact analysis | Version/constraint model and solver policy deferred |
| 2 | Manual load order without dependency metadata | No resolver work | Fragile/order-dependent; silent missing/conflicting deps; non-reproducible |
| 3 | Latest-version greedy resolution | Simple updates | Breaks profiles/saves unpredictably; non-reproducible; poor conflict diagnosis |
| 4 | One hard-locked global set | Simple | Multiple campaigns/profiles conflict; poor experimentation/lifecycle |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must keep reproducibility and deterministic conflict diagnostics |

**Recommended alternative and rationale:** Option 1 (ADR-R5-006). Profiles make launches and saves reproducible; dependencies are declarations, not accidental directory order. Upgrade/downgrade/removal are explicit transitions with conflict/migration reports; no implicit hot install during simulation.

**Significant risks:** constraint-language complexity; ambiguous solver policy; optional-dependency UX; update discovery deferred.

**Consequences:** *Original fidelity:* original profile pins expected converted content versions; mod changes are explicit. *Authored/modding:* standalone/multi-mod dependency graphs without CT base; optional content/compatibility patches expressible. *Verification/security:* deterministic resolver, profile integrity, no discovery-order loading; identity substitution rejected. *Deferred:* version/constraint syntax, solver policy, profile serialization, update discovery, multi-version coexistence, optional UX.

### D2.3 — Untrusted content, trust boundaries and safe package ingestion (ADR-R5-007)

**What accepting commits the project to:** untrusted-by-default packages/scripts with mandatory engine protections (safe ingestion, least-privilege capabilities, budgets, mediated interfaces, integrity/validation, isolated failures), separated from optional distribution-platform policies; signing is not safety.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | Layered untrusted-by-default protections + optional signing/platform policy (recommended) | Defense in depth independent of distribution channel; bounded deterministic failures; supports local/independent content | Design/validation effort; threat model/capability/budget details deferred |
| 2 | Signed packages treated as trusted/safe | Simple trust signal | Signing proves integrity/key possession, not benign behavior; excludes local content |
| 3 | Blanket user trust prompt with full access | Minimal sandbox work | Users cannot assess capabilities; ambient access/escalation; unacceptable default |
| 4 | No sandbox; rely on curated repositories | Less engine work | Excludes local/independent content; curation misses accidents/supply-chain compromise |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must preserve mandatory engine protections and avoid signature-as-safety |

**Recommended alternative and rationale:** Option 1 (ADR-R5-007), with mandatory protections: validate paths/links/sizes/counts before extraction, reject traversal/unsafe links/oversized malformed packages, validate resources/references/limits, prevent namespace/dependency impersonation, enforce declared least-privilege capabilities, deterministic budgets, isolate failures and recover safely. Optional platform signing/curation/OS sandboxing may layer on top but are not required trust proofs. No security implementation in R5.

**Significant risks:** threat-model completeness; capability grant UX; budget calibration; parser/extraction bugs; social engineering cannot be solved by engine alone.

**Consequences:** *Original fidelity:* none to original semantics; original content passes the same untrusted-content pipeline with profile provenance. *Authored/modding:* independent authors distribute locally without signing gate or central service; users see capability/validation diagnostics. *Verification/security:* core security boundary; deterministic failure/quarantine/rollback; no partial unvalidated application; trusted engine vs untrusted content explicit. *Deferred:* threat model, capability catalog/grant UX, budget accounting, archive extraction implementation, signing/reputation formats, platform-policy interface, recovery tooling.

### D2 — group summary, dependencies and deferred items

**Recommended combination:** D2.1 option 1 + D2.2 option 1 + D2.3 option 1. Each is a separate choice; selecting one does not accept the others.

**Significant disadvantages and risks across the group:** manifest/profile format choices deferred; constraint/lifecycle complexity; security design effort; no centralized service or signing trust shortcut.

**Dependencies on other groups:** D2 consumes D1 identities/composition and R4-011/012/013; D3 sandbox uses D2.3 trust boundary and D2.1/2.2 package resolution; D4 persistence/rules/campaigns consumes profiles; D5 verifies package/dependency/security behavior. Acceptance of D2 must not accept D1 or D3–D5.

**Decisions deferred after acceptance:** manifest/archive/profile formats, version/constraint syntax, integrity/signature algorithms, update discovery, capability/budget catalogs, threat model, distribution tooling, implementation, all final formats/APIs and R6.

## D3 — Scripting, editable content and authoring

**Presentation status:** Prepared only — not presented; pending owner authorization. No decision is requested by this preparation record.

**Scope:** Four independently consequential directions: D3.1 host-owned capability-scoped Luau contexts/actor execution, D3.2 sandbox isolation/budgets/mediated cross-mod interfaces, D3.3 editable family-aware converted semantic content/shared authoring semantics, D3.4 hybrid authoring core/headless tools/editor architecture.

**Affected ADRs:** ADR-R5-008 (D3.1), ADR-R5-009 (D3.2), ADR-R5-010 (D3.3), ADR-R5-011 (D3.4).

**Relevant R5 requirements:** REQ-R5-013–020, REQ-R5-029–032, REQ-R5-041–044.

**Accepted R4 inputs and constraints:** ADR-R4-002, R4-003, R4-004, R4-006, R4-011, R4-013, R4-014. No final Luau API/IR/sandbox implementation; a Luau coroutine is not assumed equivalent to a recovered original interpreter continuation; converted events are not opaque bytecode and direct Luau translation is not assumed equivalent; editor development/UI framework/language/file format not authorized or chosen.

### D3.1 — Luau host contexts, actor-scoped execution and semantic access (ADR-R5-008)

**What accepting commits the project to:** host-owned, capability-scoped Luau contexts owned by content sets/sessions, actor-scoped functions via host continuations, declared events, deterministic RNG via host stream handles, mediated semantic state access, source mapping/debugging and versioning; Luau coroutines are not original continuations.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | Host-owned capability-scoped Luau contexts owned by content set/session, actor-bound via host continuations (recommended) | Least privilege; deterministic host scheduling/state/RNG; isolated mods; composes with native family content | API/context design effort; final API/IR deferred |
| 2 | Global Luau state with unrestricted engine API | Easiest start/full access | No isolation/collisions/capability escalation/nondeterminism; unacceptable default |
| 3 | One full VM per actor | Strong per-actor separation | Overhead; conflicts with content-set ownership/lifetimes; still needs mediation; cross-actor semantics extra |
| 4 | Luau as universal converted-event representation | One language | No equivalence evidence; risks altering family/timing/continuation semantics; conflicts with accepted D2.1 option 2 |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must preserve host determinism, capability mediation and continuation distinctions |

**Recommended alternative and rationale:** Option 1 (ADR-R5-008), building directly on ADR-R4-004 and ADR-R4-013. Trusted engine functionality stays native; scripts are untrusted content in isolated logical environments. Actor-scoped functions use host-owned continuation services; coroutines are only script scheduling. Events/RNG/state pass through declared mediated interfaces; scripts compose/replace only declared hooks/public interfaces.

**Significant risks:** host API/mediation complexity; performance/debugging unknown; inheritance of original continuation semantics must stay in native family executors.

**Consequences:** *Original fidelity:* original-profile timing/continuation semantics remain with family-aware native executors/host continuations; Luau does not redefine them. *Authored/modding:* campaigns/mods use Luau hooks without privileged classes or CT-specific scripting. *Verification/security:* deterministic event/RNG/state mediation, context isolation, no ambient handles; enforcement detailed in D3.2. *Deferred:* Luau API/IR, context/VM architecture, capability/event/RNG/state APIs, debugger/source-map protocol, serialization.

### D3.2 — Sandbox isolation, capability enforcement and execution budgets (ADR-R5-009)

**What accepting commits the project to:** host-enforced declared capabilities, no ambient filesystem/network/engine handles, deterministic execution/memory/object/message budgets, isolated deterministic failures/diagnostics, cross-mod communication only via declared mediated interfaces.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | Host-enforced capability least privilege + deterministic budgets + isolated contexts + mediated cross-mod interfaces (recommended) | Failure isolation; bounded misuse; works for local/distributed mods; deterministic diagnostics | Accounting/mediation overhead; catalog/budget tuning needed |
| 2 | Trust Luau sandbox alone with full engine API | Minimal host work | Ambient access/escalation; no budgets; cross-mod corruption; unsafe default |
| 3 | Per-mod OS process sandbox only | Strong OS isolation option | Not uniformly available/embedded; still needs semantic capability control/determinism; optional layer |
| 4 | No budgets; user removes bad mods | No enforcement work | Excessive consumption/freezes; nondeterministic failures; poor recovery |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must keep untrusted boundary, bounded deterministic failures and mediation |

**Recommended alternative and rationale:** Option 1 (ADR-R5-009). Scripts get no ambient FS/network/OS/engine-memory/private-state access; capabilities are declared/granted/enforced. Deterministic step/instruction, memory/object, event/message/wakeup quotas bound execution; wall-time guards are diagnostic only and never change simulation outcomes. Failures isolate to the script/context with deterministic diagnostics; cross-mod interaction only via declared public events/interfaces/messages.

**Significant risks:** budget accounting correctness; capability grant usability; platform differences; no sandbox implementation authorized.

**Consequences:** *Original fidelity:* trusted original-profile behavior unaffected; scripts cannot alter host state/timing or gain special escape. *Authored/modding:* all mods/campaigns run under same capability/budget model; optional platform policies layer only. *Verification/security:* capability negative/escalation tests, ambient denial, budget/isolated failure, mediation tests. *Deferred:* capability catalog/grant flow, budget quantities/accounting, context runtime, cross-mod API, diagnostics schema, platform policy, implementation.

### D3.3 — Editable converted content and shared authoring semantics (ADR-R5-010)

**What accepting commits the project to:** converted original events as family-aware editable native semantic content with stable IDs, provenance/evidence mapping, shared validation/authoring participation and no opaque-bytecode lock-in or direct-Luau-equivalence claim.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | Family-aware editable native semantic content + human-readable/structured views; Luau only at declared composition hooks (recommended) | Preserves family semantics; inspectable/editable; provenance/evidence mapping; shared validation; no ROM reconstruction | Family operation models/schema/tooling work; some constructs awkward textually |
| 2 | Opaque converted bytecode with script replacement only | Cheap converter path | Violates first-class editable/inspectable direction; poor diagnostics/editing |
| 3 | Translate all converted events directly to Luau | One familiar language | No semantic-equivalence evidence; hides family timing/continuation/scheduling differences; incompatible with accepted D2.1 option 2 |
| 4 | One generic neutral IR/script for every family | Potential common editor model | Loses meaningful differences or over-generalizes; premature IR |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must preserve family semantics, editability, provenance and no ROM reconstruction |

**Recommended alternative and rationale:** Option 1 (ADR-R5-010). Family-aware semantic operations/definitions are the editable source of truth for converted content; human-readable text and structured editors are views. Unknown constructs are explicit/diagnosable. Edits validate against family semantics, retain stable identity/provenance with edit markers, and round-trip native semantic content—not a ROM. Converted and authored content share validation/provenance/authoring where semantics overlap; Luau composes at hooks.

**Significant risks:** semantic schema coverage per family; unknown/low-level construct policy; round-trip normalization; tooling effort.

**Consequences:** *Original fidelity:* family-aware native executors stay authoritative; evidence mapping retained; no silent correction. *Authored/modding:* authored events/campaigns can use the same semantic ecosystem without original content. *Verification/security:* parsed/validated as untrusted content, deterministic operations, no executable bytecode needed for inspection, sandboxed hooks. *Deferred:* family schemas/operation catalogs, unknown-construct policy, canonical text/serialization, normalization, source-map depth, editing rules/UI representation.

### D3.4 — Authoring environment and editor architecture (ADR-R5-011)

**What accepting commits the project to:** a hybrid authoring architecture—shared authoring libraries/core over runtime content/validation/simulation semantics, headless tools/validation, replaceable editor front end—covering the full capability list; no UI framework, layout, language or file format selected; editor development not authorized.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | Shared authoring core/libraries + headless tools/validation + replaceable editor front end (recommended) | One content model across editor/tools/runtime; testable headless; UI evolves independently; supports external tools | Authoring-core boundary/API design; UI work deferred |
| 2 | Monolithic separate desktop editor owning all logic | Clear product surface | Duplicates content/validation/simulation; hard headless automation; divergence risk |
| 3 | Integrated in-engine editor only | Reuses running engine/preview | Couples UI to runtime; weak batch/source-control workflows; harder external tooling |
| 4 | Plain-text + external tools only, no authoring architecture | Minimal upfront work | No coherent validation/undo/inspection/migration model; duplicates logic; accessibility gaps |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must preserve headless validation, shared semantics and no premature UI/format choice |

**Recommended alternative and rationale:** Option 1 (ADR-R5-011). Authoring is a separate concern over shared libraries/services; preview uses the same deterministic headless path and presentation provider contract, no privileged content semantics. Support transactional undo/redo, autosave/recovery, validation/diagnostics, source-control-friendly human-readable content, import/export/external editing/interoperability, extensible tooling and keyboard/mouse accessibility. No framework/language/layout/file format commitment; editor development unauthorized.

**Significant risks:** authoring-core API design; preview/debug protocol; canonical format deferred; accessibility and extension model need future work; scope risk if implementation creeps in.

**Consequences:** *Original fidelity:* editing/inspecting converted content uses same family validation/provenance; preview is modeled/synthetic evidence, not original-runtime verification. *Authored/modding:* campaigns/mods are first-class projects with dependencies/overlays/standalone validation/export. *Verification/security:* editor handles untrusted content through validated boundaries; no capability bypass; deterministic preview; transactional/autosave safety. *Deferred:* framework/layout/language, process/plugin architecture, authoring-core API, preview/debug protocol, canonical format, undo granularity, asset import, accessibility details, extension API, implementation.

### D3 — group summary, dependencies and deferred items

**Recommended combination:** D3.1 option 1 + D3.2 option 1 + D3.3 option 1 + D3.4 option 1. Each is a separate choice; selecting one does not accept the others.

**Significant disadvantages and risks across the group:** API/IR/sandbox/format design deferred; capability/budget calibration; family semantic modeling effort; authoring core/UI effort; risk of implementation creep must be blocked.

**Dependencies on other groups:** D3 depends on D2 packaging/trust boundary, D1 identity/provenance/composition, and accepted R4-004/006/011/013/014; D4 rules/campaigns/persistence consume script hooks, editable content and authoring model; D5 verifies capabilities/editing/security. Acceptance of D3 must not accept D1, D2, D4 or D5.

**Decisions deferred after acceptance:** Luau API/IR/context/sandbox, capability/budget catalogs, family schemas, canonical text/IR, authoring-core/editor API/UI framework/language/layout/format, preview/debug protocol, editor implementation and all final formats/APIs, R6.

## D4 — Rules, campaigns, persistence and presentation

**Presentation status:** Prepared only — not presented; pending owner authorization. No decision is requested by this preparation record.

**Scope:** Four independently consequential directions: D4.1 gameplay rules/profiles vs engine services and no universal combat schema, D4.2 first-class campaigns/total conversions with explicit R4 gaps, D4.3 mod-aware persistence/migration without silent loss, D4.4 presentation/audio/localization extension preserving R4-009/010.

**Affected ADRs:** ADR-R5-012 (D4.1), ADR-R5-013 (D4.2), ADR-R5-014 (D4.3), ADR-R5-015 (D4.4).

**Relevant R5 requirements:** REQ-R5-021–028, REQ-R5-033–040.

**Accepted R4 inputs and constraints:** ADR-R4-002, R4-003, R4-005, R4-007–013. Original limitations belong to the original profile; authored content may exceed original limits; no silent behavior correction; original-save import deferred; backend-neutral rendering and qualified audio direction preserved; no premature backend/audio engine/original-music representation selection; no implementation/R6.

### D4.1 — Gameplay rules, profiles and engine-service boundaries (ADR-R5-012)

**What accepting commits the project to:** a five-way separation—fundamental engine services, replaceable gameplay rules/profile providers, content-defined behavior, original-profile compatibility policies and future engine-extension capabilities—so CT is one rules/content profile and authored games can differ substantially; no universal CT combat schema.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | Engine services + replaceable rules/profile providers + content-defined behavior + declared extension hooks; CT as one profile (recommended) | Supports CT fidelity and very different authored games; avoids universal schema; keeps trusted deterministic core | Provider/hook interfaces and validation deferred; upfront separation work |
| 2 | One universal flexible combat/rules schema | Common tooling/editor model | Leaks CT assumptions or becomes a programming language; hard validation; limits novel mechanics |
| 3 | Fixed CT battle engine with tunable parameter tables | Direct CT fidelity; simpler | Authored games cannot change rules; original limits leak; fails general engine goal |
| 4 | Content scripts own full battle loop/scheduling | Maximum flexibility | Moves deterministic clock/scheduling/state into untrusted content; harder verification/security; duplicates engine services; unequal classes |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must preserve service/rules/profile/content separation and no universal CT schema |

**Recommended alternative and rationale:** Option 1 (ADR-R5-012). Engine services own deterministic timing/scheduling phases, identity/state, event/continuation execution, content resolution, validation, persistence and presentation/audio event transport. Profiles/providers define calculations, scheduling policies, progression, inventory/equipment, abilities/statuses, targeting/enemy policy, rewards, party, encounter composition, movement/collision/traversal and victory/defeat/transition policies through declared contracts. Content defines specific data/scripts/encounters/maps; original quirks/limits live in the original profile; new engine capabilities are explicit future extensions.

**Significant risks:** boundary between scheduling services and replaceable scheduling policies; provider interface granularity; trusted-native vs script rules; validation contract; scope creep into engine implementation.

**Consequences:** *Original fidelity:* original profile preserves recovered rules/quirks/limits where observable; no engine hardcoding/silent correction. *Authored/modding:* campaigns can define substantially different rules and exceed original counts; no CT characters/formulas required. *Verification/security:* trusted deterministic host; untrusted rule hooks capability-scoped/budgeted; no script-owned scheduling loop. *Deferred:* provider interfaces, participant/targeting/status/encounter/movement contracts, native-vs-Luau rules, validation schemas, hook catalog, future engine-extension process.

### D4.2 — Original campaigns and total conversions (ADR-R5-013)

**What accepting commits the project to:** campaigns as first-class content sets/profiles with independent identity, bootstrap, rules profile, resources, launch and saves; no CT ROM/assets/characters/maps/encounters/story/IDs/limits required; CT is one optional content set. New R5 proposals beyond R4 (campaign bootstrap/selection/profile registry) are explicitly flagged, not silent R4 expansion.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | Campaign as first-class content set/profile/bundle with own namespace/bootstrap/profile/resources/launch; CT optional peer (recommended) | True ROM-independent authoring; isolation/direct distribution; uniform ecosystem | Requires new campaign bootstrap/selection/profile contracts beyond R4; gaps flagged |
| 2 | Total conversion as mod over required CT base | Reuses base for CT-adjacent mods | Violates no-ROM/no-original-dependency requirement; inherits IDs/limits; fragile removal |
| 3 | Fork engine or campaign-specific build | Short-term freedom | Fragmentation/maintenance; contradicts general-purpose engine goal |
| 4 | One global default campaign namespace | Simple startup | Collisions; cannot isolate campaigns/mods/saves or distribute standalone games |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must preserve ROM-independent total conversions and explicit R4 gap accounting |

**Recommended alternative and rationale:** Option 1 (ADR-R5-013). A campaign declares identity/version, initialization record (starting characters/party/state/flags), rules profile, world/maps, story/event graph, scenes/endings, localization bundles, presentation/audio resources and launch metadata. Launch resolves an explicit campaign profile and creates campaign-scoped state; no hidden default CT content root. Saves include campaign/profile identity and are campaign-isolated. Campaigns may mix converted/authored content when declared; standalone distribution uses the package/profile model. Campaign bootstrap/selection, profile registry and story/progression model are new R5 proposals/gaps beyond accepted R4.

**Significant risks:** new lifecycle/bootstrap design; profile registry/launch workflow deferred; campaign-specific mechanics may need future engine extensions; distribution tooling.

**Consequences:** *Original fidelity:* CT campaign is one content set/profile preserving original behavior; no engine-level CT assumption. *Authored/modding:* enables original games with custom rules/scenes/endings/localization/presentation/audio, selection/launch, isolated saves and standalone distribution. *Verification/security:* campaign content untrusted; deterministic validated launch/profile resolution; campaign isolation prevents cross-campaign save/state access. *Deferred:* campaign manifest/bootstrap/selection/profile registry, campaign-specific mechanics hooks, story/progression schema, ending/credits conventions, launch UI/workflow, cross-campaign-version save compatibility, standalone distribution format.

### D4.3 — Mod-aware persistence and migration (ADR-R5-014)

**What accepting commits the project to:** namespaced versioned mod/campaign state with explicit migrations, declared compatibility ranges, strict validation, atomic commit and diagnostic recovery; no silent state loss or corruption.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | Strict validation + explicit ordered migrations + declared compatibility ranges + namespaced state + refusal/recovery (recommended) | Protects user state; auditable/deterministic; supports updates/removal with explicit policy; matches R4-012 | Migration authoring discipline; content changes may require explicit user action |
| 2 | Best-effort load, drop unknown/missing state | Never blocks loading | Silent state loss/corruption; hides incompatibility; violates requirement |
| 3 | Single un-namespaced mod extension blob | Simple save extension | Collisions/ownership ambiguity; independent mods interfere; hard migration |
| 4 | Restart/re-save on any content change | Simple invariant | Unacceptable progress loss; poor mod lifecycle |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must forbid silent state loss/corruption and preserve campaign isolation |

**Recommended alternative and rationale:** Option 1 (ADR-R5-014), extending ADR-R4-012. Saves record campaign identity, rules/content profile, resolved content-set references (identities/versions/integrity/profile), engine/save version and ordered state sections. Each content set owns namespaced, versioned state; absent section never permits silent drop of present state. Compatibility combines strict validation, declared ranges and explicit ordered migrations; validate preconditions/chain, transform deterministically, validate result, commit atomically. Missing/incompatible/renamed/removed content produces diagnostics and explicit migration/disposition or refusal; aliases resolve renames. Mod install/update/removal/downgrade during a campaign is an explicit profile transition, never silent hot change. Deterministic restore includes declared RNG/state plus transient reconstruction per R4-003; original-save import stays deferred.

**Significant risks:** migration language/ownership; compatibility-range model; removal/rename policy; recovery UX; atomic storage implementation deferred.

**Consequences:** *Original fidelity:* original-profile semantic state preservation remains; no SRAM layout; original-save import not implied. *Authored/modding:* campaigns/mods own namespaced state/migrations; standalone/mixed campaigns isolated. *Verification/security:* untrusted state/migrations validated/bounded and namespace/campaign-isolated; deterministic transforms/atomic commit; prior save intact on failure. *Deferred:* save format/schema, migration definition language/ownership, compatibility-range syntax, removal/rename policy, rollback/backup, recovery tooling, original-save import.

### D4.4 — Presentation, audio and localization extensibility (ADR-R5-015)

**What accepting commits the project to:** logical content-scoped visual/animation/effect/UI/font/glyph/localization/audio resources, cues, sync metadata and campaign presentation policies realized by backend-neutral providers with declared capability negotiation; backend/audio-engine/original-music representation not selected.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | Logical presentation/audio/localization definitions + provider-neutral contracts + declared capability negotiation (recommended) | Backend-independent authored content; can exceed original capabilities; supports mods/campaigns/localization; matches R4-009/010 | Capability/layout/effect vocabulary and fallback rules needed; backend feasibility unproven without prototypes |
| 2 | Fixed engine resource types/layouts approximating original hardware | Direct CT path | Limits authored content/UI/effects; leaks old constraints |
| 3 | Content directly loads backend assets/APIs | Few abstractions | Couples content to backend; breaks portability/modularity; unsafe/unverifiable |
| 4 | One global visual/audio/localization policy | Simple | Campaigns/mods cannot vary policies safely; conflicts with composition/campaign identity |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must preserve R4-009/010 and avoid premature backend/audio decisions |

**Recommended alternative and rationale:** Option 1 (ADR-R5-015). Content declares logical presentation resources, animations, effects, UI definitions/layouts, font/glyph resources, localization bundles, music/SFX, audio cues/sync metadata and campaign policies. Backends/providers realize them and report capabilities; content can request capabilities beyond original hardware; fallback/validation is explicit, never silent degradation. Localization stays separable/moddable with distinct menu/world/help semantics where used. Audio preserves R4-010 cue/policy/backend/resource separation and sequence-capable model; playback fidelity/original-music representation remain conditional/deferred. No backend or audio engine selected.

**Significant risks:** capability vocabulary/layout/effect/font/cue schemas; backend feasibility and audio fidelity unproven; prototypes/captures blocked; fallback policy gaps.

**Consequences:** *Original fidelity:* original profile declares original-like policies through the same logical model; R4-009/010 preserved; no visual/audio equivalence claim. *Authored/modding:* campaigns/mods replace/extend all listed resources/policies without CT asset/resolution/audio-format dependencies. *Verification/security:* untrusted resources/fonts/audio parsed/validated with limits; providers mediate access; presentation cannot affect simulation outcomes; deterministic fallback/diagnostics. *Deferred:* capability vocabulary, effect/layout contract, font/glyph pipeline, cue/sync schema, localization format, fallback policy, backend/audio-engine selection, prototypes, original-music representation/fidelity.

### D4 — group summary, dependencies and deferred items

**Recommended combination:** D4.1 option 1 + D4.2 option 1 + D4.3 option 1 + D4.4 option 1. Each is a separate choice; selecting one does not accept the others.

**Significant disadvantages and risks across the group:** provider/hook design effort; campaign lifecycle gaps beyond R4; migration discipline/burden; backend/audio feasibility unproven; broad scope requires strict deferral discipline.

**Dependencies on other groups:** D4 consumes D1 identity/resolved content, D2 profiles/trust, D3 scripts/editing/authoring, and accepted R4-002/003/005/007–013; D5 verifies rules/campaigns/migrations/presentation extensions. Acceptance of D4 must not accept D1–D3 or D5.

**Decisions deferred after acceptance:** rules-provider contracts, campaign bootstrap/selection/registry/distribution, save/migration formats and policies, presentation capability/layout/effect/font/cue schemas, backend/audio-engine/prototype choices, original-music fidelity, original-save import, implementation, R6.

## D5 — Modding verification and validation

**Presentation status:** Prepared only — not presented; pending owner authorization. No decision is requested by this preparation record.

**Scope:** One direction D5.1: layered modding verification/compatibility testing building on ADR-R4-014, with explicit evidence-class separation and future runtime evidence blocked.

**Affected ADR:** ADR-R5-016 (D5.1).

**Relevant R5 requirements:** REQ-R5-045–048.

**Accepted R4 inputs and constraints:** ADR-R4-002, R4-003, R4-011–014. No production test harness or runtime prototype is authorized in R5; synthetic/static analysis cannot claim original-game equivalence; original execution/JP/captures remain unauthorized.

### D5.1 — Modding verification and compatibility testing (ADR-R5-016)

**What accepting commits the project to:** a layered verification approach for mods/campaigns/content: structural validation, semantic validation, deterministic synthetic execution, compatibility/security suites and future independently observed runtime evidence seams, all built on ADR-R4-014 with provenance-tagged evidence classes.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | Layered verification: structural → semantic → synthetic execution → compatibility/security → future runtime evidence (recommended) | Matches R4-014; catches defects cheaply; works now under current authorization; separates evidence classes; covers mods/campaigns/total conversions | Cannot prove unobserved original behavior; fixture/provenance discipline and future runtime authorization needed |
| 2 | Only structural schema validation | Cheap; catches malformed data | Misses semantic conflicts, dependency/override bugs, capability escapes, migration errors, runtime scheduling interactions |
| 3 | Only end-to-end synthetic game runs | High-level confidence | Slow/fragile diagnosis; weak negative/malformed security coverage; still not original-runtime evidence |
| 4 | Infer compatibility/equivalence from static analysis/provenance | No execution needed | Unsupported claim; misses dynamic composition/migration/script failures; violates evidence discipline |
| 5 | Custom/other direction supplied by owner | Depends on explicit custom decision | Must preserve evidence separation and no equivalence claim from synthetic/static methods |

**Recommended alternative and rationale:** Option 1 (ADR-R5-016), extending ADR-R4-014. Structural validation checks manifests, identities/references/collisions, dependency constraints/cycles, resource schema/path/size safety, save/section schema and provenance presence. Semantic validation checks family/operation validity, extension/patch preconditions, conflict rules, capability declarations, rules-profile contracts, migration chains and resolution/trace invariants. Synthetic execution runs deterministic headless authored/mixed/total-conversion campaigns/mods under profiles with trace/snapshot/replay hooks for dependency selection, overlays, script dispatch/waits/RNG/state/budgets/failure isolation and save/migration/restore, checking provenance-labelled synthetic/recovered-semantics expectations. Compatibility/security suites cover cross-version profiles, mod interactions, missing/incompatible content, capability negatives, malformed/traversal/oversized/impersonation inputs and deterministic failure/recovery. Future independently observed runtime/differential evidence seams are defined but blocked. Fixtures label structural/semantic/synthetic/recovered-expectation/runtime classes; synthetic/static results never claim original-game equivalence. No harness or runtime prototype is authorized.

**Significant risks:** validation rule catalogs/fixture metadata/harness design deferred; synthetic fixtures may embed modeling errors; original fidelity remains unproven.

**Consequences:** *Original fidelity:* original-content mods check regression against modeled expectations only; no original-runtime/visual/audio/JP equivalence claim. *Authored/modding:* standalone/mixed/total-conversion campaigns use the same resolved-content/synthetic pipeline with no CT dependency; cross-mod/version/migration/security suites apply uniformly. *Verification/security:* includes capability enforcement, sandbox isolation, budgets, malformed/traversal/impersonation and deterministic-failure negative tests; fixtures deterministic/provenance-tagged. *Deferred:* validation rule catalogs, fixture provenance format, harness design, capability negative-test suite, cross-version matrix policy, migration fixture rules, runtime/differential capture authorization and implementation.

### D5 — group summary, dependencies and deferred items

**Recommended combination:** D5.1 option 1. It is a separate choice; selecting it must not accept D1–D4.

**Significant disadvantages and risks across the group:** synthetic expectations can repeat modeling errors; evidence class discipline must be maintained; future runtime verification remains blocked; harness implementation deferred.

**Dependencies on other groups:** D5 depends on D1 resolved content/identity, D2 dependencies/packages/security, D3 scripts/editing/authoring, D4 rules/campaigns/persistence/presentation, and accepted ADR-R4-014; acceptance of D5 must not accept other groups or authorize harness/runtime prototypes.

**Decisions deferred after acceptance:** validation rule catalogs, fixture provenance format, test harness design, capability/security negative suites, cross-version matrix, migration fixtures, runtime/differential capture authorization, implementation, R6.

**Preparation stop point.** All five groups are prepared only. No group has been presented, no R5 ADR is accepted and the R5 owner decision process has not begun. Further action requires explicit owner direction.
