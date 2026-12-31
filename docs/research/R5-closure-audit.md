# R5 Closure Audit

| Field | Value |
|---|---|
| Phase | R5 — Modding, extensibility and content authoring research |
| Scope audited | [R5-research.md](R5-research.md), [R5-ADR-register.md](R5-ADR-register.md), [R5-owner-decisions.md](R5-owner-decisions.md), index/verification-record updates, narrow R5 validator checks and regression tests |
| Evidence baseline | Accepted R4 architecture ADR-R4-001–014 and R0–R4 records; active pins `CT@21d4d3d294a559fdac7b7f01661db0d1b462fdd7` (v1.5) and `NSHVC@4bd88999197840fb145c3bacb028a2e7639bbf5d` (6.43.1); prior static US ROM findings only; no runtime/original-game evidence |
| Disposition | **CONDITIONAL PASS — R5 research complete; owner review prepared; stop here** |

This audit checks the authorized R5 research scope. It does not accept any R5
ADR, start the R5 owner decision process, authorize implementation, converter
construction, editor development, prototypes, final APIs/schemas/formats/mod
package formats, captures or R6 work. All 16 R5 ADRs remain proposed.

**Boundary note.** Both corpora were inspected read-only before R5 research and
match the recorded pins (clean trees; no advance), so no delta audit was needed.
R5 adds no new S1–S4 evidence or ROM-backed measurement; all R5 requirements and
recommendations are derived project-level research, not recovered Chrono
Trigger functionality. No accepted R4 decision was silently revised: new needs
beyond R4 (campaign bootstrap/selection/profile registry, rules-provider
boundaries, family-aware editable content models, authoring-core/preview
boundaries) are recorded as explicit R5 proposals/gaps for owner decision.

## 1. Formal audit matrix

| # | Criterion | Evidence examined | Result | Basis / conditions |
|---:|---|---|---|---|
| 1 | Reference corpora reconciled before substantive research | Read-only status/HEAD/describe against active pins in R5-research §1.2; closure §5 | **PASS** | Both corpora clean and at recorded pins; no advance; no unnecessary delta audit. Historical citations preserved. |
| 2 | All authorized domains A–L comprehensively covered | R5-research §§5–16; coverage table §20; closure §2 | **PASS** | All 12 domains (A identity, B packaging/dependencies, C composition, D Luau/sandbox, E editable content/authoring, F rules/profiles, G campaigns/total conversions, H editor, I persistence/migration, J presentation/audio/localization, K security, L verification) cover requested questions and state candidates, recommendation and gaps. |
| 3 | Traceable R5 requirements derived without duplicating existing IDs | R5-research §3; validator R5 requirement checks | **PASS** | 48 unique `REQ-R5-001…048` requirements with ESS/BND/ADV classes and explicit basis/traceability; each references accepted R4 inputs, project goals or derived needs; no duplicate definitions across research documents. |
| 4 | Candidate architectural approaches compared | Candidate tables in R5-research §§5–16 | **PASS** | Every domain compares at least two viable approaches (most compare 3–5) with advantages/disadvantages and explains the provisional recommendation; no final format/io/API selected. |
| 5 | Cross-domain capability scenarios evaluated | R5-research §17; closure §3 | **PASS** | All 14 required hypothetical scenarios evaluate required capabilities/REQs, accepted R4 ADRs, proposed R5 ADRs, mechanisms, ownership/dependency boundaries, validation, compatibility/security, remaining gaps and owner decisions. Conceptual only. |
| 6 | Proposed ADRs complete, grouped and status-consistent | R5-ADR-register; R5-owner-decisions §2; validator checks | **PASS** | 16 proposed ADRs (ADR-R5-001–016) with decision subject, status, requirements/evidence, accepted-R4 dependencies, alternatives, provisional recommendation, advantages/disadvantages, original-fidelity, authored/total-conversion, security/determinism, verification, assumptions, deferred implementation decisions and owner status. Grouped D1–D5 with 16 separate sub-decisions; all `Proposed — pending owner authorization`, owner rows `pending owner review`, 0 accepted. |
| 7 | Dependencies/interactions with accepted R4 decisions explicit | R5-research §4 and per-ADR dependencies; R5-owner-decisions briefs | **PASS** | Each R5 ADR references accepted R4 ADRs; no accepted R4 decision reopened or contradicted; R4 gaps for campaigns/rules/authoring are flagged explicitly as new R5 proposals. |
| 8 | Security, compatibility and determinism considered | R5-research §§15, 18; ADR-R5-007/009/014/015/016; scenarios S2, S8–S13 | **PASS** | Untrusted-by-default boundary, safe ingestion, capabilities, budgets, isolation, mediated cross-mod interaction, signing-not-safety, no silent state loss, deterministic resolution/execution/migration; engine protections separated from platform policy. No security subsystem implemented. |
| 9 | Evidence and requirements discipline maintained | R5-research §1, §3, §19; ADR evidence/basis; closure §4 | **PASS** | Recovered/static evidence, accepted owner decisions, derived requirements, recommendations, assumptions, unresolved questions and blocked verification kept distinct; no new capability claimed as recovered CT functionality; no original-equivalence claim from synthetic/static methods. |
| 10 | Research integrity and provenance checks pass | Commands in closure §5; validator; tests | **PASS** | 34/34 ROM tests, 100/100 research-integrity tests (68 prior + 32 new R5 tests), 487/487 validator checks (277 prior + 210 narrow R5 checks); R5 checks validate structure/internal consistency only. |
| 11 | No unauthorized implementation, corpus change or scope expansion | Changed-file scope: R5 docs, index/verification updates, bounded validator/tests only | **PASS** | No engine/converter/editor/backend code, scaffolding, prototypes, final APIs/schemas/formats/mod package formats or security subsystem; corpora unmodified; local commit only; not pushed. |
| 12 | Closure disposition, owner review preparation and stop condition consistent | R5-owner-decisions header/§2/§5; this audit §6; closure checks | **PASS** | Owner review prepared only, no group presented, owner decision process not begun, all 16 ADRs proposed; disposition is CONDITIONAL PASS and stops for explicit owner review. |

## 2. Domain coverage audit

| Domain | Required questions covered | Research location | ADR | Audit result |
|---|---|---|---|---|
| A Content identity and resource resolution | Semantic/scoped IDs, namespaces/ownership, cross-set refs, discovery/resolution, provenance, collisions, validation, rename/migration, logical-vs-storage IDs, original traceability | §5, §20 | ADR-R5-001, ADR-R5-002 | Covered; syntax/namespace/alias details deferred |
| B Mod packaging and dependency management | Manifests, identity/versioning, engine compatibility, required/optional/incompatible deps, ordering/cycles/transitive closure, determinism, integrity/provenance, diagnostics, local dev, distribution/install, profiles, upgrade/downgrade/removal/migration | §6, §20 | ADR-R5-005, ADR-R5-006 | Covered; logical model only, formats deferred |
| C Content composition and conflict resolution | Add/replace/extend/structured mods/compose/explicit precedence/conflicts/overlays/conditions/disable-remove/patches/trace; candidates including hybrid | §7, §20 | ADR-R5-003, ADR-R5-004 | Covered; explicit non-last-wins operations/trace proposed; vocabulary deferred |
| D Luau execution, capabilities and sandbox | Host integration, capability scope, ownership/contexts, actor functions/continuations, scheduling/wait/cancel, events, RNG, state, composition/replacement, error isolation, budgets/memory, FS/network, cross-mod, permissions, debugging/source maps, API versioning, trusted vs untrusted, coroutine caveat | §8, §20 | ADR-R5-008, ADR-R5-009 | Covered; host-owned capability contexts/continuations/budgets proposed; API/IR/sandbox deferred |
| E Editable converted content and shared authoring semantics | Inspect/edit/replace/extend/new/compose, family semantics, evidence mapping, stable IDs, provenance, validation, round-trip, representations/editor views | §9, §20 | ADR-R5-010 | Covered; family-aware editable native semantics proposed; schemas/IR deferred |
| F Gameplay rules and profile extensibility | Attributes/progression, equipment/inventory, items/abilities/statuses/damage, participants/encounters, turn/gauge/action scheduling, enemy/targeting, rewards, party, movement/collision/traversal, campaign mechanics, victory/defeat/transitions; five-way distinction; limits | §10, §20 | ADR-R5-012 | Covered; services/rules/content/profile/extension separation proposed; provider interfaces deferred |
| G Original campaigns and total conversions | Campaign identity/init/start state, world/maps, story/events, scenes/endings, profiles, localization, presentation/audio, selection/launch, save isolation, standalone distribution; R4 sufficiency/gaps | §11, §20 | ADR-R5-013 | Covered; first-class campaign model proposed; R4 bootstrap/selection/profile-registry gaps flagged |
| H Editor architecture and authoring workflows | All authoring capabilities, separate desktop/integrated/shared libraries/hybrid, undo/redo, transactions, autosave/recovery, import/export, preview, headless validation, VCS-friendly content, external tools, extensibility, accessibility; no UI/format commitment | §12, §20 | ADR-R5-011 | Covered; hybrid shared core/headless/front-end proposed; implementation unauthorized |
| I Mod-aware persistence and migration | Mod state ownership/namespaces/versioning, save content refs, replacement compatibility, install/removal, migrations, missing/incompatible/renamed/removed content, validation, atomicity, diagnostics/recovery, campaign isolation, deterministic restore | §13, §20 | ADR-R5-014 | Covered; namespaced versioned state, explicit migrations/ranges, no silent loss proposed; format deferred |
| J Presentation, audio and localization extensibility | Visual resources, animation, effects, UI/layouts, fonts/glyphs, dialogue/localization, music/SFX, audio cues/sync, campaign policies; R4-009/010 preserved; hardware limits not imposed | §14, §20 | ADR-R5-015 | Covered; logical definitions/capability negotiation proposed; backend/audio choices and fidelity deferred |
| K Security, trust and failure isolation | Untrusted ingestion, malformed resources, traversal/unsafe extraction, consumption, impersonation/identity conflict, escalation, FS/network, cross-mod, script failure, deterministic failures, validation, integrity, diagnostics/recovery; mandatory vs platform | §15, §20 | ADR-R5-007, ADR-R5-009 | Covered; untrusted-by-default engine protections proposed; signing not safety; implementation deferred |
| L Modding verification and compatibility testing | Synthetic campaigns/mods, dependency/overlay/conflict, deterministic execution, capability/sandbox, migration, missing/invalid, cross-version, mod interaction, total conversions, provenance; five evidence layers | §16, §20 | ADR-R5-016 | Covered; layered verification proposed on ADR-R4-014; harness/runtime blocked |

## 3. Scenario coverage audit

| Scenario | Accepted R4 ADRs | Proposed R5 ADRs | Requirements | Result |
|---|---|---|---|---|
| S1 Localization-only mod | ADR-R4-007, ADR-R4-011, ADR-R4-013 | ADR-R5-003, ADR-R5-015 | REQ-R5-009, REQ-R5-010, REQ-R5-037, REQ-R5-040 | Covered; composition message-key/glyph gaps noted |
| S2 Visual resource replacement mod | ADR-R4-009, ADR-R4-011, ADR-R4-013 | ADR-R5-001, ADR-R5-003, ADR-R5-015 | REQ-R5-001, REQ-R5-009, REQ-R5-010, REQ-R5-037, REQ-R5-038, REQ-R5-039 | Covered; capability/animation/fallback gaps noted |
| S3 Original dialogue/field-event edit | ADR-R4-004, ADR-R4-005, ADR-R4-006, ADR-R4-007, ADR-R4-011 | ADR-R5-003, ADR-R5-004, ADR-R5-010 | REQ-R5-009, REQ-R5-010, REQ-R5-011, REQ-R5-012, REQ-R5-017, REQ-R5-018, REQ-R5-019, REQ-R5-020 | Covered; family operation/patch schema gaps noted |
| S4 New playable character | ADR-R4-003, ADR-R4-008, ADR-R4-011, ADR-R4-012, ADR-R4-013 | ADR-R5-001, ADR-R5-003, ADR-R5-012, ADR-R5-014 | REQ-R5-001, REQ-R5-009, REQ-R5-012, REQ-R5-021, REQ-R5-034 | Covered; party/recruitment rule-contract gaps noted |
| S5 New techniques, equipment, encounters | ADR-R4-008, ADR-R4-011, ADR-R4-013 | ADR-R5-003, ADR-R5-005, ADR-R5-006, ADR-R5-012 | REQ-R5-005, REQ-R5-006, REQ-R5-008, REQ-R5-009, REQ-R5-010, REQ-R5-011, REQ-R5-021, REQ-R5-022, REQ-R5-023 | Covered; rules/encounter interface gaps noted |
| S6 Extend existing map/story | ADR-R4-001, ADR-R4-003, ADR-R4-004, ADR-R4-011, ADR-R4-012 | ADR-R5-003, ADR-R5-004, ADR-R5-013, ADR-R5-014 | REQ-R5-009, REQ-R5-010, REQ-R5-012, REQ-R5-026, REQ-R5-027, REQ-R5-033 | Covered; extension-point/story/campaign gaps noted |
| S7 Substantially different battle rules | ADR-R4-002, ADR-R4-003, ADR-R4-008, ADR-R4-011, ADR-R4-013 | ADR-R5-006, ADR-R5-008, ADR-R5-012 | REQ-R5-021, REQ-R5-022, REQ-R5-023, REQ-R5-024 | Covered; rules-provider boundary gaps noted |
| S8 Two mods modify same original resource | ADR-R4-011, ADR-R4-013, ADR-R4-014 | ADR-R5-001, ADR-R5-003, ADR-R5-004, ADR-R5-006 | REQ-R5-002, REQ-R5-009, REQ-R5-010, REQ-R5-011, REQ-R5-012 | Covered; conflict policy/precedence gaps noted |
| S9 Compatibility patch reconciles conflicts | ADR-R4-011, ADR-R4-013 | ADR-R5-003, ADR-R5-004, ADR-R5-005, ADR-R5-006 | REQ-R5-005, REQ-R5-006, REQ-R5-009, REQ-R5-010, REQ-R5-011, REQ-R5-012 | Covered; patch/version-range gaps noted |
| S10 Mod update requires state migration | ADR-R4-003, ADR-R4-012, ADR-R4-014 | ADR-R5-006, ADR-R5-014, ADR-R5-016 | REQ-R5-033, REQ-R5-034, REQ-R5-035, REQ-R5-036 | Covered; migration/rollback gaps noted |
| S11 Mixed converted/authored campaign | ADR-R4-004, ADR-R4-007, ADR-R4-008, ADR-R4-009, ADR-R4-010, ADR-R4-011, ADR-R4-012, ADR-R4-013 | ADR-R5-001, ADR-R5-003, ADR-R5-010, ADR-R5-013, ADR-R5-014 | REQ-R5-001, REQ-R5-017, REQ-R5-025, REQ-R5-026, REQ-R5-037 | Covered; campaign bootstrap/mixed-profile gaps noted |
| S12 Entirely original campaign (no ROM-derived deps) | ADR-R4-001, ADR-R4-005, ADR-R4-007, ADR-R4-008, ADR-R4-009, ADR-R4-010, ADR-R4-011, ADR-R4-012, ADR-R4-013 | ADR-R5-001, ADR-R5-005, ADR-R5-006, ADR-R5-011, ADR-R5-012, ADR-R5-013, ADR-R5-014, ADR-R5-015 | REQ-R5-025, REQ-R5-029, REQ-R5-037, REQ-R5-038 | Covered; campaign bootstrap/distribution gaps noted |
| S13 Malicious/defective package | ADR-R4-004, ADR-R4-013, ADR-R4-014 | ADR-R5-005, ADR-R5-007, ADR-R5-008, ADR-R5-009, ADR-R5-016 | REQ-R5-013, REQ-R5-015, REQ-R5-041, REQ-R5-042, REQ-R5-043, REQ-R5-044 | Covered; threat model/budget/platform gaps noted |
| S14 Inspect/edit/debug converted event | ADR-R4-004, ADR-R4-006, ADR-R4-011, ADR-R4-014 | ADR-R5-004, ADR-R5-010, ADR-R5-011, ADR-R5-016 | REQ-R5-017, REQ-R5-029, REQ-R5-031, REQ-R5-045 | Covered; family schema/IR/debugger/UI gaps noted |

## 4. Evidence, limits and residual risks

**Evidence used in R5:** accepted R0–R4 records (S1/S2/E4 where previously
recorded), accepted R4 architecture directions, explicit project goals/owner R5
authorization, and derived/assumed design reasoning. **No new S4 runtime
verification, no original-game execution, no upstream converter/corpus
execution, no JP ROM evidence and no new ROM measurement occurred.**

| ID | Risk / open item | Why it remains open | Consequence / next action owner may authorize |
|---|---|---|---|
| R5-R1 | Original-runtime/gameplay/visual/audio fidelity of mods and campaigns | Original execution and captures unauthorized; synthetic/static methods cannot prove unobserved behavior | No original-equivalence claim; ADR-R5-016 defines future runtime evidence seams only |
| R5-R2 | JP parity/content/mod applicability | No Japanese ROM supplied; compare only with authorization | JP behavior remains unverified as in R4 |
| R5-R3 | Rendering backend, audio engine and original-music fidelity | R4-009/010 defer backend and audio fidelity; prototypes/captures blocked | ADR-R5-015 keeps logical definitions/capability negotiation; choices remain deferred |
| R5-R4 | Concrete schemas/formats/APIs/authoring representation and editor UX | R5 authorizes research only; formats/editor/UI deferred | All content/package/save/API/serialization and editor choices require later owner authorization and design |
| R5-R5 | Synthetic fixtures/static checks can embed modeling errors | Expectations derive from modeled semantics, not original runtime observation | Verification detects modeled regressions only; future runtime evidence needed for stronger claims |
| R5-R6 | New campaign/rules/authoring-core seams beyond R4 | R5 proposes conceptual extensions (ADR-R5-011/012/013) not yet owner accepted; R4 deferred these | Owner decisions needed before treating them as accepted architecture; no silent R4 expansion |
| R5-R7 | Security threat model and resource-budget calibration incomplete | R5 proposes mandatory protections conceptually; no security implementation/validation harness authorized | Future security design/review; signing/platform policies remain optional layers |
| R5-R8 | No independent R5 ROM/corpus execution evidence | R5 research-only authorization; corpora unchanged; no new measurement | R5 claims remain derived requirements/recommendations; no S4 upgrade |

## 5. Checks observed

Run after the R5 research records and narrow validator extension were added:

| Check | Command | Result |
|---|---|---|
| Reference corpus status | Read-only `git status`/`rev-parse`/`describe` for both corpora | **clean; both at recorded pins** (`CT@21d4d3d`, `NSHVC@4bd88999`); no advance |
| ROM synthetic tests | `python3 -m unittest discover -s verification/rom -p 'test_*.py'` | **34 tests, OK** (exit 0) |
| Research-integrity tests | `python3 -m unittest discover -s verification/research-integrity -p 'test_*.py'` | **100 tests, OK** (exit 0; 68 prior + 32 new R5 regression tests) |
| Research validator | `python3 verification/research-integrity/validate_research.py` | **487 passed, 0 failed, 0 skipped, 0 blocked** (exit 0; 277 prior + 210 narrow R5 checks; informational notes only) |
| Analyzer determinism / ROM identity | Prior R4 runs unchanged; no new R5 analyzer/ROM work | **not rerun** (no R5-related change to R4 analyzer or ROM) |

**R5 mechanical versus manual coverage.** The validator mechanically checks the
48 R5 requirement definitions/classes/uniqueness/references, the 16 ADR
identifiers/required fields/REQ-R5 and accepted-R4-ADR references,
D1–D5 group membership and headings/sub-decisions, proposed-versus-accepted
status consistency across register/owner table/ADR status lines, domain A–L
coverage, S1–S14 scenario coverage and closure disposition consistency. Semantics,
evidence labels, correctness of derived requirements, candidate quality, risks,
consequences, assumptions and whether prose implies unauthorized scope remain
manual review; the validator checks structure/internal consistency, not truth.
R5 checks skip cleanly when no R5 documents exist, so older fixtures remain
valid. No production build/typecheck exists in R5 (research/documentation only);
no engine implementation or build was authorized or performed.

## 6. Disposition

**CONDITIONAL PASS.**

R5 meets the authorized research scope: both corpora are reconciled with no
advance; domains A–L are comprehensively covered; 48 traceable R5 requirements
are derived; candidate approaches are compared; 14 cross-domain capability
scenarios are evaluated; 16 proposed ADRs with required fields are prepared in
five owner decision groups D1–D5; accepted R4 dependencies and explicit R4 gaps
are recorded; security/compatibility/evidence boundaries are explicit; narrow
R5 validation and regression tests pass; and owner review is prepared without
starting the owner decision process. No unauthorized implementation, editor,
converter, prototype, final format/API, corpus change, push or R6 work occurred.

It is **conditional**, not unconditional, because:

1. All 16 R5 ADRs are proposed only; no R5 ADR is accepted and the R5 owner
   decision process has not begun. Owner decision groups D1–D5 are prepared only.
2. R4 deferred decisions and new R5 gaps (campaign bootstrap/selection/profile
   registry, rules-provider contracts, editable family content models,
   authoring-core/preview boundaries, formats/schemas/APIs/editor UX) remain open
   for owner decisions and later design.
3. Original-game execution, upstream converter/corpus execution, JP ROM use,
   original visual/audio capture, rendering/audio backend prototypes and
   original-fidelity evidence remain blocked/unauthorized.
4. R5 adds no new runtime/ROM evidence; synthetic/static/modeled verification
   cannot establish original-game equivalence.

**Stop point.** Do not automatically accept any R5 ADR, begin the R5 owner
decision process, proceed to R6, start implementation, engine scaffolding,
converter construction, editor development, backend/runtime prototypes, final
APIs/schemas/serialization/mod package formats, security implementation or
captures without explicit owner authorization. Await explicit owner review and
further authorization. All proposed owner decision groups are prepared in
[R5-owner-decisions.md](R5-owner-decisions.md); none has been presented.
