# M6 — Native Field, World, Actor and Interaction Systems Report

**Status:** Implementation and local verification complete; completion report recorded.
**Accepted by the owner on 2027-01-01 at `888385342b8cec7bdd52289292ee2077afdfeaeb`**,
including the preimplementation engineering refinement. M7 is authorized; M8–M13 and R7
remain unauthorized.
**Authorization:** Owner M6 implementation and engineering modernization authorization
(2027-01-01), following formal acceptance of M5 at
`afacace256c8ee6aa1818160b219d93413738ed7`.
**Accepted baseline:** `GR-REQ-BASELINE-01` — ACCEPTED — FROZEN.
**Scope:** Generic native field/world/actor/interaction systems, independently authored
field demonstration, deterministic headless verification and reports only. No original
Chrono Trigger content, profile policy, rendering, audio, persistence, battle or editor
system is implemented.

This report records M6-local design decisions, requirements/ADR traceability, component
and system ownership, verification evidence and limitations. The preceding source-tree
migration and C++23 refinement are recorded separately in
[M6-preimplementation-refinement.md](M6-preimplementation-refinement.md).

## 1. Formal M5 acceptance

M5 — Host-Managed Event Execution and Luau Integration, including its engineering
refinement, was formally accepted by the owner at
`afacace256c8ee6aa1818160b219d93413738ed7` on 2027-01-01. The acceptance and its
documented limitations (shared VM heap isolation, empirical budget calibration,
third-party sanitizer coverage and cross-platform verification) were recorded in the
authoritative owner decision and baseline status documents by
`a501fd67290a9a4e89b091cd0f25419d72eaf740`, together with authorization of the ordered
source-tree, C++23, M6 implementation and verification work. M1–M5 were not reopened;
no demonstrated defect required changing their behavior or reference outputs.

## 2. Starting and final revisions

- Starting accepted baseline: `afacace256c8ee6aa1818160b219d93413738ed7`.
- M5 acceptance and M6 authorization:
  `a501fd67290a9a4e89b091cd0f25419d72eaf740`.
- Mechanical source-tree migration:
  `112f0a8a7872e5210ddc19dbbac8de280b438d1b`.
- C++23 modernization and focused regression tests:
  `513d6af891766f74e48e1278c0af1ce65d4c6ff0`.
- Standing engineering conventions:
  `87016d273ff9f59c9ca6be9d5f6ab091fe7afcd4` (starting revision for M6
  implementation).
- M6 implementation revision:
  `bc46e7875972c66adeaad4de758f35d637e2a35d`.
- M6 verification revision (final implementation/verification revision before this
  report): `af1ff0ad2b08ddb3a8aa5fa22aadd6820b99cd73`.
- Final documentation/evidence revision: this commit (parent
  `af1ff0ad2b08ddb3a8aa5fa22aadd6820b99cd73`); working tree clean after the commit. No
  history rewrite and no push occurred.

## 3. Preimplementation refinement disposition

**PASS.** Formal M5 acceptance, mechanical source-tree centralization, C++23 review and
modernization, focused compile-time/runtime regression tests and standing convention
updates were completed and verified before M6 implementation. All five existing
reference-output hashes were preserved. Full findings, intentionally unchanged code,
defects corrected and the gate evidence are in
[M6-preimplementation-refinement.md](M6-preimplementation-refinement.md). M6 was
implemented from clean tree `87016d2`.

## 4. Source-tree organization compliance

M6 follows the standing centralized layout:

- Public headers: `include/ct/content/field_definition.hpp`,
  `include/ct/field/field_world.hpp`, plus additions to existing public headers under
  `include/ct/content/`, `include/ct/campaign/`, `include/ct/scripting/` and
  `include/ct/sim/`.
- Private implementation: `src/content/field_definition.cpp`,
  `src/field/field_world.cpp` (typed EnTT components, runtime state and system stay
  private in this translation unit), and the existing private simulation access headers
  in `src/simulation/`.
- No second public include hierarchy, no exposed private/third-party headers and no
  merged architectural target were introduced. `ct_field` is a separate module target;
  `ct_content`, `ct_campaign`, `ct_headless` and tests consume it explicitly.
- Boundary checks, Doxygen input, clang-format discovery and CMake source lists include
  the new `include/ct/field/` and `src/field/` paths. Existing target helper
  `ct_configure_first_party_target` and warning/sanitizer settings apply to the new
  target and test.

## 5. C++23 engineering compliance

M6 applies the standing C++23 requirements without changing accepted M2–M5 behavior:

- Strongly typed field identities (`FieldPlaceId`, `FieldMapId`, `FieldActorId`,
  `FieldObjectId`) with explicit parse results, `valid()`/`value()`, defaulted ordering
  comparisons and lower-token validation.
- `constexpr` tile-passability predicate `field_tile_passable(char)` and `inline
  constexpr` family/version/payload constants; defaulted equality on outcome and
  snapshot value types; scoped enumerations for direction/role/command kind; no
  redundant `inline` on functions.
- Existing shared locale-independent ASCII predicates from `include/ct/core/ascii.hpp`
  are used for deterministic token validation; no locale-sensitive `<cctype>`
  classification was added.
- Standard library facilities (`std::optional`, `std::map`, `std::set`, `std::vector`,
  `std::string_view`, `std::visit`-style existing content dispatch, `std::int32_t`) are
  used where clear; structured `Status`/`Diagnostic` remains the error model.
- Public field headers keep EnTT private. Runtime mutation uses the existing
  session-owned `Simulation`/`EntityStore` rather than global state; `FieldRuntime` is
  non-copyable, non-movable, session-owned and not thread-safe.
- No new dependency, C++26 facility, custom allocator, forced inlining, speculative
  SIMD, new PImpl layer or unnecessary script/native bridge was introduced.
- Public interfaces document enduring ownership, lifetime, ordering, mutation, failure,
  determinism and limitation contracts without milestone/requirement/ADR/process
  metadata in first-party C++ API docs.

## 6. M6 acceptance criteria and results

| Criterion | Result | Evidence |
|---|---|---|
| Authored `field.world` spatial content separate from runtime state | PASS | `field_definition.hpp/.cpp`, authored ingestion, `field_slice.ctpkg` |
| Native EnTT ECS components, views, queries and lifecycle | PASS | Typed components in `src/field/field_world.cpp`; component/system inventory below |
| Meaningful generic traversal/collision | PASS | `ct_m6_field` traversal, collision and state-dependent path checks |
| Actor/object identity, ownership, placement, leave-play and handle invalidation | PASS | `ct_m6_field` leave-play/invalidation checks; `EntityStore` generation/owner semantics |
| Deterministic field scheduling, waits and resumption | PASS | `field-runtime` simulation system; M5 waits/resumption checks; `ct_m6_field` |
| Capability-mediated field interactions and versioned host API | PASS | Host API v2 `host.field`; grant/denial checks; host-api-1 rejection |
| Explicit scene handover and retained/scene-local state | PASS | Connected-place traversal + explicit handover + refusal checks |
| Semantic snapshot/fingerprint support with M5 scripted-session refusal preserved | PASS | Non-scripted fixture snapshot/restore validation; scripted refusal unchanged |
| Independently authored vertical slice editable without recompiling | PASS | `campaigns/field_slice/`; `ct_m6_field` and `ct_m6_headless_reproducibility` edits |
| Headless commands, deterministic traces and trace-on/off equivalence | PASS | `gorgon-ritcher-headless` field options; `tests/m6_demo_check.cmake`; 345 trace events |
| Debug, Release, ASan+UBSan and pinned offline verification | PASS | 32/32 tests in all four configurations; actual sanitizer coverage reported below |
| Existing reference outputs preserved | PASS | M2–M5 hashes unchanged in all four configurations |

Owner acceptance remains pending; this table is a local verification disposition, not
owner acceptance.

## 7. Requirements and ADR traceability

- **REQ-GR-014 (conditional Chrono Trigger profile):** M6 implements a generic,
  family-separated authored `field.world` model and field interaction scripts through
  the existing actor-scoped event family. Field execution is distinct from campaign
  progression, events and future battle; no generic interpreter conflation is
  introduced. Original Chrono Trigger profile execution semantics and fidelity remain
  conditional/deferred to M11; no original content or compatibility policy is added.
- **REQ-GR-015 (conditional Chrono Trigger profile):** M6 provides the generic native
  foundation for deterministic field turns, logical waits/yields/resumes,
  actor-scoped interaction targets, continuation invalidation and terminal scene
  handover. Original-profile field-event rules such as engine/content preemption
  countdown behavior, original command/turn budgets and original field scripts remain
  M11 profile work and are not claimed as verified here.
- **ADR-R4-002 — Logical simulation clock, scheduling and determinism:** field commands
  execute inside ordered simulation phases on the accepted logical clock; one pending
  command per field session; deterministic component-view scans and normalized
  definitions; no parallel clock or scheduler.
- **ADR-R4-003 — State ownership, object identity and persistence boundary:** mutable
  field runtime is session-owned; typed semantic identities are separate from EnTT
  handles; persistent semantic retention is explicit and bounded; snapshots exclude raw
  handles/storage/continuations; production persistence remains deferred.
- **ADR-R4-005 — Scene and cinematic handover execution:** explicit handover destroys
  source scene entities, validates destination placement/occupancy, recreates
  destination scene entities and retains only declared semantic state. No universal
  resumable scene semantics were added.
- **ADR-R4-006 — Inter-object invocation and continuation model:** actor/object
  interactions reuse host-owned M5 event contexts, actor-scoped target handles, waits
  and invalidation instead of creating another continuation mechanism.
- **ADR-R4-011 — Offline conversion and runtime content boundaries:** field content is
  authored semantic content in the existing typed content system; no original maps,
  converted assets or converter work are introduced.
- **ADR-R4-013 — Extensibility foundations and R5 boundary:** `field.world` is an
  independently authored content family; runtime does not hardcode demonstration maps,
  identities or interaction rules; alternative traversal policies remain separable from
  spatial definitions.
- **ADR-R5-003 — Content composition, replacement and conflict resolution:** field worlds
  participate in typed package resolution, replacement/composition actions, references,
  provenance and immutable resolved content.
- **ADR-R5-012 — Gameplay rules, profiles and engine-service boundaries:** field runtime
  exposes bounded capability-mediated host operations; gameplay/profile rules remain
  outside the engine service; no final universal map/editor schema is fixed.
- **ADR-R5-013 — Original campaigns and total conversions:** the new world is
  independently authored and ROM-free; total conversion support is not claimed beyond
  the generic content/runtime boundaries.

No accepted requirement or ADR was changed, and no deferred decision beyond authorized
M6 scope was resolved.

## 8. Architecture and dependency boundaries

- `ct_content_model` (`src/content/`): adds dependency-free `field.world` identity,
  validation, normalization and authored-content parsing/serialization. It depends only
  on `ct::core`; no filesystem, EnTT or SDL3.
- `ct_field` (`ct::field`, `src/field/field_world.cpp`): new static library dedicated to
  native field/world runtime state, components, system, snapshot validation and
  fingerprints. Public headers include only core/content/sim/field interfaces; EnTT is
  a private link dependency.
- `ct::field` links PUBLIC `ct::sim`, PRIVATE `ct_dependency_entt`; CMake link
  allowlist rejects any other direct dependency. It does not link or include SDL3, Luau,
  filesystem, `content_io`, campaign or scripting headers.
- `ct_campaign` links PUBLIC `ct::sim`, `ct::scripting` and `ct::field`; campaign
  mediation supplies field host callbacks and owns the field runtime. `ct_headless`
  links `ct::field` explicitly for CLI field commands/output.
- `tests/boundary_checks.cmake` adds `field_files`, field include-area allowlists,
  field module forbidden-header rules and a public-header rule that keeps EnTT out of
  `include/ct/field/`. It also includes `m6_demo_check.cmake` in the build/verification
  file scan.
- The runtime obtains validated handles through `sim::EntityStore` and accesses the
  registry through the established internal boundary: `SimulationContext::entities()`
  during system execution, and private `sim::detail::EntityStoreAccess` / a narrowly
  scoped friend `sim::detail::SimulationAccess` for outside-tick native queries and
  snapshot restoration. Public field headers expose no registry type.
- Third-party isolation is preserved: SDL3 remains platform-only; EnTT remains private
  to `ct::sim` and `ct::field` implementation; Luau remains private to `ct::scripting`;
  no filesystem dependency is introduced into engine/runtime modules.

## 9. Actual EnTT usage

EnTT is the actual ECS storage and query facility for native field state, not a
replacement entity allocator or synthetic payload bag:

- `sim::EntityStore` owns the `entt::registry` encapsulated by the accepted simulation
  boundary. The field runtime creates and destroys entities through the store, obtaining
  validated `sim::EntityId` handles with owner/restore-epoch/generation invalidation.
- The field runtime attaches typed components directly into EnTT storage with
  `registry.emplace<T>(entity, ...)`, reads them with `registry.get<T>(entity)` and
  checks required component composition with `registry.all_of<...>(entity)`.
- Actor occupancy is queried with
  `registry.view<FieldActorComponent, FieldPositionComponent, FieldSceneTag>()`; solid
  object occupancy is queried with
  `registry.view<FieldObjectComponent, FieldBlockingComponent, FieldPositionComponent,
  FieldSceneTag>()`. The native system iterates matching view entities and reads
  components through each view.
- `FieldSceneTag` marks active scene membership; destroying all source scene entities
  destroys their component storage with the entities, and destination entities are
  created with fresh EnTT handles. No separate side-table ECS or generic property bag
  duplicates EnTT storage.
- Entity payload metadata `(kFieldActorPayloadTag, definition_index)` and
  `(kFieldObjectPayloadTag, definition_index)` is stored through the accepted
  `EntityStore::set_payload` API for field-entity identification and restore validation.
  Payload indices are derived from canonical sorted definition order and are not
  semantic identities, persistence formats or script identities.

## 10. Component inventory and responsibilities

| Component | Storage | Data | Responsibility / lifecycle |
|---|---|---|---|
| `FieldActorComponent` | EnTT typed component on leader and active actors | local actor name, role (`leader`/`npc`), persistent flag, interaction-presence plus typed event reference, movement `steps` | Actor participation metadata and movement count; attached at spawn and reattached during validated snapshot restore |
| `FieldPositionComponent` | EnTT typed component on actors and objects | integer `x`, `y`, facing direction | Spatial cell placement shared by traversal/occupancy queries; copied during restore |
| `FieldObjectComponent` | EnTT typed component on active objects | local object name, authored blocking flag, persistent flag, interaction-presence plus typed event reference | Object participation metadata; attached at spawn and reattached during restore |
| `FieldBlockingComponent` | EnTT typed component on active objects | mutable `solid` boolean | Current solidity used by collision views and `host.field` queries/mutations; persistent objects retain it across handover |
| `FieldSceneTag` | Empty EnTT tag component on every active scene entity | none | Filters occupancy/actor/object views to the current scene and makes scene membership explicit |

Not every actor/object needs every gameplay component: actor entities have actor,
position and scene tag; objects have object, blocking, position and scene tag. No
battle/equipment/progression components exist. Runtime-only maps hold active identity to
validated handle mappings and retained semantic records; these are not a parallel ECS
component store.

## 11. Native system inventory and responsibilities

| Native system | Registration | Responsibilities |
|---|---|---|
| `campaign-progression` | Existing `ct_campaign` system in `SimulationPhase::simulate` | Existing declarative campaign stage/outcome progression; unchanged M4 behavior, now ordered before field runtime |
| `field-runtime` | New `FieldRuntime::create` registration in `SimulationPhase::simulate`, after `campaign-progression` and before event execution | Executes at most one pending field command per tick (move, handover, actor leave, object leave); performs tile/occupancy/connection collision and placement; emits optional field move/result/passability/handover/leave observations; emits pending field interaction observation before event execution; maintains scene entities and retained records |
| `campaign-event-execution` | Existing M5 `EventRuntime` system in `SimulationPhase::simulate`, registered after field runtime | Advances queued/resuming event contexts, host waits and invalidation; unchanged M5 scheduler/clock/RNG authority; consumes actor-scoped interaction target handles |

Registration order is deterministic and verified by trace order in `ct_m6_field`:
`campaign-progression` < `field-runtime` < `campaign-event-execution`. There is no
competing event scheduler, clock, RNG stream or continuation mechanism. Field calls are
mediated through the session API, not through arbitrary registry access.

## 12. Actor/object identity and lifecycle

- Semantic identity is the typed local `FieldActorId`/`FieldObjectId` parsed from
  authored lowercase tokens within configured length limits. Actor and object local names
  share one uniqueness namespace. Identity is independent of runtime `sim::EntityId`
  handles, EnTT entity indices and snapshot array positions.
- Definitions declare the unique persistent leader (`hero` in the demonstration) with
  no scene placement, and non-player actors/objects with place and initial cell.
  Definitions are validated for role, placement bounds/passability, non-overlap with
  each other and the start cell, and optional interaction reference type.
- At session creation after simulation initialization, `populate_initial_scene()`
  creates the leader and destination scene contents in the session's entity store and
  applies retained state. Entities are created only through `EntityStore::create` with
  payload metadata and typed EnTT components.
- Runtime handles are invalidated on destruction: `EntityStore` generation/epoch
  validation rejects stale or foreign handles; `FieldRuntime::actor_entity` /
  `object_entity` and interaction queries resolve only live current-scene identities.
- `leave_actor` / `leave_object` commands destroy the current entity and update active
  identity maps. Persistent actors retain `left_play`; persistent objects retain
  `solid` and `left_play`; scene-local objects reset to authored placement/state on
  re-entry. Non-persistent actors (supported by the content model) respawn at authored
  placement on re-entry; persistent actors that left play do not respawn.
- The leader cannot leave play (`field.leader_cannot_leave`). Leaving an already absent
  actor/object is rejected (`field.actor_not_present` / `field.object_not_present`);
  unknown identities are validation errors. Waiting event contexts whose target handle
  is destroyed are invalidated with `actor.invalidated`, and later ticks do not revive
  them.

## 13. Spatial representation

- Coordinates are zero-based signed integer cell coordinates (`std::int32_t`), x
  increasing east and y increasing south; cardinal facing is an explicit scoped enum
  with canonical tokens `north`, `east`, `south`, `west`.
- Maps are authored rectangular grids with explicit positive `width` and `height`
  bounded by `ContentLimits`, plus exactly `height` rows of `width` ASCII tile
  characters. There is no SNES map numbering, tile dimension, fixed coordinate precision,
  object count, hardware memory layout or traversal restriction.
- Tile semantics are explicit and minimal: `.` and `+` are passable floor cells; `#`
  and `~` are impassable. `content::field_tile_passable` is the single `constexpr`
  predicate; unsupported tile characters are rejected during validation.
- Places reference a map by local name and own explicit directed connections. A
  connection names a source cell, destination place and destination cell; it is a
  one-way edge. Validation requires both cells to exist/passable in their maps, unique
  outgoing connection per source cell and known destination place. Multiple connections
  may arrive at one destination.
- Immutable `FieldWorldDefinition`/`ResolvedContent` data is separate from mutable
  `FieldRuntime` state. Normalization canonicalizes unordered maps/places/actors/objects
  by local name while preserving authored map row order.
- This is a generic demonstration schema, not a declared final universal map schema or
  level-editor format. Traversal policy (currently tile passability + actor/object
  occupancy + explicit connection lookup) is kept distinct from map geometry, so future
  alternative policies can operate on the same represented cells.

## 14. Authored place/map content

- New family `field.world` with typed nested `FieldWorldDefinition`,
  `FieldMapDefinition`, `FieldPlaceDefinition`, `FieldConnection`,
  `FieldActorDefinition` and `FieldObjectDefinition`, plus direction/role token
  conversion and validation/normalization helpers.
- Content model integration: identity family registration, definition variant and
  validation/serialization dispatch, reference sites for actor/object interaction events
  targeting `event.definition`, optional bootstrap `field <world-ref>`, and
  `FieldWorldReplacement` composition action. Resolver/composition checks verify field
  references, replacement identity/family and resolved definitions.
- Authored `ct-authored-content-v1` grammar additions parse and canonically serialize
  `field.world` blocks and nested `map`/`place`/`connection`/`actor`/`object` blocks;
  bootstrap accepts the optional `field` reference. Invalid field syntax, wrong/duplicate
  fields and malformed references report source diagnostics.
- Validation defects are rejected with validation statuses (for example
  `content.invalid_field_definition`, `content.invalid_identity`,
  `content.definition_family_mismatch`, `content.limit_exceeded`,
  `content.invalid_reference`) covering duplicate names, map dimensions/row width/height,
  unsupported tiles, unknown map/place/connection targets, missing/multiple/wrong-role
  leaders, non-persistent or placed leaders, missing NPC placement, out-of-bounds or
  impassable placement, overlapping placement/start cell and non-actor-scoped interaction
  references.
- Field runtime creation prevalidates the referenced `field.world` identity/family,
  definition presence and actor/object interaction event targets as active actor-scoped
  events (`EventContextKind::actor`) before registering the system.

## 15. Movement and traversal

- `CampaignSession::prepare_field_move(direction)` validates campaign lifecycle and
  field availability, then queues one direction command; at most one field command may
  be pending (`field.command_pending`).
- On the next simulation tick, `field-runtime` executes the queued command. Candidate
  cell = current leader cell + direction delta. Checks occur in deterministic order:
  out-of-bounds -> `blocked_boundary`; non-passable tile -> `blocked_tile`; actor
  occupancy -> `blocked_actor`; solid object occupancy -> `blocked_object`. A connection
  at the candidate cell is evaluated against the destination cell/occupants; if blocked,
  movement is refused with that reason; otherwise handover occurs.
- Successful ordinary movement updates leader cell/facing and increments `steps`.
  Successful connection traversal performs scene handover, sets destination placement and
  facing, increments `steps` and reports `transitioned`. Blocked requests leave
  position, facing and movement count unchanged.
- Deterministic competing-request behavior: the API accepts only one pending command per
  field session before the tick; a second prepare or interaction is refused with
  `field.command_pending` until execution. Turns are explicit simulation ticks, so no
  simultaneous multi-actor movement race exists in the accepted single-leader M6 slice.
- Field execution performs no per-tick whole-world copy, whole-world snapshot creation
  or unconditional tracing; pending command storage is fixed-size, and trace text is
  built only when tracing is enabled.

## 16. Collision and passability

- Tile passability derives from the authored map predicate; bounds reject outside cells.
- Actor collision uses an EnTT view over active scene actor/position/tag components;
  leader and non-leader actors occupy their current cells, and actors cannot be entered.
- Object collision uses an EnTT view over active scene object/blocking/position/tag
  components and checks the mutable `solid` flag; non-solid objects do not block movement
  or destination arrival.
- Authored placement cannot overlap or occupy impassable cells. Runtime handover
  destination arrival rechecks bounds, tile passability, actor placement and solid
  objects, including retained persistent object state and persistent-left-play exclusion.
- `host.field.set_object_solid` refuses to make an active object solid when any actor
  occupies its cell (`field.object_occupied`), preventing hidden actor/object overlap;
  `solid` state is runtime mutable only for active objects and refuses unknown/absent
  objects. Persistent object solidity participates in retained state and snapshots.

## 17. Interaction contracts

- Actor and object definitions may carry an optional typed reference to an event
  definition; validation requires the resolved active event to use actor context.
  Interactions are resolved by semantic local identity, not by raw handles.
- `CampaignSession::field_interact_actor(actor)` /
  `field_interact_object(object)` resolve an active target (`field.unknown_actor` /
  `field.actor_not_present` / `field.unknown_object` / `field.object_not_present`), require
  an authored interaction (`field.no_interaction`), submit its event trigger through the
  M5 `EventRuntime` with the live target entity handle, record an optional bounded
  interaction observation, and advance exactly one simulation tick (one field turn) so
  the interaction context executes/resumes after the field system.
- No active command may be pending when an interaction is submitted
  (`field.command_pending`). Missing event runtime returns
  `campaign.event_runtime_unavailable`. Accepted interaction returns a monotonic context
  id and records `FieldInteractionOutcome{accepted, "accepted", context}`.
- Scripts see only capability-mediated `host.field` operations and existing host state
  operations; no registry, native component, raw entity handle or engine pointer is
  exposed. The object payload identity available to existing actor inspection allows
  scripts to distinguish object interaction targets without adding a new engine bypass.

## 18. Field scheduling and deterministic ordering

- Field turns align to the accepted `Simulation` logical clock and phase ordering. The
  field system is registered in `SimulationPhase::simulate` as `field-runtime` after
  `campaign-progression` and before the M5 `campaign-event-execution` system, so
  progression, field command execution/observation and event-context execution have a
  fixed per-tick order.
- A field interaction advances one tick after event submission, so the submitted context
  can execute in the same tick's event phase; logical `host.wait(ticks)` suspends it via
  the M5 wait deadline and resumes on the appropriate later tick(s). Each waiting
  interaction yields the field turn rather than blocking the simulation or using Luau
  coroutine state as a scheduler.
- Ordering is deterministic: definitions normalize by local name, maps/places/objects/
  actors are scanned in stable keyed order, EnTT view occupancy queries return one
  deterministic blocking reason (the system checks actor occupancy before object
  occupancy), and traces use monotonic tick/sequence order. The same seed and action
  sequence produce identical snapshots, context states, traces and fingerprints in
  independent sessions.
- Because field turns can advance the logical clock without a declarative campaign
  transition, campaign snapshot validation for field sessions requires
  `transition_count <= completed_ticks` (non-field sessions retain the M4 exact
  `transition_count == completed_ticks` invariant). Field commands never create
  transition counts or modify campaign stages.

## 19. M5 event-runtime integration

- M6 reuses the accepted M5 `EventRuntime` for event definitions, Luau compilation/
  execution, capability checks, context lifecycle, logical waits, deterministic
  scheduling, resource budgets, diagnostics, semantic ledger mixing and traces. No
  competing event interpreter or continuation system exists.
- Script definition host API versioning now accepts `host_api` 1 through 2. Version 1
  remains compatible for existing scripts, exposes no `host.field` table and rejects
  scripts requesting `field.read` or `field.write` with `script.invalid_content`.
  Version 2 scripts receive `host.field` only when all six field callbacks are supplied;
  partial callback sets are rejected at runtime creation (`script.invalid_content`), and
  existing 5-callback aggregate initialization remains valid.
- Field interactions submit existing event triggers with the active target handle;
  event contexts remain host-owned and are invalidated by the existing runtime when
  their actor/object target entity is destroyed (`actor.invalidated`).
- M5's explicit refusal to snapshot/restore sessions with an event runtime
  (`campaign.execution_state_unsupported`) is preserved unchanged; scripted field
  sessions (including the demonstration slice) are never snapshotted.

## 20. Host API and capability changes

- Capability catalog adds `field.read` (`Capability::field_read`, bit 7) and
  `field.write` (`Capability::field_write`, bit 8); `all_capability_bits()` is now
  `511u`. Existing capability tokens and bits are unchanged.
- `HostCallbacks` gains six optional callbacks: `field_place`, `field_leader`,
  `field_object_solid`, `field_object_present`, `field_actor_present`,
  `field_set_object_solid`; campaign session binds them to its field runtime when present.
- Host API version 2 installs `host.field` with six operations:
  - `host.field.place()` -> active place token (`field.read`).
  - `host.field.leader()` -> x, y, steps (`field.read`).
  - `host.field.object_solid(name)` -> boolean (`field.read`).
  - `host.field.object_present(name)` -> boolean (`field.read`).
  - `host.field.actor_present(name)` -> boolean (`field.read`).
  - `host.field.set_object_solid(name, solid)` -> mutation (`field.write`), refusing
    occupied cells/unknown/absent objects.
- Each operation enforces its capability before invoking the host callback, validates
  argument types/names through existing host helpers, maps host failures to structured
  diagnostics and mixes semantic ledger values/traces consistently with existing host
  operations. No unrestricted registry access, entity handles, raw EnTT types or native
  internals are exposed.
- Error categories preserve existing contracts: unknown/absent field targets and
  invalid arguments are validation/refusal statuses where appropriate; capability denial
  and resource limits use existing M5 error paths.

## 21. Wait and continuation semantics

- Field interaction scripts use the existing M5 `host.wait(ticks)` operation and
  `wait.request` capability; waiting records a host-owned context state `waiting` and a
  logical wait deadline. The interaction call returns after the tick in which the
  context was submitted; it does not run Luau coroutines directly from field code.
- While a context waits, normal `--advance` ticks (or `CampaignSession::advance()`)
  resume it on deadline; resumption continues the same host-owned context with
  deterministic resume accounting and traces (`label=wait:<ticks>`).
- Actor/object leave-play or scene handover destroys the target entity handle; the M5
  runtime invalidates a waiting context whose target subject is destroyed
  (`ContextState::invalidated`, diagnostic code `actor.invalidated`). The invalidated
  context stays invalidated on later ticks and performs no further script mutation.
- Logical waits and yields remain host scheduling semantics distinct from arbitrary Luau
  coroutine behavior; no new wait primitive or continuation representation was added.

## 22. Leave-play and invalidation

- `prepare_field_leave_actor` / `prepare_field_leave_object` validate lifecycle,
  pending-command state, identity validity/existence and active presence; the leader is
  refused (`field.leader_cannot_leave`). The queued command executes in `field-runtime`:
  the entity is destroyed through `EntityStore`, active handle mappings are erased and
  the removal outcome records `removed=true`, `reason="removed"`.
- Persistent actor state retains `left_play=true`; persistent object state retains
  `left_play=true` and its current `solid` value. Subsequent scene handovers recreate
  destination contents but skip retained left-play persistent actors/objects; scene-local
  objects reset to authored placement and blocking state on re-entry.
- Runtime handles for destroyed entities fail `EntityStore::is_alive` and are rejected by
  field queries and interaction resolution. Removing an already removed/unplaced entity
  produces `field.actor_not_present` / `field.object_not_present`; unknown identities
  remain `field.unknown_actor` / `field.unknown_object`.
- Optional trace observations report `field_leave_play:actor:<name>`,
  `field_leave_play:object:<name>` or refusal reasons, with no semantic effect when
  tracing is disabled.

## 23. Scene and place handover

- Explicit `CampaignSession::prepare_field_handover(destination, x, y)` validates
  lifecycle, pending-command state, known destination place and different active place
  (`field.unknown_place`, `field.handover_same_place`), then queues a handover command
  executed by the next tick. Connection traversal invokes the same internal handover
  path for a validated directed edge.
- Preconditions checked at execution: destination place exists, destination cell is
  in-bounds and passable, and destination cell has no non-left-play actor or solid
  object. Refusals are non-fatal movement/handover outcomes (`blocked_boundary`,
  `blocked_tile`, `blocked_actor`, `blocked_object`) recorded as `field_handover_refused`
  traces and outcomes; the source scene remains unchanged on refusal.
- On success, the runtime destroys all source scene entities (including leader, active
  actors and active objects, invalidating their EnTT-backed entity handles), switches to
  the destination place/map, creates a fresh leader at destination coordinates preserving
  leader facing and movement steps and the leader's semantic identity/payload, then
  spawns destination scene actors/objects in canonical order using persistent retained
  state. Source scene-local actor/object state is retired; no hidden storage overlaps
  source and destination scenes.
- Waiting event contexts whose target entity was destroyed are invalidated by the M5
  runtime; no implicit context migration/resumption across places is implemented.
  Terminal handover semantics are explicit; universal resumable scene storage is not
  introduced.
- Trace output identifies `field_handover:source->destination@x,y` on success or
  `field_handover_refused:destination:reason` on refusal.

## 24. Retained and scene-local state

- Campaign counters/flags, lifecycle/stage state and M5 event-context records remain
  campaign-owned and persist across field handover (subject to normal completion/
  invalidation rules).
- Leader semantic identity and movement progress (`facing`, `steps`) are retained
  across handover; leader position becomes the destination placement.
- Persistent actor retained state is explicit `left_play` only; its position/facing/
  steps are scene-local and recreated at authored place placement.
- Persistent object retained state is `solid` plus `left_play`; non-persistent objects
  and non-persistent actors are scene-local and reset on re-entry. Active current-scene
  actors/objects and their EnTT handles/components are scene-local and destroyed on
  handover.
- Snapshot state contains only declared field semantic records plus campaign/simulation
  snapshot state; no raw EnTT storage, runtime pointers, handles, owner tokens or Luau
  coroutine internals are retained or serialized.

## 25. Snapshot support and limitations

- `FieldSnapshot` (`kFieldSnapshotVersion = 1`) holds active place, leader placement/
  facing/steps, canonical sorted active actor records, canonical sorted active object
  records, canonical sorted persistent actor `left_play` records and canonical sorted
  persistent object `solid`/`left_play` records.
- `FieldRuntime::validate_snapshot` checks version, known place, leader direction and
  in-bounds/passable placement, canonical ordering, unique active identities,
  place membership, passable/non-overlapping actor/object cells, exact persistent
  record sets, persistent left-play exclusion from active presence, required presence of
  active persistent actors/objects, object solid rules and canonical snapshot shape.
  `validate_store_snapshot` additionally verifies the simulation entity-store snapshot
  contains exactly the field payload entities implied by the field snapshot: matching
  count, known actor/object payload tags/indices, no duplicate/missing/foreign field
  payloads. Invalid snapshots return `field.invalid_snapshot` (validation) or campaign
  `campaign.invalid_snapshot`.
- `CampaignSession::snapshot` includes optional `field` state only for field sessions;
  restore validates campaign/content/lifecycle/counters/flags/transition invariant and
  field snapshot + store snapshot before calling `simulation_.restore`, then reattaches
  typed EnTT components to the restored entities through payload identities and updates
  runtime active handle maps. Failed restore prevalidation leaves session state
  unchanged.
- Limitation preserved from M5: sessions owning an event runtime refuse snapshot and
  restore with `campaign.execution_state_unsupported`, because script execution,
  continuation and Luau state are not snapshot-capable in the accepted M5 boundary.
  Field snapshot/restore is therefore verified with a separate non-scripted authored
  field fixture; scripted field sessions expose semantic state inspection and
  fingerprints instead. Production persistence, save files and migrations remain
  deferred.
- Session semantic fingerprint appends canonical field semantic text when a field
  runtime exists, so M6 state changes are reflected in campaign-level fingerprints while
  preserving M4/M5 session behavior without a field world.

## 26. Failure and refusal contracts

- Authored content failures are structured validation statuses with source diagnostics:
  malformed field/world syntax, invalid/duplicate identities, unsupported tile/width/
  height/row count, unknown map/place/connection target, invalid leader/placement/
  overlap, wrong interaction event family/context, invalid host API version and
  field-capability use with host API v1.
- Runtime API preconditions return `ErrorCategory::refused` for lifecycle pause/
  complete/terminate, unavailable field runtime (`campaign.field_runtime_unavailable`),
  unavailable event runtime (`campaign.event_runtime_unavailable`), pending command
  (`field.command_pending`), same-place handover (`field.handover_same_place`), leader
  leave (`field.leader_cannot_leave`), missing interaction (`field.no_interaction`),
  uninitialized runtime (`field.uninitialized`) and occupied object mutation
  (`field.object_occupied`).
- Identity/reference failures return validation errors (`field.invalid_identity`,
  `field.unknown_actor`, `field.unknown_object`, `field.unknown_place`,
  `field.actor_not_present`, `field.object_not_present`, `field.invalid_snapshot`,
  `field.invalid_interaction`, `field.invalid_direction`); missing internal field
  entities/components are `internal_defect`/`field.internal_defect`; allocation failures
  are `resource_exhausted`/`field.allocation_failed` with spawned handles cleaned up.
- Blocked traversal/solid-object/occupancy/handover-bounds outcomes are successful tick
  results with explicit reason tokens, not silent success or tick failures. Trace
  observations are diagnostic only and do not alter outcomes.

## 27. Independently authored demonstration

`campaigns/field_slice/` is an independently authored ROM-free campaign in editable
`ct-authored-content-v1` text and external Luau files:

- `field_slice.ctpkg`: package `field_slice` namespace `field.slice`, campaign
  `field.slice:campaign.definition/expedition`, bootstrap stage `trail` with optional
  `field field.slice:field.world/trail`, counter `keys` and flags `bridge_open`,
  `guide_spoke`, `shrine_visited`, `bell_rung`, `guide_absent`.
- Two connected places, `camp` and `shrine`, each on a 7x5 authored map with wall/boundary
  tiles and open floor; directed connections `camp (5,1)->shrine (1,1)` and
  `shrine (5,1)->camp (1,1)`.
- Leader `hero` (persistent, starts at `camp 1 1` facing east); persistent NPCs `guide`
  at `camp 3 1` and `keeper` at `shrine 3 1`; scene-local non-persistent object `crate`
  at `camp 2 1` (blocking); persistent objects `barrier` at `camp 3 3` (blocking,
  toggled by script) and `bell` at `shrine 4 3` (non-blocking, toggled/left play).
- Five external scripts (`scripts/guide_talk.luau`, `barrier_toggle.luau`,
  `crate_toggle.luau`, `keeper_talk.luau`, `bell_ring.luau`) declare `host_api 2`,
  least-privilege capabilities (`field.read`/`field.write` where required, plus existing
  state/time/actor/wait capabilities), and five actor-scoped event definitions.
- Behavior demonstrated: blocked-by-object crate, toggle crate and pass; north wall
  collision; blocked movement by guide; barrier toggle opening path; yielding guide
  dialogue waiting two ticks then setting `bridge_open`/`guide_spoke` and incrementing
  `keys`; leaving guide during a second waiting interaction invalidating that context;
  connection traversal to shrine; keeper yielding interaction observing place/actor/
  object presence and setting flags; bell interaction waiting while bell leaves play,
  invalidating context; handover back to camp; blocked handover to occupied shrine cell
  and out-of-bounds cell; successful handover; retained persistent actor/object state
  and reset scene-local crate.
- No map, actor/object identity or interaction rule of this slice is hardcoded in engine
  code; `ct_m6_field` and the headless reproducibility check copy and edit the authored
  content to prove behavior changes without recompiling.

## 28. Exact headless execution commands

From repository root with the Debug build:

```sh
cmake --build build/dev-debug --target gorgon-ritcher-headless

./build/dev-debug/bin/gorgon-ritcher-headless \
  --campaign-root campaigns/field_slice \
  --campaign-id 'field.slice:campaign.definition/expedition' \
  --seed 42 \
  --grant 'field.slice:script.definition/guide_talk=field.read,state.read,state.write,actor.inspect,time.read,wait.request' \
  --grant 'field.slice:script.definition/barrier_toggle=field.read,field.write,state.write,actor.inspect' \
  --grant 'field.slice:script.definition/crate_toggle=field.read,field.write' \
  --grant 'field.slice:script.definition/keeper_talk=field.read,state.write,time.read,wait.request' \
  --grant 'field.slice:script.definition/bell_ring=field.read,state.write,time.read,wait.request' \
  --field-move east --field-interact-object crate \
  --field-move east --field-move east --field-move north --field-move west \
  --field-move south --field-move south --field-move east --field-move east \
  --field-interact-object barrier --field-interact-actor guide \
  --advance 1 --advance 1 --field-interact-actor guide \
  --field-leave-actor guide \
  --field-move east --field-move east --field-move east \
  --field-move north --field-move north --field-interact-actor keeper \
  --advance 1 --field-interact-object bell --field-leave-object bell \
  --field-handover camp 1 1 --field-move east \
  --field-handover shrine 3 1 --field-handover shrine -1 1 \
  --field-handover shrine 1 1 --dump-trace
```

The runner accepts `--field-move north|east|south|west`,
`--field-handover PLACE X Y` (three argument tokens), `--field-interact-actor NAME`,
`--field-interact-object NAME`, `--field-leave-actor NAME` and
`--field-leave-object NAME` in the action sequence. Omitting `--dump-trace` keeps tracing
off; trace enablement does not change semantic behavior. The same canonical command is
used by `tests/m6_demo_check.cmake` (`ct_m6_headless_reproducibility`). CTest also runs
the focused native suite as `ct_m6_field` and the complete suite as `ctest --preset
dev-debug`.

## 29. Authored edits without recompilation

- `ct_m6_field::test_authored_edits_without_recompilation` copies `field_slice`, edits
  the authored crate placement from `position 2 1` to `position 4 1`, resolves it
  without rebuilding and verifies the original session blocks east movement
  (`blocked_object`) while the edited session moves east (`moved`).
- `ct_m6_headless_reproducibility` copies `field_slice`, edits
  `scripts/guide_talk.luau` from `keys = keys + 1` to `keys = keys + 2`, reruns the full
  canonical command using the existing headless executable and verifies final
  `campaign_state counter=field.slice:campaign.counter/keys value=2` while the original
  output has `value=1` and the reference hash changes.
- Invalid authored spatial edits (row width, unsupported tile, wall placement, overlap,
  unknown connection/start/leader, host-api-1 field capability) are also rejected by
  content/runtime validation without executable changes.

## 30. Negative and boundary tests

`tests/test_m6_field.cpp` (`ct_m6_field`, 259 `TEST_CHECK` assertions across seven test
groups) covers:

- Traversal, blocked boundary/tile/actor/object, state-dependent barrier/crate changes,
  connected traversal and explicit handover.
- Field waits, pending commands, capability grants/denial and host field queries/
  mutations, object-occupied refusal.
- Leave-play and handle invalidation for actors and objects, persistent left-play
  non-respawn, scene-local reset, leader leave refusal, unknown/absent identity errors.
- Non-scripted snapshot capture/restore, corrupted snapshots (wrong version, unknown
  place, invalid/overlapping/passable placements, ordering, persistent records, missing/
  foreign field store entities) and state preservation after failed restore.
- Determinism, isolation, ordered system trace labels, trace-off semantic equivalence.
- Invalid authored content/references and host API version/capability validation.
- Authored edit behavior without recompilation.

Boundary tests also scan all first-party C++/build verification files for forbidden
dependency headers, include-area violations, third-party leakage, retired naming and
non-goal tokens, including the new field module/public headers.

## 31. Session isolation

`ct_m6_field` creates two same-seed sessions, runs the same scripted sequence and checks
equal semantic fingerprints, equal trace text, equal event-context states/resumes/
capability masks and equal `FieldSnapshot`s. A third untraced session produces the same
semantic/simulation/fingerprint snapshot/context state as traced sessions while its trace
is empty. A separate seed-99 session holds different campaign/field state, rejects a
live entity handle from the first session via `EntityStore::is_alive` (foreign handle
isolation), remains at camp with four active entities and initial position/flag values,
and does not alter the first session's fingerprint. Field state and retained records are
per-session; no global mutable state exists.

## 32. Deterministic traces and fingerprints

Canonical M6 reference output from the command in §28 (Debug, Release, ASan+UBSan and
pinned offline Release all identical): **394 lines, 32,966 bytes**,
`trace_events=345`, `trace_dropped=0`,
campaign fingerprint `F229F4648C1986FC`, simulation fingerprint `CA937845AD88F055`,
trace fingerprint `1118E0491D980C5C`, field fingerprint `59509BBB3ACDCE95`.
Final semantic state:

- `campaign_state counter=field.slice:campaign.counter/keys value=1`
- flags: `bell_rung=0`, `bridge_open=1`, `guide_absent=1`, `guide_spoke=1`,
  `shrine_visited=1`
- `field_state place=shrine leader=1,1 facing=north steps=10`
  `field_fingerprint=59509BBB3ACDCE95`
- `field_actor id=keeper x=3 y=1 facing=south steps=0`
- retained: `guide left_play=1`, `keeper left_play=0`, `barrier solid=0 left_play=0`,
  `bell solid=0 left_play=1`.

Trace observations include movement request/result (`field_move_request:<dir>`,
`field_move_result:<dir>:<reason>:<x>,<y>`), passability reason
(`field_passability:<reason>`), handover success/refusal
(`field_handover:src->dst@x,y`, `field_handover_refused:destination:reason`),
interaction identity (`field_interaction:actor|object:<name>`), leave-play
(`field_leave_play:actor|object:<name>`), wait transitions (`wait:<ticks>`), phase/system
execution labels (`campaign-progression`, `field-runtime`,
`campaign-event-execution`) and event context state observations. Trace output is
bounded by the existing `TraceOptions` (`max_trace_events`) and optional.

## 33. Trace-on/off equivalence

`ct_m6_field` runs the same scripted sequence in traced and untraced sessions and asserts
equal campaign semantic fingerprint, equal simulation state fingerprint, equal field
snapshot and equal event-context states/resumes/capability masks; untraced trace text is
empty. In the non-scripted snapshot test, plain and traced sessions restored from the same
snapshot produce equal field snapshots and semantic/simulation fingerprints, while only
the traced session records trace observations. Trace enablement therefore does not alter
semantic behavior; traces are diagnostic only.

## 34. Existing reference-output hash comparison

All five pre-existing reference outputs were recomputed in Debug, Release, ASan+UBSan and
clean pinned offline Release and matched their documented SHA-256 values byte-for-byte:

| Reference output | SHA-256 (all four configurations) |
|---|---|
| M2 deterministic headless runner | `737d63265ddbf8d49a7cf0c75e9534868696eb0074155f00bea198763e624d1d` |
| M3 content demo | `5e25e07896ca57ffc4c49fc17df40e09fe23a45e6f0401343d90f7c7d64b34bb` |
| M4 base campaign | `4f9c4b56b47e90981126966e14cfd67cbb2166d9cb55012bfc93c2e9337039ea` |
| M4 Storm Watch variant (`--dump-trace`) | `81427c0ee9810c76666fecb6472931749f3f84a20444ac1a8c1a09e566341f53` |
| M5 scripted demo with trace | `51b9107f39790bfdfa55a05492db30d24960615ce4abcafb18175405d8b8bb31` |

## 35. M6 reference-output hash

The canonical M6 command in §28 produces SHA-256:

`abb4eb7b4972b02b322d2061ce6348f3172c8b904492436ffc8da19b73671c8e`

The hash is identical in Debug, Release, ASan+UBSan and clean pinned offline Release.
`tests/m6_demo_check.cmake` computes the SHA-256 of two identical runs in CMake, requires
this exact value, checks all key semantic/trace markers and verifies the authored script
edit changes observable behavior.

## 36. Debug, Release and sanitizer results

All checks passed on Apple Silicon macOS arm64 (`Darwin 27.3`) with Apple Clang
21.0.0.21000503, CMake 4.5.2, Ninja 1.13.2, Doxygen 1.19.0 and clang-format 23.1.8:

- Debug build and CTest: **32/32 passed**.
- Release build and CTest: **32/32 passed**.
- ASan+UBSan build and CTest (`ASAN_OPTIONS=detect_leaks=0` on macOS): **32/32 passed**,
  no sanitizer diagnostic observed. Leak sanitizer detection is disabled by that
  environment setting; ASan/UBSan instrumentation passed on all first-party tests.
- Clean pinned offline Release build and CTest: **32/32 passed** (see §38).
- Doxygen (`ct_docs`): completed with zero warnings.
- clang-format (`ct_format_check`): **78/78 first-party C++ files conform**.
- Architectural dependency/boundary checks: passed (included in CTest
  `ct_m1_boundary_checks`).
- Whitespace checks: `git diff --check` and trailing-whitespace scan of new/changed
  first-party text files clean.

## 37. Actual sanitizer coverage

From `build/dev-asan/compile_commands.json`: **46/46 first-party translation units
instrumented** (tests 20, `src/content` 9, `src/simulation` 7, `src/core` 1,
`src/platform` 1, `src/app` 1, `src/content_io` 1, `src/scripting` 1, `src/field` 1,
`src/campaign` 1, `tools/headless` 1, `tools/perf` 1, `tools` 1). **0/187
third-party translation units in the compilation database instrumented**; Luau
(including VM, compiler and support libraries) is not sanitizer-instrumented, and
SDL3/header-only EnTT remain outside first-party sanitizer instrumentation. No claim of
third-party sanitizer coverage is made. `ASAN_OPTIONS=detect_leaks=0` was used on macOS
as in prior milestones.

## 38. Clean pinned offline verification

A fresh build directory `/tmp/ct-m6-pinned-offline` configured with
`-G Ninja -DCT_DEPENDENCY_MODE=PINNED -DCT_ALLOW_DEPENDENCY_DOWNLOAD=OFF` and built/
tested from scratch. Configure logs report all three dependencies acquired as
`method=cached-source`, `provenance=pinned`, exact-pin SHA-256 verified:
SDL3 3.4.22 (`60311d7e…`), EnTT 4.0.0 (header-only pinned source,
`1160aaa5…`), Luau 0.751 (`0a57088d…`); no download occurred. CTest passed **32/32**
and all five existing hashes plus the M6 reference hash matched the other
configurations.

## 39. Dependency provenance and compatibility

No new third-party dependency, pin change, license change or vendored code was added.
The approved foundational dependencies remain SDL3 3.4.22, EnTT 4.0.0 and Luau 0.751
under the system-first/cached-source/pinned-fallback policy and pinned-offline
reproducibility. EnTT 4.x component/view APIs used by `ct::field` are validated by the
existing dependency probes and compile/link tests; no private third-party headers are
exposed in public field headers. C++23 remains the first-party language contract; no
C++26 facility or compatibility shim was introduced. Dependency provenance and notices
in `third_party/README.md` and `third_party/licenses/` are unchanged.

## 40. Doxygen and clang-format compliance

- New/modified public headers (`include/ct/field/field_world.hpp`,
  `include/ct/content/field_definition.hpp`, `EventRuntime` host callback/capability
  declarations, `CampaignSession` field methods, `HostCallbacks` field callbacks and
  `validate_campaign_bootstrap_payload` parameter) carry Doxygen contracts for
  ownership, lifetime, ordering, mutation, error/refusal semantics, determinism and
  limitations. `FieldRuntime::Impl` is marked internal with Doxygen conditional
  exclusion; no warnings were emitted by `ct_docs`.
- No milestone identifiers, research phases, requirement/ADR identifiers or acceptance
  history were added to first-party C++ API documentation.
- All 78 first-party C++ files conform to repository `.clang-format` via
  `ct_format_check`; the repository formatting configuration was not changed.

## 41. Research-integrity and ROM synthetic results

- Research-integrity validator: **605 checks executed, 605 passed, 0 failed**
  (`python3 verification/research-integrity/validate_research.py`).
- Research-integrity regression suite: **121 tests OK**
  (`python3 -m unittest discover -s verification/research-integrity -p 'test_*.py'`).
- ROM synthetic regression suite: **34 tests OK**
  (`python3 -m unittest discover -s verification/rom -p 'test_romlib.py'`).
- Historical research records and accepted ADR/baseline content were not rewritten.

## 42. Platform verification status

Verified only on Apple Silicon macOS arm64 (Darwin 27.3, Apple Clang 21.0.0.21000503).
Windows x86-64 and Linux x86-64 are planned reference platforms but remain unconfigured,
unbuilt and unverified. No cross-platform claim is made.

## 43. Outstanding limitations and risks

- Scripted session snapshot/restore remains refused
  (`campaign.execution_state_unsupported`); field snapshot support is verified only for
  non-scripted fixtures. Full scripted field continuation persistence is deferred.
- Field snapshot/entity-store validation relies on internal payload/entity invariants
  and the private simulation access boundary; changes to `EntityStore` internals require
  keeping field restore payload validation synchronized.
- Field tracing is bounded diagnostic observation, not a replay log; trace events can be
  dropped at the configured maximum (`trace_dropped` reported), and traces do not capture
  raw path/frame history or Luau heap contents.
- Scene handover is terminal for current-scene entities and invalidates target handles;
  no resumable authored scene stack or cross-scene continuation migration exists.
- Field slice scheduling is generic single-leader deterministic turn execution; original
  Chrono Trigger profile policies (preemption countdown behavior, original command/turn
  budgets, original field scripts and CT profile compatibility catalog) remain
  conditional/deferred to M11.
- No final universal map schema, editor schema/UI, rendering/UI/audio, battle,
  equipment/progression, production save/load/migrations, converter or ROM support.
- Windows/Linux and third-party sanitizer coverage remain unverified; Luau/SDL3/EnTT
  third-party code is not sanitizer-instrumented.
- `FieldRuntime` is session-owned and non-thread-safe; concurrent use from multiple
  threads is outside its contract. M5 shared-heap isolation and empirical budget
  calibration limitations remain accepted M5 limitations.

## 44. Deferred responsibilities

M7–M13 and R7 remain unauthorized and deferred. Specifically deferred: M7 logical
presentation/rendering, M8 battle simulation, M9 production persistence/save schema and
migrations, M10 conversion, M11 Chrono Trigger profile integration/fidelity verification
and CT-specific field rules, M12 shared authoring tools/editor, M13 expanded
modding/security/compatibility/release verification, R7 owner decisions, original CT
maps/assets/scripts, final map/editor schemas, future placeholders, production
save/load/migrations, ROM conversion, editor UI, rendering/UI/audio and battle systems.

## 45. Scope compliance

M6 implements only the authorized generic field/world/actor/interaction foundation:
authored `field.world` content, typed field runtime using real EnTT components/views,
traversal/collision, actor/object lifecycle, deterministic field scheduling reusing M5
events/capabilities/waits, explicit handover, snapshots/fingerprints for supported
session scope, optional bounded tracing, headless actions and the independently authored
ROM-free `field_slice` campaign. No original Chrono Trigger maps/assets/scripts or
CT-specific policy, rendering/UI/audio, battle, production save/load, converter, editor
UI or future milestone placeholder was implemented. No accepted requirement, ADR or
research record was changed; M1–M5 demonstration campaigns and reference hashes remain
preserved. No history rewrite or push occurred.

## 46. Local commits and clean working-tree status

| Purpose | Commit |
|---|---|
| Formal M5 acceptance and M6 authorization | `a501fd67290a9a4e89b091cd0f25419d72eaf740` |
| Mechanical source-tree migration | `112f0a8a7872e5210ddc19dbbac8de280b438d1b` |
| C++23 modernization and focused regression tests | `513d6af891766f74e48e1278c0af1ce65d4c6ff0` |
| Standing source-tree and C++23 conventions | `87016d273ff9f59c9ca6be9d5f6ab091fe7afcd4` |
| M6 implementation | `bc46e7875972c66adeaad4de758f35d637e2a35d` |
| M6 verification tests and reference-output check | `af1ff0ad2b08ddb3a8aa5fa22aadd6820b99cd73` |
| Completion documentation and README update | this commit (parent `af1ff0ad2b08ddb3a8aa5fa22aadd6820b99cd73`) |

No commit was amended, no history was rewritten and nothing was pushed. Working tree is
clean after this commit. M6 owner acceptance and M7–M13/R7 authorization remain pending.
