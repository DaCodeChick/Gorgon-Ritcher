# R4 Architecture Research

| Field | Value |
|---|---|
| Status | R4 research record — candidate designs and provisional recommendations only; no architecture is accepted by this document |
| Evidence baseline | R0–R3 records, active corpus pins `CT@21d4d3d294a559fdac7b7f01661db0d1b462fdd7` / `NSHVC@4bd88999197840fb145c3bacb028a2e7639bbf5d`, US ROM static aggregate evidence (`de5822f4…9312`), [R4-carry-forward-resolution.md](R4-carry-forward-resolution.md) |
| Decisions | See [R4-ADR-register.md](R4-ADR-register.md); all 14 ADRs (ADR-R4-001–014) were **accepted as conceptual directions** on 2026-12-31 (D1.1–D1.3 option 1; D2.1 option 2; D2.2–D2.4 option 1; D3.1–D3.3 option 1; D4.1–D4.3 option 1; D5.1 option 1), with all qualifications and deferred decisions retained. No ADR remains pending; no implementation, schema, format, converter, prototype or R5 authorization. |
| Closure | See [R4-closure-audit.md](R4-closure-audit.md) |

## 1. Purpose, constraints and evidence rules

R4 investigates a modern, hardware-independent C++23 / SDL3 / Luau engine
(AGPL-3.0) that can execute converted Chrono Trigger content and independently
authored content. The project preserves recovered game semantics and expressive
capabilities; it does not preserve the SNES machine, memory map, PPU/OAM/VRAM
interfaces, DMA, SPC700/DSP, or upstream converter internals. Normal engine
execution has no ROM dependency.

**Owner-review qualification note.** The owner provisionally accepted the R4
research (CONDITIONAL PASS, commit `39c0b1b`) and required targeted
qualifications of the Luau/converted-content, transient-state, timing and audio
recommendations. Those qualifications are applied in Domains B–D, G and H and in
the affected ADRs; see [R4-owner-decisions.md](R4-owner-decisions.md). On
2026-12-31 the owner accepted ADR-R4-001–003 (D1.1–D1.3 option 1),
ADR-R4-004–007 (D2.1 option 2; D2.2–D2.4 option 1), ADR-R4-008–010
(D3.1–D3.3 option 1), ADR-R4-011–013 (D4.1–D4.3 option 1) and ADR-R4-014
(D5.1 option 1) as conceptual directions, retaining all qualifications and
deferred decisions. These are owner-approved conceptual directions only; no
implementation, final schema/format/API, converter, prototype or R5 work is
authorized.

This document distinguishes:

- **Established requirements** (`REQ-R4-*`, essential or boundary) derived from
  recovered semantics or project goals.
- **Constraints** already accepted in earlier phases (licence, authorized stack,
  provenance rules, owner decisions OD-R0/R1/R2/R3).
- **Candidate designs** compared in each domain.
- **Recommendations** — provisional, supported by evidence where available.
- **Owner decisions** — grouped in the ADR register; not taken here.
- **Open assumptions / blocked evidence** — listed explicitly, never silently
  converted into architecture.

Evidence states follow the repository convention: **S1** statically established
implementation fact, **S2** derived behavioural semantics, **S3** upstream-
reported verification, **S4** independently executed verification (here only
synthetic harness tests, not original-game execution), **S5** inference
requiring runtime confirmation, **S6** unresolved behavioural question. The
separate activity evidence classes are used where relevant: **E1** static
resolution, **E2** execution without ROM/corpus, **E3** execution requiring
the ROM, **E4** ROM-resident content (read-only aggregate measurement here).
Nothing in R4 upgrades the R3 CONDITIONAL PASS, claims Japanese parity, or
claims gameplay-observed equivalence. No original game, converter, or upstream
corpus code was executed for R4; the only new ROM-backed activity was
read-only aggregate measurement by
`verification/rom/analyze_r4_carryforwards.py`.

## 2. R4 research plan, work packages and completion criteria

| Work package | Scope | Primary evidence | Output | Completion criterion |
|---|---|---|---|---|
| WP-R4-00 | Corpus reconciliation | Delta `f4e5f42→21d4d3d`, `9f26b1e→4bd88999`; existing provenance records | Committed reconciliation; active pins | Deltas inspected; affected records identified |
| WP-R4-CF | Carry-forward resolution | R3 register; US static source/ROM aggregate harness | [R4-carry-forward-resolution.md](R4-carry-forward-resolution.md) | Every register row resolved, dispositioned, or blocked with missing evidence named |
| WP-R4-A | Engine decomposition | Interpreter families, subsystems, PKG-* boundaries | Domain A; ADR-R4-001 | Responsibility boundaries and alternatives compared |
| WP-R4-B | Simulation, timing, determinism | PKG-TIMING, PKG-EVENT, PKG-RNG, CART-CF-01 | Domain B; ADR-R4-002 | Logical clock, ordering, precision, RNG ownership addressed |
| WP-R4-C | State ownership and identity | CEVT-CF-03, VER-011/012, PKG-STATE | Domain C; ADR-R4-003 | State domains, lifetimes, sharing, identity and persistence boundary explicit |
| WP-R4-D | Event execution and Luau | PKG-CEVT/EVENT/TIMING, CEVT-CF-01/04/05, CIN-CF-01 | Domain D; ADR-R4-004…007 | Five interpreter families and text/scene boundaries preserved; Luau options compared |
| WP-R4-E | Battle architecture | PKG-CBTL/BSCRIPT/RNG/CART, CBTL-CF-01, CIN-CF-01 | Domain E; ADR-R4-008 | Simulation/rules/presentation split; encounter and profile consequences |
| WP-R4-F | Rendering and presentation | PKG-RENDER/PALETTE/SCROLL/CFIELD/CBTL/CINEMA, CFIELD-CF-01 | Domain F; ADR-R4-009 | Observable 2D presentation requirements and backend options compared |
| WP-R4-G | Audio architecture | PKG-CAUD, CAUD-CF-01, sound state rows | Domain G; ADR-R4-010 | Structural evidence limits and playback options explicit; no emulator |
| WP-R4-H | Content and conversion boundary | PKG-WORLD/CFIELD/CBTL/CINEMA/CAUD, R1/R0 records | Domain H; ADR-R4-011 | Offline conversion, revision identity, authored content and mod overlay boundaries |
| WP-R4-I | Persistence and compatibility | Save blocks, PKG-STATE/RNG, VER-012 | Domain I; ADR-R4-012 | Semantic persistence, migration, missing-content policy addressed |
| WP-R4-J | Extensibility foundations | Project goals; R1–R4 findings; R5 boundary | Domain J; ADR-R4-013 | Extension points and R5 constraints identified without final mod API |
| WP-R4-K | Verification architecture | Verification register, harnesses, test strategy | Domain K; ADR-R4-014 | Authorized vs blocked verification methods distinguished |
| WP-R4-ADR | Decision register | All domains | [R4-ADR-register.md](R4-ADR-register.md) | 14 provisional ADRs with required fields and grouped owner decisions |
| WP-R4-CLOSE | Closure audit | All R4 records and checks | [R4-closure-audit.md](R4-closure-audit.md) | Evidence-based PASS / CONDITIONAL PASS / FAIL; stop for owner review |

**Coverage rule.** A domain is covered when its recovered inputs are cited, its
material design questions have at least two viable approaches compared, its
assumptions and blocked evidence are explicit, its recommendation (if any) is
marked provisional, and its dependencies on other domains are represented.

**Termination rule.** R4 ends at the closure audit. It does not begin R5,
modding API design, implementation, converter construction, final schemas, or
final serialization formats.

## 3. Derived architectural requirements

Classes: **ESS** = established requirement necessary to preserve recovered
behavior or satisfy the project mandate; **BND** = boundary/evidence constraint;
**ADV** = architectural quality/extension requirement recommended for owner
consideration. Requirement IDs here are research IDs, separate from package
`REQ-*` IDs.

| ID | Class | Requirement | Evidence / basis |
|---|---|---|---|
| REQ-R4-001 | ESS | Organize the engine by explicit responsibilities and interfaces, not by upstream source directories, original memory regions, or SNES hardware blocks. | Mandate; R1; PKG-*; CEVT-CF-03 |
| REQ-R4-002 | ESS | Preserve the distinct execution semantics of recovered interpreter families (field event, world script, battle, battle graphics/screen, scene, animation script) and text facilities; do not assume one generic interpreter fits all. | PKG-CEVT/EVENT/WORLD/CBTL/BSCRIPT/RENDER/CINEMA/TIMING; CEVT-CF-01/04/05; CART-CF-01 |
| REQ-R4-003 | BND | Keep platform/application lifecycle separate from simulation and presentation so simulation can run headless and deterministically. | Project goal; Domain K verification needs |
| REQ-R4-004 | ADV | Design subsystem interfaces so independently authored content and alternative presentation/audio providers can replace or extend original-game services without recompiling the core. | Project goal; R4 scope J |
| REQ-R4-005 | ESS | Provide a deterministic logical simulation clock independent of wall time, render frame rate, and display refresh. | PKG-TIMING; CEVT-CF-07 boundaries; deterministic verification |
| REQ-R4-006 | ESS | Preserve recovered logical frame/cadence semantics: field turns and command budgets, waits and yields, battle clock progression, and frame-counted animation durations; treat hardware scanline cut-offs as presentation scheduling policy, not required emulated counters. Original throughput limitations become explicit compatibility policies only where they affect observable behavior, and authored content does not automatically inherit them. | PKG-TIMING; PKG-EVENT; CART-CF-01; Domain B |
| REQ-R4-007 | ESS | Preserve recovered fairness/order behavior for field object turns and battle action/actor ordering, including observable effects of script stalls and waits. | PKG-EVENT; PKG-TIMING; PKG-CBTL; CART-CF-01 |
| REQ-R4-008 | ESS | Keep random streams independently owned and deterministically consumed; preserve recovered stream separation, conditional draw order, and persistence rules for original content. | PKG-RNG; VER-012; CBTL-CF-01; CART-CF-01 |
| REQ-R4-009 | ESS | Make fixed-width arithmetic, rounding, truncation, and clamping semantics explicit where recovered semantics depend on them; do not rely on host overflow or floating-point accidents for those behaviors. Floating-point arithmetic is permitted elsewhere and is not universally prohibited. | PKG-CBTL/BSCRIPT/EVENT/WORLD/RNG; Domain B |
| REQ-R4-010 | ADV | Support pause/suspension boundaries, deterministic replay/tracing, and snapshot-based debugging as first-class simulation capabilities. | Domain K; project engineering goals |
| REQ-R4-011 | ESS | Model state by semantic ownership domain (campaign, place, scene, battle, interpreter execution, transient presentation/audio), not as a flat SNES/WRAM address map. | CEVT-CF-03; VER-011; R1 OD-R0-05; Domain C |
| REQ-R4-012 | ESS | Preserve intentional shared state and cross-subsystem handover semantics through explicit typed contracts; eliminate raw storage-overlap constraints while retaining transient semantic state by ownership, lifetime, access behavior and observable consequence, even when it is unsaved. | CEVT-CF-03; VER-011; CBTL-CF-01; CEVT-CF-04/05 |
| REQ-R4-013 | ESS | Give script-visible actors/objects stable scoped identities with defined lifetime and invalidation; preserve call/continuation behavior when objects leave play, switch scripts, or restart. | CEVT-CF-04; PKG-CEVT |
| REQ-R4-014 | ESS | Persist semantic campaign state and declared RNG/stream semantics, not original SRAM layout; migration and validation are explicit. | Save blocks; VER-012; PKG-STATE; VER-011 |
| REQ-R4-015 | ADV | State representation must distinguish persistent, transient, shared, context-reused, incidental and unresolved state by semantic responsibility, and support deterministic snapshots, debugging and mod extension without requiring a specific architecture (ECS is not mandatory). | Domains C/J/K |
| REQ-R4-016 | ESS | Preserve each recovered interpreter family's instruction ordering, continuations, yielding, waiting, cancellation, and interpreter-specific state; a Luau coroutine is not automatically equivalent to the original scheduler. A shared semantic representation must keep these family-specific semantics. | PKG-CEVT/EVENT/TIMING; CEVT-CF-04; Domain D |
| REQ-R4-017 | ESS | Preserve inter-object invocation semantics for original content: actor-scoped function tables, 8-level continuation stacks, fire/preempt/defer/drop behavior, wait-for-start/wait-for-end calls, party-place lookup, and invalidation. | CEVT-CF-04; Domain D |
| REQ-R4-018 | ESS | Preserve terminal scene handover semantics: scene programs own execution and use their own object/task scheduling; field event execution does not resume across the handover; return begins a fresh field entry. | CEVT-CF-05; CIN-CF-01; PKG-CINEMA |
| REQ-R4-019 | ESS | Provide script/event error handling, diagnostics, and traceability to source commands or authored scripts; enforce bounded execution/resource limits for authored content without silently changing original semantics. | Domain D; R5 readiness |
| REQ-R4-020 | ESS | Define an explicit role for Luau and deterministic capability/scheduling boundaries, and represent converted original events as editable, inspectable semantic content supporting editing, replacement, extension, composition with authored content and semantic traceability. Preserve original execution semantics, not original machine-oriented instruction encoding. Exact IR, script language, serialization format, capability API and editor architecture remain undecided. | Mandate; owner review 2.1; Domain D; ADR-R4-004 |
| REQ-R4-021 | ESS | Separate battle simulation/rules from battle presentation, while modelling any observable action–animation synchronization as an explicit contract. | PKG-CBTL/BSCRIPT/CART; Domain E |
| REQ-R4-022 | ESS | Preserve recovered battle semantics for original content: handover inputs, setup, clocks/action ordering, targeting, action scripts, damage/healing arithmetic, statuses, rewards, and state restoration. | PKG-CBTL/BSCRIPT; CBTL-CF-01; R2 |
| REQ-R4-023 | ESS | Represent encounter composition as field-script/object-driven enemy formation plus data-driven enemy/battle context; do not invent or require a central encounter table for original content. | CBTL-CF-01; Domain E |
| REQ-R4-024 | ADV | Support alternative combat rules and content as profiles/plugins rather than hardcoding Chrono Trigger limits in every battle subsystem. | Project goal; R4 scope E/J |
| REQ-R4-025 | ESS | Preserve observable 2D visual semantics (composition, layers/priority, palettes/color math, blending, clipping/masking, scroll/camera, transitions, parallax, per-row effects, choreography, text layout) without PPU/VRAM/OAM/DMA structures. | PKG-RENDER/PALETTE/SCROLL/CFIELD/CBTL/CINEMA; CFIELD-CF-01; Domain F |
| REQ-R4-026 | ESS | Preserve original logical pixel/tile semantics while making resolution independence, scaling, and aspect-ratio policy explicit; optional wide-view content is separate from original gameplay data. | CFIELD-CF-01; PKG-RENDER/PALETTE/SCROLL; Domain F |
| REQ-R4-027 | ADV | Put rendering behind a backend abstraction and compare SDL3 rendering options against required effects; do not select a backend prematurely. | Mandate; Domain F; ADR-R4-009 |
| REQ-R4-028 | ESS | Preserve recovered audio behavior responsibilities (music state/transitions, sound cues, priority/interruption, loops, tempo/pitch/envelope intent, sync points) without an SPC700/DSP emulator; distinguish recovered musical content from unrecovered driver-level playback semantics and keep playback resource design open to faithful sequence execution and authored music. | PKG-CAUD; CAUD-CF-01; Domain G |
| REQ-R4-029 | BND | Do not claim complete audio equivalence from structural song/sample extraction; audio fidelity architecture is conditional on further evidence. Do not prematurely select a playback architecture that prevents faithful sequence execution or independently authored musical content. | CAUD-CF-01; PKG-CAUD; Domain G |
| REQ-R4-030 | ADV | Decouple audio cue/policy logic from the playback backend and support independently authored audio resources; the separation may proceed now, while playback representation and fidelity remain evidence-dependent. | Project goal; Domain G/J |
| REQ-R4-031 | ESS | Normal engine execution must not require an original ROM; conversion is offline, revision-identified, validated, and produces only native content. | Mandate; R4 scope H |
| REQ-R4-032 | ESS | Independently authored content must not require ROM-derived identifiers, cartridge limits, or original assets; content references use scoped logical identifiers/paths. | Mandate; R4 scope H/J |
| REQ-R4-033 | ESS | Keep original input, converter intermediates, converted native content, and authored content distinct in provenance and lifecycle; converter internals are not runtime architecture. | CEVT-CF-08; CBTL-CF-01; Domain H |
| REQ-R4-034 | ADV | Content loading validates references, types, versions, and required capabilities, and reports failures deterministically; R5 owns the final package/mod format. | Domain H/J/K |
| REQ-R4-035 | ESS | Persistence covers campaign state, save slots, roster/inventory/progression, flags, settings, and required RNG semantics, with content-version and missing-content handling. | Save blocks; VER-012; PKG-STATE; Domain I |
| REQ-R4-036 | ESS | New Game Plus and save migration are explicit semantic transformations; changed/missing content references fail or repair through defined policy, never silent corruption. | PKG-STATE; Save blocks; Domain I |
| REQ-R4-037 | ADV | Do not require original SRAM-layout compatibility as a native persistence format unless the owner later authorizes it; original layout is evidence only. | VER-011/012; Domain I |
| REQ-R4-038 | ESS | The architecture must not block new characters, maps, enemies, items, techniques, rules, events, presentation, music, localization, or total conversions. | Mandate; R4 scope J |
| REQ-R4-039 | ADV | Use capability/schema/provider extension points and content profiles instead of closed CT-specific enumerations; leave mod API, package format, editor and compatibility policy to R5. | R4 scope J |
| REQ-R4-040 | ESS | Verification architecture must support deterministic simulation tests, golden behavioral traces, arithmetic/RNG regression, event scheduling tests, content/reference validation, and synthetic authored content without requiring original execution. | R4 scope K; R3 baseline |
| REQ-R4-041 | BND | Verification that requires original-game execution, original visual/audio capture, or JP content remains blocked and cannot be claimed under current authorization. | R4 scope K; ROM authorization |
| REQ-R4-042 | ADV | Expose deterministic trace hooks, structured diagnostics, semantic identifiers, and headless operation to make future verification and conversion validation efficient. | Domains B/D/K |

## 4. Cross-subsystem responsibility and dependency map

| Producer → consumer | Required information / contract | Evidence | Domain / ADR |
|---|---|---|---|
| Input → menus/field/battle | Raw input state; context-specific actions and mode transitions; repeat/timing policy where observable | R1/R2 input findings; PKG-MENU | A, B; ADR-001/002 |
| Field simulation → event executors | Object placement/visibility, turns/budget, scene entry, call targets, world/field mode | PKG-EVENT/TIMING, CEVT-CF-04/05 | B, D; ADR-002/004…006 |
| Field script/objects → battle | Party placement/pose, enemy candidates/records, ground/palette/picture context, setup/options flags, saved position | CBTL-CF-01, PKG-CBTL | C, E; ADR-003/008 |
| Battle simulation → battle presentation | Action/effect events, actor/target/slot state, animation marks/waits, audio cues, formation/clock state | PKG-CBTL/BSCRIPT/CART/RENDER | E, F, G; ADR-008/009/010 |
| Battle → field | Restored place/script context, fighter positions, flags (stay-apart/music/loss), outcome | CBTL-CF-01; battle_return | C, E; ADR-003/008 |
| Field/world → scene | Scene number/flags, keep-picture/no-music, field-to-scene effect trigger; fresh field entry after scene | CEVT-CF-05, CIN-CF-01 | D, F; ADR-005/009 |
| State domains ↔ persistence | Versioned semantic campaign snapshot, content IDs/versions, RNG state per stream, mod payload sections | Save blocks, VER-012, PKG-STATE | C, I; ADR-003/012 |
| Content layer → all consumers | Resolved typed resources/records by scoped IDs; locale/text resources; capability declarations | R0/R1/R3, CEVT-CF-01/08, CBTL-CF-01 | H, J; ADR-011/013 |
| Audio cue layer → playback backend | Music state changes/fades/loops, SFX priority/interruption, sync markers | PKG-CAUD; CAUD-CF-01 | G; ADR-010 |
| Simulation → verification | Deterministic clock/turns, RNG state, event journal, semantic hashes/diagnostics | PKG-TIMING/RNG/EVENT | B, K; ADR-002/014 |
| Luau authoring tier → host | Capability-scoped calls to movement, actors, UI, audio, content, state; deterministic scheduling contract | Mandate; Domain D/J | D, J; ADR-004/013 |

No row requires shared mutable memory between domains. Each handover is a
typed, observable contract so that native state need not reproduce original
address aliasing.

### 4.1 Material assumptions

| ID | Assumption | Impact if false | Disposition |
|---|---|---|---|
| A-R4-01 | Original-content target profile is derived from US recovered semantics for R4; JP details are unresolved. | JP profiles/localization need separate data and verification. | Explicitly bounded; do not claim parity. |
| A-R4-02 | Original-content quirks (caps, truncation, RNG stream behavior, turn/clock rules) are preserved through a Chrono Trigger profile, not as universal engine laws. | Recovered CT behavior may leak into authored content defaults. | Recommendation only; owner decision ADR-004/008/013. |
| A-R4-03 | Render/display cadence and resolution need not match SNES hardware exactly, but logical frame/timing semantics must remain observable. | Emulator-like fidelity or exact speedrun timing may require stricter policy. | Presentation policy decision; ADR-002/009. |
| A-R4-04 | Luau's role is not finalized; R4 compares options and cannot require a single integration model. | Early choice could constrain conversion fidelity or modding ergonomics. | Owner decision group D2; ADR-004. |
| A-R4-05 | Original music/sound may be played from native-converted resources adapted in fidelity rather than by emulating the SNES audio hardware; exact fidelity remains unproven. | Higher fidelity requirement needs new audio research/evidence. | ADR-010 conditional. |
| A-R4-06 | Future tooling may validate conversion output statically and through synthetic tests, but original execution/capture remains unavailable under current authorization. | Claims of equivalence stay limited; differential verification is future work. | ADR-014; closure condition. |

## 5. Domain A — Native engine decomposition

**Recovered inputs.** The original implementation comprises several distinct
runnable contexts: field traversal plus field-event/object scripts, world
traversal scripts, menus and fixed text/UI, battle simulation plus battle
graphics/screen scripts, scene programs with their own objects/tasks and
cinematic scripts, text/handover helpers, and the audio/sound interface. R2/R3
recover their semantics, not a reusable native module layout. CEVT-CF-03/04/05
show that original communication uses shared memory tables and direct calls
inside place-local object spaces; CBTL-CF-01 shows battle receives a composite
handover (party, enemy records, ground, palette, picture, flags) and returns a
result plus restored field context. CFIELD-CF-01 shows converter-side side-art
data is not a runtime subsystem.

**Design questions.** What are the natural responsibility boundaries? Where do
event execution, presentation and content loading sit? How can subsystems remain
replaceable/extensible without turning CT-specific limits into core laws?

| Candidate | Advantages | Disadvantages / failure modes | Fit with requirements |
|---|---|---|---|
| A1. Responsibility-layered modular core: platform/app, content layer, simulation domains (field, world, battle, scene, event, state, RNG), presentation (render/UI/audio/animation), scripting host | Clear dependency direction; headless simulation; testable handovers; supports alternative front ends and authored content | Requires designing handover/data contracts early; risk of over-layering if boundaries are too fine | Strong fit: REQ-R4-001/003/004/011/012/038 |
| A2. Actor/service bus with many small services (movement, triggers, UI, audio, scripts as peers) | Flexible, localizes features; fits ECS-like actors | Implicit ordering and cross-service dependencies can hide scheduler semantics; harder deterministic reasoning; performance/debug overhead if bus is untyped | Partial: good for actors/events, weak for timing/persistence clarity |
| A3. Mirror original directories/memory regions as modules | Familiar mapping to upstream | Violates “preserve game, not machine”; leaks hardware limits and address aliasing; blocks extension | Reject (REQ-R4-001/011) |
| A4. ECS-first core | Flexible entity composition, potential for new content | Not required by evidence; makes script-continuation/global state and object identity semantics less direct; may add complexity without demonstrated benefit | Acceptable only as an internal pattern within a simulation domain (REQ-R4-015), not as mandated decomposition |

**Recommendation (provisional).** Adopt a responsibility-based modular design
(ADR-R4-001): a platform/application layer; a content layer that resolves and
validates resources; a deterministic simulation layer containing state domains,
event execution, field/world/battle/scene domains and shared services (RNG,
clock, handover); and a presentation layer (renderer, UI/dialogue, audio,
animation consumers). Interfaces between simulation and presentation are typed
events/commands and read views. Keep conventional C++23 project organization
(libraries/modules with clear include boundaries); **directory and module
organization remain undecided**. Use ECS only inside a domain if later
prototyping shows it helps entity composition; do not assume it is mandatory.

**Unresolved:** whether UI/dialogue is one presentation service or UI plus
text-execution services (menu and world text execution have simulation effects
and yielder semantics); performance implications of handover copying for large
scenes; final dependency-inversion/framework choices. Owner group D1/D2.

## 6. Domain B — Simulation, timing and determinism

**Recovered inputs.** Original timing is frame/tick driven, with different
schedulers per context: field event objects and their wait/retry/call behavior
(PKG-EVENT, CEVT-CF-04), world scripts, battle clock/action ordering (PKG-CBTL,
PKG-TIMING), scene frame/vblank task lists (CEVT-CF-05), and animation frame
countdowns and fairness gates (CART-CF-01). Waits are semantic: `$D8` stalls its
script until battle completion; `$AB/$B7` stall until counted animation
completion; call-wait commands poll each frame; menu/world dialogue yields per
step or waits for input. Scanline cut-offs in pose/animation rendering are
original throughput gates, not durations, yet their observable consequences
(pose queue delays, off-screen clamp) belong to semantic scheduling policy.

**Requirements.** Logical time must not depend on wall-clock/render rate
(REQ-R4-005). Each context clock and update order must be explicit, with field
turns, event command budgets, call priority/continuation, battle action ordering,
animation timing, pause and audio sync represented as semantic rules
(REQ-R4-006/007/008). Do not instantiate a simulated SNES vertical counter.

**Owner-review qualification (2.3).** Fixed-step logical simulation remains a
candidate, not an accepted decision. Determinism must not impose unnecessary
implementation restrictions:

- Fixed-width arithmetic is required only where recovered semantics depend on
  it (8/16-bit/24-bit script values, wrapping/turn accounting, clock/gauge
  arithmetic, damage/healing truncation and clamps, RNG draw math). Floating-point
  arithmetic is allowed elsewhere; it must not leak nondeterminism into gameplay
  outcomes or replay-visible state.
- Variable-rate presentation (frame interpolation, skipped render frames, display
  refresh changes) must not alter deterministic gameplay outcomes: RNG draws,
  waits, animation completion, clocks, handover order or script steps.
- Original throughput limitations (e.g. per-frame pose build limits) become
  explicit compatibility policies only where they affect observable behavior.
  They are not a general simulation law.
- Independently authored content does not automatically inherit original timing,
  capacity or arithmetic restrictions; it selects its own content/profile rules.
- No optional hardware-emulation mode is introduced as an “authenticity profile”.
  Compatibility profiles are semantic policies, not emulated SNES timing.

| Candidate | Advantages | Disadvantages / failure modes | Fit |
|---|---|---|---|
| B1. Fixed-step logical simulation tick with deterministic subsystem phases (input → field/world/menu or battle → scripts → animation → audio cues → handover) and separate render interpolation/metadata | Deterministic replay; straightforward golden traces; render rate independent; matches frame-derived semantics | Phase ordering must be chosen carefully; sub-frame ordering can create accidental differences; requires explicit handling of long/multi-step commands | Strong: REQ-R4-005…010 |
| B2. Purely event-driven/priority queue scheduler with logical timestamps | Efficient when idle; expressive for async scripts | Hard to preserve per-frame polling, fairness, preemption order and stall semantics; timing ties become implementation-sensitive | Viable only inside B1 for presentation/scheduling sub-queues |
| B3. Wall-clock/variable delta-time simulation | Simple game loop | Non-deterministic; breaks frame-count waits, animation, RNG/consumption order, replay | Reject for simulation; allowed for presentation scaling |
| B4. Simulated hardware timing (scanlines/vertical counter) | Superficially matches original scheduling | Reproduces machine, not game; brittle across display modes; contradicts mandate | Reject |

**Sub-policies under recommendation (ADR-R4-002).**
- **Clocks:** one canonical integer simulation tick (and named sub-phases) with
  domain clocks derived from it. Field, world, menus, battle, and scene may
  advance in different modes; mode transitions are explicit. If a future
  content profile needs a different cadence, express it as a profile clock, not
  a hidden hardware counter.
- **Cadence/fairness:** model field turn order/budgets and battle clock fairness
  as scheduler rules with stable tie-breaking. Rendering may run at a variable
  rate, skip or duplicate presentation frames without changing gameplay
  outcomes. Where original behavior depends on presentation throughput (e.g.
  per-frame pose build limits), expose an explicit compatibility policy only
  where the effect is observable, document it as a semantic approximation, and
  do not apply it to authored content by default.
- **Script budgets:** each interpreter gets a deterministic instruction/step
  budget per tick where recovered semantics require it. Authored scripts can
  have resource limits and timeouts (REQ-R4-019); original semantics must not
  be changed by a safety limit without recording a compatibility profile.
- **Priority/continuation:** scheduler order and call-stack preemption/deferral
  are separate (ADR-R4-004/006); never rely on host thread scheduling or Luau
  coroutine run order.
- **Animation:** durations are integer logical ticks (including recovered
  battle fifth-duration quantization as content/rules policy where applicable);
  events such as “animation complete” are explicit notifications. Render-side
  interpolation may smooth display only and must not alter logical completion.
- **Audio synchronization:** cue events carry logical tick/sequence context;
  playback backend may smooth/queue for audio device latency, but reported
  logical sync points stay deterministic. Exact music/SFX timing fidelity is
  conditional (Domain G).
- **Pause/suspension:** pause is a simulation state with explicit rules per
  domain (field pause, menu stall, battle animation wait, audio continuation or
  fade) based on recovered behavior; snapshot/replay occurs only at valid
  boundaries. Background/thread suspension must not advance logical time.
- **RNG:** RNG service owns named streams (field, scene, battle draw/fighter
  order, battle formation, battle AI, loot, animation/behavior as recovered in
  PKG-RNG and CBTL-CF-01). Each stream has explicit seed/lifecycle/persistence
  rules (between-battle index saved; field/scene/active indices reset/re-derived
  for original content; VER-012). Draw order is part of the contract; a draw must
  happen at the recovered semantic point regardless of render frame count.
- **Arithmetic:** define integer width/overflow helpers where recovered
  semantics depend on them: script values, battle damage/healing, clocks,
  timers and RNG, with division/truncation, rounding and clamping explicit.
  Floating-point arithmetic is permitted for non-gameplay or presentation math
  and for future authored profiles; where it affects deterministic gameplay, the
  profile must define deterministic evaluation and hashing/replay rules.
- **Replay/verification:** input stream + initial snapshot + content/profile/
  engine version is a replay key; trace events include tick, domain, actor,
  command/step, RNG draw owner, and handover payload summary. This is an
  architectural capability requirement (REQ-R4-010/042), not an implementation
  now.

**Open assumptions:** exact tick rate/cadence contract for original profile vs
authored content; which original throughput gates are observable enough to need
an explicit compatibility policy; how audio device latency is compensated; where
fixed-width arithmetic ends and floating-point or wider native types are allowed;
how replay hashing treats floating-point values. Owner group D1/D3.

## 7. Domain C — State ownership and object identity

**Recovered inputs.** CEVT-CF-03 identifies persistent, handover, transient and
incidental-alias state. VER-011 finds pervasive cross-area byte reuse; only 205
of 2,100 saved bytes are aliased. Most other aliases cross areas used in
mutually exclusive modes, but that shows storage reuse, not semantic
unimportance: unsaved state can be essential to arithmetic, RNG consumption,
interpreter continuations, scheduler ordering, cross-subsystem communication,
handovers, animation completion, temporary effects and observable behaviour.
VER-012 establishes RNG persistence. Original object identity is place-local
(64 field slots, 8-level continuation stacks, 16 functions per object;
CEVT-CF-04), place/object state is reset on entry, and battle/scene have their
own object spaces (CEVT-CF-05, CBTL-CF-01).

| Candidate | Advantages | Disadvantages / failure modes | Fit |
|---|---|---|---|
| C1. Domain-owned typed aggregates + explicit handover records + generational handles for script-visible actors | Matches recovered ownership; explicit lifetimes/invalidation; deterministic serialization; no alias map | Requires defining each domain’s data and handover contracts; cross-domain queries need APIs | Strong: REQ-R4-011/012/013/015 |
| C2. One global key-value/state service (semantic IDs for all state) | Simple lookup/discovery; mods can inspect/override | Weak encapsulation; easy to recreate hidden global coupling; lifetime/ownership validation harder | Acceptable as a low-level registry, not as the primary model |
| C3. ECS world for all campaign and transient state | Flexible composition/queries | Persistent campaign data, script continuations and global handover state fit awkwardly; serialization/migration harder; promotes architecture-by-trend | Optional internal pattern; not mandatory |
| C4. Native mirror of original WRAM/address map | Direct converter mapping | Recreates machine/aliases; violates OD-R0-05 and mandate | Reject |

**State categories (owner-review qualification 2.2; ADR-R4-003).** Persistence
and semantic importance are independent properties. State is classified by
semantic responsibility, ownership, lifetime, access behavior and observable
consequences:

| Category | Meaning | Native treatment (candidate) |
|---|---|---|
| Persistent semantic state | Campaign data whose meaning survives save/load (party/member records, inventory, flags, world progress, settings, NG+, between-battle RNG index, etc.). | Semantic campaign fields; versioned persistence; never an SRAM block copy. |
| Transient semantic state | Unsaved state with an observable role: RNG indices, interpreter continuations/call stacks, scheduler ordering/waits, place objects/poses, battle clocks/actions, scene tasks, handover values, temporary gameplay effects, animation completion flags. | Owned by its domain; preserved in simulation snapshots/traces where needed; not discarded because it is unsaved. |
| Intentional shared state | Named roles shared across subsystems (member records, party membership, story flags, handover records, palettes/ground, scene/field entry state). | Typed owner plus explicit handover/query contract. |
| Context-dependent storage reuse | One original storage location carries different semantic roles in different execution modes; cross-mode aliases are the bulk of the remaining CSV aliases. | Model each semantic state under its owner; do not reproduce the byte overlap. |
| Incidental implementation scratch | Temporaries with no observable role beyond the current operation (e.g. fetch scratch used by `$48/$49`). | No native field or compatibility requirement; may be dropped. |
| Unresolved alias behavior | Bytes whose semantic role has not been recovered. | No native field inferred from address; remains open; later observable role becomes owned semantic state. |

**State domains (recommended model, ADR-R4-003).**
1. **Campaign persistent state:** party roster/membership, member records
   (stats/HP/MP/equipment/techniques), inventory/money, names, story/chest flags,
   world travel/progress, settings/play time, New Game+ counter, fixed battle
   orders, between-battle RNG index, declared cursor preferences. Only semantic
   fields with recovered roles; no SRAM block copy.
2. **Place state:** current place/layout, collision/passability instance,
   place-local objects, their semantic scripts/poses/call stacks, place flags,
   view/camera, arrival/left-exit data. Initialized/rebuilt on entry while
   preserving recovered entry/handover semantics.
3. **Scene state:** scene number, scene-owned objects/tasks, script continuation
   and scene art/registry state; lives only during scene handover.
4. **Battle state:** combatants, formation/slots, clocks/ATB, statuses, action
   queue/current action scripts, command/item state, RNG stream positions,
   rewards/loot bookkeeping; transient semantic state except declared persisted
   items.
5. **Interpreter execution state:** per-actor semantic program counters,
   continuation stacks/saved levels, wait/retry flags, script variables, shared
   interpreter state—owned by its executing context and preserved even when not
   saved.
6. **Presentation/audio transient state:** animation pose queues, palette/mixing
   state, text layout, music/SFX player state and render caches; observable
   presentation state is retained/updated by its owner, while pure caches may be
   reconstructed. Transferred presentation state uses explicit handover.

**Object identity.** Script operands index slot spaces (e.g. 64 field objects;
party-place mapping). A native host can use generational `ActorId` handles
internally and keep an explicit slot map for script-visible lookup; when an
actor leaves play, its script functions are invalidated and waiters release
per CEVT-CF-04. Scene and battle actors are separate contexts, not entries in
one global actor table. Cross-context transfer (field→battle, battle→field,
field→scene) uses temporary transfer records.

**Shared state and communication.** Intentional shared state is normalized into
typed owners plus handover APIs: member records are campaign-owned with battle
views referencing/deriving combat copies; ground/palette/picture are battle
handover context; scene entry parameters and battle return outcomes are explicit
events. Context-dependent storage reuse gets no raw alias slot; each observable
semantic state using the storage is owned by its domain even if unsaved.
Incidental implementation scratch with no observable role gets no native field.
Unresolved bytes stay open and create no per-address native field.

**Consequences.** Persistence serializes campaign state + declared RNG
positions + referenced content/mod versions; transient field/scene/battle state
is rebuilt or initialized according to recovered semantics, not simply ignored.
Debugging can snapshot whole domains including transient semantic state; mod
extension can attach declared state sections later (R5). ECS remains optional
inside domains such as place actors or battle combatants if prototyping
justifies it.

**Open assumptions:** precise campaign fields required for 100% original save
compatibility (no native SRAM requirement, but import/migration may be desired);
how script variables are scoped across nested calls (global vs object-local
event variables) in all edge cases and JP; mod state sections. Owner group D1.

## 8. Domain D — Event execution and Luau integration

**Recovered inputs.** R1–R3 recovered distinct interpreter families:
field events/object scripts, world scripts, battle scripts, battle-graphics /
screen scripts, scene scripts, and animation scripts (`PKG-CEVT`, `PKG-EVENT`,
`PKG-WORLD`, `PKG-CBTL`, `PKG-RENDER/PALETTE/SCROLL`, `PKG-CINEMA`). Their semantics differ in
state, scheduling, and instruction classes. CEVT-CF-01 additionally separates
menu fixed-text, world text, and menu help-text processing. CEVT-CF-04 defines
inter-object calls as 64-slot place-local actors with 16-function tables, 8
saved-level slots, three call modes (`$02/$03/$04`, `$05/$06/$07` for party
places) and `$00` unwinding. CEVT-CF-05 shows scene entry is a terminal handover
to scene-owned objects/tasks/scripts with no return into field event execution.
CART-CF-01 shows animation scripts with wait/completion marks.

**Key semantics a design must preserve (REQ-R4-016/017/018/019).**
- Deterministic instruction order and per-tick command budgets/yields per family.
- Continuations and saved positions across calls, loops, waits and handovers.
- Preempt/defer/drop behavior, duplicate call handling, wait-for-start/
  wait-for-end phases, invalidation on object removal/script-off, and party-place
  lookup semantics.
- Reentrancy and cancellation: an actor's script state is separate from other
  actors; killing/switching an actor releases waiters; a caller blocked on a
  call has its own resumable state.
- Interpreter-specific state: operand encodings, 8/16-bit/24-bit value helpers,
  flags, text pointer state, object-specific animation state, battle action
  registers and scene task lists are not interchangeable.
- Error handling: original scripts assume well-formed data; malformed converted/
  authored content needs validation, clear diagnostics, and bounded recovery.
- Traceability: each executed step must identify script/family and source
  offset or authored source location.

**Converted-content editability and a single content class (owner review 2.1).**
Preserving original execution semantics is mandatory; preserving the original
machine-oriented instruction encoding is not. Converted original event programs
must be first-class, editable, inspectable content, not an opaque immutable
compatibility payload. Native semantic execution is distinct from keeping the
original bytecode as the content model. The candidate architecture must support:

| Required capability | Architectural provision (candidate; representation/formats not finalized) |
|---|---|
| Edit converted original events | Converter emits semantic event content: semantic operations, control flow, family-specific state and named content references where recovered, with origin/source mapping. Tools (later) edit this content; it is validated and compiled/loaded by the runtime. Original script bytes are converter input, not the native authoring format. |
| Replace original event behavior | Events, scripts and actor functions have stable scoped semantic IDs. A replacement/composition mechanism can override or wrap a converted event, actor function or handler; Luau handlers/adapters can delegate to native capabilities. Exact override scope and API are deferred to R5. |
| Add new events to converted campaigns | Authored events attach to content-owned triggers, objects and queues through the same content/runtime foundation. They can mix native semantic event operations with Luau extension handlers where authorized. |
| Extend original maps, encounters, characters, items and techniques | Content layer exposes scoped IDs and extension/override records. Event content references logical content IDs, not cartridge addresses. Extensions declare capabilities/profile and are validated. |
| Author entirely new campaigns | New content sets declare their own profile/caps/cadence, IDs, assets and rules; no ROM-derived identifiers, assets or CT limits are required. Native semantic runtime and Luau tier are available to authored content too. |
| Replace or extend gameplay rules through authorized scripting interfaces | Battle/field/content rules are behind provider/profile boundaries; Luau can call capability-scoped host functions with deterministic scheduling and resource limits. Final scripting API is deferred to R5. |
| Combine converted and independently authored content | One content resolver and runtime compose converted and authored records/scripts by scoped IDs. Original and authored events can interact through explicit host capabilities/handover bridges; there is no isolated compatibility island. |
| Debug and inspect converted event programs | Semantic debug views expose operations, control flow, actor/call stacks, variables and handover events; stable IDs and source maps link steps to original command offsets and later edits. Original raw bytes are not required for debugging. |
| Maintain semantic traceability after modification | Trace events identify script/actor/semantic step, authoring location and original-origin reference where one exists. Replaced/inserted/edited steps retain provenance/version metadata; validation and tests record the content version used. Semantic origin can be preserved without keeping the original bytecode executable. |

The exact semantic representation (instruction/IR shape, script language,
serialization, API, editor) is **not** selected here. Sharing a representation
does not require one universal interpreter: family-specific semantic behaviour
must still be preserved (REQ-R4-002/016).

**Luau constraints.** Luau is authorized, but its coroutines are cooperative
Luau execution primitives; they do not reproduce field object turn rounds,
per-object priority stacks, retry-until-valid polling, `$04` two-phase waits,
off-screen animation clamps, battle clock ordering, or scene frame/vblank task
queues by themselves. Luau also does not make 8/16-bit wrapping arithmetic,
RNG draw points, or deterministic ordering automatic. A capability-scoped sandbox,
determinism contract, explicit resource accounting and trace hooks are required
where authored Luau can affect gameplay or replace converted behavior.

| Candidate | Strengths | Weaknesses / risks | Fit |
|---|---|---|---|
| C1. Native semantic executors with an editable semantic content representation and Luau extension capabilities | Preserves native family semantics; editability/inspectability built into converted content; Luau extensions via capabilities; avoids two permanent content classes if representation is shared or convertible | Risk of separate original-versus-authored representations/executors if not unified; editing semantics/traceability need explicit design; implementation burden | Viable; recommended direction must explicitly include its editable representation and single-class composition |
| C2. Shared semantic execution foundation supporting both converted and authored content | One semantic content class and runtime path; converted programs are naturally editable/extensible/mixable with authored ones; family-aware runtime can preserve different semantics; easier shared debugging/traceability | Foundation must model family differences without erasing them; representation design must not become a machine-bytecode clone; migration/tooling questions remain | **Recommended (provisional)**; exact IR/language/format deferred |
| C3. Native compatibility executors with Luau-based replacement and composition mechanisms | Strong original-fidelity path; fast extension via Luau replacement/wrapping; keeps original execution isolated | Converted content can become an opaque immutable payload unless native representation is editable; two unequal content classes; replacement/composition semantics and traceability need explicit bridging | Acceptable only with editability and composition additions; otherwise insufficient |
| C4. Direct or intermediate-representation-assisted translation to Luau where semantic equivalence can be demonstrated | Familiar Luau tooling/debugging; could unify authoring model if equivalence holds | Must reproduce custom stacks, priority/preemption, polling waits, 8/16-bit arithmetic, RNG draws, cancellation and trace semantics; equivalence proof and origin traceability are hard; generated code complexity | Candidate per family/feature only after demonstrated semantic equivalence and traceability |
| C5. One universal interpreter that erases family semantics | Fewer runtimes/languages | Loses recovered scheduling/state/control differences; conflates shared representation with identical execution; high semantic-loss risk | Reject for original semantics (REQ-R4-002) |

**Recommendation (provisional, ADR-R4-004).** Adopt C2: a **shared semantic
execution foundation** for converted and authored event content, realized with
family-aware native semantic executors/profiles so original execution semantics
are preserved. Converted original programs are emitted as editable, inspectable
semantic content with origin/source mapping and stable IDs; authored events use
the same foundation and can replace, wrap, extend or compose with converted
events through scoped content references and capability-scoped Luau interfaces.
Luau remains the authorized authoring/mod scripting tier with deterministic
scheduling, step/resource budgets, structured errors and trace hooks; Luau
handlers can call host capabilities and interact with event/actor handovers.
C1's editable representation and C3's Luau replacement/composition mechanisms
are required parts of the recommendation; C4 (direct/IR-assisted Luau
translation) remains a candidate per family or feature only where semantic
equivalence and traceability can be demonstrated. Do not assume converted
scripts stay permanently separate from authored scripts. Do not finalize the IR,
script language, serialization format, capability API or editor architecture in
this review.

**Family-specific execution decisions.**
- **Field/object calls (ADR-R4-006):** model actor-scoped callable functions and
  continuation frames as explicit semantic state. Caller lookup by slot/party
  place, wait flags, validity checks and target completion are host services,
  not Luau coroutine state. Saved positions are semantic continuations in the
  shared content model, not raw byte offsets required at runtime.
- **Scene handover (ADR-R4-005):** scene entry is a terminal context switch
  carrying limited parameters and scene number/flags. The field executor is
  destroyed (not suspended) for the duration; scene executor owns scene objects,
  frame/vblank tasks and scripts; completion requests a fresh field entry. A
  future general engine may offer resumable scene transitions for authored
  content, but the original profile preserves terminal behavior.
- **Text/facilities (ADR-R4-007):** keep menu fixed text, world dialogue and
  help text as separate execution/flow behaviours over shared string/number/
  glyph services. Menu text can be a pure immediate formatted writer; world text
  has yields/waits/substitution lists; help text has its own variable-width
  line task. Localization plugs into a string/locale layer without merging
  control-flow semantics.
- **Errors/limits:** every executor reports family, script ID, semantic step/
  source location and reason on failure; validation happens at load time for
  structural errors; runtime limits (instruction budget, recursion/call depth,
  memory/time quotas for Luau) protect the host while original-profile limits
  are recorded separately. Sandboxed authored scripts receive only explicit
  capabilities. Debugging supports semantic step/trace hooks, breakpoints at
  content IDs/source locations, deterministic replay, origin-to-edit mapping and
  inspection of continuation stacks.
- **Authoring and replacement boundary:** converted event content remains
  editable semantic data; replacements/extensions are content/script overlays
  using stable IDs and declared capabilities. Exact replacement precedence,
  dependency resolution and mod packaging are R5 research.

**Open assumptions:** exact shared semantic representation/IR and whether it is
one format or family-tagged forms; how editing/tooling preserves origin
traceability across changes; scope and precedence of replacement/composition;
when direct Luau translation can demonstrate equivalence; exact Luau capability
API; whether mods can replace original scripts at all extension points (R5);
semantics of malformed-script recovery. Owner group D2.

## 9. Domain E — Battle architecture

**Recovered inputs (PKG-CBTL, PKG-BSCRIPT, PKG-RNG, PKG-CART, CBTL-CF-01).**
Battle is driven from field handover, not from a central encounter table:
party placement/pose, enemy formation derived from visible enemy objects
(≤12 candidates scanned, ≤6 chosen, 8-slot mapping, type-2/apart flags),
16×16 ground/passability slice, palette/picture/scroll context, party saved
state, and two config bytes (`battle_setup_flags`, `battle_options`) are passed
in. `BattleSetUp` builds combatants from party records and 23-byte enemy-kind
records, initializes clocks/gauges/statuses/command/item state, and constructs
randomized fighter/enemy order arrays from battle RNG streams. Battle simulation
includes ATB/clock progression, command selection, targeting (single/group/
line/row/self/party/all patterns), action scripts with waits and animation
marks, damage/healing arithmetic (integer truncation, clamps, caps), status
application/removal, counters/counterattacks, tech/TP and item use, steals/
drops/XP/loot, formation/victory/defeat/escape handling. Battle presentation
uses its own graphics scripts, fighter pictures, animation timing (including
duration/fairness rules) and sound cues; script animations can synchronize by
waiting for presentation completion. Return restores field context, positions,
maps and flags; options influence losing, gathering and music.

| Candidate | Strengths | Weaknesses / risks | Fit |
|---|---|---|---|
| E1. Monolithic battle module with presentation callbacks | Fast to map from source; easy direct port | Mixes rules with drawing/sound and field-specific state; hard to test headless, replace rules or add authored content | Reject for target architecture |
| E2. Battle simulation/rules core + event/command interface to battle presentation, with content-driven enemy/ability data and profiles | Headless deterministic tests; presentation replaceable; supports alternative rulesets; clean handover contracts | Needs well-defined action/effect event schema; must faithfully model observable waits/synchronization; more upfront interface work | Recommended (ADR-R4-008) |
| E3. Fully generic table/data-driven combat engine (one universal rules schema) | Maximum reuse for arbitrary games | CT rules include special cases, action scripts, quirks and state interactions; a universal schema can distort or constrain them; conflicts with Preserve the game | Reject as mandatory; provide extension hooks/profiles instead |
| E4. ECS combat core | Flexible entity/target composition | Same concerns as state ECS plus action ordering/script continuations tie to combatants; no requirement for it | Optional internal implementation under E2 |

**Recommendation (provisional, ADR-R4-008).** Separate:
1. **Encounter/formation preparation** (field-driven; content carries enemy
   object placement/kind/trigger context and setup/options; engine provides
   formation building rules/profile).
2. **Battle simulation core** owning combatant state, clocks/turns, action
   scheduling, rules (damage/heal/status/targeting/rewards), and RNG streams.
   Rules are invoked through interfaces so a Chrono Trigger rules profile
   preserves quirks (integer truncation, caps, event order, RNG draws) and
   independently authored combat rules can be substituted/added without
   hardcoding CT limits into unrelated systems.
3. **Battle presentation controller** consuming simulation events and running
   the battle graphics/screen/animation scripts, handing back explicit
   completion/acknowledgement signals where the original waits for presentation
   (e.g. action script markers, formation/sprite prep). It never owns combat
   outcomes.
4. **Handover boundary** returning a battle result plus party/field restoration
   inputs; field application of result follows recovered return semantics.

**Scenario/profile design.** CT-specific limits (3 party members, 8 slots, 6
chosen enemies, 12 candidates, command set, caps/truncation, ATB constants,
menu-turn behavior) belong in the CT content/rules profile, not in universal
engine APIs. New content can define different party sizes, clocks, action
resolution timing, status/cap rules, or presentation bindings via profile/
provider registrations (R5 research for mod-facing APIs). Preserve original
action ordering, RNG consumption and arithmetic where original content uses the
CT profile; do not silently correct original quirks. Independent authored
content may opt into corrected/variant rules explicitly.

**Encounter composition requirement.** No invented central encounter schema.
Content needs representable capabilities for: enemy object spawn/placement and
kind references; scripted triggers and battle setup/options; enemy kind data;
formation selection rules; ground/palette/picture context; and field return
effects. R5/content format research decides the exact schema.

**Open assumptions:** boundary between simulation and presentation for
timing-sensitive action scripts (how much action scripting is rule execution vs
choreography); treatment of presentation waits as simulation barriers; exact
battle RNG semantics completeness (some JP/runtime aspects blocked); whether
enemy AI/behaviours are data scripts or rules providers. Owner group D3.

## 10. Domain F — Rendering and presentation

**Recovered inputs (PKG-RENDER/PALETTE/SCROLL, PKG-CFIELD, PKG-CBTL, PKG-CINEMA, CART-CF-01,
CFIELD-CF-01).** Observable visual requirements include: tile-based field/world
maps with layers, priority ordering and per-tile attributes; character/object
poses with facing animations and attachment; palettes and colour effects
(brightness/fades, highlight/shadow, blending, fixed-colour windows); windows/
masks (e.g., letter-map windowing and screen masking); camera/scroll and
parallax; background layers with per-row effects (wave, gradient, brightness);
scanline-derived battle/cinematic effects; screen transitions (fades, mosaics,
wipes/flash/wave); battle formation/ground/picture composition and sprite
sequencing/choreography; scene/cinematic compositions and text; wide-window
field-side conversion data as an optional presentation variant. These must be
expressed without PPU registers, VRAM/OAM formats or DMA interfaces.

| Candidate | Strengths | Weaknesses / risks | Fit |
|---|---|---|---|
| F1. Logical 2D renderer abstraction with CPU/GPU-agnostic command list; SDL_Renderer backend first | SDL3-native, simple, broad hardware support, good for 2D batching; enough for most tile/sprite/text work | Per-row palette/colour math, arbitrary shader effects, high-res interpolation and advanced blending may require workarounds; SDL_Renderer feature set varies with backend | Strong baseline candidate; needs prototype for effect coverage |
| F2. SDL_GPU backend with custom 2D pipeline/shaders (palette LUT, color math, per-row modulation, mask) | Full control for SNES-like effects at modern resolutions; explicit render passes/offscreen targets; backend-neutral shader pipeline | More implementation complexity; GPU resource/pipeline management; requires careful fallback/portability; not required for every 2D feature | Strong for demanding effects; evaluate via prototype, do not select now |
| F3. Two backends behind shared presentation contract | Choose per platform/effect; preserves portability | Duplicate maintenance/feature drift unless conformance-tested | Possible target after prototypes; backend abstraction recommended regardless |
| F4. Reproduce PPU/VRAM/OAM/DMA pipeline | Direct port mapping | Violates mandate; blocks resolution independence/extensibility | Reject |

**Recommendation (provisional, ADR-R4-009).** Define a backend-neutral renderer
interface around a virtual 2D scene description (layers, quads/sprites, palette
and colour-effect parameters, clipping/masks, per-row effect hooks, transitions)
and logical pixel coordinate space (original content uses its recovered low-res
logical canvas). Do not choose SDL_Renderer vs SDL_GPU now; evaluate both via
small prototypes against a required-effect checklist. Preserve palette/colour
math semantics in a presentation color model (not raw registers); implement
scanline-derived effects as explicit row/time effects. Keep logical presentation
state separate from simulation; renderer consumes read-only state and
presentation events, and cannot alter RNG/outcomes.

**Resolution/aspect policy.** Original content uses a logical reference canvas
and integer-friendly scaling with configurable aspect handling (4:3-class
original presentation vs widescreen displays); HUD/window anchoring and optional
wide-view content (CFIELD-CF-01 generated sides) are presentation/content
choices, not changes to map/passability semantics. Authored content declares
its canvas/resolution and scaling policy. Pixel snapping vs filtering, subpixel
camera motion, and interpolation are owner-facing policies to decide with
visual review; R4 only requires that these policies are explicit and do not
alter simulation.

**Camera/coordinates.** Use a renderer-neutral world/pixel coordinate model
derived from logical content units; transformations (parallax, layer offsets,
rotation/affine where scenes require it) belong to presentation state.
Clipping/masking/windows are first-class presentation features, not emulated
register writes.

**Open assumptions:** required visual-fidelity threshold (exact original pixel
timing vs modern smoothed display); whether scanline-derived effects need
deterministic visual regression testing against original captures (blocked under
current authorization); palette precision/rounding model; backend choice. Owner
group D3; visual verification needs future authorization.

## 11. Domain G — Audio architecture

**Recovered inputs and limits (PKG-CAUD, CAUD-CF-01).** Structural evidence
recovers song/sequence data, instrument/sample associations, sound-effect data
and call sites: field/world scripts change music, fade/stop music, trigger sound
effects, and battle/setup flags include `NO_MUSIC`/`MUSIC_GOES_ON` behavior;
scene starts preserve or silence music by flag. Sound-effect interruption and
music transitions are observable responsibilities. However driver-level
sequence execution (SPC700 program and DSP timing/envelopes) was explicitly not
pursued and is not recovered. Structural song, track and sample recovery does
not establish faithful playback. Therefore R4 cannot specify sample-accurate
playback equivalence or claim that converted music will sound identical.

**What can be recommended now vs what depends on further audio evidence
(owner review 2.4):**

| Area | Status | Basis |
|---|---|---|
| Separate audio cue/music policy from playback backend and content resources | Safe to recommend now | Game logic needs deterministic cue ordering, transitions/fades/stops, SFX priority/interruption roles, scene/battle flags and logical sync points independent of audio implementation. |
| Keep a resource/policy model that can carry sequence-level information (events, instrument/sample references, loops, timing metadata) and can also carry authored music/SFX | Safe to recommend now | Prevents prematurely locking into rendered stems only; supports independently authored musical content and later faithful sequence execution if evidence supports it. |
| Backend abstraction (SDL3 audio streams/mixing behind an interface), device-latency compensation outside simulation time | Safe to recommend now | Architecture boundary; does not select how original music resources are represented or prove fidelity. |
| No SPC700 or SNES DSP emulator | Standing constraint | Hardware emulation violates the project mandate; not authorized. |
| Representation of converted original music: preserved sequence/event data, adapted native sequences, rendered/streamed stems, or hybrid | Evidence-dependent | Driver-level sequence/DSP playback semantics are unrecovered. Stems alone may foreclose sequence-level execution/mod editing; native sequence playback requires additional semantics. |
| Exact tempo/tuning/pitch, envelopes/effects, loop points, fade/interruption timing, SFX priority details, cinematic sync | Evidence-dependent | Structural extraction and call-site roles do not establish playback semantics. |
| Choice of native sequence engine vs adapted-audio conversion; acoustic acceptance criteria | Evidence-dependent / owner decision | Requires further audio-semantic research, prototype evidence and an owner fidelity target. |

| Candidate | Strengths | Weaknesses / risks | Fit |
|---|---|---|---|
| G1. Cue/policy layer + pluggable SDL3 audio backend + content-defined resources; resource model retains sequence-level structure and supports authored music, with rendered/adapted assets as options pending evidence | Clean separation; authored audio; explicit transitions/priority/loops/sync; no emulator; does not preclude faithful sequence execution | Playback representation/fidelity still open; sequence metadata and loop/sync conventions need design; conversion path may require rendering or sequence preparation | Recommended **architecture separation now**; resource representation/fidelity conditional (ADR-R4-010) |
| G2. Native sequence playback engine using additional recovered playback semantics | Could achieve faithful, editable, event-level music if semantics are recovered | Driver semantics currently unrecovered; cost/risk; must not become an SPC/DSP emulator | Conditional candidate — requires further audio evidence |
| G3. Fixed rendered/streamed-stem-only playback for original music | Simpler playback and predictable audio | May foreclose sequence-level execution/editing, dynamic mixing/loop semantics and authored musical structure if adopted as the only model | Not recommended as a locked-in architecture; may be one resource option later |
| G4. SPC700/DSP emulator | Direct original-data playback | Violates “not an emulator” mandate; heavy legacy baggage; poor authoring/mod story | Reject |
| G5. External middleware dependency | Features out of the box | Unapproved dependency; stack baseline is SDL3; integration/licence risk | Not proposed in R4; owner approval required if ever considered |

**Recommendation (provisional, ADR-R4-010).** Separate three concerns now:
(a) **audio cue/music policy** owned by simulation/content events (state machine:
play track, transition/fade, stop, SFX trigger, priority/interruption rules,
scene/battle flags, loop points, sync markers); (b) **playback backend
boundary** using SDL3 audio streaming/mixing behind an interface; (c)
**content-defined audio resources** with authored metadata. Preserve logical cue
timing/ordering relative to simulation; compensate device latency in the
backend, not by changing simulation time. Loops/fades/priority/synchronization
must be declarative. Keep the resource model open enough to retain recovered
sequence structure and support authored musical content; do **not** prematurely
select native sequence playback vs adapted/rendered stems as the only format.
For original content, represent recovered structural music/SFX relationships
without claiming hardware-accurate DSP; select playback representation and
fidelity strategy only after additional audio-semantic evidence, prototype
evaluation and owner review. No SPC700/DSP emulator.

**Evidence required before playback architecture recommendation is final:**
recovered intent for tempo/loop/fade/pitch/envelope/effect playback semantics
or an owner-approved fidelity target; assessment of sequence-preserving
conversion vs adapted audio/rendered stems and loop points; sound-effect
priority/interruption semantics beyond call-site roles; legal/provenance review
of converted vs re-authored audio; playback synchronization needs for
animation/cinematics; acoustic/visual acceptance criteria. Owner decision group
D3 plus owner decision on fidelity/evidence authorization.

## 12. Domain H — Native content and conversion boundaries

**Recovered inputs and project boundaries.** The original input is a specific
revision of a legally supplied ROM. Offline conversion identifies the revision,
validates/decodes supported content and writes native content; normal engine
execution never opens the ROM. Original content covers maps/passability/art,
place records and field scripts/objects/enemy placements, text, battle enemy/
rules data, scene programs/art, music/SFX references, save/progression
semantics and triggers. Converter-derived wide-view field sides and other
presentation intermediates are distinct from original data. Upstream `game.dat`
is comparative evidence only; no converter internal format is mandated. The
absence of an upstream encounter table does not permit inventing an inaccurate
one (CBTL-CF-01).

| Candidate | Strengths | Weaknesses / risks | Fit |
|---|---|---|---|
| H1. Separate offline converter → versioned native content set(s); runtime resolves scoped logical resources through a content layer, with overlay/mod roots and editable semantic converted event content | Strong ROM-free runtime; clean provenance; converted content is editable/composable with authored content (owner review 2.1); supports total conversions/mod overlays; validation at conversion/load | Needs content model/versioning discipline; overlay precedence and conflict policy (R5); conversion tooling separate from engine | Recommended (ADR-R4-011) |
| H2. Runtime reads original ROM/archive directly | Fewer conversion steps | Violates ROM-free runtime; carries cartridge/hardware constraints; poor modding | Reject |
| H3. Adopt upstream `game.dat` or converter directory layout as engine format | Existing converter pipeline reuse | Upstream format is comparative, not designed for native extensibility/modding; locks architecture to converter internals | Not recommended; only comparative input for requirements |
| H4. One monolithic archive with fixed schema | Simple distribution | Rigid for mods/overrides and authored content; schema churn; poor incremental validation | Possible packaging detail later; not mandated |

**Recommendation (provisional, ADR-R4-011).** Treat content as a separate
layer with explicit identities and responsibilities:
1. **Source/revision identity:** converter detects/validates authorized input
   revision (e.g. US SHA-1) and records provenance metadata (revision, converter
   version); original ROM bytes/assets never enter repository research records.
2. **Offline conversion pipeline:** transforms original content into validated
   native data, including semantic entities (places/maps/passability, event
   programs, enemy kinds/placement context, battle tables, text/locale, scene
   programs/art, audio references) and optional variants (e.g. wide-view
   sides). Converted event programs are emitted as editable, inspectable
   semantic content with stable IDs and origin mapping—not opaque bytecode—so
   they can be edited, replaced, extended and combined with authored content
   (owner review 2.1). The pipeline preserves required conversion obligations
   rather than reproducing converter internals.
3. **Runtime content layer:** loads content sets by manifest/identity, resolves
   logical references (scoped IDs/paths), validates types/references/capabilities
   at load or conversion, and exposes content records/services to domains
   (read-only to simulation except through owned APIs/services). No original
   cartridge limits or SNES identifiers are required for authored sets.
   Authored content can define its own content set and total conversion without
   ROM-derived IDs or original assets. Converted and authored content share the
   resolver/composition model; replacement/extension and mod overlays layered
   in R5 via the resolver. R4 requires scoped/resolvable references so
   replacement and composition are possible; it does not finalize the schema,
   format, replacement precedence or packaging.
4. **Schema/serialization:** deliberately unfinalized. Candidate patterns
   (structured files, packed archives, database) are left to later research;
   R4 only requires a versioned manifest/capability declaration and content
   reference integrity. `game.dat` and converter output are comparative.

**Conversion obligations to preserve (non-exhaustive, from recovered records):**
place/layout/collision/ground/art; field script programs and object tables,
animation/look references; text control semantics and locale strings; battle
enemy kinds and formation/setup context; field→battle→field and field→scene
handover state; scene programs/art/tasks; audio cue references and song/SFX
resources; save-relevant IDs and progression semantics; campaign/world flags.
Validation must catch missing references, unsupported versions/capabilities,
malformed encodings and inconsistent limits before runtime. Original content
still relies on CT profile rules (limits/quirks); authored content declares its
own profile/capabilities. Total conversions are content sets that do not depend
on original CT identifiers or content.

**Open assumptions:** native content granularity/packing, hot reload/editor
needs (R5), localization resource model, conversion of audio (see G), exact
content version/compatibility policy. Owner group D4.

## 13. Domain I — Persistence and compatibility

**Recovered inputs (save block list, VER-011/012, PKG-STATE, PKG-RNG).** The
original save block list at `$FF:FA7B` saves 2,100 bytes: campaign/party/member
records, inventory/money/names, techniques, story progress/chests/second-bank
state, world travel/position, settings/play time, save counters, New Game+
counter, fixed battle orders, between-battle RNG index, cursor preferences, and
a few location flags. Field/scene/active-battle RNG indices are not saved; the
field stream reseeds from saved play-time frames at place entry; battle streams
seed from the saved between-battle index. Original save-anywhere is restricted
by screen flags. Some saved bytes are incidentally aliased; native representation
must preserve meaning, not byte layout. Original SRAM layout is not the native
format (REQ-R4-037).

| Candidate | Strengths | Weaknesses / risks | Fit |
|---|---|---|---|
| I1. Versioned semantic snapshot of campaign state + RNG positions + content/mod references, with migration/validation pipeline and atomic slot writes | Explicit meaning; content-version aware; mod extension sections possible; debugging; failure recovery | Requires schema/version migrations; must map all semantically saved fields; original save import needs separate converter if ever requested | Recommended (ADR-R4-012) |
| I2. Serialize native object graph/memory for speed | Simple implementation | Ties saves to code/layout; breaks on refactors/mods/content changes; unsafe | Reject as persisted format (internal snapshots may use it) |
| I3. Original SRAM block layout | Maximum original-save binary familiarity | Recreates machine/aliases; incompatible with new content/characters; violates mandate | Reject; original layout remains evidence only |
| I4. Event-sourced journal of all actions | Replay/debug advantages | Large, complex migration/branching, poor fit for simple save slots; not required | Not needed; optional debug tool |

**Recommendation (provisional, ADR-R4-012).** Use semantic, versioned save
snapshots with: stable save-slot semantics (multiple slots + metadata/thumbnail
hooks later), campaign/progression/party/inventory/flags/world/settings/NG+
state, declared RNG stream state per original rules (between-battle index for
original content; stream seeds/reset policies explicit), and content reference
metadata (content set IDs/versions, mod manifests). Loading validates version,
content references and structure; missing/changed content goes through an
explicit policy (fail with diagnostic, or migration/repair if provided), never
silent corruption. Keep atomic writes and a previous-save/backup failure path.
Separate in-memory simulation snapshots from on-disk saves; the latter guarantee
compatibility across engine/content versions. New Game Plus state is part of
campaign semantics (e.g. counter and flags) and must survive migration.
Original SRAM import is not a mandate; if later desired, it belongs in a
dedicated converter with ROM-backed static semantics and does not dictate native
layout.

**Open assumptions:** final save-slot policy, mod extension state schema, cloud/
platform storage (not in scope), whether import of original saves is wanted,
content-ref migration policy for user mods, exact campaign field completeness
vs JP. Owner group D4.

## 14. Domain J — Extensibility foundations

R5 owns modding and extensibility research, the mod API/package format, editor
architecture and compatibility policy. R4 must ensure its candidate design
does not block the required futures (REQ-R4-038/039): original campaigns, new
characters, maps, enemies, items, techniques, alternative combat rules, custom
events, custom presentation, custom music, localization, and total conversions.

**Extension points required by R4 findings (provisional, not final APIs):**

| Extension area | Architectural provision | Constraint / R5 question |
|---|---|---|
| Content catalogs and overlays | Scoped logical IDs resolved by the content layer; content sets/manifests; ability to replace/extend records and assets | Overlay precedence, conflict rules, package format, dependency resolution |
| Characters/party/roster | Campaign member records/roster exposed through generic profile services; CT limits belong to CT profile | Stat/equipment/technique schemas; portrait/pose/animation references |
| Maps/places/world | Place/layout/collision/art records with generic place-entry and object spawn APIs; world map/travel data separated | Tooling/editor, streaming, arbitrary map sizes, non-CT collision extensions |
| Enemies and encounters | Enemy kind/formation data and field-script/object spawn triggers; formation builder uses profile rules | Enemy AI/behavior authoring model; formation rules for authored content |
| Items/techniques/shops/recipes | Content records plus rules-provider hooks; text/string substitution via localization | Data schema stability, effect/action composition |
| Combat rules | Rules provider/profile boundary in battle simulation; event/effect hooks; alternative resolution/turn models | Security/determinism of rule plugins; compatibility policy |
| Events/scripts | Native semantic execution families for original content; Luau capability host for authored scripts; event triggers/handover hooks | Luau host API, scheduler integration, mod isolation, save script state rules |
| Presentation | Backend-neutral renderer, UI/dialogue services, animation/presentation controllers consuming simulation events; content-defined visuals | Shader/effect extensibility, UI layout/theming, mod-supplied render extensions |
| Audio | Audio cue policy + pluggable backend/resources; declarative loop/fade/priority metadata | Sequence vs rendered resource formats, SFX definition format, sync API |
| Localization/text | Shared string/locale/glyph services with world/menu/help execution semantics preserved; authored locale tables | Font/glyph pipelines, RTL/CJK, fallback/missing-string policy, text substitution contexts |
| Persistence | Versioned campaign state + declared mod/state extension sections/resolver refs | Mod state section namespacing, uninstall/migration behavior, content-version compatibility |
| Total conversions | Content sets need no ROM-derived identifiers/assets or CT limits; selectable game/profile definition; optional engine-level services | Scope definition (engine feature set vs per-game module), branding/UX, save slot isolation |

**Constraints on R4 choices.** Do not embed fixed CT maxima in core scheduler/
battle/party APIs; put them in profiles/content rules. Do not make content
references machine addresses or converter filenames; use scoped logical IDs.
Do not close the content schema or mod API now. Avoid architecture that makes
hot-reload/editor integration impossible, but do not design an editor. Keep
deterministic capability sandboxing available for mod scripts. Record that R5
must research: mod manifest/package format, dependency/overlay resolution,
version compatibility, script API scope, asset pipeline for authored content,
security/resource limits, tooling/editor boundaries, and total-conversion
packaging. No mod API, package format, editor architecture or compatibility
policy is finalized in R4.

**Risks/failure modes:** extension APIs that only wrap CT-specific structs;
hardcoded resource paths/indices; save files tied to content order; global
mutable singletons; Lua/Luau scripts with unrestricted host access; loading
untrusted native libraries under the mod label. These are constraints for R5 and
future ADRs.

## 15. Domain K — Verification architecture

**Goal.** Demonstrate semantic preservation without claiming unavailable
evidence. Current authorization blocks original-game execution, upstream
converter execution, and JP ROM use; verification must distinguish strategies
available now from those needing future authorization (REQ-R4-040/041).

| Verification strategy | What it checks | Available now? | Evidence class / limits |
|---|---|---|---|
| Deterministic simulation tests with synthetic fixtures | Clock/turn ordering, waits, calls, handovers, animation completion, state lifetimes | Yes (design requirement; harness later) | Synthetic expected fixtures derived from recovered semantics; passing tests do not prove original-game equivalence |
| Golden behavioral traces | Tick-by-tick event/RNG/state/handover sequences; regression and replay | Yes for synthetic/authored content; original goldens require authorized execution | Expected traces must record provenance (source-derived vs runtime-observed) |
| Arithmetic/RNG regression | Fixed-width wrap/round/truncate/clamp; stream independence, draw order, persistence/reset | Yes | Can validate implementation against derived tables/formulas; does not prove every original call path |
| Event scheduling tests | Field turn budgets, priority/preempt/defer/drop, wait-for-start/end/invalidation, scene frame/vblank task lists, stalls | Yes with synthetic scripts | Tests semantics we model; original runtime paths blocked |
| Content conversion validation | Revision ID, syntax/records, cross-references, required fields, limit checks; aggregate invariants against ROM-derived counts | Yes for static data; no upstream converter execution | Structural validation, not visual/audio/gameplay equivalence |
| Reference integrity | Scoped IDs, locale keys, asset references, enemy/script links, handover requirements | Yes | Catches broken content; not semantic proof |
| Save/progression tests | Save/load round-trip, version migration, missing-content failure, NG+ state, RNG persistence | Yes with synthetic/authored saves | Does not validate original SRAM conversion unless separately built/authorized |
| Rendering comparisons | Synthetic expected images for logical layers/effects; conversion-side asset consistency; structured scene snapshots | Partial now (CPU/reference renderer or deterministic description tests); original pixel comparisons blocked | Authorized visual comparison needs reference captures; GPU variance must be handled |
| Audio comparisons | Structural cue-event traces/loop metadata; synthetic audio callback tests | Partial: cue/state timing tests yes; perceptual/SPC-accurate comparison blocked | Audio architecture conditional; no equivalence claim |
| Differential verification vs original | Compare states/traces/frames/audio against authorized original execution | Blocked | Requires future explicit authorization/tooling; design hooks (journal/headless/replay) now to enable it |
| Synthetic independently authored content tests | End-to-end exercises of new characters/maps/enemies/rules/scripts/audio/localization/total conversion patterns | Yes (design requirement) | Demonstrates architecture permits extensions; not CT fidelity |

**Recommended verification architecture hooks (provisional, ADR-R4-014).**
- Deterministic simulation core with headless runner and an input-script
  interface; simulation tick and sub-phase events journaled with stable IDs,
  actor/script family, continuation state, RNG stream/draw labels, and handover
  summaries.
- Semantic snapshot/restore separate from disk saves; content/profile/version
  metadata included in trace manifests.
- Validation layers: converter-side and content-loader schema/reference checks;
  runtime precondition/postcondition checks for handovers; test-only
  invariant assertions with clear “debug/test build” gating.
- Rendering/audio test seams: renderer can emit deterministic display-list/
  scene snapshots and compare synthetic frames; audio cue layer can emit
  deterministic cue/loop/fade timelines independently of device playback.
- Trace provenance metadata: each golden fixture labels whether expected values
  came from recovered source semantics (S1/S2), static ROM content (E4), or
  authorized runtime observation (S6). Do not mix derived expectations with
  claimed runtime observations.
- Keep R3 harness baseline maintained (ROM synthetic tests, research-integrity
  tests, validator, deterministic aggregate analyzers) and add future harnesses
  as bounded research tools—not production engine scaffolding.

**Blocked/future verification work:** original execution capture, original
pixel/audio golden comparison, JP content parity, complete converter validation
against original behavior, false-negative rate of structural decoding. Any of
these requires explicit owner authorization beyond R4.

## 16. R4 coverage and handoff summary

All domains A–K have documented coverage against the R4 work packages. The
trace from requirements to decisions is:

| Domain | Requirements | ADR(s) | Carry-forwards / evidence used | Disposition at R4 |
|---|---|---|---|---|
| A Decomposition | REQ-R4-001…004 | ADR-R4-001 | R1, PKG-*; CEVT-CF-03/04/05; CBTL-CF-01 | Covered; option 1 accepted as conceptual direction (D1.1), implementation/deferred items open |
| B Timing/determinism | REQ-R4-005…010, 042 | ADR-R4-002 | PKG-TIMING/EVENT/RNG; CART-CF-01; VER-012 | Covered; option 1 accepted as conceptual direction (D1.2), scanline deadlines separated, implementation/deferred items open |
| C State/identity | REQ-R4-011…015 | ADR-R4-003 | CEVT-CF-03; VER-011/012; PKG-STATE | Covered; option 1 accepted as conceptual direction (D1.3), implementation/deferred items open |
| D Events/Luau | REQ-R4-016…020 | ADR-R4-004, 005, 006, 007 | CEVT-CF-01/04/05; CIN-CF-01; PKG-CEVT/EVENT | Covered; D2.1–D2.4 accepted as conceptual directions (D2.1 option 2; D2.2–D2.4 option 1), implementation/deferred items open |
| E Battle | REQ-R4-021…024 | ADR-R4-008 | CBTL-CF-01; PKG-CBTL/BSCRIPT/RNG/CART | Covered; option 1 accepted as conceptual direction (D3.1), encounter mechanism recovered, implementation/deferred items open |
| F Rendering | REQ-R4-025…027 | ADR-R4-009 | PKG-RENDER/PALETTE/SCROLL/CFIELD/CBTL/CINEMA; CFIELD-CF-01 | Covered; option 1 accepted as conceptual direction (D3.2), backend choice and prototypes deferred |
| G Audio | REQ-R4-028…030 | ADR-R4-010 | PKG-CAUD; CAUD-CF-01 | Covered; option 1 accepted as conceptual direction (D3.3), resource representation and fidelity conditional/deferred |
| H Content | REQ-R4-031…034 | ADR-R4-011 | CEVT-CF-08; CBTL-CF-01; PKG-*; R3-inventory | Covered; option 1 accepted as conceptual direction (D4.1), schemas/formats and converter implementation deferred |
| I Persistence | REQ-R4-035…037 | ADR-R4-012 | Save blocks; VER-011/012; PKG-STATE/RNG | Covered; option 1 accepted as conceptual direction (D4.2), SRAM layout rejected as native format, save schema/migration deferred |
| J Extensibility | REQ-R4-038, 039 | ADR-R4-013 | Project goal; Domains C/D/E/H/I | Covered; option 1 accepted as conceptual direction (D4.3), R5 constraints recorded and mod surface deferred |
| K Verification | REQ-R4-040…042 | ADR-R4-014 | Verification register; harnesses; R3 baseline | Covered; option 1 accepted as conceptual direction (D5.1), implementation/deferred items open and blocked strategies named |

**Owner review point.** Owner decisions are grouped in
[R4-ADR-register.md](R4-ADR-register.md) §2 and detailed in
[R4-owner-decisions.md](R4-owner-decisions.md). D1–D5 are decided: all 14 ADRs
(ADR-R4-001–014) are accepted as conceptual directions, with all qualifications
and deferred decisions retained. No group remains open. Acceptance of a concept
does not authorize implementation, backend/prototypes, final APIs, schemas,
formats, converter construction or original-execution captures. R5 or
implementation must not begin without explicit authorization.
