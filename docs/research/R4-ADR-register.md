# R4 Provisional Architecture Decision Register

| Field | Value |
|---|---|
| Status | All records are **PROPOSED — PENDING OWNER AUTHORIZATION**. No ADR is accepted. |
| Basis | [R4-architecture-research.md](R4-architecture-research.md), [R4-carry-forward-resolution.md](R4-carry-forward-resolution.md), R0–R3 records |
| Requirement source | `REQ-R4-*` in the architecture research record |
| Scope limit | Recommendations only. No final architecture, schemas, formats, APIs, implementation, or R5 work is authorized by this register. |

Each ADR lists the subject, requirements, evidence, constraints, candidate
approaches with advantages/disadvantages, compatibility/modding/verification
consequences, outstanding assumptions, recommendation and owner status.
Recommendations are provisional and are not binding until the owner accepts
them. Owner decisions are grouped in §2.

## 1. Provisional ADRs

### ADR-R4-001 — Engine decomposition and subsystem boundaries

- **Status:** Proposed — pending owner authorization (Group D1).
- **Decision subject:** Responsibility-based decomposition of the C++23 engine
  into platform/application, content, deterministic simulation domains and
  presentation, with explicit interfaces and no SNES/memory-map structure.
- **Relevant requirements:** REQ-R4-001, 002, 003, 004, 011, 012, 038.
- **Supporting evidence:** R1/R2/R3 subsystem and interpreter findings (PKG-*);
  CEVT-CF-03/04/05 (shared-state and handover realities); CBTL-CF-01 (composite
  battle handover); CEVT-CF-08/CFIELD-CF-01 (converter data boundary); mandate.
- **Constraints:** C++23, SDL3, Luau, AGPL-3.0; no emulator/compatibility layer;
  no reproduction of upstream directories/VRAM layout; headless simulation
  required for verification; R5 owns final mod API; directory/module layout
  undecided.
- **Candidate approaches and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| A1 Responsibility-layered modular core with domain boundaries and presentation adapters (recommended provisionally) | Clear dependencies; testable headless simulation; explicit handovers; replaceable presentation/content; supports authored content | Interface design effort; risk of over-layering; needs discipline to avoid leaky views |
| A2 Peer services/actor bus | Flexible local composition; fits entity variation | Scheduling/ordering and cross-service dependencies become implicit; harder deterministic verification and persistence |
| A3 Mirror original source/memory regions | Direct mapping from upstream | Preserves the machine, not the game; leaks limits/aliases; blocks extension |
| A4 ECS-first core | Flexible entity composition | Not required; script continuations/global domain state and handovers fit awkwardly; extra complexity |

- **Recommendation (provisional):** A1. Core simulation depends on content and
  platform abstractions, not presentation. Presentation consumes simulation
  views/events. ECS may be used locally later if justified, not mandated.
- **Compatibility consequences:** Preserves distinct subsystem behaviors through
  interfaces rather than shared memory; enables content/profile swapping.
  Upstream comparison requires re-mapping concepts, not code reuse.
- **Modding consequences:** Defines natural extension seams (content layer,
  rules providers, script host, presentation/audio providers), but does not
  finalize mod-facing APIs or package layout (R5).
- **Verification consequences:** Enables headless deterministic tests at domain
  and handover boundaries; needs per-boundary contract tests and trace hooks.
- **Outstanding assumptions:** UI/dialogue placement across presentation and
  text-execution responsibilities; interface breadth; ECS benefit unknown.
- **Owner authorization status:** Not authorized/accepted. Group D1 decision.

### ADR-R4-002 — Logical simulation clock, scheduling and determinism

- **Status:** Proposed — pending owner authorization (Group D1).
- **Decision subject:** Fixed-step deterministic logical simulation time with
  per-context clocks, explicit scheduler order, fixed-width arithmetic,
  frame-based animation, pause rules and stream-owned RNG; hardware timing
  restrictions are not emulated.
- **Relevant requirements:** REQ-R4-005, 006, 007, 008, 009, 010, 042.
- **Supporting evidence:** PKG-TIMING (clock/gauge/tick behavior); PKG-EVENT
  (field turns, waits, instruction budgets, call continuation); PKG-RNG (streams
  and persistence); PKG-CBTL (battle action clocks/order); CART-CF-01
  (animation ticks, fairness, completion waits); CEVT-CF-04/05; VER-012.
- **Constraints:** No wall-clock/variable-delta simulation; no simulated SNES
  vertical counter; deterministic replay and tests required; audio device
  latency cannot change simulation time; preserve recovered quirks.
- **Candidate approaches and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| B1 Fixed-step logical tick with ordered sub-phases + decoupled render interpolation (recommended provisionally) | Deterministic; replayable; render-rate independent; fits frame-counted semantics and polling waits | Phase order must be specified; long/multi-step commands need explicit budgets; presentation smoothing requires care |
| B2 Purely event-driven timestamp queue | Efficient idle time; async-friendly | Hard to preserve polling/fairness/tie/preemption order; timing becomes implementation-sensitive |
| B3 Variable delta time | Simple presentation loop | Non-deterministic RNG/animation/waits; breaks verification |
| B4 Simulated scanline/PPU timing | Closely mirrors original scheduling | Recreates the machine and hardware limits; fragile and contrary to mandate |

- **Recommendation (provisional):** B1 with named domain clocks/sub-phases;
  integer tick timing for waits, animation, clocks, gauges; stream-owned RNG
  with deterministic draw points and persistence (between-battle index for
  original content); explicit wrap/truncate/clamp helpers; deterministic input
  replay and trace journals. Presentation may skip/interpolate frames but must
  not alter logical completion. Model original throughput gates (e.g. pose
  fairness) as explicit policy where observable; do not simulate scanlines.
- **Compatibility consequences:** Preserves observable timing/order and RNG
  consumption without hardware counters; exact speedrunning/hardware-perfect
  timing may require an optional stricter profile. Original quirks preserved
  via profiles.
- **Modding consequences:** Authored content can define cadence/rules profiles
  later; mods must obey deterministic scheduling/RNG contracts. No mod API yet.
- **Verification consequences:** Enables deterministic simulation tests, golden
  trace/replay comparisons, arithmetic/RNG regression and pause/snapshot tests;
  original timing comparison still requires blocked execution evidence.
- **Outstanding assumptions:** original-profile cadence and optional authentic
  throughput policy; audio latency compensation; scripting time budget rules;
  floating-point exclusion policy; replay hash definition.
- **Owner authorization status:** Not authorized/accepted. Group D1 decision.

### ADR-R4-003 — State ownership, object identity and persistence boundary

- **Status:** Proposed — pending owner authorization (Group D1).
- **Decision subject:** Semantic state domains with explicit handovers and
  generational script-actor identities; no WRAM/address model; persistence uses
  semantic campaign state, not SRAM layout.
- **Relevant requirements:** REQ-R4-011, 012, 013, 014, 015, 035, 037.
- **Supporting evidence:** CEVT-CF-03 (memory-operand ownership/lifetime,
  1,585 sites); VER-011 (57,977 US aliased bytes; 205 saved aliases; most aliases
  mode scratch); save-block list (2,100 bytes); VER-012 (RNG persistence);
  CEVT-CF-04 (place-local slot identity/8-level stacks); CEVT-CF-05 (scene
  context); CBTL-CF-01 (battle handover/restore).
- **Constraints:** No flat memory map or per-address native fields; incidental
  aliases get no guarantee; original object invalidation/wait semantics must be
  preserved; no original SRAM layout as native format; ECS not required.
- **Candidate approaches and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| C1 Domain-owned typed state + explicit handover records + generational actor handles (recommended provisionally) | Matches recovered ownership/lifetimes; explicit cross-domain contracts; deterministic persistence/debugging; no alias constraints | Requires defining domain models/handover APIs; cross-domain queries need services |
| C2 Global semantic key-value state registry | Simple discovery/override; mods can inspect | Weak encapsulation/lifetime checks; recreates hidden global coupling |
| C3 ECS-first world | Flexible composition/queries | Persistent campaign, script continuation and handover state fit poorly; migration/handover complexity |
| C4 Native WRAM mirror | Direct converter mapping | Recreates machine and aliases; violates owner decisions/mandate |

- **Recommendation (provisional):** C1. Domains: campaign persistent; place;
  scene; battle; interpreter execution; presentation/audio transient. Intentional
  shared state becomes typed ownership plus handover API (party/members, ground/
  palette/picture, flags, results). Incidental mode scratch is disposable.
  Script-visible slots map to stable actor handles with defined invalidation.
- **Compatibility consequences:** Original behavior preserved through handover/
  invalidation semantics, not memory layout; enables independent content/state
  changes. Original save import needs a separate converter if ever wanted.
- **Modding consequences:** State can gain declared extensions and content
  references later; namespace/version policy left to R5; actor handles enable
  stable script references; no mod API finalized.
- **Verification consequences:** Semantic snapshots and handover tests are
  straightforward; state-owner tests verify no hidden aliases; save round-trip/
  migration tests possible without SRAM comparison.
- **Outstanding assumptions:** complete campaign field set (JP included);
  script-variable scoping edge cases; mod state-section policy; original save
  import desire.
- **Owner authorization status:** Not authorized/accepted. Group D1 decision.

### ADR-R4-004 — Event execution model and Luau role

- **Status:** Proposed — pending owner authorization (Group D2).
- **Decision subject:** Family-specific native semantic execution for converted
  original scripts, with Luau as a capability-scoped authored/mod tier whose
  precise role remains an owner decision.
- **Relevant requirements:** REQ-R4-002, 016, 019, 020, 038, 039.
- **Supporting evidence:** PKG-CEVT/EVENT/WORLD/CBTL/BSCRIPT/RENDER/CINEMA (distinct
  interpreters and scheduling); CEVT-CF-04 (call/continuation semantics);
  CEVT-CF-05 (terminal scene handover); CART-CF-01 (animation wait marks);
  project mandate for Luau.
- **Constraints:** Do not equate Luau coroutines with field turn scheduling,
  8-level call stacks, retry-until-valid waits or scene task lists; preserve
  traceability and 8/16-bit/24-bit arithmetic behavior; malformed content needs
  validation/diagnostics; original semantics must not be silently corrected.
- **Candidate approaches and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| D1 Direct script-to-Luau translation | Familiar tooling; small scripts readable | Must synthesize stacks, preemption, polling waits, arithmetic/RNG order in Luau; cancellation/trace semantics fragile; generated code complexity |
| D2 Native semantic IR/bytecode VM(s) for all original families (recommended core) | Preserves per-family semantics/traceability; deterministic validation/step budgets; original content is data | Implementation burden for multiple families; IR scope must stay semantic, not machine clone |
| D3 Hybrid: D2 for original content + Luau host tier for authored/mod scripts/extensions (recommended overall) | Fidelity path plus accessible authoring/mod layer; sandbox/capabilities; clear ownership | Two execution models; explicit scheduling/capability contracts and tests required |
| D4 Authored Luau calls native gameplay capabilities; original content native (compatible variant of D3) | Strong isolation; uniform original path | Capability API must be broad enough without CT-specific lock-in |
| D5 One universal interpreter (Luau or new VM) for everything | One runtime/language | Erases recovered family differences; high semantic-loss risk; contradicts REQ-R4-002 |

- **Recommendation (provisional):** D3/D4: native per-family semantic executors
  for converted original content; Luau authoring/mod tier via deterministic,
  capability-scoped host API with step/resource budgets, structured errors and
  trace hooks. Do not force family unification. Exact Luau authority (which
  gameplay/game logic it may host or replace) is owner-decided; direct
  translation may be tested later only with equivalence evidence.
- **Compatibility consequences:** Preserves distinct original execution
  behavior; avoids leaking CT schemes into all scripting; allows original
  scripts to be validated in native form. Luau-only replacements for original
  scripts are not assumed.
- **Modding consequences:** Luau gives a low-friction extension tier for R5;
  original scripts remain data/IR, not automatically mod-source; hook points and
  capability set require R5 design; mod isolation uses sandbox/budgets.
- **Verification consequences:** Native executors support deterministic step
  tests/golden traces with source offsets; Luau host needs determinism and
  sandbox tests; direct translation equivalence remains a future experiment.
- **Outstanding assumptions:** Luau scope/priority; per-family IR representation;
  capability API; whether mods can override original script programs; error
  recovery semantics.
- **Owner authorization status:** Not authorized/accepted. Group D2 decision.

### ADR-R4-005 — Scene and cinematic handover execution

- **Status:** Proposed — pending owner authorization (Group D2).
- **Decision subject:** Scene entry as a terminal ownership handover to a
  scene-local execution context with its own objects, tasks and script family;
  field event execution is destroyed and a fresh field entry follows scene
  completion.
- **Relevant requirements:** REQ-R4-002, 006, 016, 018, 025.
- **Supporting evidence:** CEVT-CF-05 (two callers, `$FF` branches, scene task
  lists, `SceneRun` to `FieldEnter`); CIN-CF-01 (static scene structures,
  ending-selection branches in field scripts, JP/runtime blocked); PKG-CINEMA;
  CART-CF-01 (script animation waits).
- **Constraints:** Original profile: no return into suspended field scripts;
  preserve keep-picture/no-music semantics and scene task scheduling; scene
  objects/tasks distinct from field object calls; runtime ending selection/JP
  remain blocked.
- **Candidate approaches and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| S1 Terminal scene context + fresh field entry after completion (recommended original profile) | Reproduces recovered ownership/scheduling and no-resume behavior; clean lifetime boundaries | Not resumable; authored content wanting overlay/return needs another mechanism |
| S2 Resumable scene overlay with field suspended | Flexible for authored cutscenes/zones | Conflicts with recovered original terminal semantics unless restricted to non-original content; adds nested lifetime/state complexity |
| S3 Run scenes as ordinary field event scripts/subprograms | One event model | Erases scene-specific tasks/objects/interpreter and violates recovered handover |
| S4 Separate engine process/thread per scene | Isolation | Unnecessary cost/complexity; hurts determinism and shared handover state |

- **Recommendation (provisional):** S1 for the original-content profile; keep
  S2 only as a possible future extension mode for independently authored
  content (not an original compatibility path). Handover carries scene number,
  mode flags and picture/music policy; completion produces a fresh-field-entry
  request. Static scene content validation and scene-entry triggers live in
  content/event data; ending selection stays field-script/state-driven, no
  hardcoded ending selector.
- **Compatibility consequences:** Matches observed terminal transitions and
  scene-local state reset; original ending flow branches remain content-driven;
  JP/runtime selection behavior not asserted.
- **Modding consequences:** New scenes/cinematics can be content-defined later;
  optional resumable mode (if adopted) would need a separate authored API;
  final scene schema/API left to R5/content research.
- **Verification consequences:** Handover tests can assert destroyed field
  context/fresh entry; scene task scheduling is testable with synthetic scenes;
  original ending/JP verification blocked.
- **Outstanding assumptions:** exact scene parameters across all US/JP scenes;
  whether authored content needs resumable transitions; visual fidelity of
  per-row scene effects; runtime ending selection.
- **Owner authorization status:** Not authorized/accepted. Group D2 decision.

### ADR-R4-006 — Inter-object invocation and continuation model

- **Status:** Proposed — pending owner authorization (Group D2).
- **Decision subject:** Actor-scoped functions with explicit continuation
  frames, invocation modes, waiting flags and invalidation as host semantics;
  not mapped implicitly onto Luau coroutines or global message queues.
- **Relevant requirements:** REQ-R4-007, 013, 016, 017, 019.
- **Supporting evidence:** CEVT-CF-04 (9,200 call instructions; 64 slots, 8
  levels, 16 functions/slot; `$02–$07` counts; preempt/defer/drop; wait-start/
  wait-end; invalidation; 61 distinct `$02–$04` operands; party operands
  0/2/4); PKG-EVENT (field scheduler context); PKG-CEVT.
- **Constraints:** Preserve observable call results and continuation behavior;
  caller/callee stacks are actor-local; object removal/script-disable releases
  waits; party-place lookup semantics; no native requirement to expose raw
  8×128 layout.
- **Candidate approaches and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| M1 Actor-scoped callable functions + explicit continuation frames + host retry/wait services (recommended) | Direct semantic match; deterministic; inspectable stacks; supports invalidation/preemption | Requires explicit frame/call APIs and content representation; must define all edge cases |
| M2 Luau coroutine per actor/call | Less custom scheduling code | Coroutine nesting does not match level preemption/replacement/retry/wait-invalid semantics; hidden state; non-deterministic if host scheduling leaks |
| M3 Global message/priority queue of invocations | Decoupled actors; flexible | Loses call/return stacks, wait-for-end/validity behavior and level semantics; ordering/tie hazards |
| M4 Direct synchronous nested function calls | Simple for blocking waits | Cannot model concurrent object execution, retries, preemption or invalid-target skip without blocking the world |

- **Recommendation (provisional):** M1. Expose content/script operations:
  request call (fire), call-wait-start, call-wait-end, party-place resolution,
  return/unwind, plus target validity checks. Continuation frames hold semantic
  program counters and caller wait state; host scheduler advances actors and
  resolves waits each logical tick. Keep original caps in CT profile; authored
  content can use profile-defined limits via same host services.
- **Compatibility consequences:** Preserves call outcomes/wait behavior and
  cancellation; native storage/layout may differ. Script disables/removals and
  place restart must invoke invalidation explicitly.
- **Modding consequences:** Script API can expose call/wait operations for
  authored actors; Luau integration would call these as capabilities, not rely
  on Luau yields; override/hook semantics left to R5.
- **Verification consequences:** Synthetic tests can cover preempt/defer/drop,
  duplicate calls, wait phases, invalid target, party place empty, unwind;
  runtime-dependent nesting frequency remains unverified against original.
- **Outstanding assumptions:** complete semantics for skipped/JP scripts; exact
  ordering when multiple saved levels become ready; whether any original scripts
  rely on undocumented edge behavior.
- **Owner authorization status:** Not authorized/accepted. Group D2 decision.

### ADR-R4-007 — Text execution, menu/world facilities and localization

- **Status:** Proposed — pending owner authorization (Group D2).
- **Decision subject:** Separate menu fixed-text, world dialogue and menu help
  text execution semantics over shared string/number/glyph/localization
  services; no premature unification of interpreters.
- **Relevant requirements:** REQ-R4-002, 016, 025, 032, 038.
- **Supporting evidence:** CEVT-CF-01 (menu 16-entry codes including tile writes,
  quota, GoTo/Number/Insert/Name/Palette/Tile/Blanks/Mode/Attributes/Hex/
  NumberBelow; world 33 `TextCode` entries with pauses/stops/inserts/common
  words; help text bank `$CC` task/bit-plane rendering); PKG-WORLD/CEVT; CIN-CF-01
  scene text; localization goal.
- **Constraints:** Preserve menu immediate/quota/tile-map semantics, world
  yielder/substitution/wait semantics, help rendering task; shared formatting
  must not erase distinct control flow; authored content/CJK/RTL support without
  CT-only limits; JP text content/parity blocked.
- **Candidate approaches and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| T1 Distinct execution semantics (menu immediate writer, world yielder, help line task) over shared format/glyph/locale services (recommended) | Preserves all recovered controls/pacing while enabling shared implementation and localization | Requires clear service boundaries and per-facility tests; not literally one text engine |
| T2 One unified text interpreter/mode flags | Single code path; easier conceptual story | Risks dropping quota/pacing/tile-write/help-task nuances; menu/world/help semantics differ materially |
| T3 Express all text as Luau scripts | Flexible authored text effects | Original timing/quota/control semantics become generated code burden; fragile localization/traceability; unnecessary for static menu fields |
| T4 Keep separate CT-only hardcoded text engines, no shared localization layer | Fastest direct mapping | Blocks new locales/content/localization workflows and duplicates formatting/glyph logic |

- **Recommendation (provisional):** T1. Shared lower-level services: string/
  locale tables, numeric/hex formatting, name/item/technique substitution
  resolvers, glyph/font layout, palette/attribute application. Execution:
  menu fixed text writes layout cells immediately within quota; world dialogue
  executes a yielding control stream with waits/substitutions; help text runs
  its own line-task/glyph pipeline. Localization maps authored text by stable
  keys; original control codes are converted as part of content, not exposed as
  a requirement for authored content.
- **Compatibility consequences:** Preserves distinct text timing/formatting and
  menu tile writes; shared services allow new locales. Original JP menu kana/
  voicing/help differences remain unverified/blocked.
- **Modding consequences:** Shared locale/string services and substitution
  resolvers are natural extension points; custom text presentation effects
  need future UI/text APIs (R5); no package/string schema finalized.
- **Verification consequences:** Per-facility synthetic tests for controls,
  quotas, waits, substitutions and help rendering; shared format/glyph tests;
  original text rendering parity requires future visual comparison/JP access.
- **Outstanding assumptions:** JP text path/content; shared string schema and
  font pipeline; locale fallback; how authored UI controls integrate with
  menu/world execution.
- **Owner authorization status:** Not authorized/accepted. Group D2 decision.

### ADR-R4-008 — Battle simulation, rules, encounter and presentation split

- **Status:** Proposed — pending owner authorization (Group D3).
- **Decision subject:** Separate battle simulation/rules from battle presentation
  and field handover; make encounter composition field-script/object-driven and
  rules/limits profile-based rather than hardcoded CT laws.
- **Relevant requirements:** REQ-R4-021, 022, 023, 024, 038, 039.
- **Supporting evidence:** PKG-CBTL/BFORM/BSCRIPT/EAI/HIT/HEAL/BARRIER/SPOILS/
  LEVEL/TECHS/ITEMS; PKG-RNG; PKG-CART; CBTL-CF-01 (field `$D8`/`$83`, 522
  triggers, 1,471 enemy-load ops, 62 setup/option pairs, 12 candidates→6 chosen,
  8 slots, ground/palette/picture handover); CIN-CF-01 battle/scene presentation
  boundaries; R2 damage/status/reward findings.
- **Constraints:** Preserve command/clock/action ordering, RNG consumption,
  arithmetic quirks/caps and field restoration for original content; do not
  silently fix quirks; do not invent an encounter table; presentation must not
  own outcomes; authored content needs alternative rules.
- **Candidate approaches and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| E1 Monolithic battle module with presentation callbacks | Fast direct mapping | Mixed concerns; hard headless tests/replacement; CT specifics leak everywhere |
| E2 Simulation/rules core + event interface to presentation + profile/content data (recommended) | Testable/deterministic core; replaceable presentation; alternative rules; clear handover | Needs explicit action/effect/sync schema and careful presentation-barrier semantics |
| E3 Universal data-driven combat engine | Reuse across games | Generic schema struggles with CT quirks/scripts; risks distortion or hardcoded exceptions |
| E4 ECS combat core | Flexible entity/target composition | Not required; continuations/action order/state coupling; optional internal choice only |

- **Recommendation (provisional):** E2. Encounter preparation/formation is
  field-driven with content enemy records and setup/options; battle simulation
  owns combatants, clocks, action scheduling, rules and RNG; CT profile supplies
  limits, formulas, quirks, target/command/status rules; rules providers allow
  alternative authored rulesets. Battle presentation consumes simulation events
  and runs battle graphics/screen/animation scripts, handing back explicit
  completion acknowledgements where original waits require them. Return applies
  recovered field restoration/flags. No universal CT maxima in core APIs.
- **Compatibility consequences:** Preserves original battle outcomes/order/RNG
  when CT profile/content are used; allows independently authored battles/rules.
  JP/runtime-dependent encounter selection remains unverified.
- **Modding consequences:** Rules providers, enemy/kind data, command/ability/
  item/status definitions and presentation bindings become extension seams;
  exact plugin security/API/format is R5. Action-script hooks must stay
  deterministic.
- **Verification consequences:** Headless simulation tests for clocks, action
  order, targeting, arithmetic, statuses, rewards, RNG streams; handover tests;
  presentation sync tests via synthetic acknowledgements; original equivalence
  requires blocked runtime evidence.
- **Outstanding assumptions:** boundary between action scripting and rules;
  presentation-wait barriers; completeness of encounter/AI data; JP differences;
  mod rules plugin constraints.
- **Owner authorization status:** Not authorized/accepted. Group D3 decision.

### ADR-R4-009 — Renderer and presentation abstraction

- **Status:** Proposed — pending owner authorization (Group D3/D4).
- **Decision subject:** Backend-neutral 2D presentation layer over logical
  pixel/tile semantics; compare SDL_Renderer and SDL_GPU, defer backend choice to
  prototypes; resolution/aspect policy explicit.
- **Relevant requirements:** REQ-R4-025, 026, 027, 004.
- **Supporting evidence:** PKG-RENDER/PALETTE/SCROLL/CFIELD/CBTL/CART/CINEMA;
  CART-CF-01 (pose/queue/fairness); CFIELD-CF-01 (wide-view sides separate from
  original map data); CEVT-CF-05 (scene composition); mandate (SDL3).
- **Constraints:** No PPU/VRAM/OAM/DMA architecture; preserve observable
  composition/layers/palettes/color math/masks/effects/transitions/choreography
  and text layout; logical simulation independent of render cadence; original
  pixel comparison/JP blocked; SDL3 baseline; no unapproved renderer dependency.
- **Candidate approaches and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| F1 Backend-neutral scene contract + SDL_Renderer implementation | SDL3-native, simple, broad 2D support; fast baseline | Per-row palette/color math, advanced shader effects and high-res scaling may be constrained; backend feature variance |
| F2 Backend-neutral contract + SDL_GPU implementation with 2D pipeline/shaders | Full control for palette LUTs, color math, masks, per-row modulation, render targets; portable GPU API | More complexity/pipeline management; fallback/portability work; not all content needs it |
| F3 Both backends behind contract, prototype-selected (recommended direction) | Can pick best fit per requirement/platform; conformance-testable | Duplicate maintenance unless contract tests enforce parity |
| F4 PPU/VRAM/OAM emulation | Direct mapping of original registers | Violates mandate; blocks resolution independence/extensibility |

- **Recommendation (provisional):** Define the backend-neutral 2D scene/
  presentation contract and logical-canvas semantics now; do not select
  SDL_Renderer or SDL_GPU in R4. Prototype a required-effect checklist (tile/
  layer/priority, palette/color math, blending/masks, per-row effects, affine/
  parallax, transitions, battle/cinematic choreography, text/glyph layout)
  before choosing a backend or dual-backend policy. Presentation effects are
  row/time effects, not simulated hardware counters; wide-view field sides are
  optional content variant. Resolution/scaling/aspect policy is explicit and
  owner-reviewed; renderer never changes simulation/RNG.
- **Compatibility consequences:** Preserves observable visuals independent of
  display resolution; original pixel-exact timing/filtering policy remains an
  owner choice; wide-view data optional. Exact visual equivalence unverified.
- **Modding consequences:** Presentation providers/content visuals can be
  extended later; shader/UI-theming/mod-supplied effects and editor workflows
  are R5/later research; scene contract must avoid CT-only hardcoding.
- **Verification consequences:** Renderer can emit deterministic display lists/
  synthetic frame snapshots for tests; original comparison requires future
  authorized captures; backend conformance tests needed if dual backend.
- **Outstanding assumptions:** backend choice; visual fidelity threshold;
  palette precision/rounding; scaling/aspect policy; scanline-effect fidelity;
  font/glyph pipeline.
- **Owner authorization status:** Not authorized/accepted. Group D3/D4 decision.

### ADR-R4-010 — Audio policy, playback backend and resource strategy

- **Status:** Proposed — pending owner authorization (Group D3).
- **Decision subject:** Separate audio cue/music policy from native playback
  backend and content-defined audio resources; no SPC700/DSP emulation;
  original-music representation/fidelity remains conditional on further evidence.
- **Relevant requirements:** REQ-R4-028, 029, 030, 004.
- **Supporting evidence:** PKG-CAUD/AUDIO (structural song/SFX/sample data and
  call sites; music transitions/fades/stop; scene/battle flags); CAUD-CF-01
  (driver-level semantics out of authorized depth); carry-forward doc §10/§11.
- **Constraints:** No emulator; do not claim equivalence from structural
  extraction; preserve observable cue/music policy and logical sync order;
  authored audio support; SDL3 baseline unless owner approves dependency.
- **Candidate approaches and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| G1 Cue/policy layer + pluggable SDL3 audio backend + content resources (sequence-like or adapted/rendered stems) (recommended direction) | Clean separation; authored audio; explicit transitions/priority/loops/sync; no emulator; incremental fidelity | Original-music resource strategy/fidelity unproven; conversion may need audio rendering; loop-point/beat sync work |
| G2 Native reimplementation of recovered SPC/sequence semantics | Potential high fidelity and event-level moddability | Driver semantics unrecovered; expensive; risks emulator-style scope |
| G3 SPC700/DSP emulator | Direct original-data playback | Violates mandate; poor authoring/mod story; legacy baggage |
| G4 External middleware | Ready features | Unapproved dependency; stack/licence/integration concerns |

- **Recommendation (provisional):** G1 architecture: declarative audio cue/
  music policy with deterministic logical timing (play/transition/fade/stop,
  SFX priority/interruption, loops, scene/battle flags, sync markers); playback
  backend using SDL3 audio streams/resources; content-defined audio metadata.
  Keep original-music representation as an open sub-decision pending extra
  evidence/prototyping; do not promise exact original audio. Compensate device
  latency outside simulation time.
- **Compatibility consequences:** Gameplay cue sequencing can be preserved;
  acoustic fidelity may differ from original. Requires evidence before choosing
  adapted sequence vs rendered/stem conversion.
- **Modding consequences:** Pluggable backend/resources and declarative loop/
  fade/priority metadata support custom music/SFX; sequence/SFX authoring format
  and sync APIs left to R5.
- **Verification consequences:** Cue/state timelines and synthetic callback tests
  available now; perceptual/acoustic/DSP comparison blocked. Need explicit
  fidelity acceptance criteria later.
- **Outstanding assumptions:** required audio fidelity; source conversion
  legality/provenance; sequence vs rendered representation; tempo/loop/fade/
  envelope behavior; SFX priority/interruption details; cinematic/beat sync.
- **Owner authorization status:** Not authorized/accepted. Group D3 decision;
  audio evidence authorization may be needed before final recommendation.

### ADR-R4-011 — Offline conversion and runtime content boundaries

- **Status:** Proposed — pending owner authorization (Group D4).
- **Decision subject:** ROM-free runtime with a separate offline converter,
  versioned native content sets, scoped logical references, validation, and
  distinct authored/mod layers; no finalized native schema or format.
- **Relevant requirements:** REQ-R4-031, 032, 033, 034, 038, 004.
- **Supporting evidence:** Mandate; PKG-CONV/CFMT/CFIELD/WORLD/CBTL/CINEMA/CAUD;
  CEVT-CF-08 (converter-side field sides separate); CBTL-CF-01 (encounter data
  and conversion obligations); R3-inventory; active corpus provenance.
- **Constraints:** No ROM at normal runtime; no ROM-derived IDs/cartridge limits/
  original assets in authored content; no reproduction of upstream converter
  internals or game data in repo; converter offline/validated; `game.dat` only
  comparative; R5 owns mod/package format.
- **Candidate approaches and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| H1 Separate offline converter → versioned native content sets resolved through a content layer, with overlay-capable scoped IDs (recommended) | ROM-free runtime; clear provenance; authored content/total conversions; validation; overlay readiness | Requires content identity/version design and converter validation; schema deferred |
| H2 Runtime reads ROM/archive directly | Fewer build steps | Violates mandate; carries hardware constraints; poor modding/provenance |
| H3 Use upstream `game.dat`/converter layout as native format | Reuses existing converter output | Comparative evidence only; not designed for native extensibility/modding; locks to internals |
| H4 Fixed monolithic archive/schema | Simple packaging | Rigid for overlays/authored sets and schema evolution; not mandated |

- **Recommendation (provisional):** H1. Offline conversion identifies/validates
  source revision, records provenance, emits validated native content sets
  (including optional variants like wide-view sides). Runtime content layer
  resolves scoped logical IDs/paths, validates references/capabilities/versions,
  and supports distinct original/content-set/mod layers. Original content keeps
  CT profile rules; authored content declares own profiles/assets without ROM
  IDs. Keep data format/serialization/package choices open (structured files vs
  archive vs database are implementation details for later).
- **Compatibility consequences:** Engine does not depend on ROM or cartridge
  limits; converter/conversion versions become explicit metadata; changed
  content can be diagnosed. Upstream format/tooling reuse is not mandated.
- **Modding consequences:** Scoped IDs and layered content sets enable overlays,
  new content and total conversions; exact overlay precedence, package format,
  dependency resolution and compatibility policy are R5.
- **Verification consequences:** Conversion-side validation, reference integrity
  tests, aggregate static checks, synthetic authored content tests; behavioral/
  visual/audio equivalence against original remains blocked/limited.
- **Outstanding assumptions:** native content granularity/packing, schema/
  versioning policy, localization/font/audio representation, conversion of
  original audio, editor/hot-reload needs, mod overlay conflicts.
- **Owner authorization status:** Not authorized/accepted. Group D4 decision.

### ADR-R4-012 — Persistence, versioning and compatibility

- **Status:** Proposed — pending owner authorization (Group D4).
- **Decision subject:** Versioned semantic save snapshots with content/mod
  references, validation, migration and explicit missing-content handling; no
  original SRAM layout; original save import optional/separate.
- **Relevant requirements:** REQ-R4-014, 035, 036, 037, 034.
- **Supporting evidence:** Save-block list (8 ranges, 2,100 bytes; save-list
  facts in carry-forward doc); VER-011 (saved alias classification); VER-012
  (between-battle RNG index saved; field/scene/battle indices not); PKG-SAVE,
  PKG-STATE, PKG-RNG, PKG-PROG, PKG-LEVEL.
- **Constraints:** No SRAM layout/native address fields; preserve semantic
  campaign, progression, NG+ and RNG rules; mods/content versions can change;
  no silent corruption; atomic failure recovery; original import not mandated.
- **Candidate approaches and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| I1 Versioned semantic snapshot + migrations/validation/content refs + atomic slots (recommended) | Meaning-based, content-version aware, mod-extensible, debuggable, robust failure handling | Requires schemas/migrations and complete semantic field mapping; content-ref policy work |
| I2 Runtime object-graph/memory dump | Fast to implement | Coupled to code/layout; breaks on refs/content/mods; unsafe |
| I3 Original SRAM block layout | Binary familiarity | Recreates machine/aliases; incompatible with new content; violates owner direction |
| I4 Event-sourced journal | Replay/debug advantages | Large/complex, migration/branching overhead; unnecessary for save slots |

- **Recommendation (provisional):** I1. Save semantic campaign state (party/
  members, inventory/money, names, techniques, story/chests, world travel,
  settings/play time, save metadata, NG+ state, fixed battle orders, declared
  cursor prefs) and declared RNG positions (between-battle index for original
  profile; resets as specified for other streams), plus content-set/mod version
  references. Validation on load; explicit missing/changed-content policy
  (diagnostic refusal or migration/repair, never silent). Atomic writes/backup/
  failure recovery. No original SRAM serialization in native saves; original
  import, if desired later, is a separate converter using static evidence.
- **Compatibility consequences:** Engine/content updates require migration
  handling; saves carry meaning not memory layout; mod removal/content changes
  are diagnosable. Original save interoperability not guaranteed.
- **Modding consequences:** Declared mod state sections/namespaces and content
  references can be supported later; uninstall/migration/compat policy belongs
  to R5.
- **Verification consequences:** Synthetic save/load round-trip, migration,
  missing-content, NG+ and RNG persistence tests; original save conversion tests
  only if that converter is authorized/built.
- **Outstanding assumptions:** full original campaign field set (JP included);
  content/mod reference compatibility policy; whether original save import is
  desired; mod state extension schema; slot UX/metadata details.
- **Owner authorization status:** Not authorized/accepted. Group D4 decision.

### ADR-R4-013 — Extensibility foundations and R5 boundary

- **Status:** Proposed — pending owner authorization (Group D4).
- **Decision subject:** Identify extension seams and constraints so R4 choices
  do not block new content, rules, scripts, presentation, audio, localization,
  mods or total conversions, without finalizing mod APIs/packages/editor.
- **Relevant requirements:** REQ-R4-004, 024, 030, 032, 034, 038, 039.
- **Supporting evidence:** Project mandate; Domain J table; Domains C/D/E/H/I
  findings; CBTL-CF-01/CEVT-CF-08 content relationships; R5 scope boundary.
- **Constraints:** No final mod API, package format, editor architecture or
  compatibility policy in R4; CT limits in profiles; logical scoped references;
  deterministic capability sandbox; do not load untrusted native code as mods
  by default; preserve provenance/AGPL.
- **Candidate approaches and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| J1 Capability/content-provider seams with profiles + sandboxed Luau tier, R5 designs mod surface (recommended) | Keeps core independent of CT limits; supports all target futures; defer package/API details | Requires disciplined provider boundaries and future R5 API design |
| J2 Design full mod API/package/editor in R4 | Early concrete interface | Premature; R5 specifically owns it; high risk of locking wrong abstractions |
| J3 Hardcode CT-specific registries and patch points only | Fastest original-content mapping | Blocks new characters/maps/rules/total conversions and external content sets |
| J4 Allow native-code mods/plugins everywhere | Maximum raw extensibility | Safety/determinism ABI/version/platform burden; not required |

- **Recommendation (provisional):** J1. Build R4 architecture around content
  providers, rules/profile providers, native event executors plus Luau
  capability host, backend-neutral presentation/audio providers, localization
  services and semantic save extension points. Keep CT-specific constraints in
  content/profile data. Hand R5 the listed research questions (package/manifest,
  overlay/dependency resolution, compatibility/versioning, script API/sandbox,
  asset/editor boundaries, total-conversion packaging). No mod-facing API or
  format is adopted here.
- **Compatibility consequences:** Future content/mod layers can add/replace
  data and behavior without engine forks; R4 must avoid schemas that only encode
  CT quirks. Original content remains a profile/content set.
- **Modding consequences:** Provides the seams R5 needs; intentionally leaves
  API shape, package format, dependency resolution, editor and compatibility
  policy unresolved. Threat model requires sandbox/budgets.
- **Verification consequences:** Synthetic authored content (characters/maps/
  enemies/rules/scripts/localization) should exercise every seam; mod isolation/
  determinism tests belong to R5.
- **Outstanding assumptions:** all R5 policy decisions; rules-plugin mechanism;
  content schema stability; whether mods can ship compiled code under any
  constrained hosting model.
- **Owner authorization status:** Not authorized/accepted. Group D4 decision.

### ADR-R4-014 — Verification architecture and evidence boundaries

- **Status:** Proposed — pending owner authorization (Group D5).
- **Decision subject:** Build verification seams into the simulation/content
  architecture (deterministic seeds, tick/event journals, semantic snapshots,
  headless operation, structured diagnostics, provenance-tagged fixtures) while
  preserving blocked evidence boundaries.
- **Relevant requirements:** REQ-R4-003, 010, 034, 040, 041, 042.
- **Supporting evidence:** R3 verification baseline; verification register;
  PKG-TIMING/RNG/EVENT; R4 carry-forward blocked items; current authorization
  limits (no original execution/JP).
- **Constraints:** No original-game execution or JP claims; synthetic/static
  methods available now; expected fixtures derived from recovered semantics are
  not runtime evidence; rendering/audio original comparisons need future
  authorization; research harnesses must stay bounded/non-production.
- **Candidate approaches and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| V1 Instrumented deterministic simulation + synthetic/golden trace architecture + content validation, provenance-tagged (recommended) | Available under current authorization; catches regressions; prepares future differential tests; supports mod/content validation | Synthetic expectations can embed modeling errors; original equivalence unproven; needs discipline to separate evidence classes |
| V2 Runtime capture/differential verification-first | Strongest fidelity evidence | Blocked by current authorization; requires original execution/tooling/JP supply |
| V3 Only unit tests on utilities/converters | Cheap | Misses scheduler/timing/handover/state-lifetime semantic bugs |
| V4 Claim equivalence from structural decoding/static source | No runtime needed | Unsupported inference; violates evidence discipline |

- **Recommendation (provisional):** V1. Make simulation headless/deterministic
  with input-script replay, stream-owned RNG states, event/tick journals,
  snapshots, semantic IDs and provenance-tagged golden fixtures. Add
  converter/content validation and synthetic authored-content tests. Define
  future differential-capture seams (trace format, display-list/audio cue
  timelines) without claiming blocked evidence. Keep rendering/audio original
  comparison and JP parity explicitly blocked. Maintain existing R3 baselines
  and treat future engine test harnesses as research/prototype work until
  authorized.
- **Compatibility consequences:** Traces/fixtures become versioned artifacts
  tied to content/profile versions; tests guide faithful preservation;
  unavailable original comparisons remain a documented gap.
- **Modding consequences:** Content/mod validation, deterministic sandbox tests
  and reference checking can later support R5 tooling; no mod API defined.
- **Verification consequences:** Enables simulation/trace/RNG/scheduling/save/
  synthetic-content tests now; original visual/audio/gameplay/JP verification
  remains blocked/future work.
- **Outstanding assumptions:** trace format details, fixture provenance
  workflow, whether/how owner will authorize future reference execution and JP
  material, rendering/audio comparison tolerances.
- **Owner authorization status:** Not authorized/accepted. Group D5 decision.

## 2. Owner decisions (grouped; all pending)

The owner should review these coherent groups after the supporting research.
None is approved by this register; recommendations are provisional. Answering a
group means accepting, rejecting, or requesting revision of its ADR(s) and the
related `REQ-R4-*` items.

| Group | ADRs / topics | Consequential choices for owner |
|---|---|---|
| **D1 — Engine shape, timing and state** | ADR-R4-001, 002, 003 | Responsibility-based modular decomposition (vs service/ECS emphasis); fixed-step deterministic logical clock and profile timing/pause policy; semantic state domains + generational actor identity and no WRAM/SRAM-layout model. |
| **D2 — Scripts, scenes and text** | ADR-R4-004, 005, 006, 007 | Role and authority of Luau vs native family executors; terminal scene handover for original profile (and whether authored resumable scenes are wanted); explicit actor continuation model; separate menu/world/help text semantics over shared localization services. |
| **D3 — Battle, presentation and audio** | ADR-R4-008, 009, 010 | Simulation/rules/profile/presentation split and encounter-as-script/content; rendering backend-neutral contract and target-effect checklist (SDL_Renderer vs SDL_GPU prototype later), scaling/aspect policy; audio cue/resource architecture and what additional fidelity evidence/authorization to pursue. |
| **D4 — Content, persistence and extensibility** | ADR-R4-011, 012, 013 | Offline converter/ROM-free runtime boundary and deferred schema/format; semantic versioned saves vs original-save import desire; extension seams now while leaving mod API/package/editor/compatibility policy to R5. |
| **D5 — Verification and evidence scope** | ADR-R4-014 | Deterministic trace/snapshot/validation architecture under current authorization; explicit preservation of blocked original execution, visual/audio comparison and JP evidence boundaries. |

**Owner decisions already in force (constraints, not reopened here):** active
technology baseline (C++23/SDL3/Luau/AGPL-3.0), preserve game not machine, no
ROM at normal runtime, no upstream converter/source reproduction, maintain
provenance and local-commit discipline, no push/history rewrite, no R5 or
implementation before explicit authorization.

## 3. Register status summary

- **14 ADRs**, all **proposed / pending owner authorization**; zero accepted.
- Each ADR traces to `REQ-R4-*`, evidence/records, constraints, candidates,
  advantages/disadvantages, compatibility/modding/verification consequences,
  assumptions, a provisional recommendation (or conditional recommendation) and
  owner status.
- Items whose recommendations remain conditional: ADR-R4-009 (backend/visual
  policy after prototypes), ADR-R4-010 (audio fidelity/evidence), ADR-R4-004
  (Luau authority), and all items depending on blocked JP/runtime evidence are
  explicitly bounded in [R4-closure-audit.md](R4-closure-audit.md).
