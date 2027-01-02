# M9 — Semantic Persistence, Profile Compatibility and Migration

**Status:** implementation, verification and documentation complete; **M9 owner acceptance pending**.
**Baseline:** `GR-REQ-BASELINE-01` (frozen R6 baseline). **Verified platform:** Apple Silicon macOS only.

> **Post-completion targeted correction (2027-01-02):** owner review authorized two narrow
> corrections after `f4ce7b709bb40c7d2b7ed03ab8649ad0894ffad3`: retained per-section historical
> package-version provenance and explicit machine-readable publication outcomes. The active
> contracts below are updated accordingly; historical verification evidence in this report is
> preserved and explicitly superseded where noted. See
> [M9 persistence closure](M9-persistence-closure.md) for the authoritative correction scope,
> reproduction, compatibility implications, updated M9 reference hashes and closure gate results.
**Decision record:** [docs/engineering/M9-deferred-decisions.md](M9-deferred-decisions.md).

## 1. Starting and final revisions

Starting accepted revision: `7a1348f7436f7de24a12a879a2783c0e80a1c1a5` (M8 formal acceptance and
M9 authorization). M8 acceptance documentation and the initial R6-DEC-016 resolution record were
committed at `5319a84ca0b91dfb076dc988d21ab69681eb1e04`; authored persistence metadata was added at
`5f902e1a9647208512ee441a5d892341f4460be0`. M9 implementation is recorded in the local commits
listed in §76. The final implementation revision before this report is
`658b1e5`; this report, the synchronized decision record and README update are committed together
in the final documentation commit. No push, amend or history rewrite was performed.

## 2. M8 formal acceptance record

The owner formally accepted M8 at `7a1348f7436f7de24a12a879a2783c0e80a1c1a5`, covering battle
gameplay and extensible rules, engineering consolidation and standing DRY verification, the
first-party C++ naming migration, detail-namespace elimination, PascalCase CMake namespaced target
migration, and updated AGENTS.md naming verification. The acceptance record is
[docs/engineering/M8-owner-acceptance.md](M8-owner-acceptance.md), committed at `5319a84` together
with the active milestone/deferred-record updates. Historical M1–M8 completion reports were not
rewritten. M9 was authorized in the same owner brief.

## 3. Authorized M9 scope

Authorized scope was REQ-GR-018, REQ-GR-045, REQ-GR-046 and REQ-GR-047 under the frozen R6
baseline and accepted ADRs ADR-R4-003, ADR-R4-012, ADR-R5-006, ADR-R5-013 and ADR-R5-014, with M2,
M3 and M8 prerequisites satisfied. M9 resolved R6-DEC-016, implemented semantic persistence,
compatibility evaluation, bounded migration, namespaced state lifecycle, staged publication and
recovery, independent profile demonstrations, headless commands, focused/fault/resource tests and
this completion report. M10–M13 and R7 remain unauthorized. Original SRAM import/export, ROM
loading/conversion, hardware memory persistence, a final production save format, save-management or
migration-authoring UI, arbitrary native migration plugins and final rendering/audio backend
selection were explicitly excluded.

## 4. Requirements and ADR traceability

| Requirement / ADR | M9 coverage |
|---|---|
| REQ-GR-018 | Hardware-independent semantic persistence through authoritative domain state owners; no SRAM/WRAM/native layouts/pointers/raw EnTT/Luau/coroutines/CT-universal schema. |
| REQ-GR-045 | Versioned save envelope, explicit compatibility evaluation, missing/renamed/removed/replaced content diagnostics, no silent fallback or default substitution. |
| REQ-GR-046 | Versioned namespaced package state ownership, schema validation, migration chains, inactive retention and explicit package replacement lifecycle. |
| REQ-GR-047 | Safe staged same-filesystem publication, validated-generation recovery, defensive parsing/resource bounds and explicit durability/concurrency limitations. |
| ADR-R4-003 | Replaceable profile boundaries and whole-content composition reused; persistence profile identity/version is authored metadata; independent CT/civic profiles exercise the same engine. |
| ADR-R4-012 | Deterministic semantic state and runtime reconstruction use existing identity/content/version/provenance infrastructure; no parallel registry or entity model. |
| ADR-R5-006 | Host remains authoritative for persistence, validation, migration and filesystem access; no new Luau filesystem or arbitrary migration authority is exposed. |
| ADR-R5-013 | Presentation remains non-authoritative and is reconstructed through the existing provider-neutral/headless seam; provider choice does not change restored gameplay state. |
| ADR-R5-014 | Deterministic simulation/RNG/entity reconstruction and stale/foreign handle separation are preserved across restoration; verification compares post-restore continuation semantics. |

## 5. R6-DEC-016 resolution

`R6-DEC-016` is resolved M9-locally in `M9-deferred-decisions.md`: preliminary canonical UTF-8
`ct-save-v1` semantic representation, independent version domains and envelopes, explicit
compatibility dispositions, bounded declarative authored migrations, versioned namespaced state
with active/inactive retention, explicit replacement authorization, transactional candidate
migration and same-filesystem staged publication with validated-generation recovery. The
resolution distinguishes accepted architecture, M9-local contracts and future evolution and does
not select a final permanent production save format.

## 6. Existing state ownership inventory

A source-level inspection covered `Simulation`, logical time, RNG services/streams, `EntityStore`,
`CampaignSession`, `CampaignPersistentState`, `FieldRuntime`, `BattleSession`/`BattleCampaignState`,
`EventRuntime`, `RuleRuntime`, `PresentationSession`, `ResolvedContent`, provenance and existing
snapshot/restore APIs. Classification and owners:

| State category | Authoritative owner | Classification |
|---|---|---|
| Campaign identity, lifecycle, stage, outcome, counters, flags, transition count, seed | `CampaignSession` | Durable semantic state; terminated refused; active/paused/completed persisted |
| Roster, experience, level, equipment, applied outcome ledger, counter/flag totals | `BattleCampaignState` | Durable semantic state |
| Simulation tick, pause flag, RNG streams, entity snapshot, synthetic state, trace sequence | `Sim::Simulation` | Durable semantic state; traces excluded/cleared |
| Field place, leader, active actors/objects, retained persistent actors/objects | `FieldRuntime` | Durable semantic state; scene-local entities reconstructed |
| Pending field command, pending interaction, active handover | `CampaignSession` / `FieldRuntime` | Boundary-restricted; capture refused |
| Terminal event context metadata and next context ID | `EventRuntime` | Durable diagnostic execution history |
| Queued/running/waiting event contexts and suspended coroutines | `EventRuntime` | Cannot be faithfully restored; explicit refusal |
| Active battle session/handover/pending battle actions | `BattleSession` / `CampaignSession` | Explicit refusal; completed outcome state durable |
| Presentation locale, focus, show identity, reconstructed scene/UI/cue state | `PresentationSession` / `CampaignSession` | Durable settings and reconstruction input; provider frames/history transient |
| Namespaced package state sections | `Persistence` host state owned by package namespace | Durable versioned semantic state |
| Trace buffer, provider recordings, transient playback | Runtime diagnostics/transient | Excluded/reconstructed; not persisted |

Entity relationships use typed content IDs and canonical entity ordinals, never native pointers,
EnTT entity values, owner tokens, restoration epochs, backend handles or process IDs.

## 7. Persistence architecture

`CT::Persistence` is the single M9 persistence module. Domain owners capture and restore their own
semantic state (`CampaignSession::CapturePersistentState`/`RestorePersistentState`, `Simulation`
snapshots and RNG restore, `FieldRuntime` snapshots, `BattleCampaignState`, terminal
`EventRuntimeSnapshot`, presentation reconstruction). Persistence adds transfer values only:
`SaveEnvelope`/`SaveDocument`, namespaced sections, compatibility reports, migration execution,
storage publication/recovery and the campaign capture/load facade. No second campaign,
simulation, entity, battle, field or content model exists.

Responsibilities are separated by files inside one static library:

- `save_document.hpp/.cpp`: representation, serialization, defensive parsing, validation, reference
  classification/recomputation, namespace section validation/creation.
- `compatibility.hpp/.cpp`: structured compatibility evaluation and transactional migration.
- `storage.hpp/.cpp`: slot paths, locking, publication, inspection, recovery, fault seam.
- `campaign_persistence.hpp/.cpp`: capture/load/publication facade integration.

## 8. Module and dependency boundaries

CMake target `ct_persistence` (`CT::Persistence`) links publicly only `CT::Campaign`, `CT::Content`
and `CT::Core`; it does not link SDL3, EnTT or Luau directly, and does not make core/content/sim
depend on persistence. Platform-specific storage primitives (`open`/`lstat`/`flock`/`fsync`/`rename`)
are confined to `src/persistence/storage.cpp`; public headers remain portable value/contract types.
`ct_persistence_tool` (`CT::PersistenceTool`, executable `gorgon-ritcher-persistence`) is headless,
independent of SDL3 and has an explicit dependency allowlist. `ct_m1_boundary_checks` now recognizes
`include/ct/persistence/`, allows the `persistence` include area for the module/tool/tests, and
forbids persistence from including platform, third-party, `content_io` or platform-specific headers.
`ct_content` remains free of persistence dependencies and accepted reference outputs are unchanged.

## 9. Save envelope contract

`SaveEnvelope` carries independent domains: save schema version (`saveSchemaVersion`, M9 value 1),
campaign state schema version (`campaignStateSchemaVersion`, value 1), informational engine version
`gorgon-ritcher-m9`, campaign `ContentID`, resolved semantic `contentRevision`, FNV-1a 64-bit
`contentFingerprint` evidence, selected profile name and persistence profile version, sorted
selected package ID/version records, sorted unique required typed content references and monotonic
publication `generation`. `SaveDocument` adds the authoritative campaign transfer state and sorted
namespaced sections. Engine version changes do not decide compatibility; equal package versions do
not bypass validation; fingerprints are evidence only and never replace explicit policy.

## 10. Save schema versioning

Save format identity `ct-save-v1` and `save_schema` version are distinct from campaign state schema,
profile persistence version, package version and namespaced section schema version. Unsupported
envelope versions are refused (`save.unsupported_version`); future section schemas are refused
(`save.future_schema`, disposition `IncompatibleVersion`); unsupported campaign state schema yields
`save.unsupported_campaign_state_schema`. Schema versions are positive integers; malformed/zero
versions are rejected. M9 does not treat these version domains as interchangeable.

## 11. Preliminary serialization representation

`ct-save-v1` is canonical UTF-8 line text, explicitly provisional. Integers are checked decimal
signed/unsigned 64-bit values via `std::from_chars` with range/overflow checks. Strings are quoted
with explicit escapes for control/quote/backslash bytes; malformed UTF-8/escapes are rejected.
Collections are emitted in canonical sorted order (packages, references, sections, fields, roster,
counters, flags, RNG streams, contexts) with duplicates rejected. Fixed tag grammar rejects unknown
tags, duplicate singleton fields, duplicate sections, trailing data and malformed lines. Input CRLF
is normalized before integrity calculation. The final `integrity` line is a 64-bit FNV-1a hash over
the normalized body; this detects corruption/change but is **not** cryptographic authenticity.
Defaults and nesting are bounded; direct C++ object memory, host endianness, pointer size and native
container layout are never serialized.

**Correction:** new/canonical section lines add an explicit quoted historical owner package version
(`namespace "ns" "owner" <schema> "state" "version"`). Existing five-token `namespace` lines are
still readable under `ct-save-v1`; parsing recovers the version only from an unambiguous matching
envelope package record and otherwise leaves provenance explicitly absent. The FNV-1a integrity
covers the updated canonical text. Envelope `package` records remain selected packages only. See
closure report §§5–7.

## 12. Campaign identity and isolation

Campaign identity is a validated `campaign.definition` `ContentID` in both envelope and campaign
state. Slot storage encodes each identity component as hexadecimal under
`<root>/campaigns/<hex(namespace)>/<hex(package)>/<hex(local)>/slot-<slot>`, preventing path syntax
collisions. Load/publish require the requested campaign identity to match envelope and campaign
state (`save.campaign_mismatch`); corrupt identity is refused (`save.invalid_campaign`). Two
campaigns and multiple slots are tested for isolation; copying another campaign's save into a slot
is refused and one campaign cannot load another's state.

## 13. Content-set identity

Envelope records semantic content revision, FNV-1a content fingerprint evidence and selected
package records. Save/load validation resolves references and active section schemas against the
destination selected resolved content/catalog; missing, disabled, removed, renamed-without-mapping
and wrong-family content is diagnosed. Compatibility does not require identical fingerprints and
does not bypass policy when fingerprints match. Renamed content requires an explicit migration
remap; guessing by label, filename, insertion order or similarity is never used.

## 14. Profile compatibility

Authored `persistence_profile <name> <version>` metadata is parsed with the package manifest,
excluded from semantic gameplay revisions and profile compatibility is explicit. Matching profile
name/version yields direct/migrated compatibility as applicable; absent or changed profile name is
refused with `UnsupportedProfileTransition`/`save.profile_transition`; profile version mismatch is
refused with `save.profile_version`. The CT-compatible (`battle_ct_slice`, version 1) and civic
(`battle_civic_slice`, version 1) profiles are independently authored and materially different.

## 15. Package compatibility

Saved package records resolve by matching selected package ID/version, explicit authorized
replacement, or inactive retention when removed. Compatible package version updates without schema
change evaluate directly compatible and update destination package records. Incompatible updates
missing migration chains refuse with `MissingMigration`; incompatible reinstalls retain state
inactive; ambiguous replacements/migrations refuse; missing saved packages are diagnosed
(`save.missing_package`) while retained state stays loadable as inactive. Package resolution uses
the existing catalog/resolved-content registry, not a second package system.

## 16. Namespaced state ownership

Each section has a stable `ContentNamespace`, owner `PackageID`, explicit historical owner
`PackageVersion` provenance (`ownerPackageVersion`, optional only for legacy unrecoverable input),
explicit positive schema version, active/inactive lifecycle state and canonical typed fields
(bounded signed 64-bit integer with inclusive range, boolean, bounded UTF-8 text up to 4096 bytes,
or typed content reference with required family). A package may declare schemas only for namespaces
it owns; migration operations are confined to declared source/target namespaces and selected package
ownership; replacement requires an explicit `persistence_replacement` declaration matching the
section's retained historical owner version exactly. Inactive retention/resave/reinstall preserves
provenance; successful activation or migration updates it to the selected destination package
version. Malformed provenance is rejected (`save.invalid_section_provenance`), active mismatch with
the selected package record is rejected (`save.inconsistent_section_provenance`), and missing legacy
provenance needed for replacement emits `save.missing_package_provenance` without authorizing a
transfer. Engine campaign state remains in typed `CampaignPersistentState`, not moved into a
universal property bag.

## 17. Namespaced state schema versioning

Schemas are authored `persistence_schema <namespace> <version>` blocks with typed fields; versions
are independent per namespace. Active section fields must exactly match the destination schema after
any migration; extra/missing/duplicate fields, wrong types, out-of-range integers, wrong reference
families and oversized text fail validation (`save.invalid_section_payload`, `save.incompatible_family`).
Each package may declare up to 64 schema versions, 64 fields per schema, 128 migrations and 16
replacement declarations (authored validation limits); save limits are separately configurable.

## 18. Installation behavior

First installation/activation occurs when the destination package owns the namespace and declares
the schema: `CreateNamespaceSection` validates package ownership, namespace, latest schema, exact
field set and value bounds before returning an active section; capture validates active sections
against selected destination schemas and package records. Loading without an existing section starts
from campaign state and current content; loading with a matching active section restores it only
after schema/reference validation.

## 19. Update behavior

A compatible package update maps saved package records to selected destination packages and
migrates each active section through its unique declared chain to the highest destination schema
version. Tested: CT `battle.ct` v1→v2→v3 plus `mod.ct` v1→v2, civic v3→v4 authored append in a
copied fixture, and a package version-only update without schema change yielding
`DirectlyCompatible`. Incompatible updates with no migration chain refuse while preserving source
state.

## 20. Removal behavior

Ordinary content resolution never deletes namespaced state. Loading with the owning package absent
retains the section explicitly `Inactive`, emits `save.missing_package` and
`save.inactive_section_retained` diagnostics, reports `InactiveStateRetained` (loadable), does not
activate the removed content or grant capabilities, and preserves inactive sections on resave.
Tests verify the retained fields and inactive state survive resave and reload.

## 21. Reinstallation behavior

When a selected package again owns the namespace, an inactive retained section is validated (and
migrated if declared) and reactivated without loss; tested with `mod_ct` reinstall restoring the
inactive `mod.ct` section and `primed` field active. An incompatible reinstall (new schema with no
migration) keeps the retained section inactive with diagnostics and schema version preserved.

## 22. Replacement behavior

A selected destination package may declare
`persistence_replacement <replaced-package> <replaced-version> <source-namespace> <target-namespace>`
for an absent saved package ID/exact version. Transfer occurs only through a declared migration chain
owned by the destination namespace; multiple matching declarations refuse (`AmbiguousMigration`),
missing chains refuse (`MissingMigration`). Tested replacement `mod_ct 1.0.0 mod.ct -> mod.ct2`
through `rename note memo` and `remove primed`, yielding active `mod_ct2` state owned by
`mod_ct_replacement` and preserved integer/text values.

## 23. Missing-content diagnostics

Missing package (`save.missing_package`), missing definition (`save.missing_definition`), removed or
disabled definition (`save.removed_or_disabled_definition`), missing schema (`save.missing_schema`)
and reference family mismatch (`save.incompatible_family`) are structured diagnostics with
compatibility dispositions `MissingRequiredContent`/`InvalidSavedState`/`InactiveStateRetained` as
applicable. Missing required content refuses load without default replacement and preserves source
state. Nested battle-profile declarations (attributes, statuses, actions, equipment, characters,
encounters) resolve through `CheckResolvedReference`; duplicate/missing required references are
diagnosed and recomputed canonically.

## 24. Renamed-content handling

Renames require explicit authored remap migration operations (`remap <field> <old-id> <new-id>`) or
explicit schema field renames; labels/filenames/order/similarity are never used. Tests verify
`battle.ct:battle.equipment/blade` → `armblade` migration updates the field and required reference
set, and verify a remap crossing namespace ownership scope is refused (`save.migration_scope`).

## 25. Migration definition model

Authored package blocks:

```
persistence_migration <source-ns> <source-version> <target-ns> <target-version>
  rename <old> <new>
  remove <field>
  add integer|bool|text <field> ...
  transform add|set|clamp <field> ...
  remap <field> <old-reference> <new-reference>
end
```

Operations are explicit, deterministically ordered, bounded and validated at ingestion and before
execution: integer add/set/clamp use checked arithmetic, ranges and text bounds; rename/remove/add
require valid distinct field names and declared bounds; remap validates typed identities and
ownership. Migration fails with structured diagnostics (`save.migration_failed`,
`save.migration_operation_limit`, `save.migration_scope`, schema validation codes) without partial
publication. No native code, shell commands or Luau execution is permitted for migration.

## 26. Migration chain resolution

For each active section the engine resolves a deterministic migration graph keyed by
(namespace, schema version). The unique path to the destination latest schema is executed in order;
direct transitions and multi-step chains (3 versions, 2 steps; budget tool 2–17 versions) execute.
Missing edge yields `MissingMigration` (`save.missing_migration`); duplicate outgoing edge or
multiple paths yields `AmbiguousMigration`; revisited state yields `CyclicMigration`; future saved
schema/downgrade yields `IncompatibleVersion` (`save.future_schema`, `save.migration_downgrade`);
chain edges over `SaveLimits::maxMigrationChainLength` or work over `maxMigrationWork` yield
`MigrationResourceExhausted` (`save.migration_chain_limit`, `save.migration_work_limit`). Discovery
order and last-loaded-wins are not used. Tested multi-step migration: CT battle v1→v2 adds `wins`
default 5; v2→v3 renames `last_place`→`last_location`, adds `streak` and clamps `wins`; `mod.ct`
v1→v2 adds bool `primed`; migration fixture v1→v3 yields two steps.

## 27. Migration ownership enforcement

Every destination migration definition must be declared by a selected package that owns its target
namespace; cross-namespace migrations require an explicit replacement record authorizing source and
target namespaces. Authored ingestion rejects foreign namespace definitions
(`content.persistence_ownership`); runtime execution rechecks scope (`save.migration_scope`), and
remaps must stay inside authorized source/target namespaces. Tests cover both ingestion and runtime
ownership violations.

## 28. Migration resource limits

`SaveLimits` defaults: max file 4 MiB, line 64 KiB, package records 256, sections 64, fields per
section 64, total fields 4096, string 4096 bytes, collection items 8192, references 4096, event
contexts 512, migration operations 128, migration chain edges 16, migration work 10000, recovery
artifacts 16, diagnostic bytes 4096. These are implementation/security bounds, configurable by a
trusted host, not original-game capacities. Budget tests verify chain length 16 allowed, 17 edges
rejected; work limit rejection; configured reductions cause structured `save.limit_exceeded` before
mutation. Authored metadata has separate limits (schemas/migrations/fields/replacements/text).

## 29. Source validation

`PrepareSaveForLoad` defensively validates source structure, envelope, campaign state consistency,
active section schemas/fields/references against source/destination declarations before migration;
source failure returns `InvalidSavedState` with `save.source_validation_failed` and leaves source
document unchanged. The source save file is never modified. `CaptureCampaignSave` validates
campaign session capture statuses and supplied active sections before producing a document.

## 30. Destination validation

After migration, all destination candidate sections are validated against destination schemas and
every required reference is validated against destination resolved content; campaign identity,
profile, stage/outcome/counters/flags/battle/field/simulation/event/presentation invariants and
session restoration are validated before outputs are assigned. Invalid post-migration state,
forbidden range, incompatible reference family and missing definitions fail with structured
diagnostics and preserve source state.

## 31. Transactional migration semantics

Sequence implemented: defensively parse source; validate source envelope/semantic state; resolve
destination content and compatibility; resolve/validate migration chains and ownership; copy
isolated candidate state; execute bounded operations; validate destination schemas and required
references; update envelope content/profile/package evidence; publish only after validation.
`PrepareSaveForLoad` does not mutate the source document; `LoadCampaignSave` constructs and validates
a fresh session into temporaries and assigns outputs only on success; source save files are
untouched on failure. Ordinary gameplay ticks retain the accepted simulation failure policy and gain
no unconditional rollback.

## 32. Semantic campaign persistence

`CampaignSession::CapturePersistentState` captures lifecycle (active/paused/completed; terminated
refused), stage, outcome/success, canonical counters/flags, transition count, seed, simulation
snapshot (clock, pause, tick/update ordering state, entity records, RNG streams, synthetic state,
trace sequence), optional field snapshot/world ID, battle campaign state, event-runtime presence/
terminal history, presentation show/locale/focus and last accepted field interaction descriptor.
Restoration validates campaign identity/content revision, lifecycle, stage/outcome/counters/flags
ranges and tick/transition consistency, owned simulation/entity/RNG, field, battle, event history
and presentation reconstruction before committing state. Creation uses the saved seed to construct
the runtime; restoration then replaces RNG stream states without drawing values.

## 33. Roster and progression persistence

Battle campaign state persists roster entries in canonical character identity order with stable
semantic character identity, experience, level, sorted equipment content IDs, applied-outcome token
ledger, counter totals and flag values. CT and civic fixtures complete actual battles, apply
rewards/progression/equipment state, serialize/restore and compare full `BattleCampaignState` and
session semantic fingerprints. `Battle::ValidateBattleCampaignState` validates roster/progression
consistency during campaign restore. No universal HP/MP/party-size/equipment-slot schema is added;
roster concepts follow existing `BattleCampaignState` and authored profiles.

## 34. Field and world persistence

Captured field state includes field world ID, active place, leader placement/facing/steps, active
actors/objects and retained persistent actor/object records in canonical identity order.
`FieldRuntime` restoration reconstructs scene-local entities through the existing EnTT entity store
and field runtime; persistent identities retain semantic identity; runtime handles are newly issued.
Tested field session saves after scripted interactions/waits complete (terminal history retained),
restores counters/flags/place/actors/objects, continues deterministic movement with equal field
state/RNG/fingerprint at each step, supports paused restoration and refuses terminated capture.
Pending field commands and active handovers are refused.

## 35. Battle persistence integration

Completed battles record outcome, applied reward/progression/equipment state and consequence
application in `BattleCampaignState`; campaign capture/restore preserves them and duplicate reward
application is refused with `campaign.battle_outcome_applied`. Active battle handover refuses
capture with `campaign.battle_active`; the owning `BattleSession` remains authoritative for active
battle execution. CT battle fixture run produces applied outcome token and roster progression that
round-trip identically; civic profile run exercises different resources/equipment/outcomes through
the same persistence path. Active battle session/pending battle action restoration is explicitly
unsupported, not approximated.

## 36. Reward application preservation

`appliedOutcomes` tokens are persisted in canonical order and restored into the existing ledger.
Restoration preserves counter/flag totals derived through battle outcomes and prevents reapplying a
completed battle's outcome/rewards after load (`campaign.battle_outcome_applied`); test verifies
battle state and semantic fingerprint remain unchanged after attempted duplicate application.

## 37. Entity reconstruction

Entity records persist semantic component values and canonical ordinals through existing
`SimulationSnapshot`/`EntityStore`; restoration uses the existing simulation restore epoch.
Tests verify original runtime handles are not alive in a fresh restored session, using them returns
`entity.foreign_handle`, newly created handles become stale after a subsequent `RestorePersistentState`
(`entity.stale_handle`), and semantic relationships resolve against validated restored state without
duplicate identities or a parallel allocator/registry.

## 38. RNG persistence

Simulation snapshots persist named RNG stream identities, seeds, states and counters through
existing RNG snapshots; `FNV1a64Hasher::RestoreValue` supports restoring intermediate hashing state
where required. Restoration replaces runtime stream state from the save without consuming draws.
Tests compare RNG stream snapshots before/after field restoration and across deterministic
continuation, and verify corrupted/missing RNG state fails restoration into a fresh/existing session
without altering the active session.

## 39. Deterministic continuation evidence

`TestSaveRoundTripAndEligibility`, `TestFieldAndPresentationBoundaries` and the headless
reproducibility test demonstrate: uninterrupted reference execution; reaching the same save
boundary; serialization/publication; destroying the original session (`load`/`continue` in a fresh
process/session); loading and reconstruction; identical subsequent inputs; equivalent semantic
outcomes/RNG/fingerprints. Field continuation compares session fingerprints, captured RNG streams
and field snapshots after each of five moves; saved/restored campaign/field semantics and RNG match.
Headless `load`/`continue` fixtures pin deterministic fingerprints (e.g., migrated load
`3BE0658624FBF5C5`, CT load `090601CDCCB4AFF7`) and output SHA-256 values. Runtime restoration epoch
and freshly issued handles are intentionally different; they are not semantic differences.

## 40. Event execution persistence boundaries

The presence of script definitions, a runtime with terminal contexts, or a presentation provider is
not refused. Terminal completed/failed/cancelled/invalidated event context metadata (identities,
states, event/script IDs, trigger, actor ordinal, ticks/deadlines/nesting, capability mask,
counters, diagnostics, ledger hash) and next context ID are persisted. Queued/running/waiting
contexts, suspended coroutines, pending host continuations and active execution are refused with
`campaign.execution_state_unsupported`; pending field commands and active battle handover are also
refused. Field test captures after completed waits, rejects while waiting, and restores terminal
history with deterministic continuation.

## 41. Luau integration and limitations

Host remains authoritative for persistence: scripts cannot access save files, migration chains,
filesystem paths or other namespaces' state; no script-facing persistence API was added because M9
did not need new script authority. Existing event runtime API version/host capabilities are
preserved; rule-hook runtime remains pure and bounded. Raw Luau VM memory, bytecode caches, coroutine
stacks and suspended execution are never serialized. Restoration reconstructs fresh runtime
environments from validated content/script sources; active script execution cannot be resumed from
a save and is explicitly refused rather than silently discarded.

## 42. Presentation reconstruction

Persistent presentation input is limited to durable settings/show identity/locale/logical focus and
last accepted field interaction descriptor; restoration reconstructs a fresh presentation session
using the host-selected provider (including the headless provider). Provider choice does not alter
authoritative gameplay state; test restores presentation fixture state with a fresh headless
provider, verifies locale/frame presence and equal semantic fingerprint. Renderer objects, GPU/audio
handles, provider-specific pointers, playback frames, scene epoch history and provider recordings
are transient/excluded; logical frame/cue state is reconstructed from current semantic/campaign
state rather than resumed exactly. Pending/unconsumed presentation signals block capture via
execution-state refusal where applicable.

## 43. Save eligibility policy

Capture is permitted at active/paused/completed boundaries with no pending field command,
interaction, handover, active battle or non-terminal event context. Capture refuses: terminated
campaign (`campaign.terminated`), active battle handover (`campaign.battle_active`), pending field
command/interaction/active transition (`campaign.execution_state_unsupported`), queued/running/
waiting event contexts (`campaign.execution_state_unsupported`), and missing required runtime
components. Completed campaigns remain restorable but cannot progress or terminate (`campaign.completed`);
paused campaigns restore paused (`campaign.paused` on advance). Unsupported states always return
structured diagnostics and never silently drop active state.

## 44. Unsupported-state diagnostics

Representative stable codes: `campaign.terminated`, `campaign.battle_active`,
`campaign.execution_state_unsupported`, `campaign.paused`, `campaign.completed`,
`campaign.battle_outcome_applied`, `campaign.invalid_persistent_state`, `save.unsupported_version`,
`save.unsupported_schema`, `save.unsupported_campaign_state_schema`, `save.invalid_document`,
`save.campaign_mismatch`, `save.missing_package`, `save.missing_definition`,
`save.removed_or_disabled_definition`, `save.missing_migration`, `save.ambiguous_migration`,
`save.cyclic_migration`, `save.future_schema`, `save.migration_scope`,
`save.migration_chain_limit`, `save.migration_work_limit`, `save.missing_content`,
`save.invalid_section_payload`, `save.incompatible_family`, `save.symlink_refused`,
`save.slot_locked`, `save.recovery_ambiguous`, `save.uncommitted_staging_only`,
`save.no_valid_save`, `save.invalid_staged_data`, `save.limit_exceeded`. Correction additions:
`save.missing_package_provenance`, `save.invalid_section_provenance`,
`save.inconsistent_section_provenance`. Compatibility reports carry bounded structured diagnostics
alongside dispositions.

## 45. Storage publication protocol

`SaveToSlot` validates campaign identity/document/size, prepares slot directory and cleanup under
exclusive slot lock, creates a collision-resistant `.stage-<pid>-<seq>.tmp` (exclusive creation),
writes bounded bytes, `fsync`s and closes, reopens/parses/validates staged bytes and requires exact
document equality, assigns the next monotonic generation above valid current/previous generations,
renames existing valid `current.save` to `previous.save`, atomically renames staging to
`current.save`, then attempts directory `fsync`. Staging cleanup occurs before publication within
bounds; backup is retained. Failures before the commit boundary preserve the previous valid save;
directory-sync failure after publication reports `save.directory_sync_failed` while new current is
visible and backup remains valid.

**Correction:** the exact commit boundary is successful rename of validated staging to
`current.save`. `SaveToSlot` and `SaveCampaignToSlot` return `PublicationResult` with explicit
`PublicationDisposition` (`NotCommitted`, `CommittedSynchronizationFailed`,
`CommittedSynchronizationUnsupported`, `CommittedSynchronized`), `boundaryCrossed`, actual
`generation`, `PublicationSyncOutcome`, `previousRecoverable`, `recoveryRecommended` and
`retryMayPublishAnotherGeneration`; `Status` diagnostics remain preserved. Committed sync failure
reports the actual new generation, recommends inspection/recovery and never reports automatic
rollback. Successful synchronization is not described as a universal power-loss guarantee.

## 46. Atomic visibility guarantees

Atomic visibility for readers relies on same-filesystem `rename` of a fully written, synchronized and
revalidated staging file over/into the active path and on the single active file name. Readers take
the same exclusive slot advisory lock and never observe partial staged bytes as active state.
`previous.save` preserves the prior generation until the next publication. Staged or uncommitted
files are never promoted during recovery. This guarantee is dependent on local filesystem rename
semantics and is verified on Apple Silicon macOS; it is not claimed for network or exotic
filesystems.

## 47. Durability guarantees and limitations

The implementation explicitly calls `fsync` on staging, `rename` for generation transitions and
`fsync` on the slot directory where supported (EINVAL/ENOTSUP directory sync is treated as a
documented platform limitation, not a successful durability proof). Process interruption recovery
uses validated generations, not timestamps. The tests simulate failures, not actual power loss or
kernel crashes. No portable power-loss durability, crash-consistency across all filesystems, Windows
behavior, network filesystem safety or OS-level hostile-local-process isolation is claimed.
Residual TOCTOU races exist between path inspection and use on non-confined filesystems; `lstat`/
`O_NOFOLLOW` refusals are best-effort local protections. Advisory `flock` is cooperative, not a
security boundary.

## 48. Interrupted-operation recovery

`RecoverSlot` uses validated generations and content:

- More than `maxRecoveryArtifacts` staging files -> `save.limit_exceeded` before mutation.
- Valid current, no newer/equal-different valid backup -> current authoritative; staging artifacts
  cleaned; cleanup failure reports `save.cleanup_failed`/`cleanupComplete=false` after current valid.
- Valid current and valid backup with newer generation or same generation/different bytes ->
  `save.recovery_ambiguous` with no mutation.
- Invalid/missing current with valid backup -> backup bytes copied to fresh recovery staging,
  re-parsed/validated against backup, renamed atomically to current, directory sync and staging
  cleanup; previous backup retained. Recovery promotion populates `RecoveryReport::publication`
  with the same structured disposition; a post-commit sync failure keeps `PromotedPrevious`, the
  actual generation and committed-sync-failed classification.
- No valid current/backup -> artifacts left untouched; valid staging only returns
  `save.uncommitted_staging_only`; invalid artifacts return `save.no_valid_save`; empty slot returns
  `save.missing_save`. Corrupt artifacts are not quarantined/removed.
- Valid staging is never promoted. Repeated recovery is idempotent (second call action none) and
  causes no additional state loss.

## 49. Fault-injection evidence

Narrow seam `StorageFault` + `StorageFaultInjector` (`fault`, `partialBytes`) selectable per
operation, applied on isolated temporary directories only. Tested `SaveToSlot` faults:
`CreateStaging`→`save.create_failed`, `PartialWrite`/`Write`→`save.write_failed`,
`SyncFile`→`save.sync_failed`, `BackupRename`→`save.backup_rename_failed`,
`PublishRename`→`save.publish_failed`, `Cleanup`→`save.cleanup_failed`,
`InvalidStagedData`→`save.invalid_staged_data`, `DirectorySync`→`save.directory_sync_failed` (new
current valid and backup retained; structured result identifies committed sync failure, actual
generation, recoverability and retry semantics); previous valid save remains loadable in all
pre-publication faults. Correction adds `DirectorySyncUnsupported` and `RollbackRename` fault
coverage plus recovery-promotion sync failure/unsupported, repeated recovery, and migration
publication sync failure. Recovery tests inject cleanup failure with valid current (retry
succeeds), publish-rename failure during backup promotion (previous remains recoverable; retry
succeeds), assert corrupt current is left untouched when no backup exists, and test ambiguous
current/backup refusal.
Migration faults/negatives separately verify source validation failure, failed operation, invalid
post-migration, missing/ambiguous/cyclic chains, ownership violation and resource exhaustion; these
simulations do not establish real power-loss behavior.

## 50. Defensive parsing

Default bounds are listed in §28; parser checks total file bytes before allocation and enforces line,
collection, string, section, field, reference, context and migration limits at each parse/validate
step. Tests cover empty/malformed envelope (`save.malformed`), unsupported envelope version
(`save.unsupported_version`), duplicate field (`save.duplicate_field`), unknown tag
(`save.unknown_tag`), integrity mismatch (`save.integrity_mismatch`), oversized integer overflow
(`save.invalid_number` via 27-digit generation), invalid UTF-8 byte (`save.malformed`), oversized
file/collection/string (`save.limit_exceeded`), duplicate section (`save.duplicate_section`), section
limit, wrong campaign family (`save.invalid_campaign`), campaign selection mismatch
(`save.campaign_mismatch`), zero schema version (`save.invalid_section`), namespace ownership
violation (`save.namespace_not_owned`), out-of-range field (`save.invalid_section_payload`),
incompatible reference family (`save.incompatible_family`), wrong/short/oversized slot
(`save.invalid_slot`), path traversal, symlink slot/artifact/root refusals
(`save.symlink_refused`), partial write, failed publication, corrupt recovery artifacts, unsupported
active state, foreign/stale handles, duplicate reward application, RNG restoration failure and
failed restoration leaving active session unchanged. Production validation/migration paths are
exercised; no test-only substitute replaces production behavior.

## 51. Filesystem and path security

Save root is trusted host input; slot tokens are validated (`[a-z0-9][a-z0-9_-]*`, length 1..48) and
campaign IDs are validated/hex-encoded per component, so callers cannot inject path separators or
traversal. Manifest/namespace/slot identities cannot select arbitrary filesystem destinations.
Slot directories/artifacts are checked with `lstat` and opened with `O_NOFOLLOW`; symlink roots, slot
directories, lock files and artifacts are refused where detected. Tests verify slot/path traversal
`../escape`, uppercase and slash tokens, oversized tokens, copying another campaign's save, symlink
slot directory and artifact refusal without modifying victim targets, and lock refusal. Remaining
hostile-local-process/TOCTOU limitations are documented in §47; no comprehensive hostile-filesystem
or OS-isolation claim is made.

## 52. Save slot isolation

Slot directory organization supports arbitrarily many validated slots per campaign and multiple
campaigns; no original three-slot limit exists. Tests verify two CT slots save/load independently,
slot one bytes unchanged by slot two publication, a slot belonging to the same campaign directory
with a forged document refuses mismatch (`save.campaign_mismatch`), copying a civic save into a CT
slot is refused, and migrating/loading one slot does not modify another slot or active session.
Migration of one slot is evaluated on isolated save documents/save files only.

## 53. Supported concurrency model

One exclusive non-blocking advisory `flock` on the slot `.lock` file serializes publish/load/
inspect/recover operations; a busy slot returns `save.slot_locked` (tested by holding the lock).
Single-writer per slot is supported; simultaneous writers are not supported. Readers and writers on
the same slot are serialized rather than claiming lock-free concurrent reads. Independent campaigns,
slots, sessions and migration candidates are isolated in-process and on disk. No concurrent
multi-process durability or lock guarantee is claimed where `flock` is unsupported or bypassed.

## 54. Independently authored profile demonstrations

ROM-free fixtures reuse/adapt existing M8 CT-compatible and civic profiles under
`campaigns/persistence_ct_slice` and `campaigns/persistence_civic_slice`:

- CT slice (`battle_ct_slice`): ATB profile with hp/mp/attack/defense/speed attributes, poison/guard/
  stun statuses, strike/lunge/mend/venom/guard actions, sword/vest/charm equipment, hero/healer/imp
  characters, skirmish encounter, xp/gold rewards and `cleared` flag; `battle.ct` schema v3 with
  battles/cleared/last_location/trophy/wins/streak; `mod.ct` schema v2 with charge/note/primed.
- Civic slice (`battle_civic_slice`): round profile with vitality/focus/resolve/wit/poise/rank,
  doubt/fortified/awe statuses, debate/rally/sabotage/shieldwall/reposition actions, ledger/badge/
  sash equipment, speaker/clerk/advocate/heckler characters, council encounter and standing reward;
  `battle.civic` schema v3 with favors/ratified/motion_title/amendments; `mod.civic` schema v3 with
  favors/ratified/motion_title/amendments.

Additional fixtures: `persistence_field_slice` (scripted field interactions/waits/handover and
field/event boundaries), `persistence_presentation_slice` (scripted presentation show/provider
reconstruction), `persistence_migration_v1` and `persistence_migration_v3` (migration schema v1 and
v1→v2→v3 package with same campaign identity). All authored fixture files total 47,001 bytes. Both
profiles use the same engine persistence infrastructure and serialize/restore complete battle/roster/
namespaced state with equal fingerprints.

## 55. Author-level extensibility demonstration

Tests edit/copy authored packages without rebuilding C++: CT schema evolution v1→v3 and mod v1→v2
are resolved/migrated by the existing executable; civic fixture append schema v4 plus migration v3→v4
adds text `motto` default `ready` and migrates an existing civic save loadably; package version update
without schema change is directly compatible; migration fixture v1→v3 changes package version and
schema declarations while preserving campaign identity; replacement/namespace-change declarations
are authored metadata. Headless tool demonstrates authored fixture migration end-to-end. No C++
profile switch or Chrono Trigger universal schema is used.

## 56. Headless persistence commands

Executable `build/dev-debug/bin/gorgon-ritcher-persistence` (`CT::PersistenceTool`) requires no ROM
and no SDL3 initialization. Commands: `create`, `inspect`, `load`, `continue`, `compatibility`,
`migrate`, `recover`, `diagnostics`; `--help`/usage documents options (`--campaign-root`,
`--campaign-id`, `--seed`, `--advance`, repeated `--section PACKAGE:NAMESPACE`, repeated
`--field NAMESPACE:NAME=VALUE`, repeated `--grant SCRIPT_ID=CAP,...`, `--save`, `--out`, `--root`,
`--slot`). Correction: publish and recover commands print a structured `publication` line
(`disposition`, `boundary_crossed`, `generation`, `synchronization`, `previous_recoverable`,
`recovery_recommended`, `retry_new_generation`), exit `3` for committed synchronization failure,
`1` for pre-commit failure and `0` for success/unsupported-synchronization success; section
printing includes `owner_version`. Pinned M9 references were updated only for these authorized
representation/output changes (closure report §28). Actual demonstrations (run from repository
root; commands below remain the reproduction commands):

```sh
BIN=build/dev-debug/bin/gorgon-ritcher-persistence
TMP=$(mktemp -d)
# Create legacy migration fixture save (schema v1, progress=250)
$BIN --command create --campaign-root campaigns/persistence_migration_v1 \
  --campaign-id migration.slice:campaign.definition/journey --seed 5 --advance 2 \
  --section migration_pkg:migration.state --field migration.state:progress=250 \
  --out "$TMP/old.save"
# Evaluate compatibility/migrate v1 -> v3 through two steps
$BIN --command compatibility --campaign-root campaigns/persistence_migration_v3 \
  --campaign-id migration.slice:campaign.definition/journey --save "$TMP/old.save"
$BIN --command migrate --campaign-root campaigns/persistence_migration_v3 \
  --campaign-id migration.slice:campaign.definition/journey --save "$TMP/old.save" \
  --out "$TMP/new.save"
$BIN --command inspect --save "$TMP/new.save"
$BIN --command load --campaign-root campaigns/persistence_migration_v3 \
  --campaign-id migration.slice:campaign.definition/journey --save "$TMP/new.save"
$BIN --command continue --campaign-root campaigns/persistence_migration_v3 \
  --campaign-id migration.slice:campaign.definition/journey --save "$TMP/new.save" --advance 2
# CT slice create/publish, inspect, load, continue, compatibility, diagnostics, recover
$BIN --command create --campaign-root campaigns/persistence_ct_slice \
  --campaign-id battle.ct:campaign.definition/skirmish --seed 42 \
  --grant battle.ct:script.definition/rules=rules.hook \
  --section battle_ct_slice:battle.ct \
  --field battle.ct:battles=2 --field battle.ct:cleared=true \
  --field battle.ct:last_location=outpost --field battle.ct:trophy=battle.ct:battle.equipment/blade \
  --field battle.ct:wins=1 --field battle.ct:streak=0 \
  --section mod_ct:mod.ct --field mod.ct:charge=4 --field mod.ct:note=camp \
  --field mod.ct:primed=true --root "$TMP/saves" --slot one --out "$TMP/ct.save"
$BIN --command inspect --save "$TMP/ct.save"
$BIN --command load --campaign-root campaigns/persistence_ct_slice \
  --campaign-id battle.ct:campaign.definition/skirmish --save "$TMP/ct.save"
$BIN --command continue --campaign-root campaigns/persistence_ct_slice \
  --campaign-id battle.ct:campaign.definition/skirmish --save "$TMP/ct.save" --advance 2
$BIN --command compatibility --campaign-root campaigns/persistence_ct_slice \
  --campaign-id battle.ct:campaign.definition/skirmish --save "$TMP/ct.save"
$BIN --command diagnostics --root "$TMP/saves" \
  --campaign-id battle.ct:campaign.definition/skirmish --slot one
$BIN --command recover --root "$TMP/saves" \
  --campaign-id battle.ct:campaign.definition/skirmish --slot one
```

Structured refusal is also demonstrated by evaluating `new.save` against the old v1 content root
(`--command compatibility --campaign-root campaigns/persistence_migration_v1 ...`), producing exit 1
with `loadable=0` and `code=save.unsupported_schema`. The CT create command in CTest publishes with
an empty save root, deletes that root and repeats to pin the second-publication generation and
deterministic output/artifact. All commands require no original ROM.

## 57. Resource and performance calibration

`tools/m9_budget/main.cpp` (`ct_m9_budget`) measures representative synthetic/persisted state in
Release (`build/m9-pinned-release/bin/ct_m9_budget`, observed Apple Silicon macOS; times are one
observed run, not thresholds). Fixture save payloads are serialized bytes; authored fixture sizes
are listed in §54.

| Dimension | Scale | Serialized bytes | Observed serialize ms | Observed parse ms | Ref/result |
|---|---|---:|---:|---:|---|
| Roster | 16 / 512 / 2048 entries | 3,259 / 66,663 / 264,319 | 0.019 / 0.187 / 0.781 | 0.039 / 0.467 / 1.748 | required refs 22 / 518 / 2054 |
| World | 32 / 512 / 2048 entities (actors/objects) | 2,295 / 18,551 / 71,551 | 0.009 / 0.049 / 0.179 | 0.035 / 0.118 / 0.425 | scales linearly |
| Namespaced sections | 1 / 8 / 32 / 64 | 1,466 / 3,069 / 8,565 / 15,893 | 0.005 / 0.010 / 0.028 / 0.047 | 0.016 / 0.027 / 0.063 / 0.105 | max sections 64 |
| Payload size | 1/4/16/64 sections × 16 fields × 1 KiB text | 18,076 / 68,593 / 270,661 / 1,078,933 | 0.060 / 0.229 / 0.908 / 3.772 | 0.101 / 0.355 / 1.391 / 5.145 | below 4 MiB file bound |
| Required references | 64 / 512 / 2048 | 4,238 / 27,982 / 109,390 | 0.019 / 0.074 / 0.288 | 0.036 / 0.194 / 0.699 | max references 4096 |
| Migration chain | versions 2 / 8 / 16 / 17 (edges 1/7/15/16) | n/a | n/a | total load/eval 0.012 / 0.004 / 0.005 / 0.005 ms | steps 1/7/15/16; 18 versions/17 edges rejected `migration_resource_exhausted` (0.006 ms) |
| Repeated save/load | 50 iterations, 1,579-byte payload | 1,579 | per iteration 0.026 ms | — | total 1.299 ms, fingerprint `90601CDCCB4AFF7` |
| Recovery artifacts | 1 / 4 / 8 / 16 staging files | n/a | total recovery 0.160 / 0.280 / 0.305 / 0.524 ms | — | cleaned 1/4/8/16; 17 rejected `save.limit_exceeded` (0.043 ms) |

Bounds verification in the same tool confirms five configured rejections: file bytes, string bytes,
section count, reference count and collection count, each `save.limit_exceeded`. A process
`getrusage(RUSAGE_SELF)` raw max-RSS observation was `17088512` (platform raw units; includes the
measurement executable and all test fixtures, not a per-operation allocation profile). No per-tick
persistence overhead exists: capture/serialization occur only on explicit save/load operations.
Scaling is linear for roster/world/sections/payload/references; migration chain/section counts are
bounded by configured limits; recovery time grows linearly with bounded staging artifacts.
Authored policy limits (profiles/package metadata), implementation resource limits (`SaveLimits`)
and representation limits (64-bit integers, bounded text) are distinct. M8 budget/capacity remains
verified (§68).

## 58. Negative verification

`ct_m9_test_persistence` (245 `TEST_CHECK` assertions across nine test groups, executed in Debug,
Release, ASan+UBSan and pinned offline Release) covers §36 cases via production paths: malformed
envelope, unsupported envelope version, invalid campaign identity, wrong campaign selection,
duplicate section, invalid namespace ownership, invalid schema version, missing package/incompatible
package update/missing required definition, invalid reference remapping/ownership scope,
incompatible content-family replacement, missing/ambiguous/cyclic/future migration, migration
operation failure/resource exhaustion/invalid post-migration state, oversized save/collection/
string/section, integer overflow, invalid encoding, invalid slot/path traversal, symlink refusals,
partial write/write/sync/backup/publication/cleanup/staging/directory-sync faults, corrupted recovery
artifact/ambiguous recovery/uncommitted staging only/no valid save, unsupported active execution
states, foreign/stale handles, duplicate reward application, RNG restoration failure, campaign/slot
isolation attempts, and failed restoration leaving active session unchanged. Specific assertions and
codes are listed in §50 and §72–§73.

## 59. Standing DRY review evidence

`python3 verification/dry/duplication_review.py` was run (default normalized token window 28):
`cross-file candidates=3950`; raw count is not an acceptance threshold. Semantic review of M9
candidates found no duplicate authoritative state model or package registry. Reused existing
mechanisms: `ContentID`/`ContentNamespace`/`PackageID`/`PackageVersion` and content-family parsing,
typed references/family validation, resolved content/provenance, structured `Core::Status`
diagnostics/categories, `FNV1a64Hasher`/`HexU64`/`AppendHexU64`, checked ASCII/text helpers,
existing simulation/field/battle/event/presentation snapshots, and `tests/test_file_support.hpp`
temporary directories/file helpers. Truly domain-specific code retained separately: save token
grammar/parser/reference recomputation, compatibility/migration graph validation, POSIX storage
system-call wrappers and CLI option parsing. Local `ParseU64`/`ParseI64` wrappers use standard
`std::from_chars` because no first-party decimal CLI helper exists; they enforce tool-boundary
parsing and do not duplicate content/save identity parsing. No speculative shared framework was
introduced; duplicated `Status::Error`/diagnostic formatting snippets are conventional small domain
helpers with independent ownership. No M9 consolidation defect required reopening accepted M8 work.

## 60. Naming convention verification

`ct_naming_check` passed: `first-party C++ identifiers conform to naming conventions; first-party
CMake namespaced targets conform to PascalCase CT conventions (362 declared type names, 15 CMake
namespaced target aliases inspected)`. `ct_naming_verifier_tests` ran 6 tests OK. New code follows
PascalCase `CT::Persistence`, PascalCase types/functions/constants/enumerators, no `k` prefixes,
lowerCamelCase variables/members with trailing underscore for private/protected members (storage
private helpers/fields), full acronym spelling (`TestRNGFailure...`, `RNG`, `SaveToSlot`),
PascalCase first-party CMake targets/aliases (`ct_persistence`/`CT::Persistence`,
`ct_persistence_tool`/`CT::PersistenceTool`), existing snake_case filenames/directories, no
`detail`/`Detail` namespaces. No verifier weakening was needed; the one M9 identifier violation
(`TestRng...`) was renamed to `TestRNGFailureAndActiveSessionIsolation`.

## 61. Inherited contract corrections

- `CompileLuauSource()` doc claimed bytecode is received only on success while implementation clears
  output before validation. Corrected the contract documentation to state output is cleared before
  validation and receives compiled bytecode only on success (empty on failure), preserving caller
  behavior; source comment in `src/scripting/luau_infrastructure.hpp` records the contract.
- Shared Luau infrastructure obtains `ExecutionLimits` from `event_runtime.hpp`: deliberately left
  unchanged because M9 introduced no concrete dependency/reuse need requiring relocation of the
  shared type; existing event/rule runtimes and host API behavior remain unchanged.
- Private authored-parser helpers depend on textual inclusion context (including M9
  `persistence_parse.hpp` inside `authored_content.cpp` anonymous namespace): deliberately left
  unchanged because M9 follows the established private parser-header pattern and introduced no new
  reuse requirement; no unrelated M8 consolidation/naming cleanup was reopened.

## 62. Architectural boundary verification

`ct_m1_boundary_checks` passes, including recognized `include/ct/persistence/` layout, persistence
include-area allowlist, new persistence no-platform/third-party/`content_io` boundary rule,
dependency allowlist for `ct_persistence_tool`, centralized include-root policy, detail-namespace
prohibition, retired naming scan and non-goal token scan (including `m9_demo_check.cmake`).
`CT::Persistence` has no SDL3/EnTT/Luau direct dependency; core/content/sim/campaign/field/battle/
presentation do not depend on persistence; headless persistence tool remains independent of SDL3.
All existing M1–M8 boundary tests remain passing.

## 63. Debug and Release results

- Debug (`build/dev-debug`, Apple Clang C++23, Ninja): full build passed, `ctest --test-dir
  build/dev-debug --output-on-failure` passed **40/40 tests** (previous 37 preserved plus
  `ct_m9_persistence`, `ct_m9_headless_reproducibility`, `ct_m9_budget`; test list has 40 entries
  including existing tests), total ~10.1 s.
- Release (`build/dev-release`, `-DCMAKE_BUILD_TYPE=Release`): full build passed, CTest **40/40**
  passed, total ~8.4 s.
- `ct_m9_headless_reproducibility` passes in Debug, Release, ASan+UBSan and pinned offline Release;
  it verifies deterministic output repetition, all 13 M9 stdout SHA-256 hashes, save artifact sizes/
  hashes, migration steps/fields, idle recovery classification and structured future-schema refusal.

## 64. Sanitizer results and actual coverage

ASan+UBSan (`build/dev-asan`, `-DCMAKE_BUILD_TYPE=Debug -DCT_ENABLE_SANITIZERS=ON`, `ASAN_OPTIONS=
detect_leaks=0`, `UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1`): full build passed, CTest
**40/40** passed (~17.4 s including `ct_m9_persistence` 0.87 s, `ct_m9_headless_reproducibility`
0.72 s, `ct_m9_budget` 0.74 s). Actual coverage: `ct_configure_first_party_target` applies
`-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all` to every first-party
target (64 first-party `.cpp` translation units under `src/`, `tools/`, `tests/` and their linked
first-party libraries; 37 public headers included), and executable targets link
`-fsanitize=address,undefined`. Third-party dependency targets (SDL3, EnTT, Luau) are added
`SYSTEM`/`EXCLUDE_FROM_ALL` by the dependency layer and are not compiled with these flags; system/runtime
libraries are not instrumented. LeakSanitizer is disabled by environment (`detect_leaks=0`); no
MSan/TSan runs; the M2 allocation-count instrumentation is disabled under sanitizers
(`CT_PERF_COUNT_ALLOCATIONS=0` path). Sanitizer findings: none reported (exit 0 across all tests).

## 65. Fresh pinned offline results

Fresh `build/m9-pinned-release` configured with `-DCMAKE_BUILD_TYPE=Release
-DCT_DEPENDENCY_MODE=PINNED -DCT_ALLOW_DEPENDENCY_DOWNLOAD=OFF -DCT_DEPS_DIR="$PWD/.deps"` completed
422 build steps and CTest **40/40** passed (~6.8 s), with no network acquisition. All nine accepted
reference outputs and all M9 deterministic references match in this configuration. The pinned
offline contract is preserved unchanged.

## 66. Doxygen and clang-format results

`cmake --build build/dev-debug --target ct_docs` exited 0 with zero warnings; `Doxyfile` has
`WARN_AS_ERROR = FAIL_ON_WARNINGS` and `QUIET = YES`, so warnings would fail the target. Public
`CT::Persistence` headers, new domain APIs and internal helpers have Doxygen comments matching the
existing documentation policy. `ct_format_check` exited 0 after `ct_format`: `116 first-party C++
files conform to .clang-format`.

## 67. Research-integrity and ROM synthetic results

- `python3 verification/research-integrity/validate_research.py`: **605 checks executed: 605 passed,
  0 failed** (359 requirement identifiers checked: 343 table-style, 16 heading-style).
- `python3 -m unittest discover -s verification/research-integrity -p 'test_*.py'`: **Ran 121 tests
  in 7.443s — OK**.
- `python3 -m unittest discover -s verification/rom -p 'test_romlib.py'`: **Ran 34 tests in 0.002s —
  OK**.
No research corpus/ROM content was modified or added; all M9 fixtures are independently authored
ROM-free content.

## 68. Existing battle budget results

`build/m9-pinned-release/bin/ct_m8_budget` passed with `m8-budget: all measurements completed` and
unchanged observed profile summaries: CT `participants=4 ticks=29 actions_resolved=8
hook_invocations=1734 observations=66 semantic_bytes=5987 fingerprint=1E1739BA58F26187`; civic
`participants=5 ticks=5 actions_resolved=5 hook_invocations=425 observations=49
semantic_bytes=5925 fingerprint=5118D5A07BE10A5E`; capacity `participants=64 pending=64
encounter_participants=64`; status growth `participants=2 active_statuses=16`; configured limits
unchanged (`participants=256 statuses=64 actions=128 attributes=128 pending=256 ticks=10000
hook_calls_per_tick=100000 deltas_per_hook_output=256 rule_hook_calls=50000`). M8 budget/capacity
verification is preserved.

## 69. All nine accepted reference hash comparisons

Recomputed from the fresh pinned offline Release build using the accepted commands; all nine match
the accepted values unchanged:

| Reference | Accepted SHA-256 | Recomputed |
|---|---|---|
| M2 deterministic headless (`--ticks 8 --seed 42 --dump-trace`) | `737d63265ddbf8d49a7cf0c75e9534868696eb0074155f00bea198763e624d1d` | match |
| M3 content demo (`ct_m3_content_demo`) | `5e25e07896ca57ffc4c49fc17df40e09fe23a45e6f0401343d90f7c7d64b34bb` | match |
| M4 base campaign (`--dump-trace`) | `4f9c4b56b47e90981126966e14cfd67cbb2166d9cb55012bfc93c2e9337039ea` | match |
| M4 Storm Watch (`--dump-trace`) | `81427c0ee9810c76666fecb6472931749f3f84a20444ac1a8c1a09e566341f53` | match |
| M5 scripted demo with trace | `51b9107f39790bfdfa55a05492db30d24960615ce4abcafb18175405d8b8bb31` | match |
| M6 field/world demo | `abb4eb7b4972b02b322d2061ce6348f3172c8b904492436ffc8da19b73671c8e` | match |
| M7 logical presentation | `9f5e1e548ba4ed76549d8e40ecc16d7b72e88fb59ddcc1dd0ff61cd14a6d2376` | match |
| M8 CT-compatible profile | `a4dec23b958405a1eca92039a4208093f372a20de71c6e57f0c84b02ed8a45de` | match |
| M8 civic profile | `f5b360b3a836c91f7ce76343b2b2bd8e6b766e6b691b20fbc6dd5a2013c8495f` | match |

M2–M8 reproducibility CTest checks also pass unchanged in Debug, Release, ASan+UBSan and pinned
offline Release. No accepted reference output was regenerated or replaced.

## 70. New M9 reference outputs

> **Correction cross-reference:** the M9 output/save hashes and sizes in this section are the
> historical pre-correction values from the original completion run. The authorized provenance
> representation and structured publication output changes superseded the affected M9 references;
> all current values, old/new sizes/hashes, exact commands and reasons are recorded in
> [M9 persistence closure](M9-persistence-closure.md) §28. Accepted M2–M8 references were not
> changed.

Exact commands are in §56 (fixture roots: `campaigns/persistence_migration_v1`,
`campaigns/persistence_migration_v3`, `campaigns/persistence_ct_slice`; identities as shown). All
stdout hashes/sizes and save artifact hashes/sizes are pinned by
`tests/m9_demo_check.cmake` / `ct_m9_headless_reproducibility` and reproduced in Debug, Release,
ASan+UBSan and fresh pinned offline Release.

| Output | Command / identity | Bytes | SHA-256 |
|---|---|---:|---|
| Legacy create stdout | `--command create` migration v1, seed 5, advance 2, `progress=250`, `--out old.save` | 888 | `76945767a867bf37334c727f373fb71291e1499438431dc3a045be4128803778` |
| Migration stdout | `--command migrate` destination v3, `old.save` → `new.save` | 1158 | `a9e4ccaf7b4a0cfe71ec15acdffa62148561af2b375c41f4a2d397d02e0eea98` |
| Migrated inspect stdout | `--command inspect --save new.save` | 942 | `c4243bdd87857f8ea88d9ca3bd4ee6babe800df484296fd6e37d752c9c281bf6` |
| Migrated load stdout | `--command load` v3, `new.save` | 168 | `5bad8c61245eed7a0510c9af4828180a166b0838daab59d3a9a2ad6f586cf270` |
| Legacy compatibility stdout | `--command compatibility` v3, `old.save` | 211 | `1551089940aca9da751d8653ad7cde0b3db195b387ea2d0779d4a8a33556e2ef` |
| Migrated continue stdout | `--command continue` v3, `new.save`, advance 2 | 500 | `dfd7e68af76ebd335abb4cced71306b94c27eeb17545aecea23b900fb8a92b60` |
| CT create/publish stdout | `--command create` CT fixture, seed 42, grant rules, 2 sections with fields, `--root ... --slot one --out ct.save` | 1783 | `1c2c5762d196946c50c6951f99e6ba488315d802bd1e03452887f981ad3db455` |
| CT inspect stdout | `--command inspect --save ct.save` | 1781 | `f1dfbe99b7676667c629b376b835c91cfcba11753936eeed68dac64d821778b8` |
| CT load stdout | `--command load` CT fixture, `ct.save` | 168 | `451c5e946177827610d7489da36695ad3a628776417236567bd4c527b44c7946` |
| CT compatibility stdout | `--command compatibility` CT fixture, `ct.save` | 96 | `8018af5e4d777abf0b737b065a2527b9983813e03d47be4d3471d8cb49112b46` |
| CT continue stdout | `--command continue` CT fixture, `ct.save`, advance 2 | 998 | `3ae774e89503e60ed7e801d0128f8210401b2365c57d7f0460845bf26be90c51` |
| CT diagnostics stdout | `--command diagnostics --root saves --slot one` | 318 | `a6ba2f30d32e35e7c986fcfbcc1eca7aace33ef9fbf10e499ab439f1ffdf3a48` |
| CT recover stdout | `--command recover --root saves --slot one` | 73 | `369a977421c3a52720d2d929458de927e51f34bb5ebb4cbc357e6605245cb2a2` |
| `old.save` artifact | migration v1 source save | 960 | `3fc2880f013154d5743423e28164ff9666791b14c6d49d464cffa0df21229d1e` |
| `new.save` artifact | migrated v3 destination save | 986 | `601627414eaf767caa45ca1ec9e29bb0e1fac55bb335c26babcf4d6ceb5f3252` |
| `ct.save` artifact | CT published slot save | 1705 | `ef2c13952e868f7e796bdd47fbcfc4c6a575e2cdde37a5fc74f289f33fcad9df` |

Key semantic evidence: migrate stdout reports `compatible_after_migration loadable=1 migrated=1
steps=2`, steps `migration.state:v1->migration.state:v2` and `v2->v3`, fields `score=5` and
`steps=100`; inspect shows schema 3; continue/load print stable lifecycle/ticks/fingerprint; CT save
contains active `battle.ct` schema 3 (six fields) and `mod.ct` schema 2 (three fields); recover idle
shows `recover action=0 recovered=0 generation=1 cleanup_complete=1 artifacts=0`; future-schema
refusal against v1 root exits 1 with `loadable=0` and `code=save.unsupported_schema`.

## 71. Semantic persistence coverage matrix

| Category | Authoritative owner | Semantic identity | Durable representation | Schema version | Capture mechanism | Restore mechanism | Reconstruction policy | Reference validation | Migration policy | Save eligibility restriction | Resource bounds | Verification evidence | Remaining limitations |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Campaign lifecycle | `CampaignSession` | campaign `ContentID` | envelope ID + `campaign` lifecycle | save 1 / campaign state 1 | `CapturePersistentState` via `CaptureCampaignSave` | validation + `RestorePersistentState` in fresh session | validate stage/outcome/counters/flags before commit | campaign/profile content checked | campaign schema explicit; unsupported refused | terminated refused; active/paused/completed allowed | file/sections/collections/references | `TestSaveRoundTripAndEligibility`, `TestProfiles...` | no active campaign handover persistence |
| Campaign progression | `CampaignSession` | stage/outcome `ContentID`s | `currentStage`, `outcome`, `outcomeSuccess` | campaign state 1 | `CapturePersistentState` | `RestorePersistentState` | validate against resolved stage/outcome | typed IDs validated | renames via remap ops | completed/paused/active allowed | strings/collection | roundtrip/headless continue | none beyond explicit migration mapping |
| Counters | `CampaignSession` | counter `ContentID` | canonical sorted counter ID/value pairs | campaign state 1 | `CapturePersistentState` | validated restore | range checked against definitions | references validated | remap supported | active/paused/completed | maxCollectionItems | roundtrip, civic/CT, budget | none |
| Flags | `CampaignSession` | flag `ContentID` | canonical sorted flag ID/bool pairs | campaign state 1 | `CapturePersistentState` | validated restore | boolean restore | references validated | remap supported | active/paused/completed | maxCollectionItems | field/CT/civic tests | none |
| Settings | `CampaignSession` | presentation show/locale/focus | envelope/campaign fields (`presentation_show`, locale, focus) | campaign state 1 | `CapturePersistentState` | fresh `PresentationSession` reconstruction | durable settings only; frames rebuilt | show ID validated | remap supported | pending presentation signals refused | string bounds | presentation boundary test | transient playback not resumed |
| Roster | `BattleCampaignState` | character `ContentID` | canonical sorted `battle_roster` entries | campaign state 1 | `CapturePersistentState` | `ValidateBattleCampaignState` + restore | stable semantic IDs; sorted | character refs validated | remap/rename via migration | active battle handover refused; completed allowed | maxCollectionItems | CT/civic battle roundtrip | no active battle session persistence |
| Attributes | `BattleCampaignState` | character/profile attributes | roster/progression state owned by battle domain | campaign state 1 | captured through battle state | restored through battle state | validated against resolved profile | profile refs validated | package/profile compatibility | as roster | collection/string | CT/civic roundtrip | profile-specific semantic values, not universal schema |
| Equipment | `BattleCampaignState` | equipment `ContentID` | sorted equipment IDs per roster entry | campaign state 1 | captured through battle state | restored through battle state | validated resolved equipment refs | `CheckResolvedReference` | explicit remap/rename | as roster | maxCollectionItems | CT/civic roundtrip, remap test | none |
| Abilities | `BattleCampaignState` / profile | character action/loadout content IDs | represented in roster/battle campaign state where supported | campaign state 1 | battle state capture | battle state restore | resolved profile validation | content refs validated | profile compatibility/migration | as roster | collection | CT/civic battle tests | profile-owned loadout semantics; no universal ability list |
| Progression | `BattleCampaignState` | character ID + experience/level | roster experience/level fields | campaign state 1 | captured through battle state | restored through battle state | validated progression values | character refs validated | migration compatible | as roster | collection | CT/civic tests; duplicate reward test | authored progression policy remains profile-owned |
| Persistent statuses | battle profile/campaign state | status `ContentID` within battle outcomes/state | persistent campaign-facing status/outcome state where represented | campaign state 1 | battle state capture | battle state restore | validated by profile | nested status refs validated | profile compatibility | active battle status execution refused; completed state allowed | collection | CT/civic profile tests; M8 profile statuses | active per-participant status execution not persisted |
| Field location | `FieldRuntime` | field world/place `ContentID`/local ID | field header, place, leader snapshot | campaign state 1 (field snapshot v1) | `FieldRuntime` snapshot capture | validated field restore | scene entities reconstructed | world/place/actor/object refs validated | remap world/place IDs supported | pending command/interaction/handover refused | field collection/string | field test/headless field fixture | none |
| Persistent actors | `FieldRuntime` | local `FieldActorID` | active + retained persistent actor records | field snapshot 1 / campaign state 1 | field snapshot | validated restore | persistent semantic identity retained; new handles | actor IDs validated | remap IDs via migration | boundary restricted | collection | field restore test | local IDs scoped to field world |
| Persistent objects | `FieldRuntime` | local `FieldObjectID` | active + retained object records (solid/leftPlay) | field snapshot 1 / campaign state 1 | field snapshot | validated restore | object state reconstructed | object IDs validated | remap IDs via migration | boundary restricted | collection | field restore test | local IDs scoped to field world |
| Scene-local entities | `EntityStore`/`FieldRuntime` | entity ordinal + semantic role | simulation entity snapshot + field active records | sim snapshot v1 / field snapshot 1 | simulation/field snapshot | existing entity store reconstruction | new runtime handles; old handles stale/foreign | component refs validated | not individually migrated; content refs explicit | boundary restricted | collection bounds | handle stale/foreign tests, field restore | no raw EnTT/registry/layout persistence |
| Battle results | `BattleCampaignState` | outcome/token identity | outcome ledger, applied outcome tokens, consequences | campaign state 1 | battle state capture | battle state restore | completed outcome only | outcome/content refs validated | profile compatibility/remap | active battle refused | collection/string | CT/civic battle tests | no in-progress battle save/resume |
| Reward application state | `BattleCampaignState` | applied outcome token + counters | `battle_applied`, counter/flag totals | campaign state 1 | battle state capture | restored ledger/totals | duplicate application refused | outcomes/counters refs validated | migration compatible | after completed battle allowed | collection | duplicate reward test | none |
| Active battle state | `BattleSession`/`CampaignSession` | battle/session token | **not persisted** | n/a | refusal | n/a | no reconstruction; explicit refusal | n/a | n/a | active handover refused `campaign.battle_active` | n/a | refusal test | future milestones may define active battle profile support |
| Pending battle actions | `BattleSession` | participant/action identity | **not persisted** | n/a | refusal (active battle) | n/a | no reconstruction | n/a | n/a | refused | n/a | active battle boundary test | active battle execution unsupported |
| RNG streams | `Sim::Simulation` | named stream ID (`campaign`, `battle`, etc.) | stream ID/seed/state/counter records | sim snapshot v1 | simulation snapshot capture | `RestoreRNGState`/stream state replacement | restore without draw; fresh session seed only constructs | stream names/state validated | no implicit migration; explicit schema | active transaction boundaries | collection bounds | field continuation/RNG test, budget | RNG splitmix/stream contract remains M2-owned |
| Logical clock | `Sim::Simulation` | logical tick/clock state | completed ticks/pause/schedule fields | sim snapshot v1 | simulation snapshot | validated simulation restore | pause flag/tick consistency checked | no content ref | versioned snapshot | active/paused | numeric bounds | campaign/field roundtrip | no real-time wall clock persistence |
| Event execution state (terminal) | `Scripting::EventRuntime` | context ID + event/script IDs | terminal context metadata + next context ID | campaign state 1 / event snapshot M9 | terminal context snapshot | validated restore into fresh runtime | metadata history only, no VM threads | event/script/trigger/actor refs validated | remap IDs via migration | only terminal contexts | maxEventContexts/strings | field save/restore test | no VM memory/bytecode cache persistence |
| Pending continuations | `Scripting::EventRuntime` | context/thread identity | **not persisted** | n/a | refusal `campaign.execution_state_unsupported` | n/a | no coroutine stack/host continuation reconstruction | n/a | n/a | queued/running/waiting/suspended refused | n/a | waiting-context refusal test | arbitrary coroutine restoration intentionally unsupported |
| Presentation state | `PresentationSession`/campaign | show ID, locale, focus | show/locale/focus + last field interaction descriptor | campaign state 1 | capture settings via campaign | fresh presentation session + provider reconstruction | scene/UI/cue rebuilt from semantic state | show/profile refs validated | remap supported | pending presentation signals refused | string bounds | presentation boundary test | renderer/audio/GPU/provider handles and frame history transient |
| Namespaced package state | `Persistence` host state | namespace + owner package | sorted typed section fields + lifecycle | per-section authored schema versions | `CreateNamespaceSection`/capture validation | schema validate/migrate/restore outputs | active/inactive retention; no capability grant inactive | typed refs + expected family | explicit bounded migration/replacement | owner/schema/profile compatibility | section/field/string/ref/migration limits | lifecycle/compat/migration tests, budget | no sandboxed untrusted plugin migrations |
| Content-set compatibility | `Content` catalog/resolved content | revision + fingerprint evidence + package records | envelope content revision/fingerprint/packages/refs | save 1 | capture/recompute refs | destination resolve/validate | explicit policy; no fingerprint shortcut | all required references checked | migration remaps/renames | incompatible/missing refused | max references/packages | compatibility/missing-content tests | fingerprint is evidence, not cryptographic identity |
| Profile compatibility | authored `persistence_profile` | profile name/version | envelope profile name/version | profile metadata | capture from resolved profile | destination profile check | transition/version mismatch refused | profile metadata validated | explicit refuse/version policy | profile mismatch refused | profile token bounds | profile transition tests, two profiles | no automatic profile conversion unless authored policy supports it |

## 72. Compatibility and migration fixture matrix

| Required fixture / behavior | Executable evidence | Result |
|---|---|---|
| 1. Valid current-version save | CT/civic capture/parse/load tests; CT headless create/inspect/load | `DirectlyCompatible`, round-trip equal |
| 2. Valid older-version save | Migration v1 `old.save`; CT v1 temp fixtures | parsed/loadable via migration; source preserved |
| 3. Direct migration | CT/mod one-step schema transitions (`add primed`, etc.); package version-only update | `CompatibleAfterMigration`/`DirectlyCompatible` |
| 4. Multi-step migration | CT `battle.ct` v1→v2→v3 + `mod.ct` v1→v2; migration fixture v1→v2→v3 | 3 steps tested, 2 steps headless; values expected |
| 5. Compatible package installation | Active sections created/validated by selected package; CT create | active schema/fields validated |
| 6. Compatible package update | Version-only CT package edit; civic v3→v4 appended migration | `DirectlyCompatible` / `CompatibleAfterMigration` |
| 7. Incompatible package update | CT package schema advanced without migration; civic schema update | `MissingMigration` / refusal, source preserved |
| 8. Explicit content-reference rename | CT temp package remap blade→armblade migration | migrated field/reference updated |
| 9. Missing required definition | Mutated CT section reference to missing equipment | `MissingRequiredContent`, `save.missing_definition` |
| 10. Removed package state retention or refusal | CT root removes mod_ct, load retains inactive; resave | `InactiveStateRetained`, `save.missing_package`, fields preserved |
| 11. Package reinstallation | Reinstall original mod_ct over retained state | active restoration with `primed` preserved; incompatible reinstall stays inactive |
| 12. Explicit package replacement | `mod_ct_replacement` declares `persistence_replacement mod_ct 1.0.0 mod.ct mod.ct2` + rename/remove migration | active `mod.ct2` state owner replacement, values preserved |
| 13. Failed migration preserving source | Migration invalid operation set/transform and invalid post-state tests | failure, source document unchanged |
| 14. Ambiguous migration rejection | Duplicate outgoing migration definitions; ambiguous replacement | `AmbiguousMigration` |
| 15. Unsupported profile transition | CT save against civic destination; profile version 1→2 | `UnsupportedProfileTransition` (`save.profile_transition`/`save.profile_version`) |
| 16. Campaign isolation | CT/civic sessions; copying civic save into CT slot | campaign mismatch refused; separate sessions restored independently |
| 17. Save slot isolation | CT slots `slot_one`/`slot_two`, forged same-dir document, migration/load slot one | slot one unchanged; mismatch refused |
| 18. Interrupted-publication recovery | Storage recovery tests: backup promotion, staging cleanup, staging-only refusal, corrupt active, ambiguous, faults/retry | validated-generation recovery/idempotent; staging never promoted |
| 19. Deterministic post-restore gameplay continuation | Field test five moves with RNG/state/fingerprint equality; headless load/continue pins | equivalent semantic output/RNG/state |
| 20. Unsupported active-execution save refusal | Pending field move, waiting event context, active battle handover tests | `campaign.execution_state_unsupported` / `campaign.battle_active` |

## 73. Recovery and fault-injection matrix

| Scenario / injected point | Expected behavior | Test evidence |
|---|---|---|
| `StorageFault::CreateStaging` | `save.create_failed`; previous active recoverable | `TestStoragePublicationAndRecovery` fault loop |
| `StorageFault::PartialWrite` | bounded partial write then `save.write_failed`; previous active intact | same |
| `StorageFault::Write` | `save.write_failed`; previous active intact | same |
| `StorageFault::SyncFile` | `save.sync_failed`; previous active intact | same |
| `StorageFault::InvalidStagedData` | read-back validation rejects `save.invalid_staged_data`; previous active intact | same |
| `StorageFault::BackupRename` | `save.backup_rename_failed`; previous active intact | same |
| `StorageFault::PublishRename` | `save.publish_failed`; rollback/previous active recoverable | same; recovery promotion fault test |
| `StorageFault::Cleanup` | `save.cleanup_failed`; active save valid/cleanupComplete false when after current | fault loop; recovery cleanup fault + retry |
| `StorageFault::DirectorySync` | `save.directory_sync_failed`; committed sync failure result with actual generation, new current visible, backup retained | fault loop asserts structured result, active load/inspection |
| `StorageFault::DirectorySyncUnsupported` | committed publication with `Unsupported` sync outcome; status ok | dedicated unsupported-directory-sync test |
| `StorageFault::RollbackRename` | pre-commit publish failure with previous backup recoverable; recovery promotes backup | dedicated rollback-rename-failure test; repeated recovery |
| Recovery promotion + directory sync failure/unsupported | `PromotedPrevious` with structured committed publication result; repeated recovery idempotent | recovery publication tests |
| Valid current + stale staging | `CleanedStaging`, staging removed, current authoritative | `recovery_cleanup` test; idempotent repeat |
| Valid backup promotion | `PromotedPrevious`, generation restored, staging cleaned; repeat action none | `recovery_promote` test |
| Only uncommitted valid staging | `save.uncommitted_staging_only`, staging never promoted | `recovery_stage_only` test |
| Corrupt current + valid backup | backup promoted; current becomes valid backup bytes | `recovery_corrupt_current` test |
| Corrupt current + corrupt/absent backup | `save.no_valid_save`; corrupt artifacts left untouched | `recovery_none` test |
| Valid current + newer/equal-different valid backup | `save.recovery_ambiguous`; no mutation | `recovery_ambiguous` test |
| Recovery cleanup/publish faults | structured cleanup/publish fault; retry succeeds, previous recoverable | `recovery_cleanup_fault`, `recovery_promote_fault` |
| Source validation/migration operation/destination failures | source/destination unchanged; structured failure | compatibility negative tests |
| Migration resource exhaustion | chain/work limits yield `MigrationResourceExhausted` | compatibility tests; budget headings |
| Staging artifact count bound | >16 staging files -> `save.limit_exceeded` before mutation | budget tool; recovery implementation path |
| Slot lock contention | `save.slot_locked` for concurrent holder | `TestSlotIsolationAndSecurity` |

Simulated faults do not establish real power-loss behavior (§47, §49).

## 74. Known limitations and unsupported states

- Active battle sessions, pending battle actions and active battle handovers are not persisted;
  active field commands/interactions and non-terminal event contexts (including suspended Luau
  coroutines/host continuations) are explicitly refused, not restored. Future profiles may define
  supported mid-battle boundaries.
- The `ct-save-v1` representation, FNV-1a integrity, migration model and limits are provisional M9
  contracts; FNV-1a provides corruption/change detection only, not cryptographic authenticity.
- Filesystem guarantees are verified on Apple Silicon macOS; Windows/Linux behavior, network
  filesystems and power-loss durability are not verified. Directory `fsync` unsupported codes are
  tolerated as documented platform limitations. `flock` is advisory and not a security boundary;
  symlink checks have residual TOCTOU limitations against hostile local processes.
- Presentation transient playback is reconstructed from semantic state rather than resumed frame-
  exactly; renderer/audio/provider handles and recordings are not persisted.
- No original SRAM compatibility, original-save conversion, ROM execution, final save-management UI,
  migration-authoring UI, arbitrary native migration plugins or final rendering/audio backend exists.
- Campaign profile compatibility is explicit; automatic profile conversion is refused unless an
  authored explicit policy/migration supports it. No universal HP/MP/inventory/equipment-slot/party/
  battle schema was introduced.
- Resource measurements are single-run observations on the verified platform, not acceptance
  thresholds or portability guarantees; process max-RSS is a whole-process observation only.
- Active trace buffers/provider recording history are excluded/transient.

## 75. Remaining deferred decisions

R6-DEC-016 is resolved M9-locally; the resolution remains provisional and does not select a final
permanent serialization format, cryptographic integrity mechanism or future active-battle/event
continuation persistence format. M10–M13 and R7 remain unauthorized and unaffected. Future owner
decisions may revise save format/limits/migration extensions, durability contracts across platforms,
active-battle persistence boundaries, and any final production save-management tooling. No M9
decision authorizes new foundational dependencies, original-game data or conversion functionality.

## 76. Local commit sequence and clean working-tree status

Commits in this authorized sequence (all local; no push/amend/history rewrite):

1. `5319a84` Record M8 acceptance and resolve M9 persistence deferred decision (pre-implementation
   record; README and M8 owner acceptance).
2. `5f902e1` Add authored package persistence schemas and bounded migration metadata.
3. `97db227` Format authored persistence metadata ingestion.
4. `396d5ce` Add authoritative semantic snapshot and restoration APIs.
5. `094f025` Implement provisional semantic save representation and validation.
6. `4b6af7b` Add explicit compatibility evaluation and bounded migrations.
7. `fa37424` Add staged slot publication, recovery and campaign persistence facade.
8. `66fadf5` Add M9 authored persistence fixtures and headless demonstration tool.
9. `658b1e5` Add focused M9 persistence and resource calibration verification.
10. Final documentation commit: synchronized `M9-deferred-decisions.md`, this
    `M9-semantic-persistence.md`, and README status/commands update.

The working tree is clean after the final documentation commit. No build artifacts/dependencies/
temporary files/ROM data were committed. The final implementation revision is `658b1e5`; the final
documentation commit is the next local HEAD (reported on completion).

## 77. M9 acceptance readiness assessment

M9 is ready for owner acceptance review against §41: R6-DEC-016 has a concrete documented resolution;
semantic campaign/roster/flags/settings/progression/RNG saves and restoration work; existing field,
scripting, battle and presentation systems integrate at documented supported boundaries with
explicit refusal of unsupported active execution; namespaced state is versioned, owned and isolated
with inactive retention/reinstall/replacement lifecycle; compatibility evaluation is explicit;
deterministic bounded migration with source/destination validation and transactional preservation is
implemented; staged publication and validated-generation recovery work under documented guarantees
with fault injection; missing/renamed/removed/replaced content yields structured diagnostics with no
tested state-loss transition; two materially different authored profiles and authored schema
evolution without C++ rebuild are demonstrated; deterministic continuation is verified; all nine
accepted reference hashes are unchanged; Debug/Release/ASan+UBSan/pinned offline builds and all 40
CTest tests pass; Doxygen/format/naming/boundary/DRY/research/ROM/M8-budget gates pass; and the
remaining limitations above are accurately documented. Formal M9 acceptance remains an owner
decision; M9 stops here without beginning M10 or R7.
