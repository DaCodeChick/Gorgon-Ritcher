# M5 — Host-Managed Event Execution and Luau Integration Report

**Status:** Implementation in progress — M5-local decisions recorded; verification and
completion report pending. M6–M13 and R7 remain unauthorized.
**Authorization:** Owner M5 implementation authorization (2027-01-01), following formal
owner acceptance of M4 at `a170f6dfd48313eb6db3a79f6174f5f34e04a4b1`.
**Accepted baseline:** `GR-REQ-BASELINE-01` — ACCEPTED — FROZEN.
**Scope:** Host-managed event execution, Luau integration, capability enforcement,
continuations, resource accounting, diagnostics and verification only.

This record owns the M5-local resolutions of the M5-applicable portions of `R6-DEC-011`
and `R6-DEC-021` and the bounded authored-content format review required by the M5
authorization. No accepted requirement or ADR is changed. Final results will distinguish
implemented behavior, actually verified behavior, synthetic verification, independently
authored campaign verification, documented guarantees, unverified assumptions and
deferred future functionality.

## 1. Bounded authored-content format review

The bounded review covered the existing `ct-authored-content-v1` grammar (UTF-8,
line-oriented, block/field `.ctpkg` files), parser structure, canonical serializer,
family-specific typing and source-location diagnostics in
`content_io/src/authored_content.cpp`.

Findings:

- Grammar: a package header plus ordered top-level blocks; definitions have a header
  naming a typed content identity and a keyword-field body terminated by `end`; maps and
  unordered collections are normalized by canonical sorting in the parser/serializer.
  Unknown families and fields are rejected; there is no opaque payload or expression
  language.
- Parser complexity: one hand-written line tokenizer, strict field parsers per family and
  structural package validation. Adding a family requires a payload parser, required
  field checks, canonical serialization, resolver/composition handling and validation;
  there is no generic reflection layer and no new parser dependency.
- Canonical serialization: deterministic for all existing families; parse of canonical
  output reproduces an equal normalized package. Escaping is a narrow double-quoted
  string with restricted escapes.
- Diagnostics: each parse error carries a logical source id and line number; validation
  errors are contextualized with source and line where raised during parsing.
- Extensibility: explicit family switches are verbose but predictable and keep typed
  identity boundaries strong. This is adequate for two narrow M5 families.
- Script-source references: a declared relative `.luau` path can be carried as a quoted
  field, resolved and loaded by the trusted ingestion boundary without embedding script
  source in `.ctpkg`.
- Suitability for future structured authoring tools: the line-oriented representation is
  editable and diffable but has no schema introspection, no comments requirement beyond
  skipped comments, no nested generic structures and no tooling metadata. It is not
  declared a permanent universal content-description language.
- Maintenance cost: maintaining per-family parser and serializer branches is acceptable
  while the family count remains bounded; a future established structured
  representation may reduce that cost only through a separate bounded owner decision.

Decision: **retain the existing format with two narrow typed family extensions**
(`script.definition` and `event.definition`). Authored Luau behavior stays in ordinary
editable `.luau` source files referenced from `script.definition`. The transport-neutral
logical package model, resolved content, compiled in-memory artifacts and runtime
execution state remain separate. No second scripting language, expression interpreter,
new parser dependency or content-ingestion rewrite is introduced. Future structured
authoring tooling and alternative representations remain deferred and do not require a
new dependency now.

## 2. M5-local decisions (`R6-DEC-011` and `R6-DEC-021`)

### 2.1 Script content identity and source ingestion (`R6-DEC-011`)

- New typed families: `script.definition` carries `label`, optional `description`, a
  normalized relative `.luau` `source` path, `entry` global function path, a
  `host_api` integer version (currently `1`) and sorted unique requested capability
  tokens in `capabilities`. `event.definition` carries `label`, optional `description`,
  a unique `trigger` token, a `context` of `campaign` or `actor`, and a typed
  `script` reference to a `script.definition`.
- Script and event definitions participate in the existing content package catalog,
  resolver, immutable resolved content, provenance and composition replacement/overlay
  operations; no parallel mutable script registry exists. Resolved event triggers must
  be unique across the resolved content.
- Source paths are syntactically validated as relative forward-slash paths with no empty,
  `.` or `..` components, no leading slash/backslash, no control bytes and bounded
  length. Directory ingestion loads only sources referenced by parsed
  `script.definition` definitions, applies symlink rejection (including symlink path
  components), containment within the ingested root, regular-file and configured
  source-byte/count limits, and UTF-8/control validation. Unreferenced `.luau` files are
  never loaded or compiled. Ingested source text is carried in
  `AuthoredContentSet::script_sources` keyed by safe relative path.
- Compiled bytecode exists only in memory inside a session's runtime. It is produced by
  Luau's trusted embedded compiler from validated source, owned by the runtime, keyed by
  script identity, and bounded by configured compiled-byte limits. No persistent
  bytecode cache and no externally supplied bytecode ingestion exist.

### 2.2 Host API versioning and capability catalog (`R6-DEC-011`)

- The engine host API version is independent of the Luau compiler/VM version.
  `host_api` must equal `1`; unsupported versions fail content validation/session
  creation explicitly.
- Stable host API version 1 catalog (capability token → host operation):
  - `time.read` → `host.time()` returns the logical tick being executed.
  - `state.read` → `host.counter(...)` / `host.flag(...)` read host campaign state.
  - `state.write` → `host.set_counter(...)` / `host.set_flag(...)` perform bounded
    committed host mutations.
  - `actor.inspect` → `host.actor(...)` inspects a live entity of the owning session.
  - `rng.draw` → `host.random(...)` draws from the session `campaign` RNG stream.
  - `wait.request` → `host.wait(...)` requests a host-managed logical-tick wait.
  - `event.emit` → `host.emit(...)` queues a nested event invocation.
- A script's declared requested capabilities are declarations only. Effective
  authority is the intersection of declared tokens and trusted host policy grants keyed
  by script content identity, computed when a context is created. Unknown requested
  tokens, malformed tokens and duplicate declarations are rejected. Default authority is
  none beyond the safe language baseline.
- Every host operation validates capability possession, context state/lifetime, actor
  ownership through the owning session's entity store, parameter types/ranges,
  target definition existence and resource budgets at the host boundary in C++. Removing
  or retaining host tables does not bypass checks. Nested invocations receive the target
  script's own policy grants, never the caller's authority.

### 2.3 Execution architecture and contexts (`R6-DEC-011`)

- `ct::scripting` is a coarse architecture target linking `ct::sim` publicly and Luau
  privately; Luau headers appear only in `scripting/src`. No filesystem, SDL3 or
  content-ingestion dependency is introduced.
- One Luau VM exists per campaign session and is created only when the resolved content
  has active event definitions; non-scripted campaigns create no VM and preserve M2–M4
  behavior and outputs. Compilation/loading occurs once at session creation, never per
  tick.
- Host-owned contexts have monotonic invocation identity (`ContextId`), script identity,
  optional actor `EntityId`, target event, effective capabilities, state
  (`queued|running|waiting|completed|failed|cancelled|invalidated`), logical wait
  deadline, usage counters and bounded diagnostic information. Raw Luau threads/stacks
  are internal execution resources, never public context handles.
- Legal transitions: queued→running; running→waiting|completed|failed|cancelled|
  invalidated; waiting→running (eligible tick)|cancelled|invalidated. Terminal states
  never resume. Removing an actor invalidates its active/waiting/queued actor contexts;
  terminating a session invalidates all contexts. Foreign, stale or unknown handles are
  rejected.
- A suspended Luau coroutine is retained only as an execution resource in the VM
  registry. The authoritative continuation fact is host-owned: context identity, actor,
  script, state, wait deadline, budgets and counters. Continuations are in memory only
  and are not serialized; recovery is by discarding or explicit non-scripted restore.

### 2.4 Scheduling, waits and calls (`R6-DEC-011`)

- Event contexts execute only inside a registered `simulate`-phase system after
  M4 campaign progression. Scheduling uses explicit host data only: monotonically
  increasing invocation ids, a per-tick ready set ordered by id, a rotating cursor after
  the last resumed context id, and a per-tick resume limit. No pointer, hash iteration,
  wall clock, thread or frame-rate ordering is used. There is no separate simulation
  clock.
- `submit_event(trigger, actor?)` validates policy/content/lifecycle and queues a
  context at the current tick without advancing time; campaign `submit_input`, `advance`
  or a later tick executes it. At each `simulate` phase the runtime invalidates queued or
  waiting contexts whose actor is no longer live, collects queued contexts and waiting
  contexts with `deadline <= current tick` into one id-ordered ready set, and rotates that
  set to start after `last_resumed_context_id` (round-robin fairness across ticks). Each
  context resumes at most once per tick and at most `max_resumes_per_tick` resumes occur
  per tick; excess ready work is deferred to the next tick without reordering.
- `host.wait(0)` is immediate and returns without yielding; `host.wait(n)` with
  `n > 0` transitions the context to waiting with host-owned deadline
  `current_tick + n` (checked for overflow and configured maximum), yields the coroutine
  through Luau, and resumes only when the host scheduler observes the deadline during a
  later `simulate` phase. Negative/non-integral/oversized arguments and waits from a
  non-yieldable or nested coroutine call fail the host call. No wall-clock sleep or
  engine-thread blocking exists.
- Nested `host.emit(trigger, actor?)` queues a new invocation at the current tick with
  nesting depth `caller depth + 1` (bounded by `max_nesting_depth`); the new context is
  appended to the current tick's work list after already ready work and gets its own
  grants. Cross-session communication is impossible because no session objects or
  foreign entity authority are exposed. Failure of one context never stops unrelated
  contexts or the session.

### 2.5 Luau embedding, sandbox, protected execution (`R6-DEC-021`)

- One VM per scripted session uses a custom tracking allocator and interrupt callback.
  `luaL_openlibs`, then unsafe facilities are removed (`os`, `debug`, `print`, `gcinfo`,
  `getfenv`, `setfenv`, `newproxy`, `load`, `loadstring`, `dofile`, `loadfile`, `require`,
  `collectgarbage` if present, `math.random`, `math.randomseed`, `math.noise`), then
  `luaL_sandbox` makes globals/library tables read-only. Each context thread gets
  `luaL_sandboxthread` proxy globals; the context-specific `host` table is installed with
  `safeenv` temporarily disabled, made read-only, and then `safeenv` re-enabled.
  Available language baseline: base safe functions, `table`, `string`, `utf8`, `bit32`,
  `buffer`, `vector`, `math` without random/noise, and `coroutine`; the VM permits no
  host filesystem, network, process, environment, native-library, raw pointer,
  unrestricted debug, wall-clock or nondeterministic RNG facilities.
- Actual Luau facilities are used: `luau_compile` with `optimizationLevel=1`,
  `debugLevel=1` for line mapping, `luau_load`, `lua_resume`, `lua_yield`,
  `lua_pcall`/protected host callbacks on the thread, `lua_ref`/`lua_unref`,
  `lua_setreadonly`, `lua_setsafeenv`, `luaL_sandboxthread`, closure upvalues, custom
  `lua_Alloc`, and `lua_callbacks(L)->interrupt`.
- Error unwinding: Luau 0.751 is built with C++ exceptions (`LUA_USE_LONGJMP` is zero).
  Host operations report failures through `luaL_error`/Luau error paths; a compile-time
  guard rejects a longjmp Luau build. Luau's protected resume/call boundary catches
  standard C++ exceptions escaping a host callback and converts them to `LUA_ERRRUN`;
  the runtime reconciles host-owned context state after every protected resume returns
  and avoids relying on VM cleanup of host-visible state. Host callbacks are not marked
  `noexcept` and do not call Lua API recursively from GC interrupt notifications.

### 2.6 Resource accounting and budgets (`R6-DEC-011`, `R6-DEC-021`)

- Execution accounting uses Luau's interrupt callback at VM safepoints (loop back edges,
  calls/returns and pattern calls; the callback receives `gc < 0`). It counts those
  safepoint callbacks, not exact bytecode instructions, and documents that
  correspondence as non-exact. GC interrupt notifications (`gc >= 0`) are ignored so
  raising a Lua error cannot recurse through GC allocation; the next VM safepoint raises
  the already-recorded abort. The implementation aborts deterministically once
  per-resume or cumulative safepoint limits are exceeded or a cancellation/abort flag is
  set. Wall-clock timing is never semantic scheduling authority.
- Memory accounting uses a custom `lua_Alloc` over the single session VM heap with
  bytes/peak tracking and an enforced `max_memory_bytes` limit enabled after safe VM
  initialization. Allocations over the limit return null, producing a controlled Luau
  memory error mapped to `script.memory_budget_exhausted`. This domain is the shared VM
  heap of the session (not a per-context memory ceiling). Code compilation allocations
  performed by `luau_compile` use Luau's internal allocator outside this domain and are
  bounded separately by source/compiled-byte limits and compiled script count; host
  vectors, source storage, trace retention and diagnostic strings are outside the VM
  allocator and bounded by their respective configured limits.
- Host resource limits are configured in `ExecutionLimits`: source bytes/files,
  compiled bytes, contexts retained, nesting depth, resumes per tick, safepoints per
  resume and cumulative per context, host calls per context, VM heap bytes, wait ticks,
  pending queued events and retained terminal contexts. A script cannot evade its
  cumulative policy by yielding; nested contexts are independent contexts counted
  against context/pending limits and get fresh per-context cumulative budgets but are
  bounded in total count and depth.

### 2.7 Mutation, failure isolation, snapshot and determinism (`R6-DEC-011`, `R6-DEC-021`)

- Host mutations commit synchronously at the host operation boundary after all
  validation; subsequent script failure does not roll back committed operations. The
  canonical execution semantic text includes per-context ledger hashes of authorized host
  operation arguments and results (time, reads, writes, actor ordinal/payload, draws,
  waits and emissions) so session fingerprints change when script-visible host effects
  change.
  Precondition/capability/argument/model refusals occur before mutation. A failed script
  context is terminal and never resumes; unrelated contexts/sessions continue. Session
  creation refuses missing source, compile error, invalid entry, unsupported host API and
  unknown/duplicate capabilities. Content/ingestion failures are refused before session
  creation.
- Snapshot and restore of a session whose content has active event definitions, or
  which has execution state, are explicitly refused with
  `campaign.execution_state_unsupported`; existing non-scripted snapshot/restore
  behavior is preserved unchanged. This prevents silently omitting active execution
  state. Restoration does not invalidate script contexts because scripted restore is
  refused.
- Determinism contract: within verified build configurations, identical content,
  seed, input/event sequence and host grants yield identical scheduling, host-operation
  order, RNG draws, state mutations, continuation resumption, diagnostics categories and
  semantic fingerprints. Sorting of content/definitions/triggers is canonical and no
  dependence on filesystem discovery order, pointers, hash iteration, wall clock or GC
  timing is used for authoritative decisions. Arbitrary Luau programs are not claimed
  generally deterministic: `pairs` iteration order over script-created hash tables,
  `os`/debug removal, numeric edge cases, GC-triggered finalizers and floating-point
  behavior are restricted or not claimed as cross-version/cross-platform guarantees.
  Trace-on and trace-off semantic behavior is identical.
- Threat model and boundary: untrusted authored scripts are confines to in-process
  Luau sandbox plus host capability checks and resource limits. This is not OS process
  isolation, not protection against unknown VM vulnerabilities, not production-grade
  security certification and not a defense against concurrent filesystem mutation
  (TOCTOU) after ingestion. Host executables/CLI policy grants are trusted input.
- Remaining deferred portions: archive extraction, package distribution/trust UI,
  release hardening, production continuation persistence/save migration, original ROM
  conversion and Chrono Trigger profile semantics, M6–M13 and R7 responsibilities.
