# R6 — Logical Architecture and Responsibility Model

**Baseline:** `GR-REQ-BASELINE-01` (proposed candidate — not accepted or frozen)
**Date:** 2027-01-01

This document consolidates the accepted R4 and R5 directions into a logical responsibility
model. It defines responsibility areas, ownership boundaries, dependency directions and
prohibited relationships. It does **not** define final C++ classes, function signatures, Luau
APIs or serialized formats. Logical boundaries do not imply dynamic libraries, separate
processes, OS services or a plugin system.

## 1. Logical responsibility areas

| Area | Owns | Provides / consumes | Governing requirements | Accepted ADRs | Prohibited or boundary notes |
|---|---|---|---|---|---|
| Platform and application lifecycle | Process startup, runtime services, input/window lifecycle, shutdown and platform adaptation. | Provides platform services to engine core; consumes no gameplay rules. | REQ-GR-002, REQ-GR-012 | ADR-R4-001 | Must not own simulation state, content semantics or force presentation; lifecycle supports headless execution. |
| Core engine services | Shared configuration, diagnostics, serialization-neutral utilities, dependency boundaries and extension registration. | Provides common services; consumes platform and explicit providers. | REQ-GR-001, REQ-GR-007, REQ-GR-011 | ADR-R4-001, ADR-R4-014 | Must not depend on CT identifiers, ROM structures, editor UI, distribution service or nativeshvc. |
| Deterministic simulation and scheduling | Logical clock, tick/sub-phases, ordering, waits/yields, pause/suspend, trace/replay and snapshot hooks. | Consumes content profile/state/rules; provides deterministic step and trace events. | REQ-GR-003, REQ-GR-004, REQ-GR-010, REQ-GR-012 | ADR-R4-002 | Wall time, render rate and presentation backend must not influence simulation outcomes. |
| Content ingestion and validation | Package/manifest validation, safe extraction, reference/schema/diagnostic checks. | Consumes untrusted package inputs; provides validated native content records and diagnostics. | REQ-GR-011, REQ-GR-027, REQ-GR-038 | ADR-R5-005, ADR-R5-007, ADR-R5-016 | No activation on validation failure; ingestion cannot grant itself capabilities or bypass trust boundaries. |
| Content identity, resolution and composition | Namespace ownership, aliases, reference resolution, composition operations, conflict detection and provenance trail. | Consumes validated content sets/profiles; provides immutable resolved-content graph and trace. | REQ-GR-008, REQ-GR-009, REQ-GR-029, REQ-GR-030 | ADR-R5-001, ADR-R5-003, ADR-R5-004 | Must not use storage/ROM addresses as semantic IDs; no implicit last-wins; resolved graph immutable during simulation. |
| Packages, dependencies and profiles | Version/capability/dependency metadata, deterministic solver, profile pins and lifecycle transitions. | Consumes manifests; provides selected package sets and transition diagnostics. | REQ-GR-027, REQ-GR-028, REQ-GR-047 | ADR-R5-005, ADR-R5-006 | No central distribution service dependency; cycles/missing dependencies fail explicitly; campaign isolation preserved. |
| Campaign lifecycle | Campaign identity, bootstrap/selection, active profile, campaign-level progression boundary and isolation. | Consumes campaign/profile manifests; provides active campaign context. | REQ-GR-031, REQ-GR-047 | ADR-R5-013 | No hidden CT base/default; campaign state separated from other campaigns and from engine configuration. |
| Field and world traversal | Places, maps, traversal, collision, interactions and field/world transition semantics. | Consumes resolved world content and actor state; provides traversal events to simulation. | REQ-GR-014, REQ-GR-015 | ADR-R4-001, ADR-R4-005, ADR-R4-006 | No SNES memory map or tile/screen storage layout; generic traversal separate from CT profile policies. |
| Actor and entity state | Stable actor/object identity, lifetime, invalidation, state domains and handover participation. | Consumes semantic state ownership rules; provides actor state to event/battle/presentation. | REQ-GR-005, REQ-GR-014 | ADR-R4-003, ADR-R4-006 | No flat per-address fields; identity is scoped and invalidation explicit; unsaved transient semantic state retained where observable. |
| Event and scene execution | Host-managed event dispatch, continuations, waits/preemption, scene/cinematic handover and script hooks. | Consumes resolved event/scene content, actor state and host services; provides deterministic execution steps. | REQ-GR-014, REQ-GR-015, REQ-GR-036 | ADR-R4-002, ADR-R4-004, ADR-R4-005, ADR-R4-006 | Luau is optional bounded behavior, not interpreter equivalence; scene handover explicit; no hidden presentation state. |
| Battle simulation | Battle lifecycle, handover, deterministic ordering/clock integration, targeting, arithmetic services, status/reward/encounter hooks and restore. | Consumes resolved battle content, rules provider, actor state and RNG streams; provides battle trace/outcome. | REQ-GR-016, REQ-GR-017 | ADR-R4-002, ADR-R4-008 | Generic services must not hard-code CT schema or universal CT caps; exact CT arithmetic is profile provider behavior. |
| Replaceable gameplay rules | Attributes, progression, party, equipment, abilities, statuses, damage/healing, targeting, encounters, scheduling policy, enemy decisions, movement, victory/rewards and campaign mechanics. | Consumes host event/state/RNG/content services; provides rule decisions through declared provider contracts. | REQ-GR-032, REQ-GR-033, REQ-GR-034, REQ-GR-035 | ADR-R4-008, ADR-R4-013, ADR-R5-012 | Providers cannot replace engine services, gain host privileges or bypass capabilities; ordinary variation must not require C++ forks. |
| Luau host and sandbox | Context lifecycle, capability grants, host-mediated continuations/events/RNG/state, budgets, source maps and failure isolation. | Consumes untrusted scripts and declared capabilities; provides bounded script results/events to host. | REQ-GR-036, REQ-GR-037, REQ-GR-039 | ADR-R4-004, ADR-R5-007, ADR-R5-008, ADR-R5-009 | No ambient filesystem/network/OS access; no private cross-mod state; no privilege via editor/debug path; deterministic limits. |
| Semantic state and persistence | Ownership-domain state model, snapshots, semantic saves, namespaced content state, versioning, migrations, compatibility and recovery. | Consumes state definitions from content/system; provides validated save/restore and snapshot services. | REQ-GR-005, REQ-GR-018, REQ-GR-045, REQ-GR-046, REQ-GR-047 | ADR-R4-003, ADR-R4-012, ADR-R5-006, ADR-R5-014 | No native SRAM layout; no silent state loss; original-save import deferred; persistence separate from disk format choice. |
| Logical rendering and presentation | Backend-neutral visual resources, layers, palette/blend/clip/camera/transition descriptions, UI layout and capability negotiation. | Consumes logical content/state snapshots; provides logical display descriptions and capability requirements to providers. | REQ-GR-020, REQ-GR-040, REQ-GR-041, REQ-GR-042 | ADR-R4-009, ADR-R5-015 | No backend handles in content; no LCD restriction; no silent degradation; presentation must not alter simulation. |
| Audio services | Logical audio cues, music state, loop/fade/transition policy, resource strategy and provider negotiation. | Consumes logical content/audio events; provides cue timelines and capability requirements. | REQ-GR-021, REQ-GR-040, REQ-GR-043 | ADR-R4-010, ADR-R5-015 | No SPC700/DSP emulator requirement; original-music representation deferred; playback backend not embedded in authoring content. |
| Text, UI and localization | Message keys, locale fallback, font/glyph coverage, layout/accessibility metadata, text execution and moddable localization resources. | Consumes logical text/UI content and font metadata; provides resolved message/UI descriptions. | REQ-GR-019, REQ-GR-044 | ADR-R4-007, ADR-R5-015 | No baked CT strings or universal layout; JP extension blocked without evidence; UI semantics separate from editor front end. |
| Offline ROM conversion | Authorized original revision identification, semantic extraction, provenance and validated native content production. | Consumes authorized ROM input outside runtime; produces native content/artifacts and provenance. | REQ-GR-024, REQ-GR-025, REQ-GR-026 | ADR-R4-011, ADR-R5-002, ADR-R5-010 | The only area permitted to understand original ROM structures; runtime must not depend on converter code, ROM data or machine encodings. |
| Shared authoring services | Semantic inspect/edit/validate/preview/package operations, transactional editing, normalization, source-control-friendly representations and diagnostics. | Consumes native semantic content and engine services; provides authoring operations to all front ends. | REQ-GR-013, REQ-GR-048, REQ-GR-049, REQ-GR-050 | ADR-R4-011, ADR-R5-010, ADR-R5-011 | No privileged runtime path, opaque bytecode mutation or editor-only semantic rules; preview labeled synthetic. |
| Headless tools | Non-UI validation, conversion orchestration, preview/trace, packaging and diagnostics. | Consumes shared authoring/engine services; provides deterministic command/result output. | REQ-GR-002, REQ-GR-013, REQ-GR-048 | ADR-R4-014, ADR-R5-011 | Must not require editor UI or a particular surface framework; same validation as runtime. |
| Editor front ends | Human interaction, presentation of authoring operations and diagnostics. | Consumes shared authoring core; never owns runtime semantics or content model. | REQ-GR-013, REQ-GR-048, REQ-GR-050 | ADR-R5-011 | Replaceable; no privileged runtime, capability bypass or final framework mandated by baseline. |
| Verification and diagnostics | Layered verification services, headless trace/snapshot/replay, provenance labels, structured diagnostic taxonomy and evidence-boundary enforcement. | Consumes simulation/content/authoring operations; provides labeled test results, traces and diagnostics. | REQ-GR-011, REQ-GR-051, REQ-GR-052, REQ-GR-053, REQ-GR-054 | ADR-R4-014, ADR-R5-016 | Research-integrity tools remain separate from production verification; synthetic/static checks never claim original-runtime equivalence. |

## 2. Dependency directions and prohibited relationships

**Permitted primary direction.** Presentation, tools, editor front ends, providers and tests
depend inward on engine services and semantic content contracts. Simulation depends on
content/state/profile contracts and replaceable providers through explicit host interfaces. The
offline converter may depend on original-format knowledge and native-content contracts; the
runtime side never depends on converter internals or original data.

**Prohibited relationships.** Engine core and deterministic simulation must not depend on:

- Chrono Trigger assets, characters, story identifiers, layout or names as universal concepts;
- ROM storage structures, cartridge addressing, SNES memory maps, SNES registers or original
  SRAM layout;
- upstream reconstructed implementation code, native-port code or nativeshvc;
- a particular editor front end, UI framework or archive/package format;
- a central distribution service, signing service or storefront;
- concrete rendering or audio backend handles embedded in content or simulation;
- presentation timing or display refresh for logical simulation progression.

**Boundary rules.**

1. Content definitions are separate from mutable simulation state; the resolved-content graph
   is immutable during simulation and profile transitions are explicit.
2. Content resolution precedes runtime execution; runtime consumes resolved native content and
   never resolution-time ROM data.
3. Native recovered event/battle/text/presentation services are distinct from optional
   sandboxed Luau behavior; Luau executes through host-mediated capabilities.
4. Converted content and independently authored content share one native semantic model once
   converted; provenance labels remain distinct but authoring/runtime rules are shared.
5. Logical presentation remains provider-neutral and capability-negotiated; modern capabilities
   are not capped to the original CT profile or to a lowest common backend feature set.
6. Persistence owns semantic save state, while mod lifecycle owns explicit profile transitions;
   neither silently invents, drops or reinterprets content namespaces.
7. Trusted reviewed native engine/provider code is distinct from untrusted packages, mods,
   campaigns, converted content, authored data and scripts. Mandatory protections apply before
   and independently of optional platform curation/signing.
8. Authoring services, headless tools and editor front ends use the same validation and
   simulation semantics as runtime; no front end gets a privileged runtime path.

## 3. Runtime, content and authoring flow (logical, not API)

1. **Discover and validate:** a campaign/profile selects local or distributable packages; safe
   ingestion validates packages and metadata before extraction or activation.
2. **Resolve and compose:** deterministic dependency resolution selects versions; explicit
   composition operations produce an immutable resolved-content graph, provenance and trace.
3. **Activate campaign:** campaign bootstrap selects the profile, rules provider, presentation
   capability requirements and isolated state domain.
4. **Simulate:** the deterministic scheduler advances field/world/event/battle/scene systems
   using semantic state and provider decisions, emitting trace and handover events.
5. **Present and localize:** logical presentation/text/audio services produce capability-tagged
   descriptions; providers negotiate required capabilities and emit explicit fallback/refusal
   diagnostics without altering simulation.
6. **Persist and migrate:** semantic campaign/content state is validated and saved; profile
   transitions run explicit compatibility checks and bounded migrations atomically.
7. **Author and verify:** shared authoring core and headless tools inspect/edit/validate/preview
   the same native content; verification labels structural, semantic, synthetic and future
   observed-runtime evidence separately.

## 4. Boundary conclusions

No accepted ADR is silently amended. Where an accepted direction requires a concrete choice
(identifier syntax, package format, rules-provider API, save schema, editor framework, backend
selection), the choice is an F2/F3 decision in `R6-deferred-decisions.md`, not a gap in this
logical architecture. The logical model requires no dynamic library, process, plugin or
service split; those are implementation choices and are not mandated by these boundaries.
