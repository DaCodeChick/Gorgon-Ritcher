# R4 Provisional Architecture Decision Register

| Field | Value |
|---|---|
| Status | **D1–D5 decided 2026-12-31:** all 14 ADRs (ADR-R4-001–014) are **ACCEPTED — OWNER AUTHORIZED** as conceptual directions (D1.1–D1.3 option 1; D2.1 option 2; D2.2–D2.4 option 1; D3.1–D3.3 option 1; D4.1–D4.3 option 1; D5.1 option 1), with all qualifications and deferred decisions retained. No ADR remains pending; no implementation, format, API, converter, prototype or R5 authorization. |
| Basis | [R4-architecture-research.md](R4-architecture-research.md), [R4-carry-forward-resolution.md](R4-carry-forward-resolution.md), R0–R3 records |
| Requirement source | `REQ-R4-*` in the architecture research record |
| Scope limit | Owner-approved conceptual directions and provisional recommendations only. No final architecture, schemas, formats, APIs, implementation, or R5 work is authorized by this register. |
| Owner review | R4 is conditionally accepted; targeted qualifications applied; detailed decision briefs and owner decisions are in [R4-owner-decisions.md](R4-owner-decisions.md). D1–D5 are decided (ADR-R4-001–014 accepted as conceptual directions); no ADR remains pending. All deferred and blocked items remain open; no implementation or R5 authorization. |

Each ADR lists the subject, requirements, evidence, constraints, candidate
approaches with advantages/disadvantages, compatibility/modding/verification
consequences, outstanding assumptions, recommendation and owner status.
Recommendations are provisional and are not binding until the owner accepts
them; owner-accepted directions are recorded in §2 and in
[R4-owner-decisions.md](R4-owner-decisions.md). Owner decisions are grouped in §2.

## 1. Provisional ADRs

### ADR-R4-001 — Engine decomposition and subsystem boundaries

- **Status:** Accepted — owner authorized (Group D1), 2026-12-31; option 1 accepted as a conceptual architecture direction. All documented qualifications and deferred decisions retained; no implementation or R5 authorization.
- **Decision subject:** Responsibility-based decomposition of the C++23 engine
  into platform/application, content, deterministic simulation domains and
  presentation, with explicit interfaces and no SNES/memory-map structure.
- **Relevant requirements:** REQ-R4-001, REQ-R4-002, REQ-R4-003, REQ-R4-004, REQ-R4-011, REQ-R4-012, REQ-R4-038.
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

- **Recommendation (owner-accepted 2026-12-31, option 1):** A1. Core simulation depends on content and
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
- **Owner authorization status:** Accepted — owner authorized 2026-12-31 (D1.1 option 1, conceptual architecture direction only). All documented qualifications and deferred decisions retained; no implementation or R5 authorization. See [R4-owner-decisions.md](R4-owner-decisions.md) D1.1.

### ADR-R4-002 — Logical simulation clock, scheduling and determinism

- **Status:** Accepted — owner authorized (Group D1), 2026-12-31; option 1 accepted as a conceptual architecture direction. All documented qualifications and deferred decisions retained; no implementation or R5 authorization.
- **Decision subject:** Candidate fixed-step logical simulation time with
  per-context clocks, explicit scheduler order, frame-based animation, pause
  rules and stream-owned RNG. Determinism is required; unnecessary
  implementation restrictions are not. Fixed-width arithmetic applies where
  recovered semantics depend on it, not universally. Hardware timing
  restrictions and throughput gates become explicit compatibility policies only
  where they affect observable behaviour; no hardware-emulation mode is added.
- **Relevant requirements:** REQ-R4-005, REQ-R4-006, REQ-R4-007, REQ-R4-008, REQ-R4-009, REQ-R4-010, REQ-R4-042.
- **Supporting evidence:** PKG-TIMING (clock/gauge/tick behavior); PKG-EVENT
  (field turns, waits, instruction budgets, call continuation); PKG-RNG (streams
  and persistence); PKG-CBTL (battle action clocks/order); CART-CF-01
  (animation ticks, fairness, completion waits); CEVT-CF-04/05; VER-012; owner
  review qualification 2.3.
- **Constraints:** Fixed-step logical simulation remains a candidate; no
  wall-clock/variable-delta gameplay simulation; no simulated SNES vertical
  counter and no optional hardware-emulation “authenticity” mode; variable-rate
  presentation must not change deterministic gameplay outcomes; fixed-width
  arithmetic only where recovered semantics depend on it; floating-point is not
  universally prohibited; original throughput limitations are explicit
  compatibility policies only where observable; authored content must not
  automatically inherit original timing, capacity or arithmetic restrictions;
  deterministic replay/tests required; audio device latency cannot change
  simulation time.
- **Candidate approaches and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| B1 Fixed-step logical tick with ordered sub-phases + decoupled variable-rate presentation (recommended provisionally) | Deterministic; replayable; render-rate independent; fits frame-counted semantics and polling waits; allows FP outside deterministic gameplay rules | Phase order must be specified; long/multi-step commands need explicit budgets; deterministic rules for any gameplay-affecting FP needed |
| B2 Purely event-driven timestamp queue | Efficient idle time; async-friendly | Hard to preserve polling/fairness/tie/preemption order; timing becomes implementation-sensitive |
| B3 Variable delta-time gameplay simulation | Simple game loop | Non-deterministic RNG/animation/waits; breaks verification |
| B4 Simulated scanline/PPU timing or hardware-emulation profile | Closely mirrors original scheduling | Recreates the machine and hardware limits; fragile and contrary to mandate |
| B5 One universal arithmetic/timing policy for all content | Uniform implementation | Imposes original restrictions on authored content; fixed-width everywhere or floating everywhere is unjustified |

- **Recommendation (owner-accepted 2026-12-31, option 1):** B1 as a candidate architecture: named domain
  clocks/sub-phases; integer logical ticks for waits, animation, clocks, gauges
  and stream-owned RNG draw points (between-battle index persisted for original
  content). Use fixed-width wrap/truncate/clamp helpers only where recovered
  semantics depend on them (script values, battle arithmetic, clocks, timers,
  RNG); permit floating-point elsewhere with deterministic evaluation/hash rules
  where gameplay-visible. Variable-rate presentation may skip/interpolate
  frames but must not alter RNG draws, waits, animation completion, ordering or
  handovers. Make original throughput gates (e.g. pose fairness) explicit
  compatibility policies only where observable; authored content chooses its
  own profile and does not inherit them by default. Do not simulate scanlines
  or create a hardware-emulation mode.
- **Compatibility consequences:** Preserves observable original timing/order and
  RNG consumption without hardware counters; original-content quirks live in
  the CT profile; authored content can use different cadence/capacity rules.
  Visual presentation can run at variable rates without changing outcomes.
- **Modding consequences:** Authored content can define cadence/rules profiles;
  mods must obey deterministic scheduling/RNG contracts. No mod API yet.
- **Verification consequences:** Enables deterministic simulation tests, golden
  trace/replay comparisons, arithmetic/RNG regression and pause/snapshot tests;
  original timing comparison still requires blocked execution evidence.
- **Outstanding assumptions:** original-profile cadence and which throughput
  gates are observable; where fixed-width arithmetic ends and floating-point or
  wider native types begin; replay hashing of floating-point values; audio
  latency compensation; scripting time budget rules.
- **Owner authorization status:** Accepted — owner authorized 2026-12-31 (D1.2 option 1, conceptual architecture direction only). All documented qualifications and deferred decisions retained; no implementation or R5 authorization. See [R4-owner-decisions.md](R4-owner-decisions.md) D1.2.

### ADR-R4-003 — State ownership, object identity and persistence boundary

- **Status:** Accepted — owner authorized (Group D1), 2026-12-31; option 1 accepted as a conceptual architecture direction. All documented qualifications and deferred decisions retained; no implementation or R5 authorization.
- **Decision subject:** Semantic state categories based on responsibility,
  ownership, lifetime, access behaviour and observable consequences; transient
  semantic state is retained even when unsaved. Explicit handovers and
  generational script-actor identities; no WRAM/address model; persistence uses
  semantic campaign state, not SRAM layout.
- **Relevant requirements:** REQ-R4-011, REQ-R4-012, REQ-R4-013, REQ-R4-014, REQ-R4-015, REQ-R4-035, REQ-R4-037.
- **Supporting evidence:** CEVT-CF-03 (memory-operand ownership/lifetime,
  1,585 sites); VER-011 (57,977 US aliased bytes; only 205 saved aliases;
  persistence is independent of semantic importance; cross-mode reuse); save
  block list (2,100 bytes); VER-012 (RNG persistence); CEVT-CF-04 (place-local
  slot identity/8-level stacks); CEVT-CF-05 (scene context); CART-CF-01
  (animation transient state); CBTL-CF-01 (battle handover/restore);
  PKG-TIMING/RNG; owner review qualification 2.2.
- **Constraints:** Persistence and semantic importance are independent; unsaved
  state can be essential to arithmetic, RNG consumption, continuations,
  scheduling, handover, animation completion and observable effects; no flat
  memory map or per-address native fields; raw storage-overlap constraints are
  removed but transient semantic states are preserved; only proven incidental
  implementation scratch is discarded; unresolved aliases remain open; original
  object invalidation/wait semantics preserved; no original SRAM layout as
  native format; ECS not required.
- **Candidate approaches and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| C1 Domain-owned semantic state + explicit handover records + generational actor handles (recommended provisionally) | Matches semantic ownership/lifetime without preserving aliases; retains persistent, transient, shared and handover state; deterministic persistence/debugging | Requires defining domain models/handover APIs and classifying recovered state; cross-domain queries need services |
| C2 Global semantic key-value state registry | Simple discovery/override; mods can inspect | Weak encapsulation/lifetime checks; recreates hidden global coupling |
| C3 ECS-first world | Flexible composition/queries | Persistent campaign, script continuation and handover state fit poorly; migration/handover complexity |
| C4 Native WRAM/address mirror | Direct converter mapping | Recreates machine and aliases; would conflate storage with semantics; violates owner decisions/mandate |

- **Recommendation (owner-accepted 2026-12-31, option 1):** C1. Classify state explicitly:
  **persistent semantic**, **transient semantic**, **intentional shared**,
  **context-dependent storage reuse**, **incidental implementation scratch**
  and **unresolved alias behavior**. Model persistent campaign state (party/
  member records, inventory, names, story/chests, world travel, settings, NG+,
  between-battle RNG index, declared cursor prefs) as versioned semantic fields;
  model transient semantic state (RNG indices, interpreter continuations/call
  stacks, scheduler order/waits, place objects/poses, battle clocks/actions,
  scene tasks, handover values, animation/temporary effects) by its owner even
  when unsaved; keep intentional shared state as typed owners plus handover
  contracts; model each semantic role of context-dependent storage reuse while
  dropping the byte overlap; drop only proven incidental scratch; leave
  unresolved aliases open. Script-visible slots map to stable actor handles
  with defined invalidation. ECS remains optional inside domains.
- **Compatibility consequences:** Original behavior is preserved through
  semantic state, ownership and handover rules, not memory layout. Unsaved
  observable behavior is not discarded. Original save import needs a separate
  converter if ever wanted.
- **Modding consequences:** State can gain declared extensions and content
  references later; namespace/version policy left to R5; actor handles enable
  stable script references; no mod API finalized.
- **Verification consequences:** Semantic snapshots/handover tests cover
  persistent and transient state; state-owner tests verify no hidden aliases;
  save round-trip/migration tests work without SRAM comparison.
- **Outstanding assumptions:** complete campaign field set (JP included);
  unresolved alias roles; script-variable scoping edge cases; debugging snapshot
  scope for transient state; mod state-section policy; original save import
  desire.
- **Owner authorization status:** Accepted — owner authorized 2026-12-31 (D1.3 option 1, conceptual architecture direction only). All documented qualifications and deferred decisions retained; no implementation or R5 authorization. See [R4-owner-decisions.md](R4-owner-decisions.md) D1.3.

### ADR-R4-004 — Event execution, converted-content editability and Luau role

- **Status:** Accepted — owner authorized (Group D2), 2026-12-31; option 2 accepted as a conceptual architecture direction. All documented qualifications and deferred decisions retained; no implementation or R5 authorization.
- **Decision subject:** Shared semantic execution foundation for converted and
  independently authored event content, with editable semantic converted
  content, family-aware native semantic execution, and a Luau
  authoring/extension/replacement tier behind deterministic capabilities. This
  preserves original execution semantics without preserving original
  machine-oriented instruction encoding or creating two unequal content classes.
- **Relevant requirements:** REQ-R4-002, REQ-R4-016, REQ-R4-019, REQ-R4-020, REQ-R4-038, REQ-R4-039.
- **Supporting evidence:** PKG-CEVT/EVENT/WORLD/CBTL/BSCRIPT/RENDER/CINEMA
  (distinct interpreters and scheduling); CEVT-CF-04 (call/continuation
  semantics); CEVT-CF-05 (terminal scene handover); CART-CF-01 (animation wait
  marks); CEVT-CF-01 (text facilities); mandate for Luau; owner review
  qualification 2.1.
- **Constraints:** Original execution semantics are mandatory; original
  instruction encoding is not. Converted original events must be editable,
  inspectable, replaceable, extensible and composable with authored content
  (no opaque immutable payload). A shared representation must retain
  family-specific semantics and scheduling. Do not equate Luau coroutines with
  field turn scheduling, 8-level call stacks, retry-until-valid waits or scene
  task lists. Preserve semantic traceability and 8/16-bit/24-bit arithmetic
  behavior where recovered semantics depend on it. Do not finalize IR, script
  language, serialization format, capability API or editor architecture here.
- **Candidate approaches and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| C1 Native semantic executors with an editable semantic content representation and Luau extension capabilities | Preserves native family semantics; editability/inspectability in converted content; Luau extensions via capabilities | Risk of separate original/authored representations unless unified; editing/traceability design needed |
| C2 Shared semantic execution foundation supporting converted and authored content (recommended provisionally) | One semantic content class and runtime path; converted programs naturally editable/extensible/composable; family-aware runtime preserves distinct semantics; shared debugging/traceability | Foundation must model family differences without erasing them; representation must stay semantic, not a bytecode clone; migration/tooling questions remain |
| C3 Native compatibility executors with Luau-based replacement and composition mechanisms | Strong fidelity path; fast extension via Luau replacement/wrapping | Converted content can become opaque/immutable; two unequal content classes; composition/traceability bridges needed |
| C4 Direct or intermediate-representation-assisted Luau translation where semantic equivalence can be demonstrated | Familiar Luau tooling; could unify authoring model if equivalence holds | Must reproduce stacks, priority/preemption, polling waits, 8/16-bit arithmetic, RNG draws, cancellation and trace semantics; equivalence proof and origin traceability hard |
| C5 One universal interpreter erasing family semantics | Fewer runtimes | Loses recovered scheduling/state/control differences; contradicts REQ-R4-002 |

- **Recommendation (owner-accepted 2026-12-31, option 2):** C2, realized with C1's editable semantic
  representation and C3's Luau replacement/composition capabilities. Converted
  original programs become family-tagged editable semantic content with stable
  scoped IDs and origin/source mapping; family-aware native semantic executors
  preserve original ordering, continuation, scheduler, arithmetic and handover
  behavior. Authored events use the same foundation and may extend, replace,
  wrap or compose with converted events via scoped references and
  capability-scoped Luau handlers; converted scripts are not permanently
  separate from authored scripts. The capability table in
  [R4-architecture-research.md](R4-architecture-research.md) Domain D defines
  the required editability, replacement, extension, new-campaign, rule-scripting,
  combination, debugging and post-modification traceability outcomes. C4
  translation remains a per-family/feature candidate only with demonstrated
  semantic equivalence and traceability. The IR, script language, serialization
  format, capability API and editor architecture remain undecided.
- **Compatibility consequences:** Preserves distinct original execution
  behavior while avoiding two unequal content classes; converted content stays
  editable/inspectable and traceable after modification; original bytecode is
  converter input only. Family semantics remain explicit rather than erased by
  a universal interpreter.
- **Modding consequences:** Luau provides an authoring/extension/replacement
  tier with deterministic scheduling, step/resource budgets, structured errors
  and sandboxed capabilities; converted and authored content share composition
  paths. Hook points, replacement precedence, API and package/editor policy
  remain R5/beyond.
- **Verification consequences:** Semantic executors support deterministic step
  tests and golden traces with semantic/editor IDs and origin mapping; edited
  content is revalidated; Luau host needs determinism/sandbox tests; trace
  fixtures record content version/edit provenance; equivalence of any C4
  translation requires proof.
- **Outstanding assumptions:** shared semantic representation/IR shape; one
  format vs family-tagged forms; editing/tooling workflow; traceability across
  edits; replacement/composition precedence; exact Luau capability API and
  whether mods can replace original scripts at all extension points (R5);
  malformed-script recovery.
- **Owner authorization status:** Accepted — owner authorized 2026-12-31 (D2.1 option 2, conceptual architecture direction only). All documented qualifications and deferred decisions retained; no implementation or R5 authorization. See [R4-owner-decisions.md](R4-owner-decisions.md) D2.1.

### ADR-R4-005 — Scene and cinematic handover execution

- **Status:** Accepted — owner authorized (Group D2), 2026-12-31; option 1 accepted as a conceptual architecture direction. All documented qualifications and deferred decisions retained; no implementation or R5 authorization.
- **Decision subject:** Scene entry as a terminal ownership handover to a
  scene-local execution context with its own objects, tasks and script family;
  field event execution is destroyed and a fresh field entry follows scene
  completion.
- **Relevant requirements:** REQ-R4-002, REQ-R4-006, REQ-R4-016, REQ-R4-018, REQ-R4-025.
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

- **Recommendation (owner-accepted 2026-12-31, option 1):** S1 for the original-content profile; keep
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
- **Owner authorization status:** Accepted — owner authorized 2026-12-31 (D2.2 option 1, conceptual architecture direction only). All documented qualifications and deferred decisions retained; no implementation or R5 authorization. See [R4-owner-decisions.md](R4-owner-decisions.md) D2.2.

### ADR-R4-006 — Inter-object invocation and continuation model

- **Status:** Accepted — owner authorized (Group D2), 2026-12-31; option 1 accepted as a conceptual architecture direction. All documented qualifications and deferred decisions retained; no implementation or R5 authorization.
- **Decision subject:** Actor-scoped functions with explicit continuation
  frames, invocation modes, waiting flags and invalidation as host semantics;
  not mapped implicitly onto Luau coroutines or global message queues.
- **Relevant requirements:** REQ-R4-007, REQ-R4-013, REQ-R4-016, REQ-R4-017, REQ-R4-019.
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

- **Recommendation (owner-accepted 2026-12-31, option 1):** M1. Expose content/script operations:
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
- **Owner authorization status:** Accepted — owner authorized 2026-12-31 (D2.3 option 1, conceptual architecture direction only). All documented qualifications and deferred decisions retained; no implementation or R5 authorization. See [R4-owner-decisions.md](R4-owner-decisions.md) D2.3.

### ADR-R4-007 — Text execution, menu/world facilities and localization

- **Status:** Accepted — owner authorized (Group D2), 2026-12-31; option 1 accepted as a conceptual architecture direction. All documented qualifications and deferred decisions retained; no implementation or R5 authorization.
- **Decision subject:** Separate menu fixed-text, world dialogue and menu help
  text execution semantics over shared string/number/glyph/localization
  services; no premature unification of interpreters.
- **Relevant requirements:** REQ-R4-002, REQ-R4-016, REQ-R4-025, REQ-R4-032, REQ-R4-038.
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

- **Recommendation (owner-accepted 2026-12-31, option 1):** T1. Shared lower-level services: string/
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
- **Owner authorization status:** Accepted — owner authorized 2026-12-31 (D2.4 option 1, conceptual architecture direction only). All documented qualifications and deferred decisions retained; no implementation or R5 authorization. See [R4-owner-decisions.md](R4-owner-decisions.md) D2.4.

### ADR-R4-008 — Battle simulation, rules, encounter and presentation split

- **Status:** Accepted — owner authorized (Group D3), 2026-12-31; option 1 accepted as a conceptual architecture direction. All documented qualifications and deferred decisions retained; no implementation or R5 authorization.
- **Decision subject:** Separate battle simulation/rules from battle presentation
  and field handover; make encounter composition field-script/object-driven and
  rules/limits profile-based rather than hardcoded CT laws.
- **Relevant requirements:** REQ-R4-021, REQ-R4-022, REQ-R4-023, REQ-R4-024, REQ-R4-038, REQ-R4-039.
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

- **Recommendation (owner-accepted 2026-12-31, option 1):** E2. Encounter preparation/formation is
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
- **Owner authorization status:** Accepted — owner authorized 2026-12-31 (D3.1 option 1, conceptual architecture direction only). All documented qualifications and deferred decisions retained; no implementation or R5 authorization. See [R4-owner-decisions.md](R4-owner-decisions.md) D3.1.

### ADR-R4-009 — Renderer and presentation abstraction

- **Status:** Accepted — owner authorized (Group D3), 2026-12-31; option 1 accepted as a conceptual architecture direction. All documented qualifications and deferred decisions retained; no implementation or R5 authorization.
- **Decision subject:** Backend-neutral 2D presentation layer over logical
  pixel/tile semantics; compare SDL_Renderer and SDL_GPU, defer backend choice to
  prototypes; resolution/aspect policy explicit.
- **Relevant requirements:** REQ-R4-025, REQ-R4-026, REQ-R4-027, REQ-R4-004.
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

- **Recommendation (owner-accepted 2026-12-31, option 1):** Define the backend-neutral 2D scene/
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
- **Owner authorization status:** Accepted — owner authorized 2026-12-31 (D3.2 option 1, conceptual architecture direction only). All documented qualifications and deferred decisions retained; no implementation or R5 authorization. See [R4-owner-decisions.md](R4-owner-decisions.md) D3.2.

### ADR-R4-010 — Audio policy, playback backend and resource strategy

- **Status:** Accepted — owner authorized (Group D3), 2026-12-31; option 1 accepted as a conceptual architecture direction. All documented qualifications and deferred decisions retained; no implementation or R5 authorization.
- **Decision subject:** Separate audio cue/music policy from a native playback
  backend and content-defined resources now; distinguish recovered musical
  content from unrecovered driver-level playback semantics; leave playback
  representation/fidelity open to faithful sequence execution and authored
  music; no SPC700/DSP emulation.
- **Relevant requirements:** REQ-R4-028, REQ-R4-029, REQ-R4-030, REQ-R4-004.
- **Supporting evidence:** PKG-CAUD/AUDIO (structural song/SFX/sample data and
  call sites; music transitions/fades/stop; scene/battle flags); CAUD-CF-01
  (driver-level semantics out of authorized depth); carry-forward doc
  §§10–11; owner review qualification 2.4.
- **Constraints:** Structural song/track/sample recovery does not establish
  faithful playback. No SPC700 or SNES DSP emulator. Do not claim equivalence
  from structural extraction. Separate what is safe now from what is
  evidence-dependent. Preserve logical cue timing/order; support independently
  authored musical content; do not prematurely select a playback architecture
  (e.g. stem-only or a specific native sequence engine) that prevents faithful
  sequence execution or authored music; SDL3 baseline unless owner approves a
  dependency.
- **Candidate approaches and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| G1 Cue/policy layer + pluggable SDL3 audio backend + content resources; sequence-capable resource model supports authored music, with rendered/adapted assets as options pending evidence (recommended architecture separation now) | Clean separation; authored audio; explicit transitions/priority/loops/sync; no emulator; does not preclude faithful sequence execution | Playback representation/fidelity still open; sequence metadata/loop conventions need design; conversion may need rendering/sequence preparation |
| G2 Native sequence playback engine using additional recovered playback semantics | Could achieve faithful, editable, event-level music if semantics are recovered | Driver semantics currently unrecovered; cost/risk; must not become an SPC/DSP emulator |
| G3 Rendered/streamed-stem-only playback as the sole original-music representation | Simpler playback and predictable audio | May foreclose sequence-level execution/editing, dynamic mixing/loop semantics and authored musical structure |
| G4 SPC700/DSP emulator | Direct original-data playback | Violates mandate; legacy baggage; poor authoring/mod story |
| G5 External middleware | Ready features | Unapproved dependency; stack/licence/integration concerns |

- **Recommendation (owner-accepted 2026-12-31, option 1):** Separate three concerns now: (a) audio cue/
  music policy with deterministic logical timing (play/transition/fade/stop, SFX
  priority/interruption, loops, scene/battle flags, sync markers); (b) playback
  backend boundary using SDL3 audio streams/resources; (c) content-defined audio
  resources with declarative metadata. Keep the resource model open enough to
  retain recovered sequence-level structure and support authored musical
  content; do not lock into fixed rendered stems as the only representation.
  Keep representation/fidelity (preserved sequence data, adapted sequences,
  rendered stems or hybrid, exact tempo/pitch/envelope/effect/loop/SFX semantics)
  as an evidence-dependent sub-decision for a later owner review. Device latency
  compensation stays outside simulation time. No SPC700/DSP emulator.
- **Compatibility consequences:** Gameplay cue sequencing can be preserved now;
  acoustic fidelity and original-music representation remain unproven and
  conditional on further audio-semantic evidence. Design does not preclude a
  faithful sequence execution path or authored music.
- **Modding consequences:** Pluggable backend/resources and declarative loop/
  fade/priority metadata support custom music/SFX; sequence/SFX authoring format
  and sync APIs left to R5; stem-only lock-in is avoided.
- **Verification consequences:** Cue/state timelines and synthetic callback tests
  available now; perceptual/acoustic/DSP comparison blocked. Need explicit
  fidelity acceptance criteria and audio-semantic evidence later.
- **Outstanding assumptions:** representation of converted original music;
  required fidelity; source conversion legality/provenance; tempo/loop/fade/
  envelope behavior; SFX priority/interruption details; cinematic/beat sync;
  whether further audio research/authorization is desired.
- **Owner authorization status:** Accepted — owner authorized 2026-12-31 (D3.3 option 1, conceptual architecture direction only). All documented qualifications and deferred decisions retained; no implementation or R5 authorization. See [R4-owner-decisions.md](R4-owner-decisions.md) D3.3.

### ADR-R4-011 — Offline conversion and runtime content boundaries

- **Status:** Accepted — owner authorized (Group D4), 2026-12-31; option 1 accepted as a conceptual architecture direction. All documented qualifications and deferred decisions retained; no implementation, schema, converter or R5 authorization.
- **Decision subject:** ROM-free runtime with a separate offline converter,
  versioned native content sets, scoped logical references, validation, and
  distinct authored/mod layers; no finalized native schema or format.
- **Relevant requirements:** REQ-R4-031, REQ-R4-032, REQ-R4-033, REQ-R4-034, REQ-R4-038, REQ-R4-004.
- **Supporting evidence:** Mandate; PKG-CONV/CFMT/CFIELD/WORLD/CBTL/CINEMA/CAUD;
  CEVT-CF-08 (converter-side field sides separate); CBTL-CF-01 (encounter data
  and conversion obligations); R3-inventory; active corpus provenance.
- **Constraints:** No ROM at normal runtime; no ROM-derived IDs/cartridge limits/
  original assets in authored content; no reproduction of upstream converter
  internals or game data in repo; converter offline/validated; `game.dat` only
  comparative; converted event programs must be editable, inspectable,
  replaceable, extendable and composable with authored content—not opaque
  bytecode (owner review 2.1); R5 owns mod/package format.
- **Candidate approaches and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| H1 Separate offline converter → versioned native content sets resolved through a content layer, with overlay-capable scoped IDs and editable semantic converted event content (recommended) | ROM-free runtime; clear provenance; converted content editable/composable with authored content (owner review 2.1); authored content/total conversions; validation; overlay readiness | Requires content identity/version design and converter validation; schema deferred |
| H2 Runtime reads ROM/archive directly | Fewer build steps | Violates mandate; carries hardware constraints; poor modding/provenance |
| H3 Use upstream `game.dat`/converter layout as native format | Reuses existing converter output | Comparative evidence only; not designed for native extensibility/modding; locks to internals |
| H4 Fixed monolithic archive/schema | Simple packaging | Rigid for overlays/authored sets and schema evolution; not mandated |

- **Recommendation (owner-accepted 2026-12-31, option 1):** H1. Offline conversion identifies/validates
  source revision, records provenance, and emits validated native content sets
  (including optional variants like wide-view sides). Converted event programs
  are emitted as editable semantic content with stable IDs and origin mapping,
  so converted and authored content share the content resolver/composition
  model. Runtime content layer resolves scoped logical IDs/paths, validates
  references/capabilities/versions, and supports original, authored and
  overlay/replacement layers. Original content keeps CT profile rules; authored
  content declares own profiles/assets without ROM IDs. Keep data format/
  serialization/package choices open (structured files vs archive vs database
  are implementation details for later).
- **Compatibility consequences:** Engine does not depend on ROM or cartridge
  limits; converter/conversion versions become explicit metadata; changed
  content can be diagnosed; converted content remains editable and composable
  rather than an immutable compatibility payload. Upstream format/tooling reuse
  is not mandated.
- **Modding consequences:** Scoped IDs, editable semantic scripts and layered
  content sets enable replacement, extensions, overlays, new content and total
  conversions; exact replacement/overlay precedence, package format, dependency
  resolution and compatibility policy are R5.
- **Verification consequences:** Conversion-side validation, reference integrity
  tests, aggregate static checks, synthetic authored content tests; behavioral/
  visual/audio equivalence against original remains blocked/limited.
- **Outstanding assumptions:** native content granularity/packing, schema/
  versioning policy, localization/font/audio representation, conversion of
  original audio, editor/hot-reload needs, mod overlay conflicts.
- **Owner authorization status:** Accepted — owner authorized 2026-12-31 (D4.1 option 1, conceptual architecture direction only). All documented qualifications and deferred decisions retained; no implementation, schema, converter or R5 authorization. See [R4-owner-decisions.md](R4-owner-decisions.md) D4.1.

### ADR-R4-012 — Persistence, versioning and compatibility

- **Status:** Accepted — owner authorized (Group D4), 2026-12-31; option 1 accepted as a conceptual architecture direction. All documented qualifications and deferred decisions retained; no implementation, schema, converter or R5 authorization.
- **Decision subject:** Versioned semantic save snapshots with content/mod
  references, validation, migration and explicit missing-content handling; no
  original SRAM layout; original save import optional/separate.
- **Relevant requirements:** REQ-R4-014, REQ-R4-035, REQ-R4-036, REQ-R4-037, REQ-R4-034.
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

- **Recommendation (owner-accepted 2026-12-31, option 1):** I1. Save semantic campaign state (party/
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
- **Owner authorization status:** Accepted — owner authorized 2026-12-31 (D4.2 option 1, conceptual architecture direction only). All documented qualifications and deferred decisions retained; no implementation, schema, converter or R5 authorization. See [R4-owner-decisions.md](R4-owner-decisions.md) D4.2.

### ADR-R4-013 — Extensibility foundations and R5 boundary

- **Status:** Accepted — owner authorized (Group D4), 2026-12-31; option 1 accepted as a conceptual architecture direction. All documented qualifications and deferred decisions retained; no implementation, schema, format, API, editor or R5 authorization.
- **Decision subject:** Identify extension seams and constraints so R4 choices
  do not block new content, rules, scripts, presentation, audio, localization,
  mods or total conversions, without finalizing mod APIs/packages/editor.
- **Relevant requirements:** REQ-R4-004, REQ-R4-024, REQ-R4-030, REQ-R4-032, REQ-R4-034, REQ-R4-038, REQ-R4-039.
- **Supporting evidence:** Project mandate; Domain J table; Domains C/D/E/H/I
  findings; CBTL-CF-01/CEVT-CF-08 content relationships; R5 scope boundary.
- **Constraints:** No final mod API, package format, editor architecture or
  compatibility policy in R4; CT limits in profiles; logical scoped references;
  editable semantic converted content with replacement/composition paths (owner
  review 2.1); deterministic capability sandbox; do not load untrusted native
  code as mods by default; preserve provenance/AGPL.
- **Candidate approaches and comparison:**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| J1 Capability/content-provider seams with profiles + sandboxed Luau tier, R5 designs mod surface (recommended) | Keeps core independent of CT limits; supports all target futures; defer package/API details | Requires disciplined provider boundaries and future R5 API design |
| J2 Design full mod API/package/editor in R4 | Early concrete interface | Premature; R5 specifically owns it; high risk of locking wrong abstractions |
| J3 Hardcode CT-specific registries and patch points only | Fastest original-content mapping | Blocks new characters/maps/rules/total conversions and external content sets |
| J4 Allow native-code mods/plugins everywhere | Maximum raw extensibility | Safety/determinism ABI/version/platform burden; not required |

- **Recommendation (owner-accepted 2026-12-31, option 1):** J1. Build R4 architecture around content
  providers, rules/profile providers, editable semantic event content with
  family-aware executors, Luau capability host and replacement/composition
  mechanisms, backend-neutral presentation/audio providers, localization
  services and semantic save extension points. Keep CT-specific constraints in
  content/profile data. Hand R5 the listed research questions (package/manifest,
  overlay/dependency replacement rules, compatibility/versioning, script
  API/sandbox, asset/editor boundaries, total-conversion packaging). No
  mod-facing API or format is adopted here.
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
- **Owner authorization status:** Accepted — owner authorized 2026-12-31 (D4.3 option 1, conceptual architecture direction only). All documented qualifications and deferred decisions retained; no implementation, schema, format, API, editor or R5 authorization. See [R4-owner-decisions.md](R4-owner-decisions.md) D4.3.

### ADR-R4-014 — Verification architecture and evidence boundaries

- **Status:** Accepted — owner authorized (Group D5), 2026-12-31; option 1 accepted as a conceptual architecture direction. All documented qualifications and deferred decisions retained; no implementation or R5 authorization.
- **Decision subject:** Build verification seams into the simulation/content
  architecture (deterministic seeds, tick/event journals, semantic snapshots,
  headless operation, structured diagnostics, provenance-tagged fixtures) while
  preserving blocked evidence boundaries.
- **Relevant requirements:** REQ-R4-003, REQ-R4-010, REQ-R4-034, REQ-R4-040, REQ-R4-041, REQ-R4-042.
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

- **Recommendation (owner-accepted 2026-12-31, option 1):** V1. Make simulation headless/deterministic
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
- **Owner authorization status:** Accepted — owner authorized 2026-12-31 (D5.1 option 1, conceptual architecture direction only). All documented qualifications and deferred decisions retained; no implementation or R5 authorization. See [R4-owner-decisions.md](R4-owner-decisions.md) D5.1.

## 2. Owner decisions (D1–D5 decided)

All five owner groups were accepted as conceptual architecture directions on
2026-12-31 (D1.1–D1.3 option 1; D2.1 option 2; D2.2–D2.4 option 1;
D3.1–D3.3 option 1; D4.1–D4.3 option 1; D5.1 option 1; ADR-R4-001–014).
Nothing is approved by this register alone; each ADR is accepted only as a
conceptual direction with its documented qualifications and deferred decisions
retained. Detailed decision briefs, alternatives and consequences are in
[R4-owner-decisions.md](R4-owner-decisions.md). Groups were presented one at a
time; accepting one group did not automatically accept the others. Each group
contains separately identifiable choices.

| Group | ADRs / topics | Consequential choices for owner |
|---|---|---|
| **D1 — Engine shape, timing and state** (decided 2026-12-31: D1.1–D1.3 option 1, conceptual only) | ADR-R4-001, ADR-R4-002, ADR-R4-003 | D1.1 Responsibility-based modular decomposition (vs service/ECS emphasis); D1.2 deterministic fixed-step logical simulation with qualified arithmetic/presentation/throughput policies; D1.3 semantic state categories (persistent, transient, shared, context reuse, incidental, unresolved), transient state retained even unsaved, generational actor identity, no WRAM/SRAM-layout model. **Owner accepted options 1 for D1.1–D1.3 with all qualifications and deferred decisions retained; no implementation or R5 authorization.** |
| **D2 — Scripts, scenes and text** (decided 2026-12-31: D2.1 option 2; D2.2–D2.4 option 1, conceptual only) | ADR-R4-004, ADR-R4-005, ADR-R4-006, ADR-R4-007 | D2.1 Shared semantic execution foundation with editable converted content, family-aware native executors and Luau authoring/extension/replacement (vs native compatibility island or direct translation); D2.2 terminal scene handover for original profile (optional resumable authored mode); D2.3 explicit actor continuation model; D2.4 separate menu/world/help text semantics over shared localization services. **Owner accepted option 2 for D2.1 and option 1 for D2.2–D2.4 with all qualifications and deferred decisions retained; no implementation or R5 authorization.** |
| **D3 — Battle, presentation and audio** (decided 2026-12-31: D3.1–D3.3 option 1, conceptual only) | ADR-R4-008, ADR-R4-009, ADR-R4-010 | D3.1 Simulation/rules/profile/presentation split and encounter-as-script/content; D3.2 backend-neutral rendering contract and deferred backend choice via future prototypes, scaling/aspect policy; D3.3 audio cue/policy/backend separation now with playback representation/fidelity conditional on further audio evidence. **Owner accepted option 1 for D3.1–D3.3 with all qualifications and deferred decisions retained; no implementation, backend/prototype or R5 authorization.** |
| **D4 — Content, persistence and extensibility** (decided 2026-12-31: D4.1–D4.3 option 1, conceptual only) | ADR-R4-011, ADR-R4-012, ADR-R4-013 | D4.1 Offline converter/ROM-free runtime boundary, editable semantic converted content/composition, deferred schema/format; D4.2 semantic versioned saves vs original-save import desire; D4.3 extension seams now while leaving mod API/package/editor/compatibility policy to R5. **Owner accepted option 1 for D4.1–D4.3 with all qualifications and deferred decisions retained; no implementation, schema, format, converter, prototype or R5 authorization.** |
| **D5 — Verification and evidence scope** (decided 2026-12-31: D5.1 option 1, conceptual only) | ADR-R4-014 | D5.1 Deterministic trace/snapshot/validation architecture under current authorization; explicit preservation of blocked original execution, visual/audio comparison and JP evidence boundaries. **Owner accepted option 1 for D5.1 with all qualifications and deferred decisions retained; no implementation, original-execution authorization or R5 authorization.** |

**Owner decisions already in force (constraints, not reopened here):** active
technology baseline (C++23/SDL3/Luau/AGPL-3.0), preserve game not machine, no
ROM at normal runtime, no upstream converter/source reproduction, maintain
provenance and local-commit discipline, no push/history rewrite, no R5 or
implementation before explicit authorization.

## 3. Register status summary

- **14 ADRs**: **all 14 accepted as conceptual directions** (ADR-R4-001–014; D1.1–D1.3 option 1; D2.1 option 2; D2.2–D2.4 option 1; D3.1–D3.3 option 1; D4.1–D4.3 option 1; D5.1 option 1; 2026-12-31); **0 pending owner authorization**.
- Each ADR traces to `REQ-R4-*`, evidence/records, constraints, candidates,
  advantages/disadvantages, compatibility/modding/verification consequences,
  assumptions, a provisional recommendation (or conditional recommendation) and
  owner status.
- Accepted ADRs retain conditional or deferred items: ADR-R4-009 (backend/
  visual policy after future prototypes), ADR-R4-010 (audio representation/
  fidelity evidence), ADR-R4-011 (content schema/format/overlay), ADR-R4-012
  (save schema/migration/import), ADR-R4-013 (mod API/package/editor/R5),
  ADR-R4-014 (trace/replay/snapshot format, harness, future reference/JP
  authorization, visual/audio captures) and ADR-R4-004 (representation,
  capability-API and editor), explicitly bounded in
  [R4-closure-audit.md](R4-closure-audit.md) and
  [R4-owner-decisions.md](R4-owner-decisions.md).
- Owner review status: D1–D5 are decided (conceptual directions accepted; all
  qualifications and deferred decisions retained); no ADR remains pending. No
  implementation, final API, schema, format, converter, prototype, capture or
  R5 work is authorized.
