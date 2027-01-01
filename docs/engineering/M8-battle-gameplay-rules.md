# M8 — Battle Simulation and Replaceable Gameplay Rules

**Status:** implementation and verification complete; **M8 owner acceptance pending**.
**Baseline:** `GR-REQ-BASELINE-01` (frozen).
**Verified platform:** Apple Silicon macOS only.
**Decision record:** `docs/engineering/M8-deferred-decisions.md`.

## 1. Formal M7 acceptance

M7 — Logical Presentation, Text, UI and Audio Service Integration was accepted by the owner
on 2027-01-01 at `6c98e7665a4aca4da1b55e0c2e981294c4badae3`. The owner authorization for M8
is recorded at `6479d7a`. M1–M7 are not reopened. M9–M13 and R7 remain unauthorized.

## 2. Starting and final revisions

Starting revision: `6479d7a` (M7 acceptance and M8 authorization). The M8 implementation is
split across the local commits listed in section 70; this report is committed with the
final documentation commit. No push, amend or history rewrite was performed.

## 3. M8 acceptance criteria and results

| Criterion | Result | Evidence |
|---|---|---|
| Generic native EnTT battle simulation with deterministic lifecycle | PASS | `ct_m8_test_battle`, headless runs |
| Replaceable rules provider without CT-specific native branching | PASS | One provider interface; two profiles with different scheduling and domain concepts |
| Typed profile content, composition/replacement and provenance | PASS | Typed replacement test resolves reward base override with `replace` provenance |
| Capability-mediated Luau hooks, host API v4 | PASS | `rules.hook` required/requested/granted; denied host API and `host.random` tests |
| Authored edits without recompilation | PASS | Edited CT package changes output; edited script check in CTest |
| Campaign/field/presentation/headless integration | PASS | Handover lifecycle, outcome application, presentation mapping, headless commands |
| Coverage of 14 gameplay areas without CT-specific hardcoding | PASS | Section 71 coverage matrix |
| Failure, refusal and partial-mutation contracts | PASS | Negative tests for validation, grants, budgets, malformed content, duplicate outcome |
| Dynamic capacity and growth measurements | PASS | 64 participants/64 pending; 16 active statuses; budget tool |
| RNG ownership, trace invariance, presentation invariance | PASS | Dedicated stream; trace on/off equality; provider invariance test |
| Focused tests, all configurations, reports, clean scope | PASS | Sections 59–65, 70 |

Results are logical/synthetic. No original-game fidelity, capacity parity, rendering/audio
backend or universal rules-engine claim is made.

## 4. Requirements and ADR traceability

| Requirement / ADR | M8 coverage |
|---|---|
| REQ-GR-016 | Gameplay rules are data/script policy over a generic native battle engine; CT concepts exist only in the authored CT slice. |
| REQ-GR-017 | Attribute ranges, party limit, costs, statuses and progression are resolved/validated content policies; no fixed CT limits are hardcoded. |
| REQ-GR-032 | Replaceable rules provider selected by typed profile identity; native scheduling primitives; authored actions/statuses/equipment/enemies/rewards/outcomes; pure Luau hooks. |
| REQ-GR-033 | Capability-mediated, bounded Luau rule hooks with no host access, filesystem, pointers or RNG; bounded structured failures. |
| REQ-GR-034 | Deterministic event ordering, engine-owned RNG, trace/presentation invariance, failure contracts and explicit participation limits. |
| REQ-GR-035 | Dynamic container growth and bounded resource accounting; measurements distinguish authored, profile, engineering and representation limits. |
| ADR-R4-002 | Data-driven gameplay definitions and rules scripts avoid hardcoded CT behavior. |
| ADR-R4-003 | Replaceable profile boundaries and whole-profile replacement preserve provenance. |
| ADR-R4-008 | Five-layer separation: content/resolution, simulation, scripting host boundary, presentation seam and campaign/app orchestration remain distinct. |
| ADR-R4-013 | Deterministic simulation and structured diagnostics are preserved. |
| ADR-R5-006 | Rules hooks are capability-mediated host services with explicit versions and grants. |
| ADR-R5-008 | Session-scoped script execution, bounded inputs/outputs and no ambient authority. |
| ADR-R5-012 | Replaceable rules-provider contract with explicit non-final interface and dynamic capacities. |
| ADR-R5-013 | Presentation observations are mapped without presentation mutating simulation or consuming RNG. |

## 5. R6-DEC-015 resolution summary

`R6-DEC-015` is resolved M8-locally in `docs/engineering/M8-deferred-decisions.md`. The
resolution defines the initial `battle.profile` rules-provider contract, provider
identity/version/tag and script binding, twelve required typed hooks, native mutation
authority, deterministic ordering, engine-owned RNG, failure/partial-mutation semantics,
four capacity-policy categories, current engineering limits, measured budgets and a
Qualification A supported/deferred/extensions assessment. It explicitly does not finalize
a universal rules API or a permanent native/Luau split.

## 6. Architectural boundaries and dependency boundaries

`ct::content` owns typed `battle.profile` definitions, validation and canonical summaries
without third-party or filesystem dependencies. `ct::content_io` parses/serializes authored
battle profiles and resolves content through existing authored content. `ct::scripting`
owns the pure Luau hook VM and host API v4. `ct::battle` owns EnTT battle simulation,
component mutation and outcome conversion. `ct::campaign` owns handover and outcome
application. `ct::presentation` remains provider-neutral; `gorgon-ritcher-headless`
orchestrates battle mode. Boundary checks and dependency-direction tests pass; no CT
identifiers, SDL handles, filesystem paths or native pointers cross content/script
boundaries.

## 7. Replaceable rules-provider architecture

A provider is an immutable resolved `battle.profile` binding one Luau script and declaring
all gameplay data, policy parameters and hook functions. `BattleSession::create` validates
and activates the provider plus encounter; provider identity/version/tag are recorded and
reported. There is no C++ provider switch or CT-specific branch. Two independent profiles
exercise materially different domains and scheduling primitives, and a typed replacement
package overrides a profile through the existing composition/resolution layer.

## 8. Battle lifecycle and ownership

A battle is owned by one `BattleSession` constructed through `create_battle`, receiving
resolved content, authored content set, provider/encounter/script identities, options and
limits. Sessions are non-copyable; foreign or stale handles are rejected by stable
participant validation. Lifecycle moves from created/active through resolved or failed;
after resolution, action submission and ticks are refused (`battle.not_active`). Campaign
handover owns suspension while a battle is active. Destruction releases the EnTT registry
and host-managed script VM without affecting other sessions.

## 9. Actual EnTT usage

`ct::battle` uses native `entt::registry` storage for one controller entity and one entity
per participant. Components hold only native engine data; providers never access the
registry. Entity creation/destruction uses the simulation identity layer, and participant
handles map to registry entities at session boundary. No EnTT headers enter content,
scripting host data or authored syntax.

## 10. Component inventory and responsibilities

Native battle components: `ParticipantTag` (index, slot, character, team, controller,
alive), `PositionComponent` (logical battle-plane coordinates), `AttributeBag` (ordered
attributes and values with declared bounds), `StatusBag` (active status entries,
duration, modifiers, stacking), `EquipmentBag` (occupied slots and bonuses),
`LoadoutComponent` (ordered action identities), `ReadinessComponent` (readiness,
initiative, acted flag), `PendingActionComponent` (pending action/target/cost/roll/plan)
and `BattleStateComponent` (tick, round, flags and terminal state). The controller entity
anchors the registry. All state is inspectable through canonical `BattleSession` queries.

## 11. Native system inventory and responsibilities

Engine-native systems in `BattleSession` perform: provider initialization and validation;
schedule gain dispatch (`initialize`/`schedule_gain`); status processing and expiry; hook
invocation with typed input construction and output validation; attribute delta/range/
overflow application; target selection and affiliation validation; action submission,
eligibility/cost validation, roll draw and precomputed plan resolution; movement policy
and bounds; equipment validation and transaction-safe rollback; enemy decision dispatch;
victory token evaluation; terminal outcome/reward/consequence calculation; canonical
observation/trace emission; and persistent campaign state application. Scripts supply
policy values but never mutate state.

## 12. Provider identity, version and compatibility

Each profile declares positive `version`, `provider` tag and script binding. Sessions
record resolved provider identity/version/tag and encounter identity; output and outcome
application compare against resolved content. `provider_version` is explicit metadata for
future migration; no cross-version implicit dialogue is implemented. Host API version 4
keeps API versions 1–3 compatible and adds capability `rules.hook` (bit 10, complete mask
`2047`). A script using `rules.hook` requires host API 4 plus a matching requested and
granted capability; otherwise activation fails before mutation.

## 13. Rules-provider content model

`battle.profile` is a typed content family referencing one `script.definition` and
declaring nested typed locals for attributes, statuses, actions, equipment, characters,
encounters, outcomes and hook bindings. Cross-content references are typed
`ContentReference` values for scripts, campaign counters (rewards) and campaign flags
(consequences). Local identities use namespaced families `battle.attribute`,
`battle.status`, `battle.action`, `battle.equipment`, `battle.character`,
`battle.encounter` and `battle.outcome`, preserving existing `ContentId` rules and
canonical resolution.

## 14. Authored syntax, ingestion and canonical serialization

The parser and serializer cover one `definition battle.profile/<token>` with nested
sub-blocks, required costs per action, optional status application, movement, roll bound,
equipment bonuses, character attributes/loadouts/slots/tags, encounter participants,
rewards/consequences, scheduling parameters, active-party limit, progression policy and
all twelve hook bindings. Existing canonical serialization and deterministic provenance/
summary extension are reused. Authored ingestion validates duplicates, missing
references, bounds, unsupported keywords and positive values with structured errors.

## 15. Provider replacement, composition and provenance

`BattleProfileReplacement` integrates with existing replacement/composition machinery.
Typed replacement test resolves a package that replaces the CT profile's encounter reward
base with 77; resolved provenance records `replace`, validation passes and the reward
evaluates to 77. Cross-content references remain typed and validated. No special-case
provider merge logic exists.

## 16. Provider script binding and VM boundary

Each profile binds one script identity through existing script content. At activation the
engine compiles the trusted script in a host-managed rule runtime, verifies all required
hook functions exist, and invokes only named pure functions with flat typed inputs. The
runtime enforces host API version/capability/grant requirements and bounded compilation,
calls, execution steps, memory, input fields, string bytes and integer lists. Runtime
errors become structured `script.*` failures; no host table, native functionality or RNG
is exposed.

## 17. Host API v4 and `rules.hook` capability

Host API 4 adds capability enum/name/bitmask entry `rules.hook` (bit 10). Existing host API
1–3 capabilities are unchanged. Script declarations request capability; activation
requires an explicit grant of `rules.hook` for the script identity. Tests confirm the full
capability mask `2047`, host API version 4, invalid future host API rejection (version 5),
required/requested/granted checks, and rejection when the grant is absent.

## 18. Hook catalog and input/output contracts

Twelve required hooks cover initialization, derived attributes, eligibility, target
selection, scheduling gain, action resolution, status processing, movement policy, enemy
decision, victory evaluation, reward amount and campaign consequence selection. Typed
inputs use bounded integers/booleans/strings/integer lists with stable naming (`a_<token>`,
`i_<token>`, `t_<token>`, `t_i_<token>`). Outputs are validated for type, exact integer
range, density, declared size, index range and semantic validity before native mutation.
The full table is in section 16 of the decision record.

## 19. Native versus Luau responsibilities

Native code owns state, identity, lifecycle, scheduling, costs, eligibility invariants,
bounds, arithmetic, mutation, statuses/equipment bookkeeping, ordering, RNG, outcomes and
resource enforcement. Luau owns pure policy calculations: derived attribute adjustments,
eligibility predicates, target choice, schedule gain, action effect formulas, status
periodic deltas, movement permission, enemy choice, victory token choice, reward amounts
and consequence selection. No engine invariant depends on trusting script input.

## 20. Pure capability-mediated script boundary and security

Rule scripts receive no host table and cannot call host services. The runtime excludes
ambient OS/filesystem/network/native handles, pointers, EnTT and RNG functions from the
sandbox; `math.random`, `randomseed` and `noise` are unavailable. Tests confirm a script
calling `host.random(10)` is rejected with a script error. Inputs and outputs are copied
bounded values; scripts cannot retain references to engine state. Source scripts are
trusted authored content; resource limits bound execution.

## 21. Failure and partial-mutation contracts

Pre-submit validation rejects foreign/stale handles, inactive sessions, non-owned pending
actions, unknown/not-in-loadout actions, ineligible actions, insufficient resources/cost
overflow, invalid target affiliation and authored party-limit violations without mutation.
Action resolution precomputes hook outputs, base deltas and movement before applying
mutations; late native overflow or application failures after earlier mutations can retain
step-wise partial mutation and return a structured error (no rollback claim). Enemy
decision/hook/script failures return errors; activation failures mutate nothing; outcome
application validates everything before committing and duplicate application is refused
with `battle.outcome_already_applied`/`campaign.battle_outcome_applied`. Equipment bonus
overflow rolls back atomically.

## 22. Deterministic ordering

Canonical ordering is fixed: initialization in encounter participant order; ATB readiness
ties by lower participant index; round initiative computed once per round in descending
initiative with lower index tie-breaking; living actors act once per round; targets in
explicit order or ascending index for all-enemies; status entries in insertion order;
plans applied in target order; costs and author-declared lists in authored order;
rewards/consequences in encounter declaration order; progression in participant index
order with duplicate character identities deduplicated. No unordered-container iteration
determines semantics.

## 23. Engine-owned RNG and draw semantics

Each battle creates its own `sim::Simulation` with a named `battle` stream seeded from
`BattleOptions.seed`; action roll bounds (`roll_bound > 0`) draw through
`SimulationContext::draw_bounded` before hook resolution. Draws appear in observations when
enabled. Scripts have no RNG. Independent sessions with different seeds are isolated; the
same seed produces identical semantic outcomes and fingerprints. Stream names alone are
not claimed to prove statistical independence.

## 24. Trace on/off semantics and bounded observations

Observations (`battle.entry`, `battle.participant`, action/status/movement/outcome/draw
events) are canonically ordered and bounded by trace limits. Semantic state and
deterministic fingerprint are identical with tracing on or off; tests confirm trace
invariance and the budget tool prints `trace_invariance=1`. Untraced runs emit no trace
event payloads. Allocator/safepoint counters can vary and are absent from the hashed
headless reference line; deterministic hook calls, compiled bytes, semantic fingerprint
and output values remain stable.

## 25. Simulation/presentation separation and provider invariance

Presentation remains a replaceable seam. Campaign maps battle observations through
`evaluate_battle_presentation` into presentation observations and
`map_battle_presentation_observation` (signal token is the battle observation kind; entity
state fields are canonical `kind:key=value`). Evaluating presentation never mutates
battle state or consumes RNG. Tests compare fingerprints and outcomes using the M7
`HeadlessRecordingProvider`, verify signal grammar validation, and confirm provider
invariance.

## 26. Participant identity, lifecycle, teams and controllers

Participants receive stable session handles backed by EnTT entities with monotonic index
and slot data, character identity, team token, controller policy (`manual` or `enemy`),
alive/defeated state and native position. Handles are validated for ownership and staleness
across calls. Defeat follows declared attribute `defeat true` at minimum; dead participants
do not act or become valid living targets according to affiliation rules.

## 27. Attributes, bounds and defeat

Profile attributes declare inclusive `[minimum, maximum]`, initial value, optional defeat
flag and optional progression flag. Character attribute entries override profile defaults
and are validated within declared bounds during initialization. Native mutation uses
checked `int64` arithmetic (`core::checked_add_i64`), clamps to declared bounds, and marks
defeat when a defeat-flagged attribute reaches minimum. Derived values are base plus
native status/equipment modifiers plus validated `attribute_final` deltas.

## 28. Resources, costs, eligibility and skipped turns

Actions declare ordered nonnegative attribute costs (at least one required by authored
syntax). Submission validates controller ownership, loadout membership, target mode and
affiliation, affordability with overflow checks and `action_eligible`. Resource deduction
occurs during resolution. Manual fallback selects the first affordable loadout action; if
none is affordable, the turn resets and emits `battle.action_skipped` without failing the
battle. Enemy participants are driven only by provider decisions.

## 29. ATB scheduling

`atb` scheduling accumulates readiness per living participant each tick using the
`schedule_gain` hook (initialized with `initialize`), comparing against authored
`ready_threshold` and retaining `ready_reset` after action resolution. Initial readiness
is authored. At threshold, an actor becomes ready; ties resolve by participant index.
Readiness resets on action completion or skipped turn; dead participants do not
accumulate readiness.

## 30. Round scheduling

`round` scheduling computes initiative once per round from living actors using
`schedule_gain`/authored readiness threshold; participants act exactly once per round in
descending initiative with lower participant index tie-breaking. A round advances after all
eligible living actors act, with round count reported. `battle_civic_slice` completes in
two rounds in the reference run.

## 31. Readiness, initiative and gain hooks

Both scheduling modes route per-actor gain through `initialize` at creation and
`schedule_gain` per tick/round, receiving actor values/indexes, tick and round. Output is
validated as a positive integer. Hooks can therefore change speed/initiative policy
without native edits; scheduling algorithms themselves remain native primitives. The
civic and CT profiles return materially different formulas.

## 32. Action resolution and attribute deltas

For each resolved action the engine draws the authored roll (if configured), gathers hook
inputs, calls `resolve_action` for each target, adds native base deltas, validates dense
`[attribute-index, delta, ...]` pairs within configured limits, then applies checked
clamped mutations. Action status application follows target resolution; status effects
and equipment modifiers are included in derived calculations where the profile exposes
them. Tests cover damage, healing, multi-target resolution and partial status application.

## 33. Target selection and target modes

Actions declare target mode `enemy`, `ally`, `self` or `all_enemies`. Submission validates
explicit target affiliation/aliveness; `select_targets` receives the candidate list and
returns exactly one eligible candidate index for single-target selection; all-enemies
resolves in ascending participant order. Invalid indices, empty candidates and affiliation
violations are structured refusals. Tests cover multi-target volleys and target
eligibility.

## 34. Actions and loadouts

Profiles declare ordered actions with target modes, ordered costs, optional status
application, optional movement request and base deltas; characters declare loadout lists
and all referenced actions must exist in the profile. Submission/equipment helpers validate
loadout membership and capacity. Tests exercise strike/lunge/mend/venom/guard and
debate/rally/sabotage/shieldwall/reposition, action skipping, rejection of actions not in
the loadout and enemy selection by index.

## 35. Equipment and loadouts

Profiles declare equipment with slot names and ordered attribute bonuses; characters
declare starting equipment, allowed equipment slots and tags. `equip` validates target
participant, equipment identity, allowed slot, slot compatibility and unlinking of any
existing item in that slot; attribute bonus recomputation checks overflow before commit and
rolls back atomically on overflow. Profiles choose authored slot counts (CT-style three
slots vs civic two-slot badge/sash model).

## 36. Movement and positioning

Participants carry logical battle-plane positions. The `movement_policy` hook receives the
requested delta, actor/target fields and positions, returns an approved `[dx, dy]` or an
empty list to refuse movement; native code validates bounds/coordinate range and applies
movement only after policy approval. `request_move` is a host command subject to policy
and session state. No continuous physics or spatial collision grid is claimed for M8.

## 37. Status effects, stacking and timing

Authored statuses declare duration, stacking policy (`refresh`, `stack`, `replace`),
action-prevention and ordered periodic/modifier effects. Native status bookkeeping applies
statuses to targets, enforces the per-participant status engineering limit while allowing
dynamic growth, processes `status_process` each relevant tick for periodic attribute
deltas, decrements durations, expires entries and emits status-changed observations in
insertion order. Tests cover poison/guard/stun and civic doubt/fortified/awe plus 16 active
status growth.

## 38. Enemy decision policies

Enemy-controlled participants are driven only by the provider via `enemy_decision`, which
receives action names/count and living opponent candidate list plus actor context and
returns `[action_index, target_index]` validated against loadout membership, cost
affordability and target affiliation before the engine resolves the action. Manual
participants require explicit/staged submissions. An invalid enemy decision produces a
structured error and failed session state; no hardcoded AI exists.

## 39. Terminal outcomes and victory evaluation

Profiles declare named outcomes with boolean terminal declarations (`true` terminal,
`false` non-terminal); `continue` is reserved. After action/tick mutation, native victory
logic invokes `victory_evaluate` with alive counts and declared outcome names; the returned
token is validated. A terminal outcome marks the session resolved, records the outcome,
invalidates pending actions and computes rewards/consequences. Engine-native defeat checks
and encounter-state participation rules remain native; profiles own outcome policy.

## 40. Rewards and campaign consequence selection

Encounter declarations list ordered rewards (campaign counter identity, base amount,
optional progress flag) and consequences (campaign flag identity / effect declarations).
`reward_calculate` returns one nonnegative integer per reward in declaration order;
`campaign_consequence` returns one 0/1 flag selection per consequence. Results are validated
against resolved `CampaignCounterDefinition`/`CampaignFlagDefinition` and reported in
canonical order. Tests verify CT xp/gold and civic standing rewards, including calculation
hooks and overrides.

## 41. Progression and levelling

Profiles declare `progression_xp_per_level` and `progression_attribute`; progress-flagged
rewards for living `player_team` participants update the authored progression attribute
per character, deduplicating repeated character identities, and compute level from
experience threshold with checked arithmetic. Handover test with authored threshold 5 and
xp 10 produces level 3 and reports reward total 10. Only this profile-defined linear
progression policy is implemented; arbitrary advancement trees are deferred.

## 42. Persistent battle campaign state and duplicate application

`BattleCampaignState` stores campaign counters, flags, progression and applied outcome
tokens persistently across campaign sessions. `apply_battle_outcome(resolved, outcome,
state)` validates provider/encounter/outcome references, counter/flag declarations,
arithmetic bounds and progression before mutating; duplicate outcome tokens are refused
without mutation. Tests verify state application, duplicate refusal and duplicate
consequence handling.

## 43. Campaign/field handover lifecycle

`CampaignSession` provides `begin_battle_handover`, `finish_battle_handover`,
`cancel_battle_handover`, `apply_battle_outcome`, `battle_handover_active`,
`battle_handover`, `battle_campaign_state` and `evaluate_battle_presentation`. Starting a
handover suspends field execution while leaving the field world intact; finishing validates
the resolved outcome, applies state and clears the handover; cancel clears suspension.
Finishing without an active handover is refused (`campaign.no_battle_handover`).

## 44. Campaign suspension and refusal rules

While a battle handover is active, campaign input submission, tick advancement, field
commands, snapshot and restore are refused with `campaign.battle_active`. This prevents
field simulation from racing authoritative battle state or silently dropping active battle
state from snapshots. Field world state remains allocated and resumes after handover
finish/cancel. Snapshot/restore of active battle state is intentionally unsupported and
explicitly refused, not approximated.

## 45. Presentation integration

`evaluate_battle_presentation` validates battle observations and maps them through the M7
presentation seam into `PresentationObservation` values; `map_battle_presentation_observation`
requires valid signal token grammar and preserves observation kind, sequence fields and
canonical `kind:key=value` entity state. Presentation providers receive mapped observations
and may transform logical presentation, but simulation state, ordering, outcome and RNG are
unchanged. Tests confirm mapping, grammar refusal and provider invariance.

## 46. Headless battle mode

`gorgon-ritcher-headless` supports `--campaign-root`, `--campaign-id`, `--battle-provider`,
`--battle-encounter`, optional `--seed`, `--battle-ticks`, `--grant` and `--dump-trace`.
It resolves authored content, stages the first affordable action for alive manual
participants, prints initial observations (`battle.entry`, `battle.participant`) and
per-tick state/observations/outcome/fingerprint, and exits 3 if ticks remain active after
the tick budget. The `battle_result` line prints deterministic fields only (lifecycle,
ticks, round, participants, hook calls, compiled bytes, semantic fingerprint).

## 47. Authored CT-compatible profile slice

`campaigns/battle_ct_slice` is independently authored content packaging an ATB profile
with hp/mp/attack/defense/speed/level attributes, poison/guard/stun statuses,
strike/lunge/mend/venom/guard actions, sword/vest/charm equipment across three slots,
hero/healer/imp characters, skirmish encounter, xp progress 10 + gold 5 rewards and
cleared consequence. Script implements deterministic CT-style damage, poison, guard, AI,
movement, rewards and outcome policy. Reference run completes at tick 29 with token
`bt-7-6735d8eba011dd77`, outcome `victory`.

## 48. Authored civic profile slice

`campaigns/battle_civic_slice` is independently authored round-scheduled content using
vitality/focus/resolve/wit/poise/rank, doubt/fortified/awe statuses,
debate/rally/sabotage/shieldwall/reposition actions, ledger/badge/sash equipment,
speaker/clerk/advocate/heckler characters, council encounter, membership standing base 60
reward and motion consequence, with `passed`/`walkout` outcomes. Reference run completes
in 5 ticks / round 2 with token `bt-7-fddbdedc417b258b`, outcome `passed`, reward 63.

## 49. Profile comparison and material differences

The profiles differ in scheduling primitive (per-tick ATB threshold vs round initiative),
domain attribute/resource vocabulary, action/status/equipment composition, character and
encounter counts, target/effect scripts, outcome vocabulary, reward model (progress xp +
gold vs standing) and progression policy. Both use the same engine, provider contract,
hook runtime and campaign integration without recompilation. This demonstrates meaningful
rule replacement rather than renaming one hardcoded ruleset.

## 50. Authored edits without recompilation

CTest `ct_m7`-style battle check and `test_m8_battle` copy the CT package, change
scheduling to `round`, give strike a poison status, adjust hero hp/mp, add a multi-target
volley action to hero loadout, change strike script damage, and verify observable output
changes with the same executable. Script edits are reloaded on next run; no C++ rebuild.
Typed replacement test additionally changes reward base through package replacement.

## 51. Focused capability and positive tests

`ct_m8_test_battle` covers lifecycle/ownership, actions/equipment/movement/statuses/CT
rewards, round scheduling/civic status/outcomes, campaign outcome/handover/duplicate/
levelling, typed replacement/no-rebuild/multi-target/denied RNG, 64 participants/pending,
and presentation invariance. `tests/m8_demo_check.cmake` verifies both reference hashes,
key output needles and the edited-script changed-output check across all configurations.

## 52. Negative and error tests

Negative tests cover missing/invalid host API version, denied/missing `rules.hook` grant,
malformed authored definitions/duplicate identities/missing references, missing hook
functions, invalid script outputs, arithmetic overflow rollback, invalid targets/loadout/
costs, enemy failure, hook/status/participant/pending/trace resource exhaustion, authored
party active-limit violation, stale/foreign handles, inactive session operations, denied
`host.random`, duplicate outcome application, finish without handover and snapshot refusal
during handover. Structured categories/codes are asserted.

## 53. Dynamic capacity growth and 64-participant test

Storage uses standard dynamic containers; no fixed CT-sized arrays define gameplay
capacity. A copied authored package declares 64 participants and `party_max_active 64`,
creating 64 entities and accepting 64 pending actions in one tick; budget tool reports
`participants=64 pending=64 encounter_participants=64`. This exceeds CT-profile party and
encounter sizes without native changes. The authored party limit is also enforced negative
test (`party_max_active 1` rejects a two-member party with `battle.party_limit_exceeded`).

## 54. Status growth and 16-active-status test

A copied authored package defines 16 distinct statuses/actions with 64-turn durations and
applies them to one participant; the engine holds 16 active statuses, emits 16
status-changed observations and processes them under hook/status limits
(`status_limit=64`). Growth beyond fixed small arrays is demonstrated; engineering limit
64 is enforced with structured resource error tested separately.

## 55. Session isolation and repeated determinism

Each session owns its EnTT registry, script runtime and RNG stream. Repeated CT and civic
runs with the same seed produce identical semantic outputs, outcomes and fingerprints;
different seeds change tokens/draws. M8 tests create separate sessions and verify no state
or RNG contamination; trace on/off and presentation provider changes leave battle
fingerprints invariant. Seven existing M2–M7 reproducibility tests pass unchanged.

## 56. Exact headless execution commands

CT-compatible slice (run from repository root, exit 0):

```sh
build/dev-debug/bin/gorgon-ritcher-headless \
  --campaign-root campaigns/battle_ct_slice \
  --campaign-id battle.ct:campaign.definition/skirmish \
  --battle-provider battle.ct:battle.profile/ct_compat \
  --battle-encounter battle.ct:battle.encounter/skirmish \
  --seed 7 --battle-ticks 30 \
  --grant battle.ct:script.definition/rules=rules.hook
```

Civic slice (run from repository root, exit 0):

```sh
build/dev-debug/bin/gorgon-ritcher-headless \
  --campaign-root campaigns/battle_civic_slice \
  --campaign-id battle.civic:campaign.definition/council \
  --battle-provider battle.civic:battle.profile/civic_round \
  --battle-encounter battle.civic:battle.encounter/council \
  --seed 7 --battle-ticks 20 \
  --grant battle.civic:script.definition/rules=rules.hook
```

Buffer growth observations: `build/dev-debug/bin/ct_m8_budget`.

## 57. M8 reference-output hashes

Deterministic SHA-256 of complete stdout from the commands above (identical in Debug,
Release, ASan+UBSan and clean pinned offline Release):

- CT: `a4dec23b958405a1eca92039a4208093f372a20de71c6e57f0c84b02ed8a45de`
- Civic: `f5b360b3a836c91f7ce76343b2b2bd8e6b766e6b691b20fbc6dd5a2013c8495f`

The `battle_result` line intentionally omits nondeterministic VM allocator/safepoint
counters so the hashed output is stable; deterministic hook call counts, compiled bytes
and semantic fingerprints remain present.

## 58. Existing M2–M7 reference-output hash comparison

All seven M2–M7 reproducibility CTest checks run unchanged and pass in all four
configurations. Their recorded reference hashes were not modified. M8 test updates to M5/
M6 host-API expectations change only expected host API version (4) and capability mask
(`2047`), not historical reference output or hashes.

## 59. Debug, Release and sanitizer test results

Full CTest passes 37/37 in Debug, 37/37 in Release and 37/37 in Debug ASan+UBSan
(`ASAN_OPTIONS=detect_leaks=0`, `-fno-sanitize-recover=all`). Includes all focused M8 tests,
reference checks, boundary/dependency/non-goal checks and M2–M7 tests. M8 reference hashes
match across configurations.

## 60. Sanitizer and build verification

ASan+UBSan build compiles all first-party targets with
`-fsanitize=address,undefined -fno-sanitize-recover=all`; the full ASan CTest suite passes
with leak detection disabled on macOS. No sanitizer report was observed in the verified
run. Platform verification is Apple Silicon macOS with Apple Clang only.

## 61. Actual sanitizer coverage and disabled checks

Measured from `build/dev-asan/compile_commands.json`: **55/55 first-party translation units
are instrumented** (content model/IO 11, simulation 7, scripting 2, presentation 2,
app/platform/core/campaign/field/battle 1 each, tests 25, tools 4). **0/187 third-party
translation units** are instrumented; SDL3, EnTT and Luau are built without sanitizer
flags. AddressSanitizer and UndefinedBehaviorSanitizer flags are present in the Ninja
build; `-fno-sanitize-recover=all` is set. LeakSanitizer/leak detection is disabled in
the reported macOS run (`ASAN_OPTIONS=detect_leaks=0`), so leak freedom is not claimed.

## 62. Clean pinned offline verification

A clean build directory (`/tmp/ct-m8-pinned-offline`) configured with
`CT_DEPENDENCY_MODE=PINNED -DCT_ALLOW_DEPENDENCY_DOWNLOAD=OFF` and local `.deps` sources
builds Release and passes CTest 37/37 with identical M8 reference hashes. No network
acquisition occurs in this mode.

## 63. Doxygen and clang-format compliance

Doxygen target `ct_docs` completes with zero warnings after complete documentation of new
public battle/content/scripting APIs and internal-constructor guards. `ct_format_check`
reports all 97 first-party files conform to `.clang-format`; the parser-local helper avoids
include-order dependence. No milestone, requirement or ADR metadata appears in C++ doc
comments.

## 64. Research-integrity, regression and ROM synthetic results

Research baseline validator passes 605 checks; research-integrity regression tests pass 121
tests; ROM synthetic suite passes 34 tests. Frozen research records, accepted baseline and
ADR documents were not modified. M8 decision/completion records are engineering records.

## 65. Boundary, non-goal and whitespace checks

CTest boundary checks pass with `battle` added as an allowed include area and campaign/
tool/test allowlists extended for battle headers; dependency-direction and non-goal checks
pass. `git diff --check` reports no whitespace errors; no CT identifiers, SNES maps,
upstream reconstructed code, nativeshvc, editor or distribution services were introduced.
C++ formatting check covers new first-party sources.

## 66. Resource-budget, capacity and growth measurements

Final `ct_m8_budget` Debug observation:

- CT: participants=4, ticks=29, actions_resolved=8, hook_invocations=1734, host_calls=0,
  safepoints≈54980, vm_bytes=523184, vm_peak_bytes≈590720, compiled_bytes=2875,
  observations=66, semantic_bytes=5987, untraced_events=0, traced_events=225,
  traced_bytes=17060, trace_invariance=1, rng_streams=1, fingerprint
  `1E1739BA58F26187`.
- Civic: participants=5, ticks=5, actions_resolved=5, hook_invocations=425, host_calls=0,
  safepoints=14798, vm_bytes=525232, vm_peak_bytes=557976, compiled_bytes=2681,
  observations=49, semantic_bytes=5925, untraced_events=0, traced_events=71,
  traced_bytes=5939, trace_invariance=1, rng_streams=1, fingerprint
  `5118D5A07BE10A5E`.
- Capacity growth: participants=64, pending=64, hook_invocations=1344, safepoints≈44297,
  vm_bytes=553880, vm_peak_bytes=586624, encounter_participants=64.
- Status growth: participants=2, active_statuses=16, status_changed_events=16,
  status_limit=64, hook_invocations=3935, safepoints≈124197.
- Reported limits: participants=256, statuses=64, actions=128, attributes=128, pending=256,
  ticks=10000, hook_calls_per_tick=100000, deltas_per_hook_output=256, rule_hook_calls=50000.

Safepoint counts and current/peak VM bytes vary slightly between runs due Luau instrumentation
and GC; semantic fields and hook invocation counts are deterministic. Measurements are
empirical observations on one machine, not acceptance thresholds or guarantees.

## 67. Authored, profile, engineering and representation limits

The decision record separates authored gameplay-policy limits (party active limit,
attribute ranges, costs, statuses, content declarations, scheduling parameters), original
CT-profile choices encoded only as profile data (ATB readiness, party 3, three slots), and
engineering safety limits (`BattleLimits`/`RuleHookLimits`/reused VM budgets) with structured
`resource_exhausted` diagnostics, from representation/dependency limits (`int64` checked
arithmetic, bounded logical coordinates, exact-integer Luau boundary around ±2^53, EnTT
entity width, host value/string caps). No CT hardcoded capacity exists in native services,
and no claim of original capacity equivalence is made.

## 68. Outstanding limitations, risks and verification scope

Implemented scope is a deterministic logical battle slice, not a complete gameplay or
original-game implementation: snapshot/restore of active battle state is refused at the
campaign boundary; partial mutation on late resolution failures is retained by contract;
arbitrary new effect languages, scheduling algorithms beyond native ATB/round, inventory/
quest craft systems and persistence/migration are deferred; reward/progression is limited
to declared per-encounter rewards and one linear XP-per-level policy; presentation mapping
is a logical observation adapter without a final renderer/audio backend; only Apple Silicon
macOS was verified; third-party translation units are not sanitizer-instrumented and leak
detection is disabled. Statistical RNG quality, original-game fidelity and capacity parity
are not claimed. Risks: future gameplay mechanics may require new native services; hooks
have bounded but nontrivial VM cost; trusted authored scripts remain trusted code within
their capability-free sandbox and resource limits.

## 69. Scope compliance

M8 implements only the authorized battle simulation, replaceable gameplay rules, tests,
measurements and reports. It reuses existing content/resolution/composition, scripting
host boundary, presentation seam and campaign lifecycle; preserves five-layer separation;
adds no CT-specific native branch, final universal rules API, backend, persistence,
converter, editor or original-game data; preserves M1–M7 acceptance; leaves M9–M13 and R7
unauthorized; and stops after M8 pending owner acceptance.

## 70. Local commits and clean working-tree status

- `6479d7a` — formal M7 acceptance and M8 authorization (pre-existing, not amended).
- `bc9cb8d` — R6-DEC-015 resolution and decision record.
- `5527779` — typed battle profile content and authored ingestion.
- `d7fa824` — host API v4 pure Luau rule-hook runtime.
- `e73d0bd` — generic EnTT battle simulation and gameplay systems.
- `8e23965` — campaign/field/presentation/headless integration.
- `509aede` — two authored battle profile slices.
- `933016a` — battle tests, budget tool and reproducibility checks.
- Final documentation commit — README status and M8 completion report (this file).

No push, amend, rebase or history rewrite was done. Verification was rerun after the last
code change; the working tree is clean after the documentation commit.

## 71. Fourteen-gameplay-area coverage matrix

| # | Gameplay area | Implemented native behavior | Provider responsibility | Authored extension path | Tests / evidence | Limitations |
|---|---|---|---|---|---|---|
| 1 | Scheduling, turn order and tick lifecycle | ATB readiness accumulation/threshold/reset; round initiative once per round, living actors once, index tie-breaks; deterministic tick loop | Scheduling policy choice, gain/initialization formulas, threshold/reset values | Profile `scheduling`/thresholds + `schedule_gain`/`initialize` hooks | CT ATB and civic round reference runs; scheduler tests; headless/budget | Only native ATB/round primitives; custom algorithms need new native service |
| 2 | Action eligibility, resources and costs | Ownership/loadout/affordability/overflow validation; ordered cost deduction; manual skip observation; enemy eligibility checks | `action_eligible` policy; cost/action declarations | Actions/costs/loadouts + eligibility hook | Eligibility/cost refusal, skip tests, both profiles | No cooldown/charge resource subclass beyond attributes |
| 3 | Target selection and multi-target resolution | Affiliation/aliveness validation; modes enemy/ally/self/all_enemies; ordered target expansion | `select_targets` candidate choice | Target mode + hook | Invalid target refusal, multi-target volley test | No spatial area-of-effect geometry or line-of-sight |
| 4 | Attributes, damage, healing and derived values | Bounded `int64` checked arithmetic, declared ranges/clamping, defeat flag, native base deltas + modifier resolution | `attribute_final` and `resolve_action` formulas | Attribute declarations, character values, action base deltas, scripts | Damage/healing tests, CT/civic scripts, overflow tests | No arbitrary effect DSL; formulas limited to flat delta pairs per hook output |
| 5 | Statuses and periodic effects | Authored stacking (`refresh`/`stack`/`replace`), duration expiry, insertion ordering, status limit, action prevention, periodic processing | `status_process` deltas; status declarations | Status blocks and action status application | Poison/guard/stun, civic statuses, 16-status growth, limit test | No arbitrary trigger scripts beyond hook catalog; status list bounded at 64 |
| 6 | Equipment and loadouts | Slot validation, ordered bonuses, starting equipment, atomic rollback on overflow, loadout membership | Stat/loadout policy via profile effects and hooks | Equipment/character declarations + replacement | Equip/overflow tests; CT/civic equipment data | Fixed equipment slots per profile; no inventory economy |
| 7 | Party composition, teams and controller policy | Encounter participant entities, team/controller tags, authored `party_max_active` enforcement, handle ownership | Team names/encounter composition/controller assignments | Character/encounter declarations and profile party limit | 64-participant growth, party-limit refusal, ownership tests | No mid-battle party swap/bench mechanics |
| 8 | Actions, abilities and enemy decisions | Loadout execution, pending-action ownership, precomputed plans, provider-driven enemy choice, manual skip | `enemy_decision` and action effect scripts | Action/character scripts and loadouts | Action chain tests, enemy choice/failure, edited volley | Enemy decision chooses one loadout action/target; no multi-step AI plans |
| 9 | Movement and positioning | Logical coordinate storage, policy-approved deltas, coordinate bounds, `request_move` command | `movement_policy` allowance/refusal | Positions + hook formula | Movement allow/refuse tests | No collision grid/physics or continuous spatial simulation |
| 10 | Victory, defeat and terminal outcomes | Native defeat/terminal checks, victory hook call, outcome validation, pending-action invalidation | `victory_evaluate` outcome token; declared outcomes | Outcome declarations + hook | CT victory/defeat, civic passed/walkout, failure tests | Outcome list bounded; no multi-phase battle transformation |
| 11 | Rewards and campaign consequences | Ordered reward/consequence validation, amount/flag checks, outcome state application, duplicate refusal | `reward_calculate`, `campaign_consequence` | Encounter reward/consequence declarations + scripts | CT xp/gold, civic standing, replacement reward 77, duplicate tests | Flat per-outcome counter/flag rewards only |
| 12 | Progression and levelling | Progress-flagged rewards applied to living `player_team`, deduplicated character progression, linear XP threshold level calculation | Progression attribute/threshold selection and reward policy | Profile progression fields + reward scripts | Handover test level 3 with threshold 5/xp 10 | Only one linear XP-per-level policy; no skill trees/inventory rewards |
| 13 | Campaign integration, persistence and consequences | Persistent `BattleCampaignState`, handover begin/finish/cancel, field suspension and snapshot refusal, state validation | Outcome/reward/flag policy | Campaign/content references and consequence declarations | Handover, duplicate apply, finish-without-handover, snapshot refusal tests | No save-file serialization/migration (M9 deferred); active-battle snapshot unsupported |
| 14 | Determinism, RNG, tracing and presentation | Isolated `battle` RNG stream, canonical ordering, bounded observations, semantic fingerprints, presentation observation mapping | Pure hook outputs; no RNG or host access | Scripts/profile content + presentation provider seam | Trace on/off, provider invariance, repeated runs, reference hashes, denied `host.random` | Logical/synthetic verification only; no pixel/audio fidelity or cross-platform claim |
