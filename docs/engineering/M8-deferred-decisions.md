# M8 Deferred Decision Resolution: Gameplay Rules Provider and Budgets

This record resolves `R6-DEC-015` within the authorized M8 scope. It defines the initial
replaceable gameplay-rules provider contract, the native-versus-Luau responsibility split,
the supported rule-hook catalog, mutation and failure contracts, capacity-policy
distinctions, and initial resource-budget calibration. These are concrete M8
implementation contracts, not a final universal rules API or a permanent native-versus-Luau
split.

## R6-DEC-015 — Rules-provider interfaces, native/Luau boundary, hook catalog, capacities and budgets

**Decision (M8-local):** a rules provider is an immutable resolved `battle.profile` content
definition selected explicitly by typed identity. It binds one capability-mediated Luau
rule script (`script.definition`) through host API version 4 capability `rules.hook`,
declares provider identity/version/tag, scheduling policy, active-party limit, progression
policy, terminal outcomes, typed local attributes/statuses/actions/equipment/characters/
encounters, and exactly one function binding for each hook in the supported catalog.

### Initial rules-provider contract

A provider profile is identified by a namespaced `content.battle.profile` identity and
carries:

- `provider_version` (positive integer, authored as `version`), `provider_tag` (authored as
  `provider`), and a bound `script` reference.
- Native scheduling policy (`atb` or `round`), readiness threshold, readiness reset,
  initial readiness, authored `party_max_active`, progression policy
  (`progression_xp_per_level`, `progression_attribute`), and `player_team` token.
- Declared terminal outcomes (`outcome <token> true|false`); `continue` is reserved.
- Declared attributes with identity, label, inclusive `int64` range `[minimum, maximum]`,
  initial value, optional defeat-at-minimum flag, and optional progression use.
- Declared statuses with identity, duration, stacking policy (`refresh`, `stack`,
  `replace`), prevents-action flag and optional periodic or modifier effects.
- Declared actions with identity, target mode (`enemy`, `ally`, `self`, `all_enemies`),
  ordered nonnegative resource costs, optional status application with duration, optional
  deterministic bounded roll, optional movement request and ordered base deltas.
- Declared equipment with slot and ordered attribute bonuses; characters with ordered
  attribute values, actions, starting equipment, allowed equipment slots and tags;
  encounters with ordered participants, rewards and campaign-flag consequences.
- Bindings for all twelve supported hooks.

Activation is `BattleSession::create`: it requires the resolved profile and encounter to
exist, validates the encounter, party limit, character/attribute references and script
bindings, creates the host-managed rule runtime with trusted capability grants, verifies
each bound hook function exists, initializes native components, and only then yields an
active session. Provider identity, version, tag and encounter identity are reported in
semantic output. No C++ provider registration table or hardcoded provider switch exists.

Compatibility is explicit: a session records the resolved profile identity/version/tag;
outcome application validates provider and encounter identity against the same immutable
resolved content. There is no cross-version implicit dialogue; future compatibility policy
is deferred. Host API compatibility preserves versions 1, 2 and 3; version 4 adds only
capability `rules.hook` (bit 10) and the pure hook VM. A script declaring `rules.hook`
requires host API version 4, must declare the capability, and must receive an explicit
trusted grant for that script identity. Missing capability, missing grant, unsupported
host API, compile/load failure and missing bound functions are rejected before activation.

### Native engine responsibilities

The native battle module (`ct::battle`) owns engine invariants and validated mutation:

- Session ownership, EnTT registry/entity lifecycle, foreign/stale handle rejection, and
  mapping stable participant slots/indices to runtime entity handles.
- Component lifetime and canonical ordering: native typed components for tag/lifecycle,
  position, attributes, statuses, equipment, loadout, readiness/pending action and battle
  state; `BattleSession` owns one `sim::Simulation` with an isolated `battle` RNG stream.
- Deterministic tick loop, scheduling (ATB accumulation/threshold/reset and round
  initiative/once-per-round with stable index tie-breaking), pending-action ownership and
  fixpoint validation, action cost validation, target affiliation/eligibility checks,
  action plan precomputation, status duration/stacking bookkeeping, movement bounds,
  participant defeat rules, victory hook dispatch, outcome tokenization, pending-action
  invalidation on completion, and conversion to persistent campaign state.
- All arithmetic bounds/overflow checks, attribute range clamping, equipment/status
  modifier sums, derived-attribute summation, delta index/density validation, and mutation
  of native components.
- Resource enforcement: session limits, partition/party limit, hook-call-per-tick limit,
  hook VM execution/memory/invocation limits, dedicated delta count, status/action/attribute
  capacities, tick cap, and trace bound. Unsupported snapshot of active battle state is
  refused at campaign boundary rather than silently omitting state.
- Structured diagnostics and optional bounded tracing/observations; no whole-world snapshot
  is created per tick, and tracing does not alter semantic behavior or consume RNG.

### Authored declarative responsibilities

Authored profile content supplies the type-safe domain model and policy parameters:
attribute/resource definitions and character values, status and action definitions,
equipment, character loadouts, encounter composition, reward/consequence declarations,
scheduling policy selection and thresholds, authored party active limit, progression
threshold/attribute, allowed outcomes, and bindings from hook names to provider script
functions. Normal attribute/resource additions, actions, statuses, equipment, encounters
and scheduling policy changes require authored content changes only, not C++ edits.

### Capability-mediated Luau responsibilities

The bound rule script executes in the host-managed pure hook VM. It receives only typed,
bounded flat input tables (integers, booleans, bounded strings and integer lists) and
returns one typed bounded value. It has no host table, EnTT registry, native pointers,
filesystem/OS access, native graphics/audio handles, native function invocation or RNG.
Only pure computations and policy decisions are delegated to Luau: derived attribute
adjustment (`attribute_final`), eligibility (`action_eligible`), target ordering/selection
(`select_targets`), readiness/initiative gain (`schedule_gain`), action effect calculation
(`resolve_action`), periodic status mutation (`status_process`), movement allowance
(`movement_policy`), enemy action/target choice (`enemy_decision`), terminal outcome
choice (`victory_evaluate`), reward amount calculation (`reward_calculate`), consequence
selection (`campaign_consequence`) and initialization readiness adjustment (`initialize`).
The script cannot mutate state directly; it returns approved values that native code
validates and applies. Engine-owned invariants are not delegated to scripts.

### Supported rule-hook catalog and input/output contracts

All twelve hooks are required exactly once in each profile:

| Hook | Typed inputs (beyond common team/index fields) | Validated output |
|---|---|---|
| `initialize` | actor attributes/indexes, tick, round | integer readiness adjustment |
| `attribute_final` | `attribute`, base value, actor/team, tick, round, status/equipment context | integer derived delta |
| `action_eligible` | `action`, actor fields/attributes, tick, round | boolean |
| `select_targets` | `action`, mode, candidate integer list, actor/team, tick | exactly one eligible candidate index |
| `schedule_gain` | actor fields/attributes, tick, round | positive integer gain/initiative |
| `resolve_action` | `action`, actor/target fields, positions, roll, status count, actor/target attributes and indexes | dense flat `[attribute-index, delta, ...]` pairs within configured bound |
| `status_process` | `status`, actor attributes/indexes, duration, tick, round | dense flat attribute delta pairs |
| `movement_policy` | `dx`, `dy`, actor/team/positions, tick, round | `[dx, dy]` or empty refusal list |
| `enemy_decision` | action names/count, living opponent candidate list, actor attributes/indexes, tick, round | `[action-index, target-index]` validated against loadout/affiliation/cost |
| `victory_evaluate` | alive counts/team fields, tick, round, outcome names | string outcome token (`continue` or declared outcome) |
| `reward_calculate` | outcome, reward count/names/base amounts, team fields, tick, round | one nonnegative integer per encounter reward |
| `campaign_consequence` | outcome, consequence count, calculated rewards, team fields, tick, round | one 0/1 integer per consequence |

Field names follow a stable convention: actor attribute values `a_<token>` and indexes
`i_<token>`; target values `t_<token>` and indexes `t_i_<token>`; action/reward/consequence
names use declared local tokens. Input fields, integer-list length, string bytes, invocation
count, per-call and total safepoints, VM memory and allocation are bounded; output type,
integer exactness, density, size, index range and semantic validity are checked before
mutation. Hook failures are returned as structured `script.*` or `battle.*` diagnostics.

### Mutation authority, ordering, RNG ownership and failure behavior

Native code is the only mutation authority. Actions are validated at submission for owner
identity, loadout membership, controller policy, eligibility, resource availability, cost
bounds and target validity; preconditions are checked without mutation. During resolution
the engine computes all per-target hook outputs, base deltas and movement decisions before
applying mutations; late failures (for example a native arithmetic bound or overflow while
applying a later effect) can leave already-applied tick mutations in place. No transaction
rollback is claimed. Enemy decision failure marks the session failed; manual/staged action
resolution errors return status and retain the documented partial-mutation boundary.
Duplicate battle-outcome application is refused before mutation; `apply_battle_outcome`
validates references, bounds and progression before committing campaign state.

Deterministic order is: participant index order for initialization and canonical state
views; ATB readiness ties resolved by first participant index and round initiative ties by
first participant index; targets in explicit single-target order or ascending participant
index for `all_enemies`; status entries in insertion order; action plans in target order;
costs in authored order; rewards/consequences in encounter declaration order; outcome
progression in participant index order with duplicate character identities deduplicated.
Native scheduling and engine-owned RNG draw order are authoritative.

The engine owns all gameplay RNG. Each battle owns a separate `sim::Simulation` with one
named stream `battle` seeded from `BattleOptions.seed`; action rolls use
`SimulationContext::draw_bounded` before hook resolution and are recorded as observations
when tracing/observation is enabled. Scripts have no RNG global (`math.random`,
`randomseed`, `noise` removed) and no host RNG call. Different seeds change battle tokens
and rolls without perturbing other sessions; trace enablement and presentation evaluation
do not draw authoritative RNG. Statistical independence is not claimed merely from
distinct stream names.

### Gameplay capacity policies and engineering limits

Four categories are kept distinct:

1. **Authored gameplay-policy limits:** profile `party_max_active`, attribute ranges,
   action costs, status durations/turns, encounter participant declarations, outcome count,
   action/status/equipment/character definitions and scheduling thresholds. These are
   validated authored content, not engine ceilings.
2. **Original-profile compatibility limits:** the CT-compatible authored slice chooses
   CT-like concepts (readiness, party size 3, three-slot equipment) as profile data only;
   no original-game party, participant, status, Tech/action, equipment or target capacity
   is hardcoded in native services. No claim of original capacity equivalence is made.
3. **Independently justified engineering resource limits:** bounded resource use,
   numerical/representation safety and denial-of-service protection. Current defaults are:
   `BattleLimits` max participants 256, statuses per participant 64, actions per
   participant 128, attributes per participant 128, pending actions 256, ticks 10000,
   hook calls per tick 100000, delta pairs per hook output 256; `RuleHookLimits` max hook
   invocations 50000, input fields 512, integer-list elements 512, output string bytes 256,
   plus reused M5 execution source/compiled/VM-memory and per-call/total safepoint limits.
   Exceeding a limit returns `resource_exhausted` with a specific `battle.*`/`script.*`
   code; refusal before mutation where pre-validated.
4. **Actual representation/dependency limits:** `int64` attribute/readiness values with
   checked arithmetic, bounded logical battle plane coordinates, Luau exact integer range
   (`±2^53` at the hook boundary), EnTT entity index/generation width and fixed-width
   vector/string host limits. These are representation constraints, not gameplay rules.

### Initial budget calibration evidence

Measured with `ct_m8_budget` on the verification machine (Apple Silicon macOS, Debug;
measurements are bounded empirical observations, not universal production-safe limits):

- CT-compatible slice, 4 participants, 29 ticks, 8 resolved actions: 1734 hook
  invocations, 0 host calls, 54978 safepoints, 523184 current / 588672 peak VM bytes, 2875
  compiled bytes, 66 observations, 5987 semantic bytes; untraced trace events 0 versus 225
  traced events / 17060 traced bytes; trace-on/off outcome and fingerprint equal; 1 RNG
  stream.
- Civic slice, 5 participants, 5 ticks, 5 resolved actions: 425 hook invocations, 0 host
  calls, 14798 safepoints, 525232 current / 557976 peak VM bytes, 2681 compiled bytes, 49
  observations, 5925 semantic bytes; 0 versus 71 traced events / 5939 bytes; trace-on/off
  invariant; 1 RNG stream.
- Capacity growth fixture (authored copy with 64 participants, `party_max_active 64`): 64
  participants, 64 pending actions accepted, 1344 hook invocations, 44285 safepoints,
  ~522–554 KiB current / 586624 peak VM bytes. This exceeds the original-profile party
  and encounter sizes without recompilation.
- Status growth fixture (authored copy with 16 distinct statuses): 16 concurrently active
  statuses on one participant, 16 status-changed observations, 3935 hook invocations,
  124197 safepoints, against the engineering limit of 64.
- Note: low-level safepoint counts and current VM allocation bytes vary by small amounts
  between runs due to Luau VM/allocator instrumentation; semantic outcomes, fingerprints
  and hook invocation counts are deterministic. Headless reference output therefore
  reports deterministic hook calls/compiled bytes/semantic fingerprint rather than
  allocator/GC-dependent counters.

These measurements justify retaining conservative bounded defaults and explicit
configurable limits for bounded-resource and denial-of-service protection; they do not
prove universal production safety, and host applications may tighten limits per session.

### Qualification A: author-level extensibility assessment

Supported without C++ changes: adding/changing attributes, statuses, actions, equipment,
characters, encounters, rewards, outcomes, scheduling policy choice (`atb`/`round`) and
parameters, derived attributes, eligibility, target selection, effect/damage/healing
formulas, periodic status effects, movement permission, enemy decisions, victory
conditions, reward amounts and consequence selection through authored declarations and
pure Luau hooks. Demonstrated by two materially different profiles plus an edited-profile
test that changes damage calculation, action/status behavior, attribute/resource values,
scheduling policy and uses the same executable.

Deferred or requiring additional native engine services: arbitrary new action effect
languages or multi-stage sub-actions, arbitrary new scheduling algorithms beyond the
native ATB/round primitives, general real-time/timeline spatial simulation, arbitrary
inventory/crafting/quest mechanics, native plugin loading, persistence/migration (M9),
original-game fidelity edge cases and full CT-profile compatibility (later profile work).
Arbitrary future gameplay mechanics are not claimed; new structural mechanics require
explicit new native services or a future rules-provider contract revision, with the
initial API explicitly non-final.

## References

- Completion report and verification evidence: `docs/engineering/M8-battle-gameplay-rules.md`
- Frozen baseline and accepted ADRs remain unmodified.
