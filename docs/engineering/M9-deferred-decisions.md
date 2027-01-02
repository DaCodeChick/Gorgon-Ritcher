# M9 Deferred Decision Resolution: Semantic Persistence, Compatibility and Migration

This record resolves `R6-DEC-016` within the authorized M9 scope. It defines concrete,
executable M9-local persistence contracts. It does not select a final permanent production
save format or expand M9 into original-game memory compatibility. Accepted architecture is
preserved: persistence transfers semantic state; domain owners remain authoritative for
runtime state; the engine does not preserve hardware memory layouts.

**Decision (M9-local):** implement one preliminary canonical UTF-8 text save
representation, explicit versioned compatibility evaluation, bounded declarative
migrations owned by content packages, and a same-filesystem staged publication protocol
with validated-generation recovery. The representation, limits and protocols below are M9
contracts and may evolve under future owner-authorized milestones.

## 1. Governing semantic model

- Durable state is captured and restored by existing authoritative owners:
  `Campaign::CampaignSession`, `Sim::Simulation` (clock, logical ordering, RNG streams,
  entity store, synthetic state), `Field::FieldRuntime`, `BattleCampaignState`,
  `Scripting::EventRuntime` (terminal context metadata only) and `PresentationSession`
  (reconstructed, non-authoritative).
- Persistence representations are transfer and reconstruction values. They are not a
  second campaign, simulation, entity, field, battle or content state model.
- The save never contains native object layouts, pointers, EnTT entity values, runtime
  owner tokens, restoration epochs, backend resource handles, process identifiers, raw
  Luau memory, coroutine stacks or hardware/SNES memory structures.
- Entity relationships restore through the existing `EntityStore`. Runtime handles are
  always newly issued; stale or foreign handles remain invalid after restoration.
- No universal HP/MP/inventory/equipment-slot/party-size schema is introduced. Roster and
  battle state follow the existing `BattleCampaignState`; independently authored campaign
  and package state lives in validated namespaced sections.
- Content packages remain the single authored-content registry. Migration and state-schema
  declarations are optional package metadata parsed and validated as part of
  `ct-authored-content-v1` manifests. They do not change resolved gameplay definitions,
  semantic content revisions or accepted M2–M8 reference outputs.

## 2. State classification

| State category | Owner | M9 classification |
|---|---|---|
| Campaign identity, lifecycle, stage, outcome, counters, flags, transition count, seed | `CampaignSession` | Durable semantic state; terminated refused; active/paused/completed captured |
| Roster, experience, level, equipment, applied outcome ledger, counter/flag totals | `BattleCampaignState` | Durable semantic state |
| Simulation tick, pause flag, RNG stream identities/seeds/states, entity snapshot, synthetic state, trace sequence | `Sim::Simulation` | Durable semantic state |
| Field place, leader placement/facing/steps, active actors/objects, retained persistent actors/objects | `FieldRuntime` | Durable semantic state; scene-local entities reconstructed by existing runtime |
| Field pending command, pending interaction observation, active handover | `CampaignSession` / `FieldRuntime` | Boundary-restricted; refuse capture |
| Completed/cancelled/failed/invalidated event context metadata and next context identity | `EventRuntime` | Durable diagnostic execution history; no VM threads or continuations |
| Queued/running/waiting event contexts, suspended coroutines, pending host continuations | `EventRuntime` | Explicit refusal (`campaign.execution_state_unsupported`) |
| Active battle session, pending battle actions, active battle handover | `BattleSession` / `CampaignSession` | Explicit refusal (`batch active state`/`campaign.battle_active`); completed outcome state is durable |
| Presentation locale, logical focus, show identity, reconstructed scene/UI/cue state | `PresentationSession` / `CampaignSession` | Durable settings and reconstructed frame; provider frames, GPU/audio handles and frame history are transient |
| Namespaced package state sections | `Persistence` host state owned by content package namespace | Durable versioned state with ownership, schema, retention and migration contracts |
| Trace event buffer, provider recording history, last field interaction presentation cue | Runtime diagnostics/transient | Excluded from durable save; traces are cleared by simulation restore |

## 3. Save envelope and versions

The preliminary representation is `ct-save-v1` canonical UTF-8 text. Integers are decimal
signed/unsigned 64-bit values with `std::from_chars` range checks and checked arithmetic;
strings are UTF-8 with control bytes escaped on output and rejected when malformed on
input; collections are canonically sorted where order is not semantic; duplicate
singleton fields, duplicate package records, duplicate referenced identities, duplicate
sections, unknown tags/fields and trailing data are rejected; nesting depth is fixed by the
line grammar and bounded. The canonical body ends with a hex FNV-1a 64-bit integrity value
covering all preceding canonical bytes. This is a corruption/change check, not a
cryptographic authenticator.

`SaveEnvelope` distinguishes independent version/identity domains:

- save format identity/version: `ct-save-v1` and `save_schema` (M9 value `1`);
- engine version: informational only (`engine_version`); it never decides semantic
  compatibility by itself;
- campaign identity: validated `campaign.definition` `ContentID`;
- campaign state schema version: `campaign_state_schema` (M9 value `1`);
- selected profile identity and profile version: authored `persistence_profile` metadata;
- content-set identity: resolved semantic `content_revision` and FNV-1a 64-bit
  `content_fingerprint` evidence, plus selected package IDs/versions;
- namespaced sections: namespace, owner package ID, owner package version (from package
  records), section schema version, `active`/`inactive` state and typed fields;
- required content references: sorted typed `(expectedFamily, target ContentID)` records
  derived from semantic state and reference-typed namespace fields;
- save generation: monotonic validated generation used only for publication/recovery,
  never file modification time.

Changing engine version does not imply incompatibility. An unchanged package version does
not prove compatibility: content references and schemas are validated against destination
content. Content fingerprints are evidence only; differing fingerprints do not
automatically reject a save and equal fingerprints do not bypass validation.

## 4. Authoritative domain capture and restoration

- `CampaignSession` exposes explicit persistent-state capture/restore methods in addition
  to the existing in-memory smoke `Snapshot`/`Restore` contract. Existing `Snapshot` and
  `Restore` behavior is not silently relaxed.
- Capture refuses terminated campaigns, active battle handovers, pending field commands and
  any non-terminal event context. The presence of event definitions, an event runtime with
  only terminal contexts, or a presentation provider/session is not by itself a refusal.
- Capture of a completed campaign records its terminal outcome; persistence restoration
  supports active, paused and completed states. Terminated sessions remain unloadable.
- Restoration validates campaign identity, stage/outcome definitions, counter/flag sets and
  ranges, transition/tick consistency, field state, event snapshot, battle state, entity
  snapshot, RNG streams and presentation reconstruction inputs before mutation. Simulation
  restore advances the entity restoration epoch; stale handles are rejected. Duplicate
  reward tokens remain rejected by the existing applied-outcome ledger.
- Representation contains no RNG consumption path. Fresh `CampaignSession::Create` uses the
  saved seed only to construct the runtime; restoration then replaces RNG stream states
  from the save without drawing values.
- Presentation is rebuilt from the saved show identity, locale, focus and durable semantic
  campaign/field state through the existing presentation session and host-selected
  provider (including the headless provider). Provider choice does not affect authoritative
  state. Playback frames, scene epoch history and presentation provider recordings are
  transient and reconstructed rather than replayed.

## 5. Namespaced package state and lifecycle

Namespaced sections contain a stable `ContentNamespace`, owner package identity, explicit
schema version, validated typed fields and an active/inactive state. Field types are
bounded signed 64-bit integer, boolean, UTF-8 text and content reference. A package
declares schemas only for namespaces it owns; migration operations are confined to the
migration's declared source/target namespace and package ownership.

Lifecycle policy:

- **First installation / activation / persistence:** destination package declares the
  section namespace and schema; active state is validated and restored into host-held
  loaded state.
- **Compatible update:** saved package ID/version maps to a selected destination package;
  every active section has a deterministic migration chain to the highest declared schema
  version for that namespace.
- **Incompatible update / unsupported schema:** evaluation refuses with structured
  diagnostics and preserves the source save.
- **Removal:** ordinary content resolution never deletes state. Loading with the package
  absent retains the section as explicitly `inactive` (reported in the compatibility
  report), does not validate/activate it as runtime state and does not grant capabilities.
  Re-saving preserves inactive sections. No silent loss occurs.
- **Reinstallation:** when a selected package again owns the namespace, an inactive
  retained section is reactivated only after schema validation/migration succeeds; an
  incompatible reinstall keeps it inactive with diagnostics.
- **Replacement:** a destination package may declare an explicit replacement record for an
  absent saved package ID and exact saved version, authorizing transfer from the old
  namespace to a namespace it owns. The section is transferred only through a declared
  migration chain; otherwise evaluation refuses.
- **Namespace changes / profile transitions:** profile identity/version changes and
  undeclared namespace changes are refused (`UnsupportedProfileTransition` or
  `MissingRequiredContent`/`IncompatibleVersion`); there is no permissive fallback.
- **Failed migration:** migration executes on an isolated candidate. Source document,
  source save file and active session remain unchanged.

## 6. Compatibility model

Compatibility evaluation is explicit and returns a structured disposition with bounded
structured diagnostics: `DirectlyCompatible`, `CompatibleAfterMigration`,
`InactiveStateRetained`, `MissingRequiredContent`, `UnsupportedSchema`,
`IncompatibleVersion`, `AmbiguousMigration`, `CyclicMigration`, `MissingMigration`,
`MigrationResourceExhausted`, `UnsupportedProfileTransition` and `InvalidSavedState`.
Only the first three are loadable.

Rules are explicit, ordered and deterministic:

1. Save schema and campaign state schema must be supported.
2. Profile name and version must match the destination resolved profile metadata; profile
   transitions are refused.
3. Saved campaign identity must exist in destination resolved content.
4. Packages resolve by matching ID/version, explicit authorized replacement, or active
   section retention when removed. Missing packages are diagnosed.
5. Each active section's schema version maps through declared migrations to the highest
   declared destination schema for its namespace; missing/ambiguous/cyclic/duplicate/
   downgrade/future paths are diagnosed.
6. Migrated sections and campaign state are validated against destination schemas and
   required references. Missing, disabled, removed, renamed-without-mapping, replaced
   incompatible or wrong-family targets are diagnosed using content provenance; no
   guessing by label, filename, order or similarity is performed.
7. Required content-reference count is bounded and every reference validated against the
   destination resolved content.

## 7. Migration model

Authored package metadata supplies declarative, versioned, bounded migration definitions
from `(sourceNamespace, sourceVersion)` to `(targetNamespace, targetVersion)`. Operations
are limited to bounded field rename, field removal, typed field addition (integer, boolean,
text with bounds), integer add/set/clamp with overflow checks, and explicit content-reference
remap. A migration chain is resolved deterministically as the unique simple path to the
destination schema version; duplicates, multiple paths, cycles, missing edges, downgrades,
future versions and chain/work/operation exhaustion are rejected. Discovery order and
last-loaded-wins are not used. Definitions must be declared by a selected package that
owns the target namespace and, for cross-namespace transfer, is explicitly authorized by a
replacement record. No native code, shell commands or Luau execution is used for migration.

Transactional sequence: parse source save and envelope defensively; validate source
structure and semantic consistency; resolve destination content/compatibility; resolve and
validate migration chains and ownership; copy candidate state; execute bounded operations;
validate results against destination schemas and content references; update envelope
content-set/generation metadata; publish only after success. Active campaign/session and
source save are never mutated during evaluation. Ordinary simulation ticks retain their
accepted failure policy and gain no unconditional rollback.

## 8. Storage publication, recovery and faults

`SaveStore` uses a trusted host save root and validated slot tokens
(`[a-z0-9][a-z0-9_-]{0,63}`). Artifacts stay inside the root. Slot identity is never derived
from untrusted paths. Symlinked roots/artifacts are refused where detectable; residual
TOCTOU limitations of non-confined local filesystems are documented.

Publication protocol (same filesystem only):

1. Validate slot, document and serialized size; create an exclusive collision-resistant
   staging file in the save root; write bounded bytes.
2. Flush and synchronize the staging file (`fsync` where supported); close.
3. Re-open and validate staged bytes (parse + integrity + structural validation).
4. Assign/verify a generation greater than all known valid generations; if an active save
   exists, atomically rename it to the previous-generation backup.
5. Atomically rename the validated staging file to the active save path.
6. Synchronize directory metadata where supported; clean stale staging artifacts within
   bounds; retain the backup until a later successful publication.

Atomic visibility is provided by same-filesystem rename on supported platforms. Process
interruption is handled by deterministic recovery using validated envelope generations.
Filesystem durability relies on explicit file and directory synchronization where the
platform supports it. Power-loss durability is not claimed universally; platform/driver
and filesystem limitations are reported. Windows behavior is not verified by M9.

Recovery classification uses validated save contents, never modification timestamps:

- Valid active save: current; uncommitted staging artifacts are cleaned and never
  promoted. A valid backup with generation newer than active is ambiguous and causes
  refusal without mutation.
- Invalid/missing active with exactly one valid backup: the backup is atomically restored
  to active; corrupt artifacts are quarantined/removed within bounded artifact counts.
- No valid active or backup: refusal `save.no_valid_save`; uncommitted staging is not
  promoted.
- Invalid staging: ignored and cleaned; current active remains valid.
- Recovery is deterministic and idempotent under supported conditions; repeated recovery
  causes no additional state loss.

Fault-injection seam: a bounded injector callback receives storage operation points
(staging creation, write chunk/partial write, write completion, flush, staged validation,
backup rename, publication rename, directory sync, staging cleanup, backup cleanup,
recovery artifact operations). Injection returns a structured status and lets tests mutate
only isolated test directories. Injected failures do not establish real power-loss
behavior.

Concurrency: single-writer per slot is supported and enforced with an exclusive advisory
lock where supported; a busy slot returns `save.slot_busy`. Readers observe the atomically
visible active file. Multiple concurrent writers are not supported. Independent campaigns,
slots, sessions and migration operations are isolated; migration of one slot cannot modify
another.

## 9. Defensive parsing and security limits

Default `SaveLimits` bound total file bytes, line bytes, envelope/package records, sections,
fields per section, total fields, string bytes, collection items, required references,
event contexts, migration operations, migration chain length, total migration work,
recovery artifacts per slot, and diagnostic bytes. Limits are configurable by trusted
hosts and are not derived from original-game capacities. Arithmetic is checked; lengths are
checked before allocation; unknown/duplicate constructs, malformed UTF-8/escapes, invalid
identities, invalid slots, path traversal and detected symlinks are rejected. Tokens and
message excerpts are bounded. The parser does not claim cryptographic authenticity or
OS-level hostile-local-process isolation.

## 10. Resource calibration and future evolution

M9 measures configured limits and observed behavior for roster, world, namespace, payload,
reference, migration-chain, repeated save/load and recovery-artifact growth. Authored policy
limits, implementation resource limits and representation limits are reported separately.
No per-tick persistence overhead is introduced; capture/serialization occur only on
explicit persistence operations. Existing M8 battle budget/capacity checks remain intact.

This representation and migration model are provisional M9 contracts. Future milestones
may change the envelope encoding, add formats or add authenticated integrity only through
owner-authorized requirements and ADRs; nothing here declares the final production format.
