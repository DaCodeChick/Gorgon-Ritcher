# M4 — Campaign Lifecycle and ROM-Free Authored Campaign Report

**Status:** Implementation in progress — milestone-local decisions recorded; final
disposition and completion report pending.
**Authorization:** Owner M4 implementation authorization (2027-01-01), following formal
owner acceptance of M3 at `2f570ecbd6e7c3ae2ab5172a9989b79e3a758dde`.
**Accepted baseline:** `GR-REQ-BASELINE-01` — ACCEPTED — FROZEN.
**Scope:** M4 campaign identity/definition, family-aware editable authored content,
filesystem ingestion, campaign bootstrap and lifecycle, state-dependent progression,
deterministic campaign execution and ROM-free authored demonstration only. M5–M13 and R7
remain unauthorized.

This record owns the M4-local resolutions of `R6-DEC-009` and `R6-DEC-010` (both F3) and
the bounded implementation plan. No accepted requirement or ADR is changed.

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
  unified content model; no campaign is hardcoded in engine code and no global campaign
  registry or singleton exists.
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

## 2. Bounded implementation plan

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

## 3. Implementation and verification report

Pending implementation and verification. Results, limitations and measured evidence will
be recorded here without declaring owner acceptance.
