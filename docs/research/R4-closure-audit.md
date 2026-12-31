# R4 Closure Audit

| Field | Value |
|---|---|
| Phase | R4 — modern engine architecture research |
| Scope audited | [R4-carry-forward-resolution.md](R4-carry-forward-resolution.md), [R4-architecture-research.md](R4-architecture-research.md), [R4-ADR-register.md](R4-ADR-register.md), [R4-owner-decisions.md](R4-owner-decisions.md), register updates, `verification/rom/analyze_r4_carryforwards.py`, narrow R4 validator checks |
| Evidence baseline | Active pins `CT@21d4d3d` (v1.5), `NSHVC@4bd88999` (6.43.1); US ROM static content `de5822f4…9312`; R3 accepted CONDITIONAL PASS |
| Disposition | **CONDITIONAL PASS — owner decisions D1–D5 recorded; no ADR pending; stop here** |

This audit checks the R4 completion criteria from the mandate. It does not
upgrade R3's CONDITIONAL PASS, authorize any ADR, start R5, or permit
implementation.

**Owner-review qualification note.** The owner provisionally accepted R4 as
CONDITIONAL PASS and required targeted qualifications of the Luau/converted-
content editability, transient state and aliases, determinism/timing, audio
fidelity limits and R4 research-integrity coverage. Those qualifications are
recorded in the carry-forward, architecture, ADR and owner-decision records.
On 2026-12-31 the owner accepted D1.1–D1.3 option 1, D2.1 option 2 /
D2.2–D2.4 option 1, D3.1–D3.3 option 1, D4.1–D4.3 option 1 and D5.1 option 1
as conceptual architecture directions (all 14 ADRs, ADR-R4-001–014),
retaining all documented qualifications and deferred decisions. The owner
decision process is complete; no ADR remains pending. R4 remains
**CONDITIONAL PASS** because the documented evidence limits and deferred
decisions remain. No implementation, backend, prototype, converter, capture,
schema, format, API or R5 authorization is granted.

## 1. Formal audit matrix

| # | Criterion | Evidence examined | Result | Basis / conditions |
|---:|---|---|---|---|
| 1 | Updated reference corpora reconciled | `CORPUS-UPDATE-f4e5f42-21d4d3d.md`, `CORPUS-UPDATE-NSHVC-9f26b1e-4bd88999.md`, README pins, prior commit `c0ad6e0`; working tree pins unchanged | **PASS** | Both deltas assessed and adopted; historical citations preserved; active pins consistent across research records. |
| 2 | Architecture-sensitive carry-forwards investigated or dispositioned | R4 carry-forward record; 18-row R3 register; US analyzer run | **PASS (bounded)** | 9 rows resolved US static scope (including VER-011 bounded disposition and VER-012 save-list evidence); 2 partial with explicit JP/runtime remainder; 1 dispositioned; 1 previously closed; 5 blocked with named missing evidence. No row silently upgraded to JP/runtime equivalence. |
| 3 | Every authorized domain A–K has documented coverage | Architecture record §§5–16; closure §2 below | **PASS** | All 11 domains (A decomposition, B timing, C state, D events/Luau, E battle, F rendering, G audio, H content, I persistence, J extensibility, K verification) contain recovered inputs, requirements, candidates, trade-offs and dispositions. |
| 4 | Candidate approaches compared against recovered requirements | Domain candidate tables; ADR candidate comparisons | **PASS** | Each domain compares at least two viable approaches (most compare 3–5) with advantages, disadvantages and requirement fit. Rejected options state why (e.g. mirroring hardware/RAM, monolithic battle, SPC emulator). |
| 5 | Material architectural assumptions explicit | Architecture record §4.1 assumptions A-R4-01…06; per-domain open assumptions; ADR assumption fields | **PASS** | Assumptions cover US-only scope, profile-based quirks, frame timing vs hardware, Luau role, audio fidelity and verification limits. |
| 6 | Cross-subsystem dependencies represented | Architecture §4 dependency table; handover descriptions in Domains C–I | **PASS** | Field/battle/scene handovers, presentation/audio events, content resolution, persistence, scripting host and verification hooks are mapped to producers/consumers, evidence and ADR. |
| 7 | Proposed decisions traceable to evidence | 14 ADRs with requirement IDs, evidence, constraints, candidates, consequences, assumptions and recommendation/status; owner status register | **PASS** | All 14 reference `REQ-R4-*` and recovered records/carry-forwards. ADR-R4-001–003 are accepted (D1.1–D1.3 option 1), ADR-R4-004–007 are accepted (D2.1 option 2; D2.2–D2.4 option 1), ADR-R4-008–010 are accepted (D3.1–D3.3 option 1), ADR-R4-011–013 are accepted (D4.1–D4.3 option 1) and ADR-R4-014 is accepted (D5.1 option 1) as conceptual directions on 2026-12-31, with qualifications/deferred decisions retained. The owner status register matches: 14 accepted, 0 pending. |
| 8 | Owner-dependent decisions clearly identified | ADR register §2 groups D1–D5; owner decision briefs D1–D5 | **PASS** | Five coherent owner groups with separated sub-decisions. D1–D5 are decided (recommended options accepted as conceptual directions only); no group remains open. All deferred decisions remain explicitly documented. |
| 9 | Unresolved questions have justified dispositions | Carry-forward §13; closure §4; per-domain open assumptions | **PASS (bounded)** | Blocked items name exact missing evidence (JP ROM, original execution, corpus execution, audio fidelity evidence, prototypes). Non-saved aliases have a bounded disposition, not an unsupported per-address proof. |
| 10 | Research integrity and provenance checks pass | Commands run below; analyzer determinism check; repository diff/status | **PASS** | 34/34 ROM synthetic tests, 68/68 research-integrity regression tests, 277/277 validator checks (68 prior R3 checks + 209 narrow R4 checks); analyzer output byte-identical across two runs. R4 evidence is S1/S2/E4, never claimed as S4 runtime. |
| 11 | No unauthorized implementation or final architectural commitment | Changed-file review: docs, README/register updates, one aggregate research harness, narrow research-validator checks/tests; no engine/converter source; no production scaffolding; no final schemas/formats/APIs | **PASS** | Only research records and bounded measurement/validation tooling added. All 14 ADRs are accepted as conceptual directions with deferred decisions retained (D1–D5); no implementation, final schema/format, API, backend, converter, capture, prototype or R5 work is authorized. Analyzer prints aggregate counts/ranges/names only and is not production implementation. Local commit only; not pushed. |

## 2. Domain coverage audit

| Domain | Required questions covered | Research location | ADR | Audit result |
|---|---|---|---|---|
| A Native engine decomposition | Lifecycle, game/campaign state, field/world, objects, events, battle sim/presentation, rendering, animation, audio, dialogue/UI, input, persistence, content validation, modding; responsibility-based alternatives; conventional C++ organization; no final dirs | §5, §4, §16 | ADR-R4-001 | Covered |
| B Simulation, timing, determinism | Logical time, cadence, subsystem clocks, budgets, priority/continuation, battle action ordering, animation, audio sync, pause/suspension, RNG ownership/persistence, arithmetic precision, deterministic replay; scanline separation | §6 | ADR-R4-002 | Covered |
| C State ownership and object identity | Campaign/scene/battle state, identity/references, lifetime, shared/transient state, interpreter state, save boundary, cross-subsystem communication, ECS consideration, consequences | §7 | ADR-R4-003 | Covered; no flat memory map |
| D Event execution and Luau | Five-family preservation, ordering, priority continuations, yielding/resumption, inter-object calls, sync/async, reentrancy, cancellation, interpreter state, error handling, debugging, determinism, mod isolation/resource limits, Luau coroutine caveat, candidates | §8 (+ ADR-R4-005/006/007) | ADR-R4-004…007 | Covered |
| E Battle architecture | Sim/rules/enemy/encounter/targeting/action/status/damage/healing/progression/presentation split; ordering/RNG/arithmetic/state; quirks vs corrections; authored rules extension; encounter composition from CBTL-CF-01 | §9 | ADR-R4-008 | Covered |
| F Rendering and presentation | Tiles/sprites/composition/camera/layers/transparency/palettes/animation/attachment/clipping/masking/transitions/parallax/scanline effects/battle/cinematic/resolution/aspect; SDL_Renderer vs SDL_GPU; no PPU/VRAM/OAM/DMA | §10 | ADR-R4-009 | Covered; backend not selected |
| G Audio architecture | Sequence playback, instruments/sample relationships, timing/sync, pitch/tuning, envelopes/effects, looping, SFX priority/interruption, music transitions, authored audio; driver disclaimers; no SPC/DSP emulator; evidence needed | §11 | ADR-R4-010 | Covered; conditional recommendation |
| H Native content and conversion boundaries | ROM input, revision ID, offline conversion, transformation, preservation, native loading/validation, authored content, mod overlays, total conversions, content organization/reference comparison, no ROM dependency, `game.dat` comparative | §12 | ADR-R4-011 | Covered; schemas/formats deferred |
| I Persistence and compatibility | Campaign/slot/character/inventory/flags/RNG/NG+, migration, content versioning, mod compatibility, missing/changed refs, validation/failure recovery; original vs native save distinction; no SRAM layout | §13 | ADR-R4-012 | Covered |
| J Extensibility foundations | Original campaigns/new chars/maps/enemies/items/techniques/rules/events/presentation/music/localization/total conversions; extension points and R5 constraints; no final mod API/package/editor/policy | §14 | ADR-R4-013 | Covered |
| K Verification architecture | Deterministic tests, golden traces, differential verification, arithmetic/RNG regression, scheduling, conversion validation, reference integrity, rendering/audio/save/synthetic content; authorized vs blocked evidence methods | §15 | ADR-R4-014 | Covered |

## 3. Carry-forward audit details

- **Register rows:** 18 (original register retained). **Verification identifiers
  are grouped inside rows** and not counted as 18 independent questions.
- **Resolved US static scope (9 rows):** CEVT-CF-01, CEVT-CF-03, CEVT-CF-04,
  CEVT-CF-05, CEVT-CF-08, CBTL-CF-01, CART-CF-01, VER-011 (bounded disposition),
  VER-012 (US save-list inspection). These are S1/S2 derived semantics plus E4
  static content; no runtime equivalence claim.
- **Partial with blocked remainder (2 rows):** CIN-CF-01 (runtime ending
  selection/sequence; JP ending content), CFIELD-CF-01 (JP place `0x58` and JP
  comparison).
- **Dispositioned/closed (2 rows):** CAUD-CF-01 (driver-level semantics out of
  authorized depth); VER-020 (previous US permutation identity; closed, not
  outstanding).
- **Blocked unchanged (5 rows):** CEVT-CF-06 and CEVT-CF-09 (JP ROM);
  CEVT-CF-07 (gameplay-observed execution); VER-001…006 (corpus execution);
  VER-022…026, 030–035, 038, 041 (runtime/JP).
- **R1 metric correction recorded:** R1's 53,727/88,718 alias figure reproduces
  only with count-only expansion excluding JP; byte-accurate US figures are
  57,977/90,397 (57,981/90,397 including JP). Qualitative aliasing conclusion
  stands.
- **Analyzer measurement:** `analyze_r4_carryforwards.py` reports 1,585/1,585
  memory operands classified across 34 places; 9,200 inter-object call
  instructions (`$02–$07` counts 3,391/260/3,565/1,023/145/816); `$D8` 522
  triggers; `$83` 1,471 enemy loads; `$FF` 320 commands split 36 scene starts,
  39 tunnel variants, 245 subcommands; 8 save ranges (2,100 bytes) with one
  saved RNG row. Two runs produced byte-identical JSON.

## 4. Evidence, limits and residual risks

**Evidence classes used in R4:**
- **S1/S2:** pinned reconstruction source facts and derived semantics
  (`CT@21d4d3d`), including all R3 carry-forward source reading.
- **E4:** US ROM static content (identity verified before analysis; aggregate
  counts/ranges only; read-only, no execution).
- **No new S4 runtime verification, no original-game execution, no upstream
  converter/corpus execution, no JP ROM evidence.**

**Residual risks / blocked evidence (conditions of this disposition):**

| ID | Risk / open item | Why it remains open | Consequence / next action owner may authorize |
|---|---|---|---|
| R4-R1 | JP content, dispatch applicability, command/text/scene/map parity | No Japanese ROM supplied; compare only with authorization | JP profile parity unverified; affects CIN-CF-01, CFIELD-CF-01, CEVT-CF-06/09, VER-011/012 JP claims, text/menu paths |
| R4-R2 | Runtime/gameplay behavior (ending selection, call nesting, encounter variation, command coverage, timing edge cases) | Original-game execution not authorized; converter execution not authorized | No gameplay-observed equivalence claim; trace/differential verification architecture ready for future authorization but unproven against original |
| R4-R3 | Audio fidelity architecture | Driver-level semantics unresolved; CAUD-CF-01 dispositioned; conversion/fidelity target unselected | ADR-R4-010 accepted conceptually (D3.3 option 1); playback representation/fidelity remains deferred and needs further audio-semantic evidence/owner review |
| R4-R4 | Rendering backend/visual fidelity | SDL_Renderer vs SDL_GPU requires prototypes; original visual captures blocked | ADR-R4-009 accepted conceptually (D3.2 option 1) and defers backend selection; required-effect checklist and owner scaling policy needed |
| R4-R5 | Luau authority and scripting API | D2.1 accepted as conceptual direction (shared semantic execution foundation; D2.1 option 2); final IR, capability API, serialization and editor deferred; R5 mod API not started | ADR-R4-004 accepted conceptually with deferred items retained; no API or format finalized |
| R4-R6 | Content/save schemas, original save import, overlays/mod compatibility | R4 forbids finalizing formats; R5 owns modding; owner may or may not want import | ADR-R4-011–013 accepted conceptually (D4.1–D4.3 option 1); schemas, formats, converter implementation, overlay precedence, save migration/import and mod API/package/editor/compatibility policy remain deferred; no format/import commitment made |
| R4-R7 | Synthetic tests/fixtures encode modeled semantics | No original reference captures; source-derived expectations can share modeling errors | Verification can catch regressions, not prove absolute original equivalence |
| R4-R8 | R4 analyzer lacks dedicated synthetic unit tests | Uses tested `romlib` primitives; verified by two deterministic runs and aggregate-count consistency | Treat as bounded research harness; add tests if extended |

## 5. Checks observed

Run after the D5 owner-decision edits were recorded:

| Check | Command | Result |
|---|---|---|
| ROM synthetic tests | `python3 -m unittest discover -s verification/rom -p 'test_*.py'` | **34 tests, OK** (exit 0) |
| Research-integrity tests | `python3 -m unittest discover -s verification/research-integrity -p 'test_*.py'` | **68 tests, OK** (exit 0; 28 new R4 regression tests) |
| Research validator | `python3 verification/research-integrity/validate_research.py` | **277 passed, 0 failed, 0 skipped, 0 blocked** (exit 0; informational notes only) |
| Analyzer determinism | `analyze_r4_carryforwards.py` twice with `cmp` | **byte-identical** US aggregate JSON (prior R4 run) |
| ROM identity | Analyzer identity check; harness requires SHA-1 `de5822f4…9312`; size 4,194,304 | **matched** (prior R4 run) |

**R4 mechanical versus manual coverage.** The validator now mechanically checks
the 42 R4 requirement definitions/classes/uniqueness/references, 14 ADR
identifiers/fields/requirement references, decision-group membership and group
headings/sub-decisions, proposed-versus-accepted status consistency across the
ADR register and owner status register, the 18 carry-forward dispositions and
counts against the R3 register, the architecture coverage table A–K and ADR set,
and the closure audit domain table/`CONDITIONAL PASS` text. Semantics, evidence
labels, candidate-comparison quality, consequences, risks and whether prose
counts match the analyzer remain manually reviewed; the validator checks
structure and internal consistency, not truth. The validator skips these R4
checks cleanly when a research tree has no R4 documents, so the prior R3 fixture
suite remains valid.

No production build/typecheck exists in R4 (research/documentation only); no
engine implementation or build was authorized or performed.

## 6. Disposition

**CONDITIONAL PASS.**

R4 meets every authorized completion criterion: corpora are reconciled,
architecture-sensitive carry-forwards are resolved/dispositioned or explicitly
blocked, all domains A–K are covered against recovered requirements, candidate
approaches are compared with trade-offs, assumptions and cross-subsystem
dependencies are explicit, all 14 ADRs trace to evidence and are accepted as
conceptual directions for D1–D5 (D5.1 option 1 included), owner decision groups
D1–D5 are all decided, and research-integrity checks pass. No unauthorized
implementation, final architecture, final schema/format, backend, converter,
capture, prototype, R5 work, or push occurred.

It is **conditional**, not unconditional, because:

1. The owner decision process is complete for D1–D5, but all 14 ADRs are
   accepted only as conceptual directions with all documented qualifications
   and deferred decisions retained. No implementation, final schema/format/
   API, backend, converter, capture, prototype or R5 work is authorized.
2. JP parity and runtime-observed behavior remain blocked by missing
   authorization/supply; they are explicitly not claimed.
3. Audio playback representation/fidelity and the rendering backend remain
   deferred under the accepted D3 conceptual directions; they require further
   evidence/prototypes and owner decisions.
4. R4 evidence is S1/S2/E4 only; no new runtime equivalence verification exists.

**Stop point.** R5, implementation, converter construction, final schemas/
formats/APIs, prototypes, captures and engine scaffolding must not begin without
explicit owner authorization. All owner decision groups D1–D5 are decided; all
14 ADRs are accepted as conceptual directions only, with qualifications and
deferred decisions retained, as recorded in
[R4-owner-decisions.md](R4-owner-decisions.md). No implementation, format,
API or expanded scope is authorized by this audit.
