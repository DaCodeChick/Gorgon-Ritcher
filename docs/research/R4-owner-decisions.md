# R4 Architecture Owner Decision Review

| Field | Value |
|---|---|
| Status | **Owner decision process complete for D1–D5 (2026-12-31).** R4 remains **CONDITIONAL PASS** because the documented evidence limits and deferred decisions remain; no implementation or R5 authorization. |
| ADR status | **All 14 ADRs (ADR-R4-001–014) accepted as conceptual directions** (D1.1–D1.3 option 1; D2.1 option 2; D2.2–D2.4 option 1; D3.1–D3.3 option 1; D4.1–D4.3 option 1; D5.1 option 1; 2026-12-31) with all qualifications and deferred decisions retained. No ADR remains pending. No implementation, schema, format, converter, capture or R5 authorization. |
| Presentation state | **D1–D5 decided; no group awaits a response.** |
| Basis | R4 research at commit `39c0b1b`, owner conditional acceptance and targeted qualifications, [R4-ADR-register.md](R4-ADR-register.md), [R4-architecture-research.md](R4-architecture-research.md), [R4-carry-forward-resolution.md](R4-carry-forward-resolution.md) |

This record prepares the five owner decision groups D1–D5. Groups keep their
existing identifiers and membership. Groups are presented one at a time,
starting with D1. The owner may accept a recommendation, select another
candidate, accept with qualifications, request further investigation, supply a
custom decision, or defer. D1–D5 have been decided (D1.1–D1.3 option 1;
D2.1 option 2; D2.2–D2.4 option 1; D3.1–D3.3 option 1; D4.1–D4.3 option 1;
D5.1 option 1; 2026-12-31). Acceptance of one group did not automatically
accept any other group. Acceptance of a conceptual direction does not authorize implementation,
final APIs, schemas, formats, backend prototypes, converter work, R5 or any
expanded scope.

## 1. Review preparation

### 1.1 Accepted research findings

The owner accepted the R4 research as CONDITIONAL PASS and accepted these
findings within their documented evidence boundaries:

- Script-driven encounter composition through field enemy objects.
- Explicit field-to-battle handover and restoration semantics.
- Terminal field-to-scene execution handovers.
- US-static recovery of RNG persistence.
- Distinct field and battle animation timing and completion behavior.
- Separation of original map content from converter-generated widescreen scenery.
- Recovered inter-object invocation and continuation behavior.
- Existing Japanese-ROM and runtime-verification limitations.

No proposed ADR was accepted by that instruction.

### 1.2 Reference corpus status

Checked read-only on 2026-12-31; no upstream advance occurred since R4.

| Corpus | Active revision | Branch | Version / tags | Working tree | Action |
|---|---|---|---|---|---|
| `chronotrigger` | `21d4d3d294a559fdac7b7f01661db0d1b462fdd7` | `main` | `v1.5` tag at parent `70c6290`; `describe` = `v1.5-1-g21d4d3d` | clean | Matches active pin; no delta assessment needed |
| `nativeshvc` | `4bd88999197840fb145c3bacb028a2e7639bbf5d` | `main` | API 6.43.1; `describe` = `exact-console-3.0-177-g4bd8899` | clean | Matches active pin; no delta assessment needed |

Both pins and identifiers are recorded in `docs/research/README.md`, the corpus
update records and the R4 records. Historical citations remain against their
original commits.

### 1.3 Targeted qualifications applied

| Review item | Qualification applied | Records changed |
|---|---|---|
| 2.1 Luau authority and converted-content editability | Converted original events are editable, inspectable semantic content, not opaque bytecode. Recommended direction becomes a shared semantic execution foundation with family-aware native semantic execution, Luau extension/replacement/composition capabilities and origin/traceability mapping. All eight requested capabilities are mapped; the four owner candidates are compared. IR, script language, serialization, capability API and editor architecture remain undecided. | Architecture Domains D, H, requirements REQ-R4-016/020/039, ADR-R4-004/011/013, decision brief D2.1/D4.1 |
| 2.2 Transient state and memory aliases | Persistence and semantic importance are separated. State is classified as persistent semantic, transient semantic, intentional shared, context-dependent storage reuse, incidental implementation scratch, or unresolved alias behavior. Unsaved semantic state is retained by its owner; remaining aliases are no longer labelled proven incidental scratch. No RAM layout is reproduced. | Carry-forward §§4–5, 14; architecture requirements REQ-R4-012/015 and Domain C; ADR-R4-003; decision brief D1.3 |
| 2.3 Determinism and original timing | Fixed-step logical simulation remains a candidate. Fixed-width arithmetic only where recovered semantics depend on it; floating-point permitted elsewhere. Variable-rate presentation cannot change outcomes. Original throughput gates are explicit compatibility policies only where observable; authored content does not inherit original restrictions. No hardware-emulation “authenticity” mode. | Architecture requirements REQ-R4-006/009 and Domain B; ADR-R4-002; decision brief D1.2 |
| 2.4 Audio fidelity limitations | Explicit split between safe-now recommendations (cue/policy/backend/content separation, sequence-capable resource model, no emulator) and evidence-dependent choices (original-music representation, playback fidelity, exact timing/loops/SFX details). No premature stem-only or sequence-engine lock-in. | Architecture requirements REQ-R4-028/029/030 and Domain G; ADR-R4-010; decision brief D3.3 |
| 2.5 R4 research-integrity coverage | Narrow validator checks added for R4 requirements, ADR identifiers/references/fields, decision groups and statuses, carry-forward dispositions, and coverage/closure summaries. See §1.4. | `verification/research-integrity/validate_research.py`, `test_validate_research.py`, this section and R4 closure audit |

### 1.4 R4 research-integrity coverage

The existing 68 validator checks and 40 regression tests were accepted as prior
results. They did not inspect the newly added R4 records. A targeted extension
now adds narrow R4 checks (277 total in the current tree) and 28 R4 regression
tests (68 total); it checks the following R4 properties mechanically. The
remaining properties are manual review.

**Mechanically validated (narrow R4 checks; exact check count varies with
pending versus accepted status rows):**

- Exactly 42 R4 requirements defined in the architecture record, with IDs
  `REQ-R4-001`…`REQ-R4-042`, allowed classes `ESS`/`BND`/`ADV`, and unique R4
  requirement definitions across research documents.
- Every `REQ-R4-*` reference in the R4 records resolves to a defined requirement.
- Exactly 14 ADR identifiers `ADR-R4-001`…`ADR-R4-014`, unique, with required
  ADR fields and at least one valid requirement reference per ADR.
- Every ADR belongs to exactly one decision group D1–D5, group membership
  agrees between the ADR register and this record, and group headings exist.
- ADR proposed-versus-accepted status matches the decision status register;
  all D1–D5 statuses are accepted with recorded owner decisions.
- Carry-forward register has 18 rows whose IDs match the R3 register; each row
  has one allowed disposition; counts match the summary table.
- Architecture coverage table covers domains A–K, references only defined ADRs,
  and includes every ADR; closure audit domain summary covers A–K and states a
  disposition; owner decision briefs have D1–D5 group headings and sub-decisions.

**Reviewed manually (not mechanically proved):**

- Semantic quality and sufficiency of the candidate comparisons, risk analysis,
  consequences, assumptions and deferred items in each decision brief.
- Correctness of recovered-behaviour descriptions and their evidence labels
  (S1/S2/E4 versus runtime claims).
- Truth of prose metrics not derived from R4 structure (for example ROM-backed
  aggregate counts in the carry-forward record; these come from the deterministic
  analyzer, not the validator).
- Whether owner qualifications were interpreted with the intended meaning and
  whether future accepted decision text matches the owner's exact wording.
- Whether any recommendation silently expands scope or implies implementation
  authorization.

### 1.5 Owner review procedure

For each group, the owner may: accept the recommendation; select another
candidate; accept with qualifications; request further investigation; supply a
custom decision; or defer. After the owner responds, the exact authorized
decision and qualifications are recorded here, ADR statuses are updated, affected
recommendations and requirements are reconciled, a local commit records the
change, and only then is the next group presented. Each decided group was
recorded and committed before the next group was presented. All five groups
were decided by 2026-12-31. R4 remains CONDITIONAL PASS because its blocked
evidence and deferred decisions are unchanged.

## 2. Decision status register

This table is the structured status record for owner decisions. `pending owner
review` means the ADR remains proposed and has no owner authorization. Any future
accepted row must record the exact authorized decision and qualifications in the
last column and match the ADR status.

| ADR | Group | Status | Owner decision |
|---|---|---|---|
| ADR-R4-001 | D1 | accepted — option 1 | 2026-12-31 owner accepted D1.1 option 1: responsibility-based modular core. Conceptual decision only; all documented qualifications and deferred decisions retained; no implementation or R5 authorization. |
| ADR-R4-002 | D1 | accepted — option 1 | 2026-12-31 owner accepted D1.2 option 1: fixed-step logical simulation with deterministic ordered phases, variable-rate-dependent presentation, and qualified compatibility policies. Conceptual decision only; all documented qualifications and deferred decisions retained; no implementation or R5 authorization. |
| ADR-R4-003 | D1 | accepted — option 1 | 2026-12-31 owner accepted D1.3 option 1: domain-owned semantic state with six-way classification, explicit handovers and generational actor handles. Conceptual decision only; all documented qualifications and deferred decisions retained; no implementation or R5 authorization. |
| ADR-R4-004 | D2 | accepted — option 2 | 2026-12-31 owner accepted D2.1 option 2: shared semantic execution foundation for converted and authored content, with editable semantic converted content, family-aware native executors and Luau composition. Conceptual decision only; all documented qualifications and deferred decisions retained; no implementation or R5 authorization. |
| ADR-R4-005 | D2 | accepted — option 1 | 2026-12-31 owner accepted D2.2 option 1: terminal scene context plus fresh field entry for the original profile, with optional resumable mode reserved for authored content. Conceptual decision only; all documented qualifications and deferred decisions retained; no implementation or R5 authorization. |
| ADR-R4-006 | D2 | accepted — option 1 | 2026-12-31 owner accepted D2.3 option 1: actor-scoped callable functions with explicit continuation frames and host wait/preemption/invalidation services. Conceptual decision only; all documented qualifications and deferred decisions retained; no implementation or R5 authorization. |
| ADR-R4-007 | D2 | accepted — option 1 | 2026-12-31 owner accepted D2.4 option 1: distinct execution semantics for menu, world and help text over shared formatting/glyph/locale services. Conceptual decision only; all documented qualifications and deferred decisions retained; no implementation or R5 authorization. |
| ADR-R4-008 | D3 | accepted — option 1 | 2026-12-31 owner accepted D3.1 option 1: battle simulation/rules core with an event interface to presentation and content/profile data. Conceptual decision only; all documented qualifications and deferred decisions retained; no implementation or R5 authorization. |
| ADR-R4-009 | D3 | accepted — option 1 | 2026-12-31 owner accepted D3.2 option 1: backend-neutral logical 2D presentation contract with backend chosen after future authorized prototypes. Conceptual decision only; all documented qualifications and deferred decisions retained; no implementation or R5 authorization. |
| ADR-R4-010 | D3 | accepted — option 1 | 2026-12-31 owner accepted D3.3 option 1: separate cue/policy, backend and content resources now; sequence-capable resource model; playback representation/fidelity conditional on further audio evidence. Conceptual decision only; all documented qualifications and deferred decisions retained; no implementation or R5 authorization. |
| ADR-R4-011 | D4 | accepted — option 1 | 2026-12-31 owner accepted D4.1 option 1: offline converter to versioned native content sets resolved by a content layer, with scoped IDs, editable semantic scripts and composition/replacement readiness. Conceptual decision only; all documented qualifications and deferred decisions retained; no implementation, schema, converter or R5 authorization. |
| ADR-R4-012 | D4 | accepted — option 1 | 2026-12-31 owner accepted D4.2 option 1: versioned semantic snapshot with validation, migrations, content and mod references and atomic slots. Conceptual decision only; all documented qualifications and deferred decisions retained; no implementation, schema, converter or R5 authorization. |
| ADR-R4-013 | D4 | accepted — option 1 | 2026-12-31 owner accepted D4.3 option 1: capability and content-provider seams with profiles, editable semantic scripts and a sandboxed Luau tier; R5 designs the mod surface. Conceptual decision only; all documented qualifications and deferred decisions retained; no implementation, schema, format, API, editor or R5 authorization. |
| ADR-R4-014 | D5 | accepted — option 1 | 2026-12-31 owner accepted D5.1 option 1: deterministic, headless simulation with trace/snapshot/replay hooks, content validation, provenance-tagged golden fixtures and synthetic authored-content tests. Conceptual decision only; all documented qualifications and deferred decisions retained; no implementation, original-execution or R5 authorization. |

### D1 owner decision (2026-12-31)

**Exact owner response:** "D1.1: Accept option 1. D1.2: Accept option 1. D1.3: Accept option 1."

**Authorized decision:** D1.1 option 1 (responsibility-based modular core,
ADR-R4-001); D1.2 option 1 (fixed-step logical simulation with deterministic
ordered phases, variable-rate-dependent presentation, and qualified
compatibility policies, ADR-R4-002); D1.3 option 1 (domain-owned semantic state
with six-way classification, explicit handovers and generational actor handles,
ADR-R4-003). These are owner-approved **conceptual architecture decisions
only**.

**Qualifications preserved:** all documented qualifications remain in force.
In particular: fixed-width arithmetic only where recovered semantics depend on
it; floating-point is not prohibited; variable-rate presentation cannot change
gameplay outcomes; original throughput limits are compatibility policies only
where observable; authored content does not inherit original restrictions; no
hardware-emulation mode; persistence and semantic importance are independent;
transient semantic state is retained even when unsaved; only proven incidental
scratch is discarded; unresolved aliases stay open; no RAM/WRAM/SRAM layout is
reproduced; and no silent correction of original observable behavior is
allowed.

**Dependent recommendations requiring reconsideration:** no D2–D5
recommendation is invalidated by D1. Recommendations in D2–D5 that depend on
the D1.1 boundaries, D1.2 timing and D1.3 state ownership must be checked
against these accepted directions when each group is presented. D2 was
presented next after D1; D3–D5 remained prepared and not yet presented at that
time.

**Requirements and constraints reconciliation:** no R4 requirement or standing
constraint changed. REQ-R4-001–REQ-R4-015, REQ-R4-035, REQ-R4-037 and
REQ-R4-042 remain as qualified. ADR-R4-001–003 move from proposed to accepted;
all deferred decisions in the D1 briefs remain deferred.

## D1 — Engine shape, timing and state

**Presentation status:** Decided 2026-12-31 — D1.1 option 1, D1.2 option 1 and D1.3 option 1 accepted as conceptual architecture decisions. All documented qualifications and deferred decisions retained; no implementation or R5 authorization.

**Decision being requested:** Decide three independently consequential
directions for the engine foundation: D1.1 engine decomposition, D1.2 simulation
timing/determinism policy, and D1.3 state ownership/identity. They are separated
so the owner can accept, qualify, change or defer each one independently.

**Affected ADRs:** ADR-R4-001 (D1.1), ADR-R4-002 (D1.2), ADR-R4-003 (D1.3).

**Relevant recovered requirements:** REQ-R4-001–REQ-R4-015, REQ-R4-035,
REQ-R4-037, REQ-R4-042. Details: D1.1 covers REQ-R4-001–004, 011, 012, 038;
D1.2 covers REQ-R4-005–010, 042; D1.3 covers REQ-R4-011–015, 035, 037.

**Established constraints:** C++23, SDL3, Luau, AGPL-3.0; hardware-independent
native execution; no SNES emulator or compatibility layer; no ROM at normal
runtime; preserve the game, not the machine; no RAM/WRAM/SRAM layout as native
state or save format; no mandatory original hardware limits for authored
content; no silent correction of original observable behavior; no reproduction
of upstream source or extracted game content; no implementation, final APIs,
schemas or formats are authorized by a conceptual acceptance.

### D1.1 — Engine decomposition (ADR-R4-001)

**What accepting commits the project to:** the selected responsibility boundary
for the engine and the interface direction between simulation, content,
presentation and platform. It does not select directory layout, module names,
public interfaces, dependencies, or implementation structure.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | **Responsibility-based modular core (recommended):** platform/app, content layer, simulation domains (field, world, battle, scene, state, event, RNG) and presentation/audio/render/UI adapters, with explicit interfaces and headless simulation | Commits to responsibility boundaries and explicit typed handovers instead of shared memory. Original fidelity: different interpreter families and handovers remain explicit and testable. Authored/modding: content, rules, scripts and presentation/audio providers become replaceable seams; no mod API yet. Verification: domains and handovers can be tested headlessly with deterministic trace hooks. | Interface design effort; risk of over-layering or leaky views; must stop domain boundaries from encoding CT-only limits. |
| 2 | **Service/actor-bus-oriented core:** many small peer services communicate through a bus | Commits to flexible service composition where actors/movement/UI/scripts are peers. Original fidelity: ordering, priority, waits and handover order must be reconstructed across services, raising semantic-loss risk. Authored/modding: flexible local replacement, but implicit dependencies and message contracts are harder to version. Verification: deterministic ordering and cross-service tests are harder; tracing crosses more boundaries. | Hidden coupling; timing/tie/ordering bugs; overhead and difficult persistence boundaries. |
| 3 | **ECS-first core:** entities/components/systems are the primary architecture | Commits to ECS as the organising model. Original fidelity: script continuations, actor-scoped call stacks, campaign state and terminal handovers map awkwardly onto components. Authored/modding: flexible data composition, but script/persistence compatibility and mod APIs become tied to ECS shape. Verification: deterministic queries/ordering need strict rules; whole-domain snapshots are harder. | Extra complexity without evidence it is needed; campaign and interpreter state fit poorly. |
| 4 | **Custom/other direction** supplied by owner | Depends on the explicit custom decision. | Must be assessed against standing constraints and R4 findings before adoption. |

**Recommended alternative and rationale:** Option 1. Recovered behavior is
naturally grouped by responsibility and ownership (field/world/battle/scene,
event families, content, presentation, persistence), and explicit handovers are
already evidenced. A modular core keeps those handovers typed and testable,
supports independent authored content, and avoids copying upstream directories
or memory regions. ECS may still be used inside a domain later if justified.

**Rejected direction:** mirroring upstream source directories or original
memory regions (violates preserve-the-game and owner decision OD-R1-02).

**Significant disadvantages and risks:** up-front interface design; possible
over-fragmentation; presentation/content leakage unless interfaces stay narrow;
no proof yet that boundary granularity is optimal.

**Consequences:** *Original-content fidelity:* preserves distinct execution
models and handovers without hardware layouts. *Authored content/modding:*
creates extension seams (content layer, rules/profile providers, script host,
presentation/audio providers) while leaving final APIs/packages to R5.
*Verification:* headless domain and handover tests become possible; contract
tests and trace hooks are required.

**Dependencies:** D1.2 clock/timing policy applies across simulation domains;
D1.3 state ownership defines domain data/handover contracts; D2.1 scripting,
D3.1 battle, D4.1 content and D5.1 verification depend on these boundaries.

**Assumptions and limitations:** UI/dialogue placement across presentation and
text execution remains open; interface breadth and ECS usefulness are unproven;
no final C++ project layout is selected.

**Deferred after acceptance:** directories/modules, dependency choices, public
interfaces, final component/service decomposition, implementation, R5 mod API.

### D1.2 — Simulation timing and determinism (ADR-R4-002)

**What accepting commits the project to:** the clock/determinism contract for
gameplay simulation and the rule for original compatibility versus authored
content. It does not fix a numeric tick rate, phase list, scheduler code, replay
format or language types.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | **Fixed-step logical simulation with deterministic ordered phases, decoupled variable-rate presentation, and qualified compatibility policies (recommended)** | Commits gameplay state to logical ticks with explicit sub-phases; presentation may run at a variable rate without changing outcomes. Fixed-width arithmetic only where recovered semantics depend on it; floating-point allowed elsewhere under deterministic gameplay/hash rules. Original throughput gates become explicit compatibility policies only where observable; authored content selects its own timing/capacity/arithmetic rules. Stream-owned RNG draws remain deterministic and persisted per stream rules. No hardware-emulation mode. | Original fidelity: recovered waits, turns, battle clocks, RNG order and animation completion can be preserved by the CT profile without scanline emulation. Authored/modding: new content can choose different cadence/limits and is not forced into SNES constraints. Verification: trace/replay, RNG and arithmetic regression are practical. | Phase order and tie-breaking must be defined carefully; identifying which throughput gates are observable needs evidence; floating-point deterministic evaluation/hashing needs policy. |
| 2 | **Event-driven timestamp scheduler core** using logical timestamps/priority queue | Commits scheduling to events rather than fixed phases. Original fidelity: polling waits, per-frame fairness, preemption order and stall semantics are hard to preserve; authored content may gain flexible async timing. Verification: deterministic tie handling becomes difficult; golden traces depend on queue policy. | Subtle ordering/preemption regressions; more complexity to match recovered field/battle cadence. |
| 3 | **Variable delta-time gameplay simulation** | Commits gameplay logic to wall-clock deltas. Original fidelity: breaks frame-counted waits, animation timing and deterministic RNG/consumption order. Authored/modding: convenient for some real-time designs but conflicts with replay/preservation. Verification: golden traces/replays are not reliable. | Nondeterminism; frame-rate-dependent gameplay; regression tests become fragile. |
| 4 | **Hardware timing/scanline emulation or one universal timing/arithmetic policy** | Rejected for original profile: recreates SNES scheduling/hardware limits; universal policy either imposes original restrictions on authored content or drops needed original width semantics. | Contradicts preserve-the-game and no-emulator constraints. |
| 5 | **Custom/other direction** supplied by owner | Depends on the explicit custom decision. | Must satisfy determinism, fidelity and authored-content constraints. |

**Recommended alternative and rationale:** Option 1. It matches recovered
frame/tick semantics and deterministic verification while explicitly avoiding
unnecessary restrictions. Fixed-width arithmetic is confined to recovered
semantic dependencies; floating-point is not banned. Variable-rate rendering
does not change gameplay outcomes. Original throughput limitations are
compatibility policies only where observable. Authored content does not inherit
original timing, capacity or arithmetic limits automatically. No
hardware-emulation “authenticity profile” is introduced.

**Significant disadvantages and risks:** more than one timing policy/profile
must be documented; original “authentic” pacing outside observable effects is
not provided; phase ordering bugs can still alter tie cases; floating-point
replay rules must be defined where allowed.

**Consequences:** *Original-content fidelity:* preserves observable ordering,
RNG consumption, waits, clocks, animation completion and required fixed-width
behavior through the content profile. *Authored content/modding:* can use
different cadence/capacity rules and floating-point where deterministic gameplay
rules define it; mods must obey deterministic scheduling/RNG contracts.
*Verification:* enables deterministic simulation/replay, arithmetic/RNG
regression and scheduling tests; original timing equivalence still needs blocked
runtime evidence.

**Dependencies:** D1.1 provides domain phases; D2.2/D2.3 define scene and actor
continuations; D3.1/D3.3 depend on action/audio cue timing; D5.1 traces record
ticks, phases, RNG draws and snapshots.

**Assumptions and limitations:** exact tick rate/phase list; which throughput
gates affect observable behavior; where fixed-width arithmetic ends; floating
evaluation/hash rules; audio latency compensation. JP/runtime verification
remains blocked.

**Deferred after acceptance:** numeric tick constants, exact scheduler/phase
implementation, arithmetic helper implementation, profile schema, replay/trace
format, language type policy, implementation.

### D1.3 — State ownership, object identity and persistence boundary (ADR-R4-003)

**What accepting commits the project to:** the semantic state model, ownership
and identity direction, and the rule that transient/unsaved semantic state is
kept. It does not select a serialization format, state schema, mod state API, or
ECS technology.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | **Domain-owned semantic state with six-way classification, explicit handover records and generational actor handles (recommended)** | Commits state to semantic categories: persistent, transient, intentional shared, context-dependent storage reuse, incidental implementation scratch, unresolved alias behavior. Transient semantic state (RNG indices, continuations, scheduler order, handovers, animation/battle/scene state) is retained by its owner even when unsaved. Intentional shared state uses typed owners/handover contracts; context reuse keeps semantic roles but drops byte overlap; only proven incidental scratch is discarded; unresolved aliases stay open. Script-visible actors use stable scoped IDs/handles with invalidation rules. Original fidelity: preserves observable effects of unsaved state and handovers without reproducing WRAM. Authored/modding: state domains can gain declared extensions later; stable script references. Verification: semantic snapshots, handover tests and state-owner tests are practical. | Requires stronger explicit domain models/interfaces and careful classification of recovered state; persistent vs transient debugging snapshot policy must be defined; some alias roles remain unresolved. |
| 2 | **Global semantic key-value state registry** | Commits state to centrally addressable semantic keys. Original fidelity: global coupling can obscure ownership/handover timing and invalidation. Authored/modding: mods can inspect/override easily if unrestricted, raising safety/compat risks. Verification: simple lookup tests, weak lifetime/ownership guarantees. | Hidden coupling; harder deterministic lifetime validation; accidental persistence of transient state. |
| 3 | **ECS-first state for campaign and transient data** | Commits all state to entity/component form. Original fidelity: campaign data, call stacks and handover payloads fit poorly; risk of semantic loss. Authored/modding: flexible composition but persistence/migration and script-state APIs shape-locked. Verification: serialization and continuation tests become complex. | Migration/handover complexity; not justified by evidence. |
| 4 | **Native WRAM/address mirror** | Rejected: treats storage as semantics and preserves aliases/hardware limits. | Contradicts owner decisions and preserve-the-game. |
| 5 | **Custom/other direction** supplied by owner | Depends on the explicit custom decision. | Must satisfy no-RAM-layout and transient-state retention constraints. |

**Recommended alternative and rationale:** Option 1. It matches the recovered
evidence: persistence is independent of semantic importance, unsaved state can
drive observable behavior, and original storage aliases are not semantic
owners. Separate categories prevent both mistakes: copying RAM layout and
discarding unsaved behavior. ECS remains an optional internal pattern inside a
domain, not a mandated architecture.

**Significant disadvantages and risks:** classification of every recovered role
is not complete; unresolved aliases may later become semantic state; explicit
handover/ownership contracts cost design effort; debugging snapshots must say
which state categories they include.

**Consequences:** *Original-content fidelity:* preserves transient observable
state, handover and invalidation semantics; original save import, if wanted, is a
separate converter, not a layout requirement. *Authored content/modding:* scoped
actor identity and owned state help stable scripts/content; mod state extension
policy stays R5. *Verification:* persistent/transient state tests, handover
tests, snapshot/debugging and save migration can be checked without SRAM layout
comparison.

**Dependencies:** D1.1 domain boundaries; D2.3 actor continuation/invalidation;
D3.1/D3.3 battle/audio transient state; D4.2 persistence; D5.1 snapshots/traces.

**Assumptions and limitations:** complete campaign field set (JP included);
unresolved alias behavior; script-variable scoping edge cases; debugging
snapshot scope; mod state policy; whether original-save import is desired;
JP/runtime evidence blocked.

**Deferred after acceptance:** state schemas, save serialization/versioning
format, actor-handle API, mod state-section API, ECS adoption, original-save
import tool, implementation.

### D1 — group summary, dependencies and deferred items

**Recommended combination:** D1.1 option 1 + D1.2 option 1 + D1.3 option 1.
Each is a separate choice; selecting one does not accept the others.

**Significant disadvantages and risks across the group:** explicit interfaces
and state categories add design work; deterministic timing/floating/hash policy
needs precision; recovered throughput gates and alias roles may stay
unresolved; benefit of ECS is unproven; all recommendations remain subject to
unavailable JP/runtime evidence.

**Dependencies on other groups:** D1.1 sets boundaries for D2.1, D3.1, D4.1 and
D5.1. D1.2 sets timing for D2.2/D2.3, D3.1 and D5.1. D1.3 sets state ownership
for D2.3, D3.3, D4.2 and D5.1. Acceptance of D1 does not accept D2–D5.

**Decisions deferred after acceptance:** implementation, final directory layout,
public interfaces, final content/save schemas and serialization formats, mod
APIs, numeric tick constants, profile formats, replay hash format and original
hardware emulation (not authorized). R5 and backend prototypes remain blocked
until separately authorized.

## D2 — Scripts, scenes and text

**Presentation status:** Decided 2026-12-31 — D2.1 option 2, D2.2 option 1, D2.3 option 1 and D2.4 option 1 accepted as conceptual architecture decisions. All documented qualifications and deferred decisions retained; no implementation or R5 authorization.

### D2 owner decision (2026-12-31)

**Exact owner response:** "D2.1: Option 2. D2.2: Option 1. D2.3: Option 1. D2.4: Option 1."

**Authorized decision:** D2.1 option 2 (shared semantic execution foundation for
converted and authored content with editable semantic converted content,
family-aware native semantic executors and Luau composition, ADR-R4-004);
D2.2 option 1 (terminal scene context and fresh field entry for the original
profile, with optional resumable mode reserved for authored content,
ADR-R4-005); D2.3 option 1 (actor-scoped callable functions with explicit
continuation frames and host wait/preemption/invalidation services,
ADR-R4-006); D2.4 option 1 (distinct menu, world and help text execution
semantics over shared formatting/glyph/locale services, ADR-R4-007). These are
owner-approved **conceptual architecture decisions only**.

**Qualifications preserved:** all documented qualifications remain in force.
In particular: converted original events remain editable, inspectable,
replaceable, extensible and composable with authored content; there is no
second-class original-content payload; original execution semantics are
preserved but original instruction encoding is not; no IR, script language,
serialization format, capability API, editor architecture, scene schema or mod
packaging is finalized; original scene handover stays terminal and ending
selection stays content-driven; actor call/return, wait, invalidation and
level-unwind semantics are explicit; the three text facilities keep distinct
execution semantics; and JP/runtime claims stay blocked.

**Dependent recommendations requiring reconsideration:** no D3–D5
recommendation is invalidated by D2. Recommendations in D3–D5 that depend on
the D2.1 execution/content foundation, D2.2 scene ownership, D2.3 actor
continuation model or D2.4 text services must be checked against these accepted
directions when each group is presented. D3 was presented next after D2; D4–D5
remained prepared and not yet presented at that time.

**Requirements and constraints reconciliation:** no R4 requirement or standing
constraint changed. REQ-R4-002, REQ-R4-006, REQ-R4-007, REQ-R4-013,
REQ-R4-016–REQ-R4-020, REQ-R4-025, REQ-R4-032, REQ-R4-038 and REQ-R4-039 remain
as qualified. ADR-R4-004–007 move from proposed to accepted; all deferred
decisions in the D2 briefs remain deferred.

**Decision being requested:** Decide four independently consequential directions: D2.1 event execution and converted-content editability, D2.2 scene/cinematic handover, D2.3 inter-object invocation and continuation, and D2.4 text execution/localization.

**Affected ADRs:** ADR-R4-004 (D2.1), ADR-R4-005 (D2.2), ADR-R4-006 (D2.3), ADR-R4-007 (D2.4).

**Relevant recovered requirements:** REQ-R4-002, REQ-R4-006, REQ-R4-007, REQ-R4-013, REQ-R4-016–REQ-R4-020, REQ-R4-025, REQ-R4-032, REQ-R4-038, REQ-R4-039. (Specific lists appear in each sub-decision.)

**Established constraints:** Preserve original execution semantics, not original machine-oriented instruction encoding; converted content must remain meaningfully editable, inspectable, replaceable, extensible and composable with authored content; no two unequal content classes; preserve family-specific scheduling/state (field turns, call stacks, scene tasks, text pacing); Luau is authorized and its coroutines are not automatically the original scheduler; no final IR, script language, serialization format, capability API, editor or mod packaging in R4; JP/runtime claims remain blocked.

### D2.1 — Event execution, converted-content editability and Luau role (ADR-R4-004)

**What accepting commits the project to:** the event-content class model, execution approach and Luau integration direction. It does not finalize an IR, script language, serialization format, capability API, editor architecture or mod replacement policy.

**Required capabilities the chosen direction must support:** editing converted original events; replacing original event behavior; adding new events to converted campaigns; extending original maps/encounters/characters/items/techniques; authoring entirely new campaigns; replacing/extending gameplay rules through authorized scripting interfaces; combining converted and authored content; debugging/inspecting converted event programs; maintaining semantic traceability after modification. The granular provision map is in architecture Domain D.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | **Native semantic executors with an editable semantic content representation and Luau extension capabilities** | Commits to native semantic execution and editable converted content, with Luau extensions. Original fidelity: strong if family semantics are modeled. Authored/modding: converted content is editable; Luau can extend; risk that original and authored content remain separate representations/runtimes unless unified. Verification: native deterministic traces possible; cross-class composition needs tests. | Two unequal content classes unless converted and authored content share a representation/resolver; editing/traceability workflow still needed. |
| 2 | **Shared semantic execution foundation supporting converted and authored content (recommended)** | Commits to one semantic content/runtime foundation for both converted and authored events, with family-aware executors and native execution of recovered semantics. Converted events are first-class editable semantic content with stable IDs and origin mapping; authored events use the same path; Luau supplies permitted extension/replacement/composition handlers. Original fidelity: preserves family scheduling/continuations/arithmetic/RNG/handovers through family-aware runtime. Authored/modding: converted events can be modified, replaced, extended and composed with new content; one debugging/trace model. Verification: shared validation, traces and origin/edit provenance; family semantics still tested separately. | Foundation must retain distinct family semantics and not degenerate into a machine-bytecode clone; representation/editing tooling and replacement precedence remain hard design work. |
| 3 | **Native compatibility executors with Luau-based replacement and composition mechanisms** | Commits to native original execution plus Luau replacement/wrapping. Original fidelity: strong for unchanged original behavior. Authored/modding: Luau can replace/compose behavior, but converted content risks becoming an opaque immutable payload and a second-class/unequal content class; editing original events directly is weak. Verification: original traces and Luau handlers can be tested, but cross-boundary origin/traceability is harder. | Fails the owner requirement unless paired with editable semantic converted content and composition; two-class content model. |
| 4 | **Direct or intermediate-representation-assisted translation to Luau where semantic equivalence can be demonstrated** | Commits to Luau as execution language where proven. Original fidelity: only if custom stacks, priority/preemption, polling waits, 8/16-bit arithmetic, RNG draws, cancellation, scene text/task rules and traceability are reproduced. Authored/modding: strongest single-language authoring story if successful. Verification: requires per-family equivalence evidence; generated code traceability is more indirect. | High semantic-loss risk and proof burden; not justified as the only strategy now. |
| 5 | **Custom/other direction** supplied by owner | Depends on the explicit custom decision. | Must satisfy editability, fidelity, composition and standing constraints. |

**Recommended alternative and rationale:** Option 2, realized with Option 1's
editable semantic representation and Option 3's Luau replacement/composition
capabilities. Converted original event programs become editable semantic
content with stable scoped IDs and origin mapping; family-aware native semantic
executors preserve original execution semantics; authored and converted content
share the content resolver/runtime and can interact through explicit host
capabilities. Luau provides an authoring/extension/replacement tier with
deterministic scheduling, resource limits, sandboxed capabilities and structured
errors. Option 4 remains a per-family or per-feature candidate only where
semantic equivalence and traceability are demonstrated. Original script bytes
are converter input, not the native content model.

**Significant disadvantages and risks:** the shared semantic representation is
unproven and must not erase family differences; tooling/editing and
traceability across edits need design; replacement/composition precedence and
Luau capability breadth are unresolved; direct-translation equivalence remains
unproven.

**Consequences:** *Original-content fidelity:* preserves execution semantics
while making converted content inspectable/editable and traceable after edits;
does not preserve instruction encoding. *Authored content/modding:* converted
and authored content are one class; extensions/replacements/composition work
through stable IDs and capability-scoped Luau; final APIs/packages are R5.
*Verification:* semantic step traces, origin/edit provenance, content-version
stamps, revalidation of edited content, determinism/sandbox tests for Luau;
equivalence tests required for any direct translation.

**Dependencies:** D1.1 boundaries and D1.2 scheduling; D2.3 actor invocation;
D2.2/D2.4 family-specific scene/text behaviour; D4.1 converted-content emission
and composition; D4.3 extension/replacement seams; D5.1 traceability.

**Assumptions and limitations:** shared representation/IR shape; one format vs
family-tagged forms; representation of call stacks/continuations; editing
workflow; replacement precedence; exact Luau API; whether mods can replace
original scripts at all extension points (R5); malformed-script recovery.

**Deferred after acceptance:** IR/script language, serialization format,
capability API, editor architecture, replacement/override precedence, mod
package manifest, implementation.

### D2.2 — Scene and cinematic handover execution (ADR-R4-005)

**What accepting commits the project to:** the original-profile scene
handover/lifetime model and whether authored content may have a separate
resumable transition mode. It does not finalize scene content schema, API or
cinematic tooling.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | **Terminal scene context + fresh field entry for the original profile, with optional resumable scene mode reserved for authored content (recommended)** | Commits original scenes to terminal ownership: field event execution is destroyed, scene owns objects/tasks/scripts, completion starts fresh field entry. Authored content may later use a documented resumable mode if R5/later design supports it. Original fidelity: matches recovered handover semantics/no-resume. Authored/modding: more flexibility for new cutscenes/zones without changing original behavior. Verification: terminal handover tests plus separate authored-mode tests. | Two modes to document/test; resumable authored mode adds design complexity later. |
| 2 | **Terminal scene handover only for all content** | Simplest lifetime model; authored scenes must return via fresh entry. Original fidelity: matches original. Authored/modding: no overlay/suspended field states for authored cutscenes unless built through field events. Verification: one clear handover model. | Less expressive for authored content. |
| 3 | **Resumable scene overlay for all content (field suspended)** | More flexible authored transitions; original fidelity conflicts with recovered terminal behavior unless original scenes forced to terminal by content, adding special cases. Authored/modding: richer scene composition. Verification: nested lifetime/state tests. | Conflicts with original semantics and complicates state ownership. |
| 4 | **Run scenes as ordinary field event subprograms / separate process** | Rejected: erases scene-specific tasks/objects/interpreter or adds unnecessary process/thread isolation and nondeterminism. | Violates recovered ownership or determinism/cost. |
| 5 | **Custom/other direction** supplied by owner | Depends on explicit custom decision. | Must not silently change original semantics. |

**Recommended alternative and rationale:** Option 1. It preserves recovered
terminal scene semantics exactly for original content while leaving a bounded,
non-original option open for authored content. Scene entry carries scene ID/flags
(picture/music policy); ending selection stays field-script/state-driven, not a
hardcoded selector.

**Significant disadvantages and risks:** optional second mode may add conceptual
overhead; authored content authors must know which model applies; runtime ending
selection and JP scene content remain unverified; visual fidelity of per-row
scene effects needs later work.

**Consequences:** *Original-content fidelity:* preserves terminal handover,
scene-local state reset, keep-picture/no-music semantics and field-entry restart.
*Authored content/modding:* new scenes/cinematics can be content-defined; only a
later authorized extension adds resumable transitions; scene schema/API is
deferred. *Verification:* handover tests can assert destroyed field context and
fresh entry; scene task scheduling testable synthetically; original ending/JP
verification blocked.

**Dependencies:** D1.2 scheduling; D2.1 execution/content foundation; D3.2
presentation effects; D4.1 scene content conversion; D5.1 tests.

**Assumptions and limitations:** exact scene parameters across US/JP; whether
authored resumable mode is wanted; cinematic visual requirements; runtime
ending selection blocked.

**Deferred after acceptance:** scene program schema/API, resumable authored mode
design, cinematic tooling, scene visual pipeline, implementation.

### D2.3 — Inter-object invocation and continuation model (ADR-R4-006)

**What accepting commits the project to:** the actor call/continuation semantics
and how waits/preemption/invalidation are represented. It does not fix C++ or
Luau API names or storage layout.

**Requirements:** REQ-R4-007, REQ-R4-013, REQ-R4-016, REQ-R4-017, REQ-R4-019.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | **Actor-scoped callable functions with explicit continuation frames and host wait/preemption/invalidation services (recommended)** | Commits to actor-local function tables and semantic continuations; call modes (immediate, wait-start, wait-end, party-place lookup), preempt/defer/drop, retries, invalidation and return/unwind are host services. Original fidelity: matches recovered call/stack behaviour. Authored/modding: authors and Luau use these capabilities; stable IDs; inspectable stacks. Verification: synthetic tests cover every edge; deterministic traces. | Explicit frame/call APIs and content representation required; edge cases need specification. |
| 2 | **Luau coroutine per actor/call** | Commits call semantics to Luau yielding. Original fidelity: coroutine nesting does not match level preemption/replacement/retry/wait-invalid/level unwinding; risk of semantic loss. Authored/modding: familiar syntax but behavior may diverge. Verification: hidden scheduler state; harder deterministic edge tests. | High semantic mismatch; hidden state; not deterministic by default if host scheduling leaks. |
| 3 | **Global priority message queue of invocations** | Decoupled actors; loses call/return stacks, wait-for-end/validity behavior and level semantics. Original fidelity: weak. Verification: ordering/tie hazards. | Does not preserve recovered invocation semantics. |
| 4 | **Direct synchronous nested calls** | Simple blocking waits, but cannot model concurrent actors, retries, preemption or invalid-target skips without blocking the world. | Fails recovered behavior. |
| 5 | **Custom/other direction** supplied by owner | Depends on explicit custom decision. | Must preserve recovered call semantics. |

**Recommended alternative and rationale:** Option 1. The recovered model is a
per-actor call stack with 8 levels, three call modes, party-place lookup and
invalidation; making these explicit host semantics preserves behavior and gives
deterministic inspection and composition with Luau/authoring capabilities.
Original CT caps live in the CT profile; authored content may define its own
limits through the same services.

**Significant disadvantages and risks:** must specify all edge cases (duplicate
calls, empty party place, waiting target removal, level unwind); content
representation of continuations is not finalized; Luau must call host
capabilities, not rely on coroutine yields.

**Consequences:** *Original-content fidelity:* preserves call outcomes, waits,
preemption, invalidation and return/unwind. *Authored/modding:* scripts get
explicit call/wait capabilities; overrides/hooks are R5. *Verification:*
synthetic scheduling tests for every call mode and invalidation; runtime nesting
frequency remains unverified against original.

**Dependencies:** D1.2 scheduler ticks; D1.3 actor identity/state; D2.1 shared
event foundation/Luau host; D5.1 traces/tests.

**Assumptions and limitations:** complete semantics for skipped/JP scripts; exact
ordering when multiple saved levels become ready; undocumented edge behavior.
**Deferred:** API names/signatures, continuation storage, engine implementation.

### D2.4 — Text execution, menu/world facilities and localization (ADR-R4-007)

**What accepting commits the project to:** separate execution semantics for the
three recovered text facilities over shared formatting/glyph/localization
services. It does not select string schema, font pipeline or editor.

**Requirements:** REQ-R4-002, REQ-R4-016, REQ-R4-025, REQ-R4-032, REQ-R4-038.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | **Distinct execution semantics (menu immediate writer, world yielder, help line task) over shared formatting/glyph/locale services (recommended)** | Commits to preserving menu quota/tile-write semantics, world waits/pauses/inserts/common-word semantics and help-text rendering task, while sharing number/name formatting, glyph/font layout, palette attributes and locale tables. Original fidelity: preserves distinct controls and pacing. Authored/modding: shared localization/substitution services extend to new content/locales. Verification: per-facility control tests plus shared format/glyph tests. | Requires clean service boundaries; not one unified interpreter; JP kana/voicing/help path remains unverified. |
| 2 | **One unified text interpreter with mode flags** | Single code path; risks losing quota/pacing/tile-write/help-task nuances; original fidelity weaker unless modes reimplement all distinctions; verification complex conditionals. | Semantic loss. |
| 3 | **All text expressed as Luau scripts** | Flexible authored effects, but original timing/quota/control semantics become generated-code burden; fragile localization/traceability; unnecessary for fixed menu fields. | Fidelity/traceability risk. |
| 4 | **Separate CT-only hardcoded text engines without shared localization** | Direct mapping but blocks new locales/content/localization workflows and duplicates formatting/glyph logic. | Conflicts with authored content/localization goals. |
| 5 | **Custom/other direction** supplied by owner | Depends on explicit custom decision. | Must preserve distinct execution semantics. |

**Recommended alternative and rationale:** Option 1. The three recovered text
facilities have materially different control/presentation semantics; sharing
only lower-level formatting, glyph and locale services preserves behavior while
enabling localization and authored content.

**Significant disadvantages and risks:** service boundaries must prevent menu
layout semantics from leaking into world text; JP text content/dispatch and
localization schema remain open; glyph/font pipeline needs later design.

**Consequences:** *Original-content fidelity:* preserves menu quota/tile writes,
world yielding/substitutions/waits and help text task. *Authored/modding:*
localization/substitution services are reusable extension points; text
authoring formats are R5/later. *Verification:* synthetic control/quota/wait
tests; visual text comparison and JP parity blocked.

**Dependencies:** D2.1 event/text execution; D1.3 text/UI transient state; D3.2
renderer/glyph presentation; D4.1 text conversion; D5.1 tests.

**Assumptions and limitations:** JP text path/content; shared string/font
schema; locale fallback; integration with authored UI controls.
**Deferred:** string/locale schema, font pipeline, text API, editor, implementation.

### D2 — group summary, dependencies and deferred items

**Recommended combination:** D2.1 option 2 (with option 1 editability and option
3 Luau composition), D2.2 option 1, D2.3 option 1, D2.4 option 1. Each is a
separate choice.

**Significant disadvantages and risks across the group:** shared semantic
representation/tooling is unproven; family semantics could be blurred if the
foundation becomes a generic bytecode; Luau API/replacement precedence
unresolved; optional authored scene mode adds complexity; JP/runtime text and
scene behavior remain unverified.

**Dependencies on other groups:** D1.1/D1.2/D1.3 set boundaries/timing/state;
D3.2 handles rendering of text/scenes; D4.1/D4.3 handle converted content
emission and extension/replacement; D5.1 captures traces/tests. Acceptance of D2
did not automatically accept D1 or D3–D5; D1 was decided separately and D3–D5
remain pending.

**Decisions deferred after acceptance:** IR/script language/serialization,
capability API, editor architecture, scene/text schemas, replacement precedence,
mod packaging, implementation, R5.

## D3 — Battle, presentation and audio

**Presentation status:** Decided 2026-12-31 — D3.1 option 1, D3.2 option 1 and D3.3 option 1 accepted as conceptual architecture decisions. All documented qualifications and deferred decisions retained; no implementation, backend/prototype or R5 authorization.

### D3 owner decision (2026-12-31)

**Exact owner response:** "D3.1: Option 1. D3.2: Option 1. D3.3: Option 1."

**Authorized decision:** D3.1 option 1 (battle simulation/rules core with an
event interface to presentation and content/profile data, ADR-R4-008); D3.2
option 1 (backend-neutral logical 2D presentation contract, with backend chosen
after future authorized prototypes, ADR-R4-009); D3.3 option 1 (separate audio
cue/policy, backend and content resources now; sequence-capable resource model;
playback representation/fidelity conditional on further audio evidence,
ADR-R4-010). These are owner-approved **conceptual architecture decisions
only**.

**Qualifications preserved:** all documented qualifications remain in force.
In particular: battle action ordering, RNG consumption, arithmetic quirks/caps
and field return semantics are preserved under the CT profile; encounters stay
field-script/object-driven; authored content does not inherit CT limits; no
PPU/VRAM/OAM/DMA architecture; no rendering backend selected and no prototype
authorized; no SPC700/DSP emulator; structural audio recovery does not prove
playback fidelity; no premature stem-only or sequence-engine lock-in; device
latency stays outside simulation time; and original visual/audio comparison
remains blocked.

**Dependent recommendations requiring reconsideration:** no D4–D5
recommendation is invalidated by D3. Recommendations in D4–D5 that depend on
the D3.1 battle/content split, D3.2 presentation contract or D3.3 audio
resource/backend boundary must be checked against these accepted directions
when each group is presented. D4 was presented next after D3; D5 remained
prepared and not yet presented at that time.

**Requirements and constraints reconciliation:** no R4 requirement or standing
constraint changed. REQ-R4-004, REQ-R4-021–REQ-R4-030, REQ-R4-038 and
REQ-R4-039 remain as qualified. ADR-R4-008–010 move from proposed to accepted;
all deferred decisions in the D3 briefs remain deferred, including backend
choice, action/effect schema, rules API, audio representation/fidelity,
authoring formats, final presentation/audio APIs and implementation.

**Decision being requested:** Decide three independently consequential directions: D3.1 battle architecture, D3.2 rendering/presentation contract and backend policy, and D3.3 audio policy/backend separation and fidelity approach.

**Affected ADRs:** ADR-R4-008 (D3.1), ADR-R4-009 (D3.2), ADR-R4-010 (D3.3).

**Relevant recovered requirements:** REQ-R4-021–REQ-R4-027, REQ-R4-028–REQ-R4-030, REQ-R4-038, REQ-R4-039, REQ-R4-004. (Specific lists appear in each sub-decision.)

**Established constraints:** Preserve recovered battle action ordering, RNG consumption, arithmetic quirks/caps and field return semantics; encounter composition remains field-script/object-driven; authored content may use different combat rules without inheriting CT limits; no PPU/VRAM/OAM/DMA architecture; SDL3 baseline; no unapproved renderer/audio dependency; no SPC700/DSP emulator; structural audio recovery does not prove playback fidelity; do not prematurely select a rendering backend or audio playback representation; original visual/audio comparison and backend prototypes are blocked until separately authorized.

### D3.1 — Battle simulation, rules, encounter and presentation split (ADR-R4-008)

**What accepting commits the project to:** the separation of battle preparation, simulation/rules, presentation and field handover, and the profile/provider approach for CT quirks and authored rules. It does not finalize an action/effect schema, rules API, enemy data schema or implementation.

**Requirements:** REQ-R4-021, REQ-R4-022, REQ-R4-023, REQ-R4-024, REQ-R4-038, REQ-R4-039.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | **Battle simulation/rules core + event interface to presentation + content/profile data (recommended)** | Commits to separate encounter preparation, battle simulation (combatants, clocks, action scheduling, targeting, damage/healing/status/rewards, RNG) and battle presentation consuming simulation events with explicit completion acknowledgements. CT limits/quirks/formulas live in the CT rules profile; authored combat rules can use providers. Encounter formation remains field-script/object-driven from enemy objects, kinds and setup/options data. Original fidelity: preserves ordering/RNG/quirk behavior under CT profile. Authored/modding: alternative rules/enemies/abilities extend via interfaces. Verification: headless simulation, RNG/arithmetic/status/reward tests, presentation-wait sync tests. | Interface/schema for action/effect events and presentation barriers is hard; must prevent presentation from owning outcomes while preserving observable waits. |
| 2 | **Monolithic battle module with presentation callbacks** | Direct mapping from source; original fidelity could be high initially, but rules, rendering, audio and field-specific state mix; authored rules/presentation replacement is difficult; headless verification is weak. | Coupling; CT limits leak; poor modding/testability. |
| 3 | **Universal data-driven combat engine with one rules schema** | Reusable for arbitrary games in principle, but CT quirks/action scripts/state interactions resist a generic schema; risk of distortion or hardcoded exceptions; authored content still needs escape hatches. | Semantic loss or schema churn. |
| 4 | **ECS-first combat core** | Flexible entity/target composition, but action ordering, script continuations and combatant state couple to ECS shape; not justified as mandatory. | Added complexity; same concerns as global ECS state. |
| 5 | **Custom/other direction** supplied by owner | Depends on explicit custom decision. | Must satisfy required interface/schema/format constraints. |

**Recommended alternative and rationale:** Option 1. Recovered behavior is a
composite handover into a distinct battle simulation with data-driven enemy kinds
and a separate presentation/script layer; battle quirks and limits are content/
rules-profile concerns, not universal engine laws. This direction supports both
faithful CT behavior and independently authored rules.

**Significant disadvantages and risks:** action/effect event contract and
presentation-synchronization boundaries need careful design; exact split between
battle action scripts and rules is unresolved; completeness of encounter/AI data
and JP differences remain open.

**Consequences:** *Original-content fidelity:* preserves CT clock/action order,
RNG draw points, arithmetic truncation/caps/quirks, encounter formation and field
restoration when CT profile/content are used. *Authored/modding:* rules
providers, enemy/ability/item/status data and presentation bindings are extension
seams; final plugin API/security is R5. *Verification:* deterministic battle
simulation tests and handover tests; presentation sync via synthetic
acknowledgements; original equivalence still needs blocked runtime evidence.

**Dependencies:** D1.2 timing/RNG; D1.3 state/handovers; D3.2 presentation;
D3.3 audio cues; D4.1 content/enemy data; D5.1 verification.

**Assumptions and limitations:** action-script vs rule boundary; presentation
wait barriers; encounter/AI data completeness; JP differences; mod rules
constraints. **Deferred:** action/effect schema, rules API, enemy/ability schema,
plugin format, implementation.

### D3.2 — Rendering abstraction, backend policy and resolution (ADR-R4-009)

**What accepting commits the project to:** a backend-neutral 2D presentation
contract and an explicit scaling/aspect policy; backend selection is deferred
subject to later authorized prototypes. It does not select SDL_Renderer or
SDL_GPU now.

**Requirements:** REQ-R4-025, REQ-R4-026, REQ-R4-027, REQ-R4-004.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | **Backend-neutral logical 2D presentation contract + required-effect evaluation, then choose backend after future prototypes (recommended)** | Commits to a virtual 2D scene description (layers, tiles/sprites, palette/color math, masks/clipping, per-row effects, transitions, camera/parallax, text/glyph layout), logical pixel/tile space and explicit scaling/aspect policy. Original fidelity: observable visual features modeled without PPU/VRAM/OAM/DMA; wide-view sides optional content. Authored/modding: content declares canvas/scaling; presentation providers can vary behind contract. Verification: deterministic display-list/scene snapshots and synthetic frames can be tested; original visual comparison blocked. Backend choice remains open. | Need to define effect checklist and contract precisely; risk of lowest-common-denominator features if backend unknown; prototypes deferred until authorized. |
| 2 | **Commit SDL_Renderer as the initial backend** | SDL3-native, simple, broad 2D support; original fidelity: may need workarounds for per-row palette/color math, advanced blending/masks or high-res scaling; authored/modding: easy baseline; verification: backend-specific rendering tests. | Feature/backend variance; may constrain demanding effects. |
| 3 | **Commit SDL_GPU as the initial backend** | Full control for palette LUTs/color math/masks/per-row modulation/render targets; original fidelity strong for effects; authored/modding: flexible shaders; verification: GPU/render-target tests and conformance needed. | Higher complexity/pipeline/portability management; fallback work. |
| 4 | **Dual SDL_Renderer + SDL_GPU backends committed now** | Platform/feature choice possible; requires contract conformance tests and duplicate maintenance. | Feature drift; maintenance cost; premature without prototypes. |
| 5 | **PPU/VRAM/OAM emulation** | Rejected: violates preserve-the-game and hardware-independence constraints. | Contradicts mandate. |
| 6 | **Custom/other direction** supplied by owner | Depends on explicit custom decision. | Must preserve observable visuals without hardware emulation. |

**Recommended alternative and rationale:** Option 1. The observable visual
requirements can be described as a 2D scene/effect contract independent of both
SNES hardware structures and a specific SDL3 backend. Choosing SDL_Renderer vs
SDL_GPU (or dual support) needs an authorized prototype against the effect
checklist; committing a backend now would be premature. Resolution/aspect
policy (logical canvas, integer/fractional scaling, 4:3-class vs widescreen,
filtering/snapping) will be owner-reviewed with those prototypes.

**Significant disadvantages and risks:** contract may under-specify effects;
exact palette/color-math precision and scanline-derived effects need decisions;
original visual comparison is blocked; dual-backend cost if chosen later.

**Consequences:** *Original-content fidelity:* preserves recovered composition/
layers/palettes/effects/choreography semantics independent of resolution; wide
view is optional. *Authored/modding:* content-defined visuals/presentation
providers can extend later; shader/UI theming APIs deferred. *Verification:*
synthetic display-list/frame tests possible; original pixel comparison and
backend conformance need future authorization/prototypes.

**Dependencies:** D1.2 variable-rate presentation; D2.2/D2.4 scene/text
presentation; D3.1 battle presentation; D4.1 visual content; D5.1 rendering
tests.

**Assumptions and limitations:** backend choice; visual fidelity target;
palette precision; scaling/aspect; original captures blocked.
**Deferred:** backend selection, prototype authorization, shader/pipeline design,
final presentation API, implementation.

### D3.3 — Audio policy, backend and playback strategy (ADR-R4-010)

**What accepting commits the project to:** adopting the safe-now separation of
audio cue/music policy, playback backend boundary and content resources, while
leaving original-music representation and fidelity conditional. It does not
select a sequence engine, rendered-stem format, middleware or audio API.

**Requirements:** REQ-R4-028, REQ-R4-029, REQ-R4-030, REQ-R4-004.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | **Separate cue/policy, backend and content resources now; sequence-capable resource model; leave representation/fidelity open pending audio-semantic evidence (recommended)** | Commits to deterministic audio cue/music policy (play/transition/fade/stop, SFX priority/interruption roles, scene/battle flags, loops/sync markers), backend boundary (SDL3 audio streams/mixing), device-latency compensation outside simulation time, and a resource model that can retain sequence-level structure and authored music, while permitting rendered/adapted assets as options. Original fidelity: logical cue sequencing preserved; acoustic fidelity/representation unproven. Authored/modding: custom music/SFX resources and metadata; no stem-only lock-in. Verification: cue-state/timeline and synthetic callback tests now; perceptual/DSP comparison later. | Representation/fidelity decision deferred; requires further audio-semantic evidence; loop/sync metadata design needed. |
| 2 | **Commit native sequence playback engine now** | Potential faithful, editable event-level music if recovered semantics were complete; currently driver semantics are unrecovered, so committing now risks inventing a format or drifting toward SPC/DSP emulation; authored/modding good only after format exists. | Premature; semantic/fidelity risk; cost. |
| 3 | **Commit rendered/streamed stems as sole original-music representation** | Simpler predictable playback; may foreclose sequence-level execution/editing, dynamic mixing/loop semantics and authored musical structure; original fidelity limited to render quality. | Forecloses faithful sequence path and in-engine music structure. |
| 4 | **SPC700/DSP emulator** | Rejected: violates no-emulator mandate. | Not authorized. |
| 5 | **External middleware dependency** | Needs owner approval; not proposed in R4; integration/licensing risk. | Unapproved dependency. |
| 6 | **Custom/other direction** supplied by owner | Depends on explicit custom decision. | Must respect no-emulator and evidence limits. |

**Recommended alternative and rationale:** Option 1. Only the architectural
separation and resource-model openness are safe to recommend now. Structural
song/track/sample recovery does not establish faithful playback, so the
representation of original music (preserved sequence data, adapted native
sequences, rendered stems or hybrid) and exact timing/pitch/envelope/effect/
loop/SFX fidelity require further evidence and review. Keeping sequence-level
information possible avoids foreclosing faithful sequence execution or
independently authored musical content; no stem-only lock-in and no emulator.

**Significant disadvantages and risks:** playback representation remains
unresolved; benefit of future sequence engine uncertain; audio conversion/
provenance and sync needs open; user-facing fidelity expectations must not be
overstated.

**Consequences:** *Original-content fidelity:* cue/music logic and ordering can
be preserved; acoustic fidelity conditional on later evidence. *Authored/
modding:* authored music/SFX and declarative loop/fade/priority metadata
supported; authoring format/API deferred. *Verification:* logical cue timelines
and synthetic audio tests now; original audio capture/perceptual comparison
blocked.

**Dependencies:** D1.2 logical time/sync; D2.2 scene flags; D3.1 battle cues;
D4.1 audio resources/conversion; D5.1 verification. May require a separate owner
decision on further audio-semantic evidence/fidelity target.

**Assumptions and limitations:** required fidelity; source conversion
legality/provenance; representation; tempo/loop/fade/envelope/SFX details;
cinematic sync. **Deferred:** playback representation/engine, sequence/SFX
authoring format, fidelity target, middleware (unless approved), implementation.

### D3 — group summary, dependencies and deferred items

**Recommended combination:** D3.1 option 1, D3.2 option 1 (backend deferred),
D3.3 option 1 (representation/fidelity deferred). Each is a separate choice.

**Significant disadvantages and risks across the group:** battle action-
presentation boundary/schema work; rendering backend and effect contract
unproven; audio fidelity/representation unresolved; authoring formats and
prototypes deferred; original visual/audio equivalence remains blocked.

**Dependencies on other groups:** D1.2 timing; D1.3 state/handovers; D2
event/scene/text; D4.1 content; D4.3 extension seams; D5.1 verification.
Acceptance of D3 did not automatically accept other groups or authorize
prototypes; D1 and D2 were decided separately and D4–D5 remained pending at
that time (D4 and D5 were decided separately later).

**Decisions deferred after acceptance:** backend choice/prototypes, action/
effect schema, rules API, audio representation/fidelity, authoring formats,
final presentation/audio APIs, implementation, R5.

## D4 — Content, persistence and extensibility

**Presentation status:** Decided 2026-12-31 — D4.1 option 1, D4.2 option 1 and D4.3 option 1 accepted as conceptual architecture decisions. All documented qualifications and deferred decisions retained; no implementation, schema, format, converter, prototype or R5 authorization.

### D4 owner decision (2026-12-31)

**Exact owner response:** "D4.1: Option 1. D4.2: Option 1. D4.3: Option 1."

**Authorized decision:** D4.1 option 1 (separate offline converter to versioned
native content sets resolved by a content layer, with scoped IDs, editable
semantic scripts and composition/replacement readiness, ADR-R4-011); D4.2 option
1 (versioned semantic snapshot with validation, migrations, content and mod
references and atomic slots, ADR-R4-012); D4.3 option 1 (capability and
content-provider seams with profiles, editable semantic scripts and a sandboxed
Luau tier, with R5 designing the mod surface, ADR-R4-013). These are
owner-approved **conceptual architecture decisions only**.

**Qualifications preserved:** all documented qualifications remain in force.
In particular: normal runtime never needs the original ROM; conversion stays
offline; authored content needs no ROM IDs, assets or cartridge limits;
converted and authored content compose, and converted events remain editable
and inspectable; no native content schema, serialization format, package
format, save format, mod API, editor or converter implementation is finalized;
original SRAM layout is not the native save format; no reproduction of upstream
converter internals or extracted content; and all R5 policy decisions remain
deferred.

**Dependent recommendations requiring reconsideration:** no D5 recommendation
is invalidated by D4. Recommendations in D5 that depend on the D4.1 content
boundary, D4.2 persistence/versioning or D4.3 extension seams must be checked
against these accepted directions. D5 was presented next after D4 as the last
decision group and was decided separately on 2026-12-31.

**Requirements and constraints reconciliation:** no R4 requirement or standing
constraint changed. REQ-R4-031–REQ-R4-039, REQ-R4-004 and REQ-R4-014 remain as
qualified. ADR-R4-011–013 move from proposed to accepted; all deferred decisions
in the D4 briefs remain deferred, including native content/save schemas and
formats, converter implementation, overlay/replacement precedence, mod API,
package format, editor, compatibility policy, original-save import, prototypes
and R5.

**Decision being requested:** Decide three independently consequential directions: D4.1 conversion/runtime content boundaries and converted-content composition, D4.2 persistence/versioning, and D4.3 extensibility foundations/R5 boundary.

**Affected ADRs:** ADR-R4-011 (D4.1), ADR-R4-012 (D4.2), ADR-R4-013 (D4.3).

**Relevant recovered requirements:** REQ-R4-031–REQ-R4-037, REQ-R4-038, REQ-R4-039, REQ-R4-004, REQ-R4-014. (Specific lists appear in each sub-decision.)

**Established constraints:** Normal runtime never needs the original ROM; offline conversion only; authored content must not need ROM-derived IDs, assets or cartridge limits; converted and authored content must compose, and converted events must remain editable/inspectable; no final native content schema, serialization format, package format, mod API, editor or converter implementation; original SRAM layout is not the native save format; no reproduction of upstream converter internals or extracted content in the repository.

### D4.1 — Offline conversion and runtime content boundaries (ADR-R4-011)

**What accepting commits the project to:** the separation of offline conversion from a ROM-free runtime content layer, scoped logical references, validation, and editable semantic converted content with layered composition. It does not finalize content schema, serialization, package format, converter implementation or overlay rules.

**Requirements:** REQ-R4-031, REQ-R4-032, REQ-R4-033, REQ-R4-034, REQ-R4-038, REQ-R4-004.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | **Separate offline converter → versioned native content sets resolved by a content layer, with scoped IDs, editable semantic scripts and composition/replacement readiness (recommended)** | Commits to revision-identified, validated conversion output loaded by a runtime content layer; converted event programs are editable semantic content with stable IDs/origin mapping, not opaque bytecode. Content sets (original, authored, replacement/overlay) resolve through scoped IDs; authored sets need no ROM IDs/assets/limits. Original fidelity: semantic content and provenance preserved; converter internals not reproduced. Authored/modding: composition, replacement, extensions and total conversions are possible; schema/format left open. Verification: converter-side and load-time validation, reference integrity, synthetic authored content tests. | Requires content identity/versioning design and conversion validation; overlay precedence/package format deferred to R5. |
| 2 | **Runtime reads original ROM/archive directly** | Rejected: violates ROM-free runtime, carries hardware limits, weak modding/provenance. | Not allowed. |
| 3 | **Adopt upstream `game.dat` or converter directory layout as engine format** | Reuses converter output but upstream format is comparative only, designed for its pipeline not native extensibility/modding; locks architecture to converter internals; original fidelity tied to upstream choices. | Over-constrains native design. |
| 4 | **One fixed monolithic archive/schema committed now** | Simple packaging but rigid for overlays, authored sets, replacement and schema evolution. | Premature; poor extensibility. |
| 5 | **Custom/other direction** supplied by owner | Depends on explicit custom decision. | Must keep ROM-free runtime and editable/composable converted content. |

**Recommended alternative and rationale:** Option 1. It is the only direction
that meets ROM-free runtime, provenance and authored-content independence while
keeping converted content editable and composable. The specific data format,
schema, package layout and converter implementation remain undecided.

**Significant disadvantages and risks:** content identity/versioning and schema
migration need design; validation of conversion correctness is limited without
authorized reference execution; overlay/replacement precedence is R5.

**Consequences:** *Original-content fidelity:* preserves conversion obligations,
traceable semantic content and optional variants (e.g. wide-view sides) while
allowing edits. *Authored/modding:* media/scripts/content use scoped IDs;
replacement/composition/overlays and total conversions become feasible; exact
package/overlay policy R5. *Verification:* static/structural conversion checks,
reference-integrity tests, synthetic content tests; behavioral/visual/audio
equivalence against original remains blocked/limited.

**Dependencies:** D2.1 semantic execution/representation; D1.3 state/content
references; D3 presentation/audio resource needs; D4.3 extension seams; D5.1
validation architecture.

**Assumptions and limitations:** content granularity/packing; schema/versioning;
localization/font/audio representation; conversion of original audio;
editor/hot-reload. **Deferred:** final content schema, serialization/archive/
package format, converter implementation, overlay precedence, editor.

### D4.2 — Persistence, versioning and compatibility (ADR-R4-012)

**What accepting commits the project to:** versioned semantic save snapshots
with validation, migration, content/mod references and explicit missing-content
handling; original SRAM layout is not the native persistence format. It does not
select a save file format, schema or original-save import tool.

**Requirements:** REQ-R4-014, REQ-R4-035, REQ-R4-036, REQ-R4-037, REQ-R4-034.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | **Versioned semantic snapshot + migrations/validation/content refs + atomic slots (recommended)** | Commits to persisting semantic campaign state (party/member records, inventory/money, names, techniques, story/chests, world travel, settings/play time, save metadata, NG+ state, fixed battle orders, cursor prefs) and declared RNG positions (between-battle index for original profile; reset rules for other streams), plus content-set/mod version references. Loading validates structure/versions/references; missing/changed content fails with diagnosis or migration/repair, never silent corruption; atomic writes/backup. Original fidelity: preserves recovered save meaning and RNG semantics, not SRAM layout. Authored/modding: content/mod version awareness; declared mod state sections can be added later (R5). Verification: round-trip, migration, missing-content, NG+ and RNG tests. | Requires schema/migrations and complete campaign field mapping; compatibility policy for changed content/mods needs design; original-save import not provided. |
| 2 | **Runtime object-graph/memory dump** | Fast to implement but ties saves to code/layout, breaks across refactors/content/mods, unsafe. | Fragile; not acceptable as persisted format. |
| 3 | **Original SRAM block layout** | Binary familiarity but recreates machine/aliases, incompatible with new characters/content and violates owner direction. | Contradicts constraints. |
| 4 | **Event-sourced journal of actions** | Replay/debug value, but large/complex migration/branching and excessive for save slots; not required. | Unnecessary complexity. |
| 5 | **Custom/other direction** supplied by owner | Depends on explicit custom decision. | Must preserve semantic campaign/NG+/RNG state. |

**Recommended alternative and rationale:** Option 1. It separates on-disk saves
from in-memory simulation snapshots and matches recovered semantic ownership and
RNG persistence. New content/mod changes can be diagnosed or migrated explicitly.

**Significant disadvantages and risks:** schema/version migration effort; exact
campaign field completeness (JP included); missing-content policy must be
defined per content kind; mod uninstall/version compatibility complexity.

**Consequences:** *Original-content fidelity:* preserves campaign, NG+ and RNG
logic without adopting SRAM layout. *Authored/modding:* content/mod references
and extension state possible; original save import optional/separate; mod
compatibility policy R5. *Verification:* synthetic save/load/migration/NG+/RNG
tests; original save conversion tests only if separately authorized/built.

**Dependencies:** D1.3 state ownership/RNG; D2/D3 transient state semantics;
D4.1 content IDs/versions; D4.3 mod state extension; D5.1 tests.
**Assumptions/limitations:** complete field set; content/mod ref policy; whether
original-save import is desired; slot UX metadata; JP evidence blocked.
**Deferred:** save format/schema, migration tooling, mod state API, original-save
import tool, implementation.

### D4.3 — Extensibility foundations and R5 boundary (ADR-R4-013)

**What accepting commits the project to:** the extension seams and constraints
needed now so R4 choices do not block new content, rules, scripts, presentation,
audio, localization, mods or total conversions. It does not design the R5 mod
API, package format, dependency/overlay system, editor or compatibility policy.

**Requirements:** REQ-R4-004, REQ-R4-024, REQ-R4-030, REQ-R4-032, REQ-R4-034, REQ-R4-038, REQ-R4-039.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | **Capability/content-provider seams with profiles, editable semantic scripts and sandboxed Luau tier; R5 designs the mod surface (recommended)** | Commits to content providers, rules/profile providers, editable family-aware event content with Luau replacement/composition, backend-neutral presentation/audio providers, localization services and semantic save extension points. CT limits live in profiles. Original fidelity: original content is a profile/content set, not engine hardcoding. Authored/modding: all target futures are reachable; R5 defines package/manifest/overlay/API/sandbox/editor/compat. Verification: synthetic authored content exercising seams; mod isolation/determinism tests later. | Requires provider discipline; API/schema stability deferred; sandbox/threat model needs R5 work. |
| 2 | **Design full mod API/package/editor now in R4** | Early concrete interfaces but violates R5 scope; high risk of locking wrong abstractions before R5 research. | Premature; scope violation. |
| 3 | **Hardcode CT-specific registries and patch points only** | Fast for original content but blocks new characters/maps/rules/total conversions and external content sets. | Fails project goal. |
| 4 | **Allow unrestricted native-code mods/plugins** | Maximum raw extensibility but safety, ABI/version, determinism and platform burden; not required. | Unacceptable default risk. |
| 5 | **Custom/other direction** supplied by owner | Depends on explicit custom decision. | Must avoid premature mod API/R5 scope. |

**Recommended alternative and rationale:** Option 1. It keeps CT constraints in
profile/content data and establishes seams that R5 can formalize, without
prematurely defining the mod API/format/editor or constraining converted-content
editability.

**Significant disadvantages and risks:** provider boundaries may need refinement
as content schema is designed; R5 workload remains large; security/sandbox and
compatibility policies unresolved.

**Consequences:** *Original-content fidelity:* original content remains a
profile/content set with no engine fork. *Authored/modding:* extension paths for
characters/maps/enemies/rules/scripts/presentation/audio/localization/total
conversions; final mod policy deferred. *Verification:* synthetic authored
content can exercise every seam; mod isolation/determinism tests belong to R5.

**Dependencies:** D1.1 boundaries; D2.1 editable scripts/Luau host; D3
providers; D4.1 content layer; D4.2 save extension; D5.1 synthetic tests.
**Assumptions/limitations:** all R5 policy decisions; rules-plugin mechanism;
schema stability; native-mod policy. **Deferred:** mod API, package/manifest/
dependency/overlay format, editor architecture, compatibility policy, R5 work.

### D4 — group summary, dependencies and deferred items

**Recommended combination:** D4.1 option 1, D4.2 option 1, D4.3 option 1. Each is
a separate choice.

**Significant disadvantages and risks across the group:** content identity/
schema/migration work; converter validation limits; overlay/precedence and mod
compatibility deferred; save field completeness; R5 scope remains large.

**Dependencies on other groups:** D1.3 state; D2.1 semantic content/editability;
D3 presentation/audio resource boundaries; D5.1 validation. Acceptance of D4
did not automatically accept other groups or authorize
schemas/formats/implementation/R5; D1–D3 were decided separately, and D5 was
decided separately later.

**Decisions deferred after acceptance:** native content/save schemas and formats,
converter implementation, overlay/replacement precedence, mod API/package/
editor/compatibility policy, original-save import, implementation, R5.

## D5 — Verification and evidence scope

**Presentation status:** Decided 2026-12-31 — D5.1 option 1 accepted as a conceptual architecture decision. All documented qualifications and deferred decisions retained; no implementation, original-execution or R5 authorization.

### D5 owner decision (2026-12-31)

**Exact owner response:** "D5.1: Option 1."

**Authorized decision:** D5.1 option 1 (deterministic, headless simulation with
trace, snapshot and replay hooks, content validation, provenance-tagged golden
fixtures and synthetic authored-content tests, ADR-R4-014). This is an
owner-approved **conceptual architecture decision only**.

**Qualifications preserved:** all documented qualifications remain in force.
In particular: original-game execution, upstream converter/corpus execution,
JP ROM use and original visual/audio capture remain unauthorized; synthetic or
static methods are available now; fixtures derived from recovered semantics are
not runtime evidence; fixture provenance is labelled; blocked comparisons are
not claimed; research harnesses stay bounded and non-production; and no
implementation, final formats, captures or R5 work is authorized.

**Dependent recommendations requiring reconsideration:** all five decision
groups are now decided; there are no further groups to present. The D5.1
verification direction depends on the D1–D4 accepted directions and must be
checked against them during any later authorized planning. All deferred items
in the D1–D5 briefs remain deferred.

**Requirements and constraints reconciliation:** no R4 requirement or standing
constraint changed. REQ-R4-003, REQ-R4-010, REQ-R4-034 and REQ-R4-040–REQ-R4-042
remain as qualified. ADR-R4-014 moves from proposed to accepted; all deferred
decisions in the D5 brief remain deferred, including trace/replay/snapshot
format, test harness implementation, reference-execution/JP authorization,
visual/audio capture plan, R5 mod verification and implementation.

**Decision being requested:** Decide D5.1 verification architecture and evidence
scope under current authorization.

**Affected ADRs:** ADR-R4-014 (D5.1).

**Relevant recovered requirements:** REQ-R4-003, REQ-R4-010, REQ-R4-034,
REQ-R4-040, REQ-R4-041, REQ-R4-042.

**Established constraints:** Original-game execution, upstream converter/corpus
execution, JP ROM use and original visual/audio capture remain unauthorized;
synthetic/static verification is available; source-derived expectations are not
runtime evidence; research harnesses must remain bounded and non-production.

### D5.1 — Verification architecture and evidence boundaries (ADR-R4-014)

**What accepting commits the project to:** building deterministic verification
seams into the simulation/content architecture and keeping evidence boundaries
explicit. It does not authorize implementation, original execution, captures,
tests beyond targeted research checks, or R5.

| # | Alternative | Practical consequences if accepted | Main risks |
|---|---|---|---|
| 1 | **Deterministic, headless simulation with trace/snapshot/replay hooks, content validation, provenance-tagged golden fixtures and synthetic authored-content tests (recommended)** | Commits to deterministic input/tick/RNG/event journaling, semantic snapshots, structured diagnostics, semantic/source IDs and content validation. Original fidelity: catches regressions in clock/turn/call/handover/animation/RNG/save semantics modeled from recovered evidence; proves consistency with derived semantics only. Authored/modding: content validation and sandbox tests support future R5/tooling. Verification: tests can run now without original execution; future differential-capture seams designed but blocked comparisons not claimed. | Synthetic expected fixtures can encode the same modeling errors; original equivalence remains unproven; trace format/versioning effort. |
| 2 | **Runtime capture/differential verification first** | Strongest original-fidelity evidence, but blocked by current authorization (execution, reference captures, JP). | Not available now; cannot be promised under current scope. |
| 3 | **Only utility/unit tests on converters and helpers** | Cheap but misses scheduler, timing, handover, state-lifetime and rendering/audio cue semantics. | Insufficient regression coverage. |
| 4 | **Claim equivalence from structural decoding/static source** | No execution needed but unsupported inference; violates evidence discipline. | Unacceptable claim. |
| 5 | **Custom/other direction** supplied by owner | Depends on explicit custom decision. | Must keep evidence boundaries honest. |

**Recommended alternative and rationale:** Option 1. It matches current
authorization and creates the hooks needed for future differential verification
without claiming unavailable runtime evidence. Every golden fixture labels its
provenance (recovered source semantics, static ROM content, synthetic authored
data); original pixel/audio/gameplay/JP comparison stays blocked. The narrow R4
validator extension is part of research integrity, not production verification.

**Significant disadvantages and risks:** synthetic fixtures may be circular
relative to recovered semantics; trace/snapshot formats will evolve; original
runtime performance/fidelity unknown; future authorization requirements remain.

**Consequences:** *Original-content fidelity:* regression detection against
modeled semantics; cannot prove unseen behavior. *Authored/modding:* validation/
determinism tests for authored content; mod sandbox tests R5. *Verification:*
deterministic simulation, RNG/arithmetic, scheduling, handover, save/migration
and synthetic content tests available; original capture/differential/JP blocked.

**Dependencies:** D1.1 headless boundaries; D1.2 deterministic clock/RNG; D1.3
snapshots/state; D2/D3 execution/presentation seams; D4.1 validation;
D4.3 content/mod tests. **Assumptions/limitations:** trace/fixture format;
provenance workflow; future owner authorization for reference execution/JP;
rendering/audio comparison tolerances.

**Deferred after acceptance:** trace/replay/snapshot format, test harness
implementation, original-game/reference execution authorization, visual/audio
capture plan, JP acquisition decision, R5 mod verification, implementation.

### D5 — group summary, dependencies and deferred items

**Recommended combination:** D5.1 option 1.

**Significant disadvantages and risks:** model-derived fixtures are not proof of
unobserved original behavior; blocked evidence remains blocked; formats/effort
need future work.

**Dependencies on other groups:** all implementation of verification depends on
the boundaries/timing/state/content decisions in D1–D4; D5 does not authorize any
of them. Acceptance of D5 did not automatically accept any other group; D1–D4
were decided separately.

**Decisions deferred after acceptance:** formats/schemas, harness/engine
implementation, reference-execution/JP authorization, visual/audio comparisons,
R5.
