# M4 — Campaign Lifecycle and ROM-Free Authored Campaign Report

**Status:** Accepted by the owner on 2027-01-01 at
`a170f6dfd48313eb6db3a79f6174f5f34e04a4b1`, limited to the actual implementation and
verified Apple Silicon macOS scope. M5 was separately authorized; M6–M13 and R7 remain
unauthorized (see `R6-owner-decisions.md` §9).
**Authorization:** Owner M4 implementation authorization (2027-01-01), following formal
owner acceptance of M3 at `2f570ecbd6e7c3ae2ab5172a9989b79e3a758dde`.
**Accepted baseline:** `GR-REQ-BASELINE-01` — ACCEPTED — FROZEN.
**Scope:** M4 campaign identity/definition, family-aware editable authored content,
filesystem ingestion, campaign bootstrap and lifecycle, state-dependent progression,
deterministic campaign execution and ROM-free authored demonstration only. M5–M13 and R7
remain unauthorized.

This record owns the M4-local resolutions of `R6-DEC-009` and `R6-DEC-010` (both F3) and
the bounded implementation plan. No accepted requirement or ADR is changed. Results below
distinguish implemented behavior, actually verified behavior, synthetic verification,
independently authored campaign verification, documented guarantees, unverified
assumptions and deferred future functionality.

## 1. M4-local decisions

### R6-DEC-009 — Campaign manifest, bootstrap, profile selection, progression/ending hooks and standalone form

**Resolution (M4-local, F3):**

- Campaign identity is a typed semantic content identity
  `<namespace>:campaign.definition/<local-name>`. A `campaign.definition` definition
  supplies human-readable label/description, the resolution profile name, explicit root
  package identities, and a typed reference to a `campaign.bootstrap` definition.
- A `campaign.bootstrap` definition names the initial `campaign.stage` and explicit
  initial `campaign.counter` and `campaign.flag` values. Campaign definitions, bootstrap
  state, counters, flags, stages and terminal outcomes are distinct typed families in the
  unified content model (`campaign.definition`, `campaign.bootstrap`, `campaign.counter`,
  `campaign.flag`, `campaign.stage`, `campaign.outcome`); no campaign is hardcoded in
  engine code and no global campaign registry or singleton exists.
- Launch selection is explicit: caller supplies immutable `ResolvedContent`, campaign
  identity and deterministic seed. The campaign session verifies that the campaign
  definition is active in the resolved content and that the resolved profile name matches
  the definition. A session is published only after complete validation; failed
  bootstrap leaves any caller-owned output unchanged.
- A campaign session owns one independent deterministic `ct::sim::Simulation`, entity
  store and RNG stream named `campaign` seeded from the launch seed. Progression is
  driven by explicit input commands; each accepted input executes exactly one logical
  simulation tick through a registered simulation system. No second clock, RNG or global
  state exists.
- Campaign stage transitions are bounded typed data: a stage maps each valid input name
  to at most one transition with typed counter/flag conditions, ordered typed
  counter/flag effects and a target stage or terminal outcome. Effects are validated
  against a copy of campaign state before any campaign-state mutation. Reaching an
  outcome completes the session. There is no general expression language, scripting,
  event continuation, quest system or production save format.
- Lifecycle states are `active`, `paused`, `completed` and `terminated`. A paused
  session refuses input; a completed or terminated session refuses input, pause, resume,
  terminate and restore. Restart is not an in-place operation: creating a fresh session
  from validated content, campaign identity and seed reinitializes the initial state
  without sharing mutable state. In-memory snapshot/restore is a smoke path only; no
  serialized save format, save slot or migration exists.
- Standalone demonstration form: an authored campaign directory containing plain UTF-8
  `*.ctpkg` package files, launched by `gorgon-ritcher-headless --campaign-root <dir>
  --campaign-id <id>`. Package files are transport inputs only; the logical package
  model remains transport-neutral. No archive, downloader, installer or distribution
  service exists.

### R6-DEC-010 — Family-aware editable representation, canonicalization and unknown-construct policy

**Resolution (M4-local, F3):**

- Selected representation: a plain line-oriented UTF-8 text format with the header
  `format ct-authored-content-v1` and extension `*.ctpkg`. It uses explicit keyword
  lines, quoted labels/descriptions with restricted escaping, decimal integers, canonical
  content/package identifiers and `end`-terminated blocks. It is human-editable,
  source-control-friendly, deterministic and independent of rendering, audio, hardware
  and original-game storage.
- Parser responsibilities: strict encoding/control validation, line and file size and
  nesting limits, duplicate/unknown-field rejection, numeric overflow rejection, block
  termination checks, typed family payload parsing and content/package validation before
  return. Unknown constructs and unknown fields are rejected explicitly; there is no
  opaque-payload exception in this format.
- Relationship to logical packages: parsing produces a validated `ContentPackage` value
  plus a logical source identifier; ingestion builds a `PackageCatalog` separately from
  dependency resolution, composition, immutable resolved content and simulation.
- Normalization/round-trip: parsing and canonical serialization normalize semantic
  collection ordering (owned namespaces, dependencies, definitions, operations, campaign
  root packages, bootstrap entries, stage transitions and conjunction conditions).
  Ordered effect sequences remain authored order because effect order is semantic.
  `serialize_package_canonical()` emits deterministic text, and parse→serialize→parse
  round-trips to an equal package.
- Limitations/boundary: this is a bounded authored-content representation for current
  typed content families, not a final editor project format, binary archive, converter
  output schema or general-purpose serialization framework. Unknown families are
  rejected. Future families extend the parser/serializer alongside their typed
  definitions.
- Filesystem ingestion trust model: the selected campaign root directory is the caller's
  trusted boundary; files inside it are treated as untrusted. Ingestion rejects symlinks,
  path escapes/invalid components, non-regular or unreadable files, oversized files,
  excessive depth/file/line counts and malformed encoding/content. Directory enumeration
  order is normalized by sorting. Concurrent filesystem mutation (TOCTOU) is not
  claimed to be defended.

## 2. Bounded implementation plan (completed)

1. Record M3 acceptance and M4 authorization through existing change control.
2. Record M4-local decisions in this document.
3. Evolve the unified content model with typed campaign families, typed composition
   actions and resolver/serialization support; add `ct::content_io` for authored
   ingestion, parsing and canonical serialization without adding dependencies.
4. Add `ct::campaign` for bootstrap, lifecycle, state-dependent progression, session
   isolation, trace and in-memory snapshot/restore.
5. Integrate ROM-free campaign launch into `gorgon-ritcher-headless`.
6. Author the `aurora_expedition` demonstration campaign with base and modifying
   packages and verify authored-content edits and composition variation without engine
   recompilation.
7. Run Debug/Release/ASan+UBSan, CTest, cross-configuration reproducibility, clean pinned
   offline rebuild, Doxygen, format, validator/regression/ROM tests and whitespace
   checks; complete this report.

## 3. Implementation summary

New architectural modules:

- `ct::content_io` (`content_io/`): authored text parsing, canonical serialization,
  deterministic directory ingestion and authored-campaign resolution helper. It links
  only `ct::content`, uses the standard library and filesystem, and has no platform,
  third-party or campaign dependency.
- `ct::campaign` (`campaign/`): campaign bootstrap, lifecycle, typed progression,
  isolated simulation/entity/RNG ownership, trace and in-memory snapshot/restore. It
  links only `ct::sim` and has no filesystem, ingestion or platform dependency.
- Typed campaign families in the unified content model (`content/`): campaign
  definitions, bootstrap, counters, flags, stages, outcomes, typed references,
  composition replacements/overlays and canonical resolution/serialization through the
  existing resolver.
- `gorgon-ritcher-headless` campaign mode: `--campaign-root`, `--campaign-id`, repeated
  `--input`, `--seed` and `--dump-trace`. The pre-existing deterministic-core mode
  (`--ticks`, `--seed`, `--dump-trace`) is unchanged.
- Authored demonstration campaign: `campaigns/aurora_expedition/base.ctpkg` and
  `campaigns/aurora_expedition/storm_watch.ctpkg`.

## 4. M4 completion report

### 1. Formal M3 owner acceptance record

M3 — Content Identity, Resolution and Composition was accepted by the owner on
2027-01-01 at revision `2f570ecbd6e7c3ae2ab5172a9989b79e3a758dde`, including the reported
implementation/correction commit set, verification evidence and documented limitations.
The acceptance and M4 implementation authorization are recorded in
`docs/research/R6-owner-decisions.md` §8, `docs/research/R6-baseline-freeze.md` §5,
`README.md` and locally committed as
`c6cf036ad2ec40a79e4db1ac21d2921ea9018b33`. M3 was not reopened.

### 2. Starting and final repository revisions

- Starting accepted baseline: `2f570ecbd6e7c3ae2ab5172a9989b79e3a758dde`.
- M4-local decision record: `1933de1de0ae252dcefa1b171f661044d2b4340d`.
- Final implementation/verification revision before this report:
  `8e7f56be3ab9d026a0ea0050414a13cf9388a66c`.
- Final documentation/evidence revision: this commit (parent
  `8e7f56be3ab9d026a0ea0050414a13cf9388a66c`); working tree is clean after the commit.
  No history rewrite and no push occurred.

### 3. M4 implementation disposition

**PASS** for locally verified primary-platform scope (Apple Silicon macOS), based on the
accepted M4 criteria and the authored, synthetic and measured evidence below. Owner
acceptance of M4 is **pending** and is not declared here. Windows and Linux remain
unverified. The demonstrated campaign is a bounded authored slice proving architectural
independence and internal consistency, not Chrono Trigger behavior, full-game
readiness, production persistence, rendering, audio or a complete security proof.

### 4. Actual M4 acceptance criteria and their results

- **Headless ROM-free launch and progression:** PASS. `gorgon-ritcher-headless` ingests
  and launches the independently authored `aurora_expedition` campaign with no ROM,
  converted content, CT identifiers, characters or assets, and progresses through five
  abstract stages (`shore`, `trailhead`, `fork`, `summit_ridge`, `river_bank`) and three
  outcomes (`dawn_discovery`, `river_passage`, `empty_handed`).
- **Multiple cross-referenced content definitions and state-dependent branch/update:**
  PASS. The campaign has cross-referenced campaign/bootstrap/counter/flag/stage/outcome
  definitions; `prepare` requires counter state, `ford` requires the `tide_read` flag
  set by `scout_tide`, and `climb`/`ford`/`turn_back` lead to distinct state-dependent
  outcomes. A second independent `lantern_watch` fixture in the test suite verifies the
  engine does not hardcode the demonstration campaign's progression.
- **Deterministic trace/replay across runs:** PASS. Identical campaign content, seed and
  input sequence produce identical semantic fingerprints and identical trace output
  across runs and across Debug, Release and ASan+UBSan builds (and the clean pinned
  offline Release build); see items 22 and 31.
- **Campaign isolation:** PASS. Independent sessions own independent simulation, entity
  store, RNG stream, counters/flags, lifecycle and tick state while sharing immutable
  resolved content; cross-session entity handles are rejected; interleaved execution
  does not cross-contaminate sessions; see item 14.
- **Deterministic content validation and resolution:** PASS. Authored packages parse,
  validate, normalize, serialize canonically, resolve through the existing deterministic
  resolver and reproduce the same semantic revision from a different filesystem path.
- **No hidden CT dependency or default:** PASS. All demonstration content uses `aurora.*`
  identifiers; boundary and campaign content token scans are clean; no Chrono Trigger
  profile/default exists; all tests run without original-game data.
- **No M5–M12 feature required:** PASS. No scripting, event continuation, traversal,
  presentation, audio, battle, production persistence, converter or editor front end is
  used or implemented.
- **Platform scope:** Apple Silicon macOS verified; Windows x86-64 and Linux x86-64
  unverified.

### 5. Applicable requirements and ADR coverage

- **REQ-GR-006:** Runtime consumes validated native authored content and requires no
  ROM data, cartridge addressing, SNES memory map or converter code. Verified by the
  ROM-free headless launch, authored packages and dependency-boundary checks.
- **REQ-GR-007:** Engine core has no dependency on Chrono Trigger assets/identifiers,
  SNES registers/maps, upstream code or a central distribution service. Verified by the
  boundary/non-goal token scan (including authored campaign content) and module
  dependency allowlists.
- **REQ-GR-031:** Campaigns are first-class profiles/content sets with bootstrap,
  selection, isolated campaign state and no hidden CT base/default. Implemented through
  `campaign.definition` profile/root/bootstrap selection and independent sessions; a
  production save/restore format remains deferred to M9.
- **ADR-R4-001 (engine decomposition):** Exercised by separate dependency-deliberate
  `ct::content_io` (ingestion) and `ct::campaign` (lifecycle/session) modules around
  `ct::content` and `ct::sim`; no universal manager or singleton.
- **ADR-R4-003 (state ownership/persistence boundary):** Exercised by explicit session
  ownership, immutable shared resolved content, isolated mutable session/simulation state
  and in-memory-only snapshot/restore; production persistence is deferred.
- **ADR-R4-005 (scene/cinematic handover execution):** Not materially exercised. Campaign
  progression is abstract stage/outcome progression built on registered simulation
  systems; no scene/handover runtime is implemented in M4.
- **ADR-R4-011 (offline conversion/runtime content boundary):** Exercised by the
  native-content runtime boundary with no runtime ROM structures; conversion itself is
  deferred to M10.
- **ADR-R5-001 (scoped semantic identities/resolution):** Exercised through campaign
  families in the existing typed identity/resolution foundation and canonical
  semantic/provenance separation.
- **ADR-R5-005 (package model/manifests/local vs distributed delivery):** Exercised by
  keeping logical packages transport-neutral while `content_io` ingests local text files;
  no remote repository, installer or distribution service exists.
- **ADR-R5-006 (dependency resolution/mod profiles/lifecycle):** Exercised by explicit
  variants as root package sets with declared dependencies, typed replacement/overlay
  composition, contributor provenance and conflict refusal; install/update/downgrade
  lifecycle remains deferred.
- **ADR-R5-011 (authoring environment/editor architecture):** Exercised at the editable
  native-content and headless-tool boundary; no editor front end is implemented.
- **ADR-R5-013 (original campaigns/total conversions):** Exercised by a standalone
  original campaign with explicit profile/root/bootstrap selection and no hidden CT base.
- **ADR-R5-014 (mod-aware persistence/migration):** Not implemented; M4 provides
  in-memory session snapshot/restore only and does not define a save schema or migration.
- **ADR-R5-015 (presentation/audio/localization extensibility):** Not materially
  exercised; M4 has no presentation, audio or localization services.

No accepted requirement or ADR was amended, weakened or reopened.

### 6. Applicable evidence obligations and their disposition

- **E-R6-12 (synthetic fixture independence and provenance labeling):** Applied.
  Verification distinguishes synthetic fixtures (`test_m3_*`, synthetic simulation
  scenario, programmatic fixtures) from the independently authored ROM-free campaign
  (`campaigns/aurora_expedition`) and from measured build/run output. Demo content is
  original and not claimed as original-game evidence.
- **E-R6-01–E-R6-11, E-R6-13–E-R6-15:** These obligations concern original-runtime
  fidelity, timing, RNG/save reachability, regional content, text/layout, scene/ending,
  visual/audio fidelity, backend feasibility, carry-forward questions, original-save
  import and upstream/corpus execution. M4 makes no fidelity claims in those areas and
  performed no original-game execution, capture, ROM acquisition, upstream converter or
  corpus work. They remain outstanding for later fidelity/backend/conversion milestones.
- **Evidence limitations:** The authored demo and tests establish bounded architecture
  independence and internal consistency on the verified platform. They do not prove
  Chrono Trigger equivalence, production security, save compatibility or full-game
  readiness.

### 7. M4-local deferred decisions and their resolutions

- `R6-DEC-009` (campaign manifest, bootstrap, profile selection, progression/ending
  hooks and standalone form) resolved as recorded in §1. The production dynamic hook /
  event continuation policy remains for M5; final save manifest fields remain for M9;
  final distribution policy remains outside M4.
- `R6-DEC-010` (family-aware editable representation, canonicalization and
  unknown-construct policy) resolved for the M4 slice as `ct-authored-content-v1` with
  strict rejection of unknown constructs and no opaque-payload exception. Final editor
  representation/project format remains for M12; converter schema remains for M10.
- Other deferred decisions (`R6-DEC-011`, `R6-DEC-016`, `R6-DEC-017`, `R6-DEC-021`, etc.)
  remain unresolved and were not implemented. No owner intervention was required beyond
  the existing M4 authorization because no accepted requirement or ADR conflicted with
  ordinary M4-local engineering choices.

### 8. Campaign identity and definition model

- Campaign identity: `<namespace>:campaign.definition/<local-name>`; semantic content
  identity independent of ROM filenames, filesystem paths, pointers, entity handles and
  original resource numbers.
- `CampaignDefinition`: identity, label, description, resolution `profile_name`,
  explicit sorted unique `root_packages` and typed `bootstrap` reference.
- `CampaignBootstrapDefinition`: identity, label, initial stage reference, explicit
  initial counter entries and flag entries.
- `CampaignCounterDefinition` (inclusive `minimum`/`maximum`, default `initial_value`),
  `CampaignFlagDefinition`, `CampaignStageDefinition` (unique input transitions),
  `CampaignOutcomeDefinition` (`success` flag).
- The distinction between campaign identity, campaign definition, content profile,
  immutable resolved content, campaign session, mutable session state, runtime entities
  and contributor/source provenance is preserved by separate types and ownership.
- No mutable global campaign state, universal campaign singleton or process-wide registry
  exists.

### 9. Editable authored-content representation and rationale

- Format: `ct-authored-content-v1`, plain line-oriented UTF-8, extension `*.ctpkg`,
  header `format ct-authored-content-v1`; top-level `package`, `version`, `contributor`,
  optional `origin`, `namespace`, `dependency`, `definition <id> ... end`, and
  `operation <target-id> <replace|overlay|disable|remove> ... end`; comments `#`; CRLF
  accepted; quoted text uses restricted double-quote escaping; decimal signed 64-bit
  integers; typed blocks for each campaign family and for synthetic verification
  families.
- Rationale: human-editable and diffable in source control, explicitly typed per family,
  deterministic ingestion and canonical output, implementable with the approved C++
  standard library without new parser dependencies, independent of rendering/audio/
  hardware and suitable as a base for later shared authoring tools.
- Parser/validation responsibilities: strict UTF-8 and control-character validation,
  line/file/block-depth limits, duplicate-field rejection, unknown-construct rejection,
  block termination enforcement, strict integer parsing with overflow rejection,
  family-specific reference/field validation and `validate_package` before returning.
- Relationship to logical packages: parsing yields a validated transport-neutral
  `ContentPackage`; ingestion collects packages into a `PackageCatalog`; dependency
  resolution, composition and immutable `ResolvedContent` remain separate stages, and
  simulation only consumes `ResolvedContent`.
- Canonicalization: package fields, namespaces, dependencies, definitions, operations,
  campaign roots, initial entries, transitions and conjunction conditions normalize to
  canonical order; effect order remains authored order because it is semantic.
  Parse→serialize→parse round-trips equal packages deterministically.
- Limitations and extension boundary: bounded to current typed families; not a final
  binary archive, editor project format, converter output format, legal/trust framework
  or general serialization framework. Unknown families/constructs are rejected; future
  families extend the parser/serializer alongside their typed model.

### 10. Content ingestion implementation

- `ct::content_io::parse_package_text` performs in-memory parsing/validation only and no
  filesystem access.
- `serialize_package_canonical` emits deterministic canonical text for validated
  packages.
- `ingest_authored_content_directory` performs deterministic directory ingestion:
  validates the selected root is a non-symlink directory, traverses without following
  symbolic links, rejects symlink entries and unsafe path components, includes only
  regular `*.ctpkg` files (other regular files are ignored), sorts relative paths,
  checks configurable file/line/file-count/depth limits, bounds reads to configured size
  and publishes the complete set/catalog only after every file parses and every package
  adds without duplicate package identity.
- `resolve_authored_campaign` locates the unique catalog campaign definition, builds
  its declared `ContentProfile` from `profile_name` and `root_packages`, resolves through
  the existing deterministic resolver and publishes only on verified active campaign
  type/profile consistency.
- Filesystem ingestion is separate from logical package definitions, dependency
  resolution, composition, immutable resolved content and runtime simulation.

### 11. Content model evolution

- Extended the unified `ContentDefinition` variant with the six typed campaign families;
  `ContentDefinition`, `definition_id`, `definition_family_name` and generic validation
  replace synthetic-only storage while preserving `SyntheticDefinition` and synthetic
  trait/option types as verification fixtures.
- Extended `ContentOperation` with campaign definition/bootstrap/counter/flag/stage/
  outcome replacement and stage/outcome overlays plus generic disable/remove shape
  validation; effects preserve order and all reference sites are typed by family.
- Generalized resolver reference collection/checking, availability checks, campaign
  bootstrap initial-range validation and canonical campaign semantic/provenance
  serialization while preserving synthetic definition text, revisions and fingerprints
  byte-for-byte (verified by unchanged M3 demo revision/fingerprint and unchanged M2
  headless fingerprint).
- No parallel competing content system, universal untyped property dictionary,
  reflection system, plugin registry or speculative extension infrastructure was added.

### 12. Campaign bootstrap implementation

- `CampaignSession::create(resolved_content, campaign_id, seed, out, options)` takes
  shared ownership of immutable resolved content, validates the revision, campaign
  identity/family, active campaign definition, resolved profile match, selected root
  packages, campaign payload, bootstrap family/definition/payload, initial stage and
  counters/flags with declared ranges, all active campaign counters/flags/stages/outcomes
  and all transition targets/conditions/effects and their typed references/values.
- Initial state is built from all active counter defaults and flags, then explicit
  bootstrap overrides are applied. Counters and flags are held in canonical identity
  order.
- Only after complete validation does construction create the owned `Simulation`,
  register the explicit `campaign` RNG stream with the launch seed, configure trace
  options, register `campaign-progression` in the `simulate` phase and initialize the
  simulation at tick zero. `out` is assigned only on overall success; failed bootstrap
  leaves any existing caller-owned output unchanged.
- Guarantees: successful construction returns a fully initialized active session;
  invalid campaign references/missing content/invalid initial state fail with validation
  statuses before publication; allocation failure follows fail-stop semantics without a
  universal rollback guarantee; content ownership is shared and the session keeps it
  alive; destruction destroys the session and owned simulation. No hidden globals or
  incidental application state initialize campaign state.

### 13. Campaign session lifecycle and transition semantics

- Lifecycle states: `active`, `paused`, `completed`, `terminated`; distinct from the
  owned simulation tick counter.
- Active execution: `submit_input` accepts one input and runs one logical simulation
  tick through the registered system.
- Pause: active → paused, pauses the owned simulation; inputs refused with
  `campaign.paused`. Resume: paused → active. Repeated/invalid transitions are refused
  (`campaign.already_paused`, `campaign.not_paused`).
- Completion: reaching a `campaign.outcome` sets the outcome/outcome-success and changes
  lifecycle to `completed` after the tick succeeds. Completed sessions refuse input,
  pause, resume, terminate and restore (`campaign.completed`); snapshot is allowed.
- Termination: active/paused → terminated, stops the owned simulation and clears pending
  state. Terminated sessions refuse input, pause, resume, terminate, snapshot and
  restore (`campaign.terminated`).
- Restart: no in-place restart/reset operation exists. Creating a fresh session from
  validated content/campaign/seed reinitializes state; the old session is unchanged.
- Destruction releases owned session/simulation/entities; immutable content may remain
  alive through other owners.
- No production save/load, save slots, migration or original-save import exists.
- Pre-mutation failures leave session state, tick and entities unchanged; a failure
  returned from a tick after mutation begins retains partial semantic/trace mutations
  under the accepted simulation failure contract (see item 17).

### 14. Independent campaign instance guarantees

- Each session owns its `Simulation`, entity store, `campaign` RNG stream, counters,
  flags, lifecycle, tick/clock usage, pending transition and trace events. Immutable
  `ResolvedContent` is shared by `std::shared_ptr<const ResolvedContent>`; sessions
  created from the same content expose the same content pointer without copying it.
- Verified: multiple sessions of the same campaign and sessions of different campaigns
  (base and Storm Watch variant) coexist; progression, pause/termination/completion,
  counters/flags, entities, tick and trace do not cross-contaminate under sequential
  interleaved execution.
- RNG isolation: each session registers its own `campaign` stream with its explicit
  seed; snapshots show independent stream seeds/states for seeds 7 and 9.
- Entity isolation: a handle created in one session's entity store is not alive in
  another session's store and is rejected with `entity.foreign_handle`; snapshot
  restore advances the restoration epoch and rejects pre-restore handles with
  `entity.stale_handle`.
- No multithreading was introduced; sequential interleaving establishes the required
  isolation properties.

### 15. State-dependent progression implementation

- Authored stages contain at most one transition per valid input token. Transitions
  carry a conjunction of typed conditions (`counter_at_least`, `counter_at_most`,
  `counter_equals`, `flag_equals` with 0/1) and an ordered list of typed effects
  (`counter_add`, `counter_set`, `flag_set` with 0/1), targeting an active stage or
  terminal outcome.
- Conditions are evaluated in stored order; an unmet condition refuses the input with
  `campaign.condition_unmet` and a diagnostic naming campaign, stage, input, condition
  target, expected threshold/value and actual value. Effects apply in stored order to a
  validated copy of campaign state with checked signed-64-bit addition, declared range
  enforcement and no partial state commit on validation failure
  (`campaign.counter_out_of_range`).
- Entering an outcome completes the session with the outcome identity and its
  `success` flag; distinct outcomes model success/failure and alternative branches.
- Demonstration behavior is data-driven: `shore` (`scout_tide` sets `tide_read`;
  `gather` adds supplies) → `trailhead` (`prepare` requires supplies ≥ 4, consumes 2,
  sets `rope_ready`) → `fork` (`climb` requires `rope_ready` and supplies, sets
  `summit_path`; `ford` requires `tide_read`, consumes supplies) → `summit_ridge`
  (`raise_beacon` requires `summit_path` and sets `beacon_lit` → `dawn_discovery`;
  `turn_back` → `empty_handed`) or `river_bank` (`follow_stream` requires `tide_read`
  → `river_passage`).
- No demonstration-specific branch exists in universal engine code; the independent
  `lantern_watch` authored fixture in tests runs a different dock/pier/lamps mechanic
  through the same generic session implementation.
- Expressive limits/architectural boundary: this is a bounded typed stage progression
  model, not a universal JRPG progression schema or production event interpreter. It
  has no scripting/expression language, actor-scoped continuations, inventory, combat,
  traversal, dialogue or quest systems. Future M5+ event/gameplay systems integrate
  through host-owned systems/content families rather than changing the campaign
  lifecycle into a scripting engine.

### 16. Campaign input and deterministic execution model

- Input is a bounded command token: lowercase ASCII letter followed by lowercase ASCII
  letters, digits or underscores, maximum 32 bytes by default. Invalid tokens fail
  validation (`content.invalid_campaign_definition`).
- Deterministic acceptance/processing order for `submit_input`:
  1. Lifecycle check (`active` required).
  2. Input token validation.
  3. Current stage lookup and unique transition lookup by exact input token.
  4. Conditions evaluated in stored order (conjunction).
  5. Effects applied in stored order to a copied counter/flag state with overflow and
     declared range checks.
  6. Transition target classification (active stage or outcome).
  7. Pending transition staged in the session.
  8. `Simulation::advance_tick()` executes phases in order:
     `prepare` (no campaign systems) → `simulate` (`campaign-progression` creates one
     deterministic entity with payload tag = transition number and outcome flag,
     commits campaign state/transition count, observes trace events) → `finalize`.
  9. After a successful tick, an outcome target completes the lifecycle; otherwise the
     session remains active.
- Each accepted input executes exactly one logical simulation tick; refused inputs do
  not tick. There is no separate campaign clock or RNG; the owned simulation logical
  clock and `campaign` RNG stream are used. No wall-clock time, rendering frame rate,
  audio timing, container iteration order, filesystem enumeration order, pointer value
  or process-global mutable state affects outcomes. No randomness was added to the
  demonstration. Real elapsed time is not used as simulation time.
- Deterministic ordering is explicitly covered by tests for acceptance order, condition
  evaluation order, effect order, terminal completion after tick and refusal behavior.

### 17. Failure and recovery semantics

- **Pre-mutation refusals:** lifecycle errors, invalid input token, unknown input,
  unmet condition, counter range/overflow check and target validation failures return
  before staging or ticking; campaign state, simulation clock, entities and trace remain
  unchanged. Refusals are safe to retry after correcting the input/preconditions.
- **Tick failures:** after `Simulation::advance_tick()` starts, a returned failure
  retains semantic/trace mutations already applied, per the accepted M2 simulation
  failure contract; pending campaign transition state is cleared on return. An
  unsuccessful tick is not automatically safe to retry; callers needing recovery must
  take an explicit snapshot before risk and restore it. Ordinary successful ticks take
  no full-state snapshot.
- **Allocation failure:** fail-stop semantics, not universal rollback, consistent with
  the accepted foundation.
- **Bootstrap/resolution failures:** invalid authored content/resolution and invalid
  session bootstrap publish nothing; existing valid resolved content, sessions and
  caller outputs remain intact.
- **Snapshot restore:** validation of campaign identity, revision, lifecycle, stage,
  counters/flags sets/ranges, transition/tick consistency and simulation state happens
  before mutation; invalid snapshots leave the session unchanged. Allocation failure
  during restore follows the simulation's fail-stop contract.
- No universal transactional runtime, undo framework or rollback networking system was
  introduced. No binding M2 requirement conflicted with M4; no owner decision was
  required.

### 18. Demonstration campaign content and narrative objective

- Files: `campaigns/aurora_expedition/base.ctpkg` (package `aurora_expedition`,
  contributor `aurora_team`, namespace `aurora.expedition`) and
  `campaigns/aurora_expedition/storm_watch.ctpkg` (package `aurora_storm_watch`,
  contributor `storm_author`, namespace `aurora.stormwatch`, dependency
  `aurora_expedition =1.0.0`).
- Narrative objective: an original expedition gathers supplies and reads the tide at a
  shore, prepares ropes and rations at a trailhead, chooses between climbing to a summit
  ridge (lighting a beacon beneath the aurora) or following the river after reading the
  tide, and can succeed, return empty-handed or take a variant-specific route.
- Base content definitions: one campaign definition, bootstrap, counter (`supplies`
  0..10), four flags (`rope_ready`, `tide_read`, `summit_path`, `beacon_lit`), five
  stages and three outcomes are cross-referenced. Outcomes:
  `dawn_discovery` (success), `river_passage` (success), `empty_handed` (failure).
- Storm Watch variant: replaces the base bootstrap with `storm_advisory = true`,
  replaces the `fork` stage (climb now requires `storm_advisory = 0` and is refused;
  `shelter` leads to a new successful `storm_shelter` outcome; `ford` remains available
  after `scout_tide`), and replaces `river_passage` with a failure outcome for the
  storm season.
- All demonstration identifiers/labels are original (`aurora.*`); no Chrono Trigger
  identifiers, characters, assets, ROM or hidden defaults are used.

### 19. Exact headless launch and execution commands

Inspect authored content directly as plain text files under
`campaigns/aurora_expedition/`. Reproduce the base success branch and trace:

```sh
./build/dev-debug/bin/gorgon-ritcher-headless \
  --campaign-root campaigns/aurora_expedition \
  --campaign-id aurora.expedition:campaign.definition/aurora_expedition \
  --seed 42 \
  --input scout_tide --input gather --input prepare --input climb --input raise_beacon

./build/dev-debug/bin/gorgon-ritcher-headless \
  --campaign-root campaigns/aurora_expedition \
  --campaign-id aurora.expedition:campaign.definition/aurora_expedition \
  --seed 42 \
  --input scout_tide --input gather --input prepare --input climb --input raise_beacon \
  --dump-trace
```

Reproduce condition refusal (no `scout_tide`, so `ford` is refused), the river branch,
the alternate failure outcome, and the composed Storm Watch variant:

```sh
./build/dev-debug/bin/gorgon-ritcher-headless \
  --campaign-root campaigns/aurora_expedition \
  --campaign-id aurora.expedition:campaign.definition/aurora_expedition \
  --seed 42 --input gather --input prepare --input ford

./build/dev-debug/bin/gorgon-ritcher-headless \
  --campaign-root campaigns/aurora_expedition \
  --campaign-id aurora.expedition:campaign.definition/aurora_expedition \
  --seed 42 --input scout_tide --input gather --input prepare --input ford --input follow_stream

./build/dev-debug/bin/gorgon-ritcher-headless \
  --campaign-root campaigns/aurora_expedition \
  --campaign-id aurora.expedition:campaign.definition/aurora_expedition \
  --seed 42 --input gather --input prepare --input climb --input turn_back

./build/dev-debug/bin/gorgon-ritcher-headless \
  --campaign-root campaigns/aurora_expedition \
  --campaign-id aurora.stormwatch:campaign.definition/storm_watch \
  --seed 43 \
  --input scout_tide --input gather --input prepare --input climb --input shelter
```

Other commands:

```sh
./build/dev-debug/bin/gorgon-ritcher-headless --help
ctest --test-dir build/dev-debug --output-on-failure -R ct_m4
```

The campaign mode prints one deterministic `step=` line per input (`accepted` with
resulting stage/outcome/transition count, or `refused` with stable code and diagnostic),
then a canonical summary line containing campaign identity, resolved content revision,
seed, lifecycle, stage, outcome and success, transition/accepted/refused counts, entity
count, campaign/simulation/trace fingerprints, and trace counts, optionally followed by
canonical trace text when `--dump-trace` is passed. It exits 0 when ingestion,
resolution, bootstrap and input processing complete (including legitimate input
refusals), and 1 for launch/content errors. The existing default deterministic-core mode
(`--ticks`, `--seed`) is unchanged; mixing `--ticks` with campaign options exits 2. No
ROM, original assets, display initialization, audio initialization or network access is
required.

### 20. Demonstration of authored-content changes affecting behavior without recompilation

The headless reproducibility check (`tests/m4_campaign_check.cmake`,
`ct_m4_headless_reproducibility`) copies the authored campaign directory without
rebuilding, changes the valid authored `base.ctpkg` line:

`effect counter_add aurora.expedition:campaign.counter/supplies 3`

to:

`effect counter_add aurora.expedition:campaign.counter/supplies 1`

It then runs the unchanged `gorgon-ritcher-headless` binary on both roots with
`--input gather --input prepare`. The original run accepts `prepare`; the edited run
refuses it with `campaign.condition_unmet`. The C++ test
`tests/test_m4_authored_content.cpp` (`test_content_edit_without_recompile`) likewise
verifies both this condition change and changing the authored bootstrap
`initial_counter supplies 1` to `4`, which changes the edited behavior back from
refusal to acceptance. No engine source or binary change is involved. Manual inspection
uses the same copy/edit/run procedure against a temporary copy of the campaign root.

### 21. Demonstration of content composition affecting campaign behavior

- Base package `aurora_expedition` is selected by the base campaign definition
  (`profile aurora_expedition`, root `aurora_expedition`).
- `aurora_storm_watch` explicitly depends on `aurora_expedition =1.0.0`, owns
  `aurora.stormwatch`, declares campaign definition `storm_watch` with root
  `aurora_storm_watch`, and applies typed replacements to the base bootstrap, `fork`
  stage and `river_passage` outcome. Resolution selects the variant package and its
  declared dependency deterministically through the existing M3 resolver.
- Resulting behavior differs meaningfully: the variant revision is
  `ct-content-v1-93C137371D7C36A4` versus base
  `ct-content-v1-66BCFE2658E6A436`; `climb` is refused because `storm_advisory` is 1;
  `shelter` is accepted only in the variant and completes with
  `aurora.stormwatch:campaign.outcome/storm_shelter` (success); `ford` +
  `follow_stream` reaches base outcome `river_passage` with `outcome_success=false` in
  the variant versus `true` in the base campaign.
- Contributor inspection shows package contributors `aurora_team` and `storm_author`;
  the variant outcome provenance history has `add`/`aurora_team` followed by
  `replace`/`storm_author`. An overlay test (`test_overlay_composition_and_conflict`)
  verifies stage/outcome overlays with `patch_author` history.
- Conflicting modifications of the same definition from two selected packages are
  refused with `content.composition_conflict` and publish no resolved content; there is
  no discovery-order or last-writer-wins behavior. No separate campaign mod system was
  introduced.

### 22. Deterministic replay or repeat-execution evidence

- CTest `ct_m4_headless_reproducibility` executes identical base and variant input
  sequences twice and requires byte-identical output; it also checks edit variation,
  refusal, alternate branches and incompatibility of `--ticks` with campaign options.
- `test_m4_campaign.cpp` verifies two independent sessions with equivalent content,
  seed and inputs produce equal campaign semantic fingerprints, simulation fingerprints
  and outcomes; replay with tracing enabled/disabled produces equal semantic
  fingerprints with trace excluded; bounded tracing drops events without changing
  semantics; a different seed keeps the same progression outcome while changing the
  semantic fingerprint (seed/RNG state is semantic); repeated execution reproduces the
  fingerprint.
- Cross-configuration byte comparisons (item 31) show Debug, Release, ASan+UBSan and
  clean pinned offline Release outputs are identical.
- Mechanism is a documented input sequence plus test fixture; no production replay file
  format, save format or rollback networking protocol is implemented.

### 23. Semantic fingerprints and trace results

- Campaign semantic fingerprint: `ct-campaign-state-v1` text hashed with FNV-1a 64,
  covering campaign identity, resolved content revision, seed, lifecycle, current stage,
  outcome identity/success, transition count, canonical sorted counters and flags, and
  the owned simulation semantic fingerprint. It excludes trace data/configuration,
  filesystem paths, pointers, contributor provenance, runtime owner tokens and
  restoration epochs.
- Owned simulation fingerprint remains `ct-state-v2`; campaign state is included in the
  campaign fingerprint, so two different campaign paths with equal tick/entity/RNG
  counts still have distinct campaign fingerprints (observed: base climb success
  `557E3C0B03CE3F32` and river success `FC911CED0D19E922` share simulation fingerprint
  `FBC9440C4D97D174` but differ in campaign fingerprint).
- Trace observations, only constructed/copied when tracing is enabled, include
  `campaign_transition` (transition count), `campaign_decision:<source-stage>:<input>:
  <target>`, `campaign_counter:<id>`, `campaign_flag:<id>` and
  `campaign_outcome:<id>:success|failure`. Disabled tracing records no events and does
  no trace label formatting/allocation; trace is bounded by `max_trace_events`
  (drop-new) and excluded from semantic fingerprints.
- Measured results (Debug/Release/ASan identical):

| Scenario | Seed | Content revision | Outcome | Campaign fingerprint | Simulation fingerprint | Trace events/fingerprint | Output SHA256 |
|---|---:|---|---|---|---|---|---|
| Base climb success (`scout_tide,gather,prepare,climb,raise_beacon`, `--dump-trace`) | 42 | `ct-content-v1-66BCFE2658E6A436` | `dawn_discovery`, success | `557E3C0B03CE3F32` | `FBC9440C4D97D174` | 66 / `3CB4B22B1D25E0D2` | `4f9c4b56b47e90981126966e14cfd67cbb2166d9cb55012bfc93c2e9337039ea` |
| Base refusal (`gather,prepare,ford`) | 42 | `ct-content-v1-66BCFE2658E6A436` | active at `fork`, none | `091615154C8A1308` | `A47B3BAA01A343B6` | 0 / `CBF29CE484222325` | n/a |
| Base river success (`scout_tide,gather,prepare,ford,follow_stream`) | 42 | `ct-content-v1-66BCFE2658E6A436` | `river_passage`, success | `FC911CED0D19E922` | `FBC9440C4D97D174` | 0 / `CBF29CE484222325` | n/a |
| Base return failure (`gather,prepare,climb,turn_back`) | 42 | `ct-content-v1-66BCFE2658E6A436` | `empty_handed`, failure | `44039EC7E0819245` | `11065CB14B7D219C` | 0 / `CBF29CE484222325` | n/a |
| Storm Watch shelter (`scout_tide,gather,prepare,climb,shelter`, `--dump-trace`) | 43 | `ct-content-v1-93C137371D7C36A4` | `storm_shelter`, success | `D0F8275AA79EDE54` | `D77AFB908EE9B68F` | 57 / `57101083BEF4642F` | `81427c0ee9810c76666fecb6472931749f3f84a20444ac1a8c1a09e566341f53` |
| Storm Watch river (`scout_tide,gather,prepare,ford,follow_stream`) | 42 | `ct-content-v1-93C137371D7C36A4` | `river_passage`, failure | `A25DA350064BC801` | `5C5E4A1B6C710F1D` | 0 / `CBF29CE484222325` | n/a |

- Existing M2 headless hash remains
  `737d63265ddbf8d49a7cf0c75e9534868696eb0074155f00bea198763e624d1d` and M3 demo
  hash remains
  `5e25e07896ca57ffc4c49fc17df40e09fe23a45e6f0401343d90f7c7d64b34bb`; no expected
  synthetic fingerprint changed. M3 test edits were mechanical type updates for the
  unified `ContentDefinition` storage/pointer type, not semantic changes.

### 24. Validation and diagnostic behavior

- All operations use existing `ct::core::Status`/`Diagnostic` values and existing status
  categories. Actionable codes include:
  - Authored parsing: `malformed_input/content_io.invalid_format`,
    `content_io.invalid_text`, `content_io.invalid_field`, `content_io.missing_field`,
    `content_io.duplicate_field`, `content_io.unknown_construct`,
    `content_io.unsupported_operation`; resource limits:
    `resource_exhausted/content_io.limit_exceeded`; ingestion:
    validation/`content_io.invalid_root`, `content_io.symlink_rejected`,
    `content_io.unsafe_path`, `content_io.io_error`, `content.duplicate_package`.
  - Resolution/content: `content.invalid_identity`, `content.missing_campaign`,
    `content.ambiguous_campaign`, `content.campaign_unavailable`,
    `content.campaign_profile_mismatch`, reference/dependency/composition errors such as
    `content.reference_unresolved` and `content.composition_conflict`.
  - Session bootstrap: `content.missing`, `content.empty_revision`,
    `content.invalid_identity`, `content.missing_campaign`,
    `content.campaign_profile_mismatch`, `content.invalid_campaign_definition` for
    missing/malformed refs, wrong families, malformed transitions, invalid initial
    ranges or invalid progression values.
  - Runtime/lifecycle: refused/`campaign.paused`, `campaign.completed`,
    `campaign.terminated`, `campaign.already_paused`, `campaign.not_paused`,
    `campaign.unknown_input`, `campaign.condition_unmet`; validation/
    `campaign.invalid_state`, `campaign.counter_out_of_range`,
    `campaign.snapshot_mismatch`, `campaign.invalid_snapshot`,
    `campaign.unknown_counter`, `campaign.unknown_flag`.
- Diagnostic messages include bounded context: campaign identity, stage identity, input
  token, condition target/expected/actual values, effect target/range, snapshot mismatch
  reason, source id and line number for parsed content and limits. Invalid resolved
  content/session is never published; missing required definitions are not substituted;
  malformed progression conditions are rejected; no Chrono Trigger fallback exists.
  Valid resolved content and independent sessions are preserved when unrelated
  resolution/launch operations fail (tested).

### 25. Security and resource boundaries

- Filesystem trust model: caller-selected campaign root is the trusted boundary; files
  inside it are treated as untrusted. Ingestion does not follow symlinks, rejects root
  and entry symlinks, rejects unsafe path components/.ctpkg non-regular entries, checks
  containment through root-relative traversal with no `..` escape, checks directory/file
  counts and depth, bounds file reads and line lengths, validates strict UTF-8/control
  bytes and rejects malformed line endings.
- Defaults: `max_file_bytes` 256 KiB, `max_line_length` 1024 bytes, `max_files` 128,
  `max_directory_depth` 4, `max_block_depth` 4, plus content collection limits (for
  example 1024 definitions per package, 4096 total definitions, 16384 total references,
  128 campaign roots, 128 bootstrap entries, 64 transitions per stage, 32 conditions/
  effects per transition). These are anti-abuse defaults independent of hardware
  constraints; callers may tighten or raise them explicitly.
- Parser rejects duplicate declarations/fields, unknown constructs, unsupported
  operations, invalid numeric tokens and signed 64-bit overflow; runtime counter
  arithmetic detects overflow and declared range violations before state commit.
  Progression evaluation is bounded by authored finite transition lists and conditions/
  effects; no recursive evaluation or cyclic evaluator exists, and reaching outcome
  completes the session.
- No unrestricted script execution occurs during content loading; no archive
  extraction, network access, downloader, installer, signing or complete mod security
  framework exists. Standard-library filesystem facilities are used. Concurrent
  filesystem mutation between validation and reading (TOCTOU) is not claimed to be
  defended. Security remains continuous work.

### 26. Architectural dependency boundaries

- `ct_content_model` (`content/`): no filesystem, platform or third-party headers;
  campaign families and composition actions are native typed values.
- `ct_content` resolver (`content/`): deterministic resolution/composition without
  filesystem or platform dependencies.
- `ct_content_io`: links only `ct::content`; uses standard library/filesystem; does not
  include SDL3, EnTT, Luau or campaign headers; parsing/serialization separated from
  logical resolution and simulation.
- `ct_campaign`: links only `ct::sim`; does not include filesystem, `content_io`,
  package/composition/resolver construction headers, SDL3, EnTT or Luau.
- `ct_headless` (`gorgon-ritcher-headless`): links `ct::sim`, `ct::content`,
  `ct::campaign`, `ct::content_io`, `ct::content_model`, `ct::core`; no SDL3/Luau/display/
  audio dependency; campaign mode is an additional mode, not a competing engine.
- `ct_app` (`gorgon-ritcher`) remains platform-only. Coarse architecture-aligned targets
  are preserved; no new dependencies or forbidden includes were introduced. Boundary
  checks enforce dependency direction, naming, non-goal tokens and authored campaign
  content token cleanliness.

### 27. Doxygen documentation and documentation-content compliance

- New public interfaces in `campaign/include/ct/campaign/campaign_session.hpp` and
  `content_io/include/ct/content_io/authored_content.hpp`, plus extended content headers,
  carry Doxygen `///` documentation covering purpose, ownership/lifetime, validity,
  invalidations, ordering, determinism, error codes/preconditions, resource limits,
  permissions/security notes and actual limitations. Content-model extensions document
  typed families, validation and composition behavior.
- `cmake --build build/dev-debug --target ct_docs` succeeded with zero first-party
  Doxygen warnings and generated HTML in ignored `build/doxygen/html`.
- API documentation was checked for development-process metadata: no milestone,
  requirement, ADR, owner-decision, baseline, acceptance or scheduling identifiers are
  embedded in first-party C++ comments; docs describe enduring contracts/limitations.
  Test identifiers with historical milestone numbers were not renamed. Zero warnings is
  not treated as proof of documentation quality; interface contract review was manual.
- Doxygen tooling remains optional, system-discovered, never auto-installed/downloaded
  and excludes third-party/generated/verification/build content.

### 28. clang-format conformance

- Repository-root `.clang-format` was preserved (Allman braces, two-space indentation,
  120-column limit, project include grouping, naming conventions).
- `cmake --build build/dev-debug --target ct_format` formatted 61 first-party C++ files;
  non-mutating `ct_format_check` reports `61/61 first-party C++ files conform to
  .clang-format`. `cmake/FormatFiles.cmake` now covers `content_io` and `campaign` root
  directories. Third-party, generated, build, reference-corpus and original-game
  material remain excluded. clang-format is system-provided and never auto-installed or
  downloaded. Formatting was applied before semantic commits.

### 29. Debug, Release and sanitizer build results

- Verified platform: Apple Silicon macOS arm64, Apple Clang 21 toolchain, CMake 4.5.2,
  Ninja 1.13.2, Doxygen 1.19.0, clang-format 23.1.8; strict first-party diagnostics
  (`-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror`) passed
  in all configurations.
- Debug build passed; Release build passed; ASan+UBSan build passed. Sanitizer coverage
  applies to first-party targets built with `CT_ENABLE_SANITIZERS=ON`; third-party
  sanitizer coverage is not claimed. `cmake --build --preset dev-release` and
  `--preset dev-asan` completed.
- Main executable startup/shutdown verified: `./build/dev-debug/bin/gorgon-ritcher
  --headless`, Release and ASan builds print `gorgon-ritcher: foundation ready
  (headless)` and exit 0; `--help` prints usage.

### 30. CTest results

- Debug CTest: **24/24 passed**.
- Release CTest: **24/24 passed**.
- ASan+UBSan CTest: **24/24 passed**.
- Clean pinned offline Release CTest: **24/24 passed**.
- New M4 tests: `ct_m4_authored_content`, `ct_m4_campaign`,
  `ct_m4_headless_campaign`, `ct_m4_headless_reproducibility`. All 20 prior M1–M3 tests
  remain passing unchanged in expectation (synthetic fingerprints unchanged).
- Commands: `ctest --test-dir build/dev-debug --output-on-failure`,
  `ctest --preset dev-release`, `ctest --preset dev-asan`,
  `ctest --test-dir /tmp/ct_m4_pinned_offline --output-on-failure`.

### 31. Cross-configuration reproducibility results

Byte-for-byte comparisons across Debug, Release and ASan+UBSan (and the clean pinned
offline Release build for campaign output) are identical:

- M2 deterministic core headless (`--ticks 8 --seed 42 --dump-trace`):
  SHA256 `737d63265ddbf8d49a7cf0c75e9534868696eb0074155f00bea198763e624d1d` in all
  configurations.
- M3 content demo: SHA256
  `5e25e07896ca57ffc4c49fc17df40e09fe23a45e6f0401343d90f7c7d64b34bb` in all
  configurations.
- M4 base campaign climb with trace: SHA256
  `4f9c4b56b47e90981126966e14cfd67cbb2166d9cb55012bfc93c2e9337039ea` in all
  configurations and pinned offline build.
- M4 Storm Watch variant shelter with trace: SHA256
  `81427c0ee9810c76666fecb6472931749f3f84a20444ac1a8c1a09e566341f53` in all
  configurations.
- Note: same-seed/same-input sessions have identical semantic outcomes and fingerprints;
  seed is semantic (different seed produces different RNG state/fingerprint while
  progression outcome remains data-determined).

### 32. Offline rebuild results

- Clean fresh Release build directory `/tmp/ct_m4_pinned_offline` configured with
  `-DCT_DEPENDENCY_MODE=PINNED -DCT_ALLOW_DEPENDENCY_DOWNLOAD=OFF`; configuration
  reported all three dependencies as verified cached-source exact pins with no download.
- Full clean build completed with strict warnings-as-errors; CTest **24/24 passed**;
  pinned offline campaign headless output was byte-identical to the Debug/Release/ASan
  output. Temporary build directory is not part of the repository. No system package
  installation, upgrade or modification occurred.

### 33. Actual dependency versions and provenance

Fresh pinned offline configure reported:

| Dependency | Version | Method/location | Provenance/verification | Target | Exact pin |
|---|---|---|---|---|---|
| SDL3 | 3.4.22 | cached-source `.deps/src/sdl3` | pinned archive SHA256 `60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427` verified | `ct_dependency_sdl3 -> SDL3::SDL3` | yes |
| EnTT | 4.0.0 | cached-source `.deps/src/entt` | pinned archive SHA256 `1160aaa50e9f28dc0e250079d6bc507e1566a9ee6db5f4f968a29d357ef17a00` verified; header-only source compile/link API validated | `ct_dependency_entt` | yes |
| Luau | 0.751 | cached-source `.deps/src/luau` | pinned archive SHA256 `0a57088d6fae0e1cad01fc7de6f8dfc0dafbeece10253c240549afeedfbea1f1` verified | `ct_dependency_luau -> Luau.Compiler + Luau.VM` | yes |

Compatibility policy remains SDL3 `>=3.2.0,<4.0.0`, EnTT `>=4.0.0,<5.0.0`, Luau required
compiler/VM capability and target validation; modes `AUTO`, `SYSTEM`, `PINNED`, `OFFLINE`
and `CT_ALLOW_DEPENDENCY_DOWNLOAD` remain; exact pins are reproducibility references,
not automatic compatibility bounds. No dependency acquisition policy was reopened and no
new dependency was added.

### 34. Research-integrity regression results

- Research-integrity validator: **605 checks executed: 605 passed, 0 failed**.
- Research-integrity regression tests: **121 tests OK**.
- ROM synthetic tests: **34 tests OK**.
- Counts unchanged from the M3 accepted baseline; no research-integrity tooling changes,
  no research rules altered to obtain passes, no new research/audit phase initiated.
  Whitespace validation (`git diff --check`) passed with no errors. The historical
  research records for M3 acceptance/M4 authorization and M4-local decisions were
  preserved through the existing change-control records.

### 35. Platform verification status

Apple Silicon macOS arm64 is the verified development platform for the observed results
above. Windows x86-64 and Linux x86-64 remain reference targets and were not configured,
built or tested here; no cross-platform build success or deterministic equivalence is
claimed. The authored format, session logic and filesystem ingestion use portable
C++23/standard-library facilities, but portability claims require actual verification
on those platforms.

### 36. Outstanding limitations and risks

- The progression model is a bounded typed stage/counter/flag/outcome model, not a
  universal JRPG progression schema or production event system; future gameplay may
  require additional typed families or host event integration rather than reusing the
  demonstration shape as a universal schema (risk: demonstration content becoming a de
  facto universal schema if not bounded).
- `ct-authored-content-v1` is a bounded editable representation, not a final editor
  project format, binary archive, converter schema or production distribution format.
- In-memory snapshot/restore is a smoke path only; there is no production save/load,
  save slot, migration, original-save import or cross-process persistence.
- Filesystem ingestion trusts the caller-selected root boundary and does not defend
  against concurrent filesystem mutation (TOCTOU); no archive extraction, downloader,
  signing, sandbox or complete mod-security framework exists.
- Fingerprints are non-cryptographic FNV-1a 64 values; they are semantic consistency
  evidence, not security hashes.
- All allocation failure behavior is fail-stop; session/simulation operations are
  single-threaded; mid-tick failures retain partial mutations under the simulation
  contract, so callers needing recovery must snapshot beforehand.
- Trace retention is bounded drop-new when configured; trace contents are diagnostic
  and excluded from semantic fingerprints.
- No original-game runtime equivalence, full-game readiness, production persistence,
  rendering, audio, localization, editor, converter or complete security proof is
  claimed. Windows/Linux remain unverified. `R6-DEC-009` dynamic production hook /
  save manifest and `R6-DEC-010` final authoring formats remain future work.

### 37. Deferred future responsibilities

- M5: host-managed event execution, actor-scoped continuations, Luau embedding,
  capabilities, budgets and scripting diagnostics (including unresolved `R6-DEC-011`,
  `R6-DEC-021`); no placeholder implementation exists.
- M6: native field/world/actor/interaction systems and traversal.
- M7: logical presentation, text/UI and audio service integration, backend negotiation.
- M8: battle simulation and production gameplay rules.
- M9: production persistence/save schema, migration/profile transitions and recovery.
- M10: authorized offline converter and conversion provenance.
- M11: original-profile fidelity/conversion integration within authorized evidence.
- M12: shared authoring services, tools and editor front end.
- M13: release quality/hardening and remaining ecosystem responsibilities.
- R7 and all other unauthorized work remain deferred. No placeholder mini-implementations
  of these future systems were created.

### 38. Deviations from authorized scope

None. Work stayed within M4 campaign lifecycle, authored representation/ingestion,
content-model evolution required for typed campaign families, bootstrap, typed
progression, headless launch, authored demo and verification. No M5–M13/R7 work, new
dependency, proprietary archive, production save, scripting/event execution, gameplay
traversal, rendering, audio, localization, converter, editor, original-game execution,
ROM/asset acquisition, history rewrite or push occurred. M1–M3 architecture was not
reopened; the unified content model was extended as required and synthetic behavior and
fingerprints were preserved. One parser defect (CRLF acceptance) found by the new test
was fixed within M4. Mechanical M3 test edits updated fixture types/pointers for
`ContentDefinition`; no synthetic expectation was weakened.

### 39. M5 readiness assessment

M4 implementation and verification are complete at the scope above; **M4 owner acceptance
is pending and M5 is unauthorized**. M5 must not start until the owner explicitly
accepts M4 and authorizes M5 with its entry decisions. Technically, M4 provides a
content-driven campaign lifecycle, typed progression/content hooks, deterministic tick
integration, isolated session state, editable authoring ingestion and immutable resolved
content on which M5 host-managed event execution and Luau integration can build. M4 does
not implement M5 capabilities, sandbox, instruction/memory budgets, script interfaces,
actor continuations or event dispatch; those remain M5 scope subject to its acceptance
criteria and unresolved decisions.

### 40. Local commit identifiers and working-tree status

Local commits on `main` (no push, no history rewrite):

| Purpose | Commit |
|---|---|
| M3 accepted baseline (starting revision) | `2f570ecbd6e7c3ae2ab5172a9989b79e3a758dde` |
| M3 owner acceptance and M4 authorization records | `c6cf036ad2ec40a79e4db1ac21d2921ea9018b33` |
| M4-local decisions `R6-DEC-009`/`R6-DEC-010` | `1933de1de0ae252dcefa1b171f661044d2b4340d` |
| Typed campaign content families and authored content ingestion | `3c2edf4438cb92ea9aee09a72d54259baa00b54e` |
| Campaign bootstrap/lifecycle implementation, headless launch and authored demo | `4faf8a0439503e300561bec519dca0f18766ad38` |
| M4 authored-content/campaign/headless verification tests | `8e7f56be3ab9d026a0ea0050414a13cf9388a66c` |
| Final documentation and completion evidence (this commit; parent `8e7f56b`) | this commit |

The suggested commit groups for progression/headless and demo/verification were combined
where needed to keep coherent, buildable commits rather than manufacture artificial or
empty commits. Working tree after this final commit is clean on `main`. M4 owner
acceptance remains pending; M5–M13 and R7 remain unauthorized.
