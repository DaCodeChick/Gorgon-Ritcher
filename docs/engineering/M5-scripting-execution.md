# M5 — Host-Managed Event Execution and Luau Integration Report

**Status:** Implementation and local verification complete; completion report recorded.
**Accepted by the owner on 2027-01-01 at `afacace256c8ee6aa1818160b219d93413738ed7`**,
including the engineering refinement. M7–M13 and R7 remain unauthorized.
**Authorization:** Owner M5 implementation authorization (2027-01-01), following formal
owner acceptance of M4 at `a170f6dfd48313eb6db3a79f6174f5f34e04a4b1`.
**Accepted baseline:** `GR-REQ-BASELINE-01` — ACCEPTED — FROZEN.
**Scope:** Host-managed event execution, Luau integration, capability enforcement,
continuations, resource accounting, diagnostics and verification only.

This record owns the M5-local resolutions of the M5-applicable portions of `R6-DEC-011`
and `R6-DEC-021` and the bounded authored-content format review required by the M5
authorization. The subsequent bounded engineering refinement is recorded in
[M5-engineering-refinement.md](M5-engineering-refinement.md). No accepted requirement or ADR is changed. Final results will distinguish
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
  behavior and outputs. Luau compilation to in-memory bytecode occurs once at session
  creation. Top-level module setup is probed at creation and executed again once per
  context on its first resume to create an isolated per-context environment; it is never
  executed again on later resumes of that context.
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
  and avoids relying on VM cleanup of host-visible state. A regression test invokes a
  throwing host callback and verifies the context fails with `script.runtime_error`
  while unrelated contexts continue. Host callbacks are not marked `noexcept` and do not
  call Lua API recursively from GC interrupt notifications.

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
- Threat model and boundary: untrusted authored scripts are confined to the in-process
  Luau sandbox plus host capability checks and resource limits. This is not OS process
  isolation, not protection against unknown VM vulnerabilities, not production-grade
  security certification and not a defense against concurrent filesystem mutation
  (TOCTOU) after ingestion. Host executables/CLI policy grants are trusted input.
- Remaining deferred portions: archive extraction, package distribution/trust UI,
  release hardening, production continuation persistence/save migration, original ROM
  conversion and Chrono Trigger profile semantics, M6–M13 and R7 responsibilities.

## 3. M5 completion report

Status values are PASS, CONDITIONAL PASS or FAIL for the M5 scope on the verified
Apple Silicon macOS platform. M5 owner acceptance remains pending; this report does not
declare M5 accepted or authorize M6–M13 or R7.

### 1. Formal M4 owner acceptance record — PASS

Formal owner acceptance of M4 is recorded in `docs/research/R6-owner-decisions.md`
section 9 at accepted baseline `a170f6dfd48313eb6db3a79f6174f5f34e04a4b1`, committed with
the M5 authorization in
`4c0de5c2b8ce46aeee710fd4493cdf5bbc061620`. Acceptance remains limited to the verified
Apple Silicon macOS scope; Windows and Linux were not verified. M4 was not reopened.

### 2. Starting and final repository revisions — PASS

The starting revision for this work was accepted M4
`a170f6dfd48313eb6db3a79f6174f5f34e04a4b1`. The implementation and test revisions are
`4c0de5c2b8ce46aeee710fd4493cdf5bbc061620` through
`e02861df1511354668b1ba9849b26d9e4052ef1c`. The final documentation revision is this
commit, whose parent is `e02861df1511354668b1ba9849b26d9e4052ef1c`. Local history was not
rewritten and nothing was pushed.

### 3. M5 implementation disposition — PASS

M5 is implemented and locally verified for the authorized scope. The implementation
adds typed script/event definitions and source ingestion, a session-scoped Luau runtime
with host-owned contexts/continuations, deterministic scheduling, capability grants,
sandboxing, resource budgets, diagnostics, campaign/headless integration, an independent
scripted demonstration campaign and negative security tests. M5 owner acceptance is
pending; no M6–M13 or R7 work was started.

### 4. Actual M5 acceptance criteria and results — PASS

- Declared actor continuations yield and resume deterministically: verified by runtime
  scheduling/wait/actor tests, campaign tests and headless demo repeatability.
- Undeclared filesystem, network, OS and private-state access is denied: verified by
  runtime capability/sandbox negatives, extended Luau sandbox probes and edited-source
  headless checks within the bounded threat model in item 22.
- Budget exhaustion fails deterministically and isolates other state: verified by
  safepoint, host-call, context/retention, wait and memory-budget tests plus failure
  isolation tests.
- Signed and unsigned inputs receive the same mandatory checks: no trusted/signature or
  editor/debug execution path exists; every ingested package and script source takes the
  same validation, sandbox, capability and budget checks. Optional signing/curation is
  not implemented and grants no bypass.
- No editor/debug bypass exists: there is no editor, debugger protocol, trusted-script
  flag or host-process escape facility; source line mapping is diagnostic only.

### 5. Applicable requirements and ADR coverage — PASS

Applicable requirements: `REQ-GR-036`, `REQ-GR-037`, `REQ-GR-038`, `REQ-GR-039`.
Exercised accepted ADRs: `ADR-R4-004` (deterministic simulation boundaries),
`ADR-R4-013` (content/runtime separation), `ADR-R4-014` (scripting/host boundary),
`ADR-R5-007` (capability-oriented host operations), `ADR-R5-008` (replaceable rules
and host authority), `ADR-R5-009` (deterministic scheduling/RNG) and `ADR-R5-016`
(security and resource limits). No accepted requirement or ADR was changed.

### 6. Applicable evidence obligations and disposition — PASS

M5 evidence gate G5 is satisfied for the verified platform scope: host continuation,
capability-negative, budget, malformed/impersonation (foreign handles/entities and
cross-session probes), sandbox and failure-isolation tests; synthetic runtime, content,
campaign and Luau API tests; independently authored scripted campaign checks; headless
negative and reproducibility checks; dependency-direction boundary checks; Doxygen and
format checks; Debug, Release, ASan+UBSan, clean pinned offline build and
cross-configuration hash comparisons. `E-R6-12` synthetic-fixture provenance labeling is
applied by keeping synthetic fixtures distinct from the independently authored campaign;
no other `E-R6-01`–`E-R6-15` obligation blocks foundational M5 architecture or
implementation, and original-equivalence, JP, visual, audio and runtime-observation
obligations remain unclaimed and separately authorized. Evidence limitations are stated
explicitly in items 22, 26, 48, 54, 55 and 56; synthetic tests do not claim production
security certification, hardware-calibrated budgets or cross-platform equivalence.

### 7. M5-local deferred decisions and resolutions — PASS

`R6-DEC-011` and `R6-DEC-021` M5-applicable portions are resolved in section 2:
retained `.ctpkg` with two narrow typed families and external editable `.luau` sources;
one VM per scripted session; host-owned contexts and continuations; deterministic
round-robin scheduling; explicit wait deadlines; requested-capability intersection with
host policy grants; bounded safepoint/memory/host resource accounting; isolated context
failure; snapshot refusal when execution state exists; and the documented sandbox
threat model. Deferred `R6-DEC-021` portions (safe extraction, capability-grant UX,
platform-policy interface, empirical calibration) and other deferred portions are listed
in items 26 and 56.

### 8. Bounded authored-content format review findings — PASS

Section 1 records the bounded review of `ct-authored-content-v1`: grammar, parser
complexity, canonical serialization, diagnostics, extensibility, external script-source
references, suitability for future authoring tools and maintenance cost. Decision:
retain the existing format with only `script.definition` and `event.definition`; no
second scripting language, expression interpreter, parser dependency or ingestion
rewrite was added.

### 9. Script identity and content integration — PASS

`script.definition` carries label, optional description, normalized relative `.luau`
source, entry function, host API version and sorted unique requested capabilities.
`event.definition` carries label, optional description, unique trigger, campaign/actor
context and a typed script reference. Both use stable `ct:` identities with families
`script.definition` and `event.definition`, participate in package parsing, canonical
serialization, resolution, provenance and composition replacement/overlay, and are
consumed as immutable resolved content.

### 10. Script-source ingestion and compilation trust boundary — PASS

Ingestion reads only `.luau` sources referenced by parsed script definitions; rejects
missing files, symlinks and symlink path components, paths outside the root, non-regular
files, invalid UTF-8/control bytes, and configured size/count limits; ignores unreferenced
`.luau` files. Source text is held in `AuthoredContentSet::script_sources` keyed by safe
relative path. The session runtime compiles validated source in memory with Luau's
embedded compiler; no external bytecode, persistent cache or untrusted parser/compiler is
accepted.

### 11. Native semantic execution and Luau integration boundary — PASS

Native C++ owns campaign state, entity lifecycle, logical time, RNG, grants, context
scheduling, waits, budgets, diagnostics and semantic fingerprints. Luau executes authored
semantic scripts only through the versioned `host` API; raw VM threads, stacks and native
handles are never exposed as public context handles. `ct::scripting` links `ct::sim`
publicly and Luau privately; Luau headers appear only in `scripting/src`.

### 12. Execution context ownership and lifecycle — PASS

Host-owned contexts carry monotonic `ContextId`, script identity, optional actor entity,
target event, effective capability mask, state (`queued`, `running`, `waiting`,
`completed`, `failed`, `cancelled`, `invalidated`), logical deadline, usage counters and
bounded diagnostics. Legal transitions are enforced; terminal states never resume;
foreign, stale and unknown handles are rejected. The VM retains suspended coroutines as
internal resources only.

### 13. Actor-scoped execution and invalidation — PASS

Actor events validate actor existence and ownership in the owning session. Actor
removal invalidates queued, running or waiting contexts for that actor; session
termination invalidates all contexts. Runtime and campaign tests verify actor
invalidation, cancellation and unchanged non-actor behavior.

### 14. Host-owned continuation representation — PASS

Continuation authority is host state: context identity, actor, script, state, wait
deadline, budgets and counters. A suspended Luau coroutine exists only in the VM
registry as an execution resource. Continuations are memory-only and never serialized;
scripted sessions with active execution state refuse snapshot/restore. No host pointer,
iteration order or VM internal state determines continuation identity or order.

### 15. Call, return, wait and resume semantics — PASS

`submit_event` queues work at the current tick; context entry calls the declared global
function, returns complete the context, and errors fail it terminally. `host.wait(0)`
is immediate and does not yield; `host.wait(n)` with positive integral `n` transitions to
waiting with host-owned deadline `current_tick + n`, yields through Luau and resumes
only when a later `simulate` phase observes the deadline. Negative, non-integral,
oversized, non-yieldable and nested waits fail deterministically. Nested
`host.emit` appends same-tick invocations with bounded depth and target grants.

### 16. Deterministic scheduling and ordering — PASS

Ready contexts are ordered by monotonic invocation id; a rotating cursor starts after
the last resumed context id; each context resumes at most once per tick and at most
`max_resumes_per_tick` resumes occur per tick; excess work defers without reordering.
Actor invalidation occurs at tick start; queued and due waiting contexts share the
ready set. No pointer, hash iteration, wall clock, thread or frame-rate ordering is
used. Runtime tests cover fairness, deferral, nested ordering, waits and seed/source
order independence.

### 17. Luau VM ownership and lifetime — PASS

One Luau VM exists per scripted session, owned by the session runtime. It is created
only when resolved content has active event definitions; non-scripted campaigns create
no VM and preserve M2–M4 behavior and fingerprints. Compilation to bytecode occurs once
at session creation; per-context top-level setup occurs on first resume. The VM and its
registered simulation callback are torn down safely with the runtime, and sessions are
isolated.

### 18. Protected execution and error-unwinding behavior — PASS

Luau 0.751 is built with C++ exceptions (`LUA_USE_LONGJMP` is zero), guarded at compile
time. Host failures use Luau error paths; protected resume/call boundaries catch
standard C++ exceptions escaping callbacks and convert them to `LUA_ERRRUN`; the runtime
reconciles host-visible context state after every protected resume. GC interrupt
notifications (`gc >= 0`) are ignored to prevent recursive `luaL_error` through
allocation; recorded aborts raise at the next VM safepoint.

### 19. Host API capability catalog — PASS

Host API version 1 exposes `host.time` (`time.read`), `host.counter`/`host.flag`
(`state.read`), `host.set_counter`/`host.set_flag` (`state.write`), `host.actor`
(`actor.inspect`), `host.random` (`rng.draw`), `host.wait` (`wait.request`) and
`host.emit` (`event.emit`). The host table is per-context, read-only and installed with
`safeenv` temporarily disabled then restored. There is no arbitrary native pointer,
filesystem, process, network or private engine access API.

### 20. Capability grant and enforcement semantics — PASS

Requested capabilities are declarations only; effective authority is the intersection
of declared tokens and trusted host policy grants keyed by script identity, computed at
context creation. Unknown, malformed and duplicate requested tokens fail validation.
Every host call enforces capability, context state/lifetime, actor ownership, argument
types/ranges, target existence and budgets in native C++. Removing or replacing host
tables cannot bypass checks, and nested emits receive the target script's grants.

### 21. Cross-context and cross-session isolation — PASS

No session objects or foreign entity authority are exposed to scripts. Contexts have
independent capability masks, budgets, actors and state; failure or cancellation of one
context does not stop unrelated contexts or sessions. Runtime tests cover cross-session
isolation, independent RNG/state, foreign context handles and foreign entity rejection.
This is execution-context isolation, not resource isolation: contexts in one session
share the single VM heap. A suspended context can retain heap objects that cause a
later, unrelated context to fail with `script.memory_budget_exhausted`; cancelling a
context releases its VM thread reference, but heap reclamation still follows Luau GC.
A regression test verifies this shared-heap limitation and its bounded error behavior.

### 22. Threat model and sandbox implementation — PASS

The sandbox removes `os`, `debug`, `print`, `gcinfo`, `getfenv`, `setfenv`, `newproxy`,
`load`, `loadstring`, `dofile`, `loadfile`, `require`, `collectgarbage` where present,
`math.random`, `math.randomseed` and `math.noise`, then makes globals/library tables
read-only with `luaL_sandbox` and per-thread `luaL_sandboxthread` globals. Runtime tests
verify absent facilities and blocked `pcall` attempts; `test_luau` probes allocator,
sandbox, read-only, thread and yield behavior. Limitations are explicit: this is
in-process confinement, not OS process isolation or proof against unknown Luau/VM
vulnerabilities; it is not production security certification and does not defend
against concurrent filesystem changes after ingestion (TOCTOU). Host CLI policy grants
are trusted input. This meets the bounded M5 threat model; dependent milestones must
not treat it as an OS security boundary.

### 23. Execution budget mechanism and actual accounting accuracy — PASS

Execution limits count Luau interrupt-callback safepoints (loop back edges, calls/returns
and pattern calls), not exact bytecode instructions. Per-resume and cumulative per-context
limits abort deterministically at a safepoint; cancellation/abort flags are handled the
same way. GC interrupts are excluded from accounting. The documentation states the
approximation; runtime tests verify deterministic exhaustion and isolation.

### 24. Memory accounting and actual coverage — PASS

The custom `lua_Alloc` tracks the single session VM heap's bytes/peak and enforces
`max_memory_bytes` after safe initialization; allocation failure produces a controlled
Luau error mapped to `script.memory_budget_exhausted`. Coverage is the shared VM heap,
not per-context memory: suspended contexts retain heap objects and can cause another
context to exhaust the same heap budget. `luau_compile` internal allocations, host
vectors, source storage, trace retention and diagnostic strings are outside the VM
allocator and bounded by configured source/compiled-byte/count and host resource limits
as documented.

### 25. Host resource accounting — PASS

`ExecutionLimits` bounds source bytes/files, compiled bytes, retained contexts, nesting
depth, resumes per tick, safepoints per resume and cumulative, host calls per context,
VM heap bytes, wait ticks, pending events and retained terminal contexts. Runtime tests
exercise context/retention, host-call, wait, nesting/resume and diagnostic limits; limits
are enforced at the host boundary and cannot be reset by yielding.

### 26. Budget calibration and defaults — CONDITIONAL PASS

Deterministic default limits are documented and enforced, and synthetic fixtures verify
exhaustion and isolation. Unmet criterion: no empirical or hardware/workload-based
calibration of default limits was performed; values are anti-abuse defaults, not measured
production caps. Consequence: this does not block deterministic M6/M8 work on the verified
scope, but production load targets and rules-specific budgets must be calibrated during
release hardening/M13 and as M8 rules providers require; no production capacity or
performance claim is made from the defaults.

### 27. Host authority over semantic state — PASS

Scripts read or mutate campaign counters and flags only through capability-checked host
operations that validate target identity, type and bounds in native C++. Mutations commit
synchronously after validation; native campaign state and semantic fingerprints remain
authoritative. Script-owned locals cannot alter content, definitions, session identity or
unrelated state.

### 28. Host authority over logical time and RNG — PASS

`host.time()` reads the current logical tick; waits use host-owned logical-tick deadlines;
`host.random()` draws from the session campaign RNG stream under `rng.draw`. Wall-clock
time is never semantic scheduling authority, and Luau `math.random`/`randomseed`/`noise`
are removed. Runtime and campaign tests verify logical waits, RNG ownership and seed
behavior.

### 29. Mutation, failure and recovery semantics — PASS

Precondition, capability, argument and model refusals occur before mutation. Authorized
host mutations remain committed after later script failure; failed contexts are terminal
and never resume; unrelated contexts/sessions continue. Per-context ledger hashes of
authorized host operation arguments/results are included in canonical semantic text so
fingerprints reflect script-visible effects. Session creation refuses missing source,
compile error, invalid entry, unsupported host API and invalid capabilities before a
session exists.

### 30. Resolution or disposition of existing tick failure contract — PASS

The M2/M4 tick failure contract is preserved and documented for M5: host operations
commit synchronously and are not rolled back when a script later fails; an event context
failure is isolated and terminal while the tick/session continues for unaffected work.
There is no new transactional rollback or snapshot recovery path for partial script
effects. This disposition is consistent with M4's established failure contract and is
covered by mutation/failure-isolation tests.

### 31. Snapshot and restoration behavior with active contexts — PASS

Any session whose content has active event definitions or which holds execution state
refuses snapshot and restore with `campaign.execution_state_unsupported`, preventing
silent loss of contexts, waits, budgets or coroutine state. Existing non-scripted
campaign snapshot/restore behavior is unchanged and verified by the M4 regression and
M5 campaign tests.

### 32. Actual determinism guarantees and limitations — PASS

Within verified build configurations, identical content, seed, input/event sequence and
grants produce identical scheduling, host-operation order, RNG draws, mutations,
resumption, diagnostics categories and semantic fingerprints; trace-on and trace-off
semantics match. Sorting is canonical and no filesystem discovery order, pointer, hash
iteration, wall clock or GC timing is authoritative. Limitations: arbitrary Luau programs
are not generally deterministic (`pairs` iteration over script-created tables, GC-triggered
finalizers, numeric edge cases and floating-point behavior across versions/platforms are
not claimed); cross-platform equivalence is unverified.

### 33. Host API versioning — PASS

Engine host API version is independent of Luau version. `host_api` must equal `1`;
unsupported versions fail content validation/session creation explicitly. The catalog,
argument/result contracts and capability mapping are documented in section 2.2 and public
headers; changing them requires a later versioned extension.

### 34. Diagnostics, source mapping and inspection — PASS

Contexts retain bounded diagnostic code, message and Luau line number; compile uses
`debugLevel=1` for line mapping. Tests verify capability/wait/sandbox/runtime error codes
and line numbers. Host-side context inspection exposes state, usage counters, effective
capabilities, deadline and diagnostics; there is no script-accessible debug library,
full debugger protocol or VM introspection surface. This meets M5 source-mapping and
inspection scope without claiming a debugger product.

### 35. Campaign integration — PASS

Campaign session creation validates/compiles script content when active event definitions
exist; validates event triggers, actor liveness and grants; submits events/inputs through
ordered campaign actions; exposes context/event result inspection and trace events; and
refuses unsupported snapshot/restore. Non-scripted M4 campaigns create no VM and keep
identical behavior. Headless CLI accepts ordered `--grant`, `--event`, `--event-actor`,
`--advance`, `--input` and output options with deterministic validation.

### 36. Authored scripted demonstration — PASS

`campaigns/scripted_expedition/` is an independent authored campaign package with four
editable `.luau` scripts (`beacon_ritual`, `tide_probe`, `echo_parent`, `echo_child`) and
packages defining campaign state, stages, outcomes and typed script/event definitions.
It demonstrates a waiting/resuming actor ritual with multiple host calls, a denied
capability script, a controlled runtime fault, nested emit, input progression, trace
observations and state changes, with no modification to `campaigns/aurora_expedition`.

### 37. Exact headless execution commands — PASS

Primary scripted demonstration command:

```sh
./build/dev-debug/bin/gorgon-ritcher-headless \
  --campaign-root campaigns/scripted_expedition \
  --campaign-id 'scripted.expedition:campaign.definition/expedition' \
  --seed 42 \
  --grant 'scripted.expedition:script.definition/beacon_ritual=state.read,state.write,actor.inspect,rng.draw,wait.request,time.read' \
  --grant 'scripted.expedition:script.definition/tide_probe=state.read' \
  --grant 'scripted.expedition:script.definition/echo_parent=state.read,event.emit' \
  --grant 'scripted.expedition:script.definition/echo_child=state.write' \
  --event scripted_denied --event scripted_fault --event-actor scripted_ritual \
  --event scripted_echo --advance 1 --input scout --advance 1 --advance 1 \
  --input pack --dump-trace
```

Expected result: contexts id1 failed `capability.denied` line 3; id2 failed
`script.runtime_error` line 3; id3 completed resumes=2 host_calls=10 capabilities=63;
id4 and id5 completed; counter supplies=5; flags actor_blessed, echo_seen,
ritual_complete and scouted=1; lifecycle active with transitions=2; trace contains
`host_operation` and `context_waiting`. Edited-source check: change `before + 1` to
`before + 2` in `beacon_ritual.luau` to get supplies=6; replacing `tide_probe.luau` with
`host.set_counter(..., 9)` still fails `capability.denied` with supplies unchanged.
CTest `ct_m5_headless_demo` and `ct_m5_headless_reproducibility` automate these checks.

### 38. Authored-source changes affecting behavior without recompilation — PASS

Headless and campaign tests copy the scripted demonstration to a temporary directory,
edit `beacon_ritual.luau` to change the increment, and run the existing unmodified
executable to observe supplies 5→6. They also change `tide_probe.luau` to attempt a
write without grant and observe `capability.denied` with state unchanged. No source
compilation of the executable is required for behavior edits.

### 39. Capability-negative verification — PASS

Runtime tests verify denial when requested authority lacks a grant, no self-grant from
script declarations, read-only host table mutation failure, invalid target/type/range and
capability denial traces. Campaign tests verify policy grant intersection and unauthorized
edit refusal; headless demo verifies denied `tide_probe` and edited unauthorized write.

### 40. Sandbox-negative verification — PASS

Runtime tests verify prohibited globals are absent and `pcall` calls to `os.execute`,
`loadstring` and `require` fail; `test_luau` probes sandbox globals, read-only tables,
`safeenv` and sandboxed thread behavior. No filesystem, network, process, debug or
nondeterministic RNG facility is reachable through the exposed scripting surface.

### 41. Resource-budget verification — PASS

Runtime tests verify missing/oversized sources, compile/entry/host-API/capability
rejections, safepoint per-resume and cumulative limits, host-call limits, context
retention and pending limits, nesting depth, wait-tick bounds and VM memory exhaustion
mapping. Budget failures are deterministic, mapped to documented diagnostics and isolated
from unrelated contexts/sessions.

### 42. Failure-isolation verification — PASS

Runtime tests verify failed contexts are terminal, unrelated contexts continue, context
cancellation and actor invalidation work, and cross-session state/RNG/contexts remain
isolated. Campaign tests verify a faulting script context fails without stopping session
progression or unrelated event work; committed mutations remain visible as documented.

### 43. Deterministic replay and repeat-execution evidence — PASS

Runtime tests compare repeat runs, reversed source/definition input order, trace on/off
behavior and seed changes. Campaign tests compare repeated sessions and session
isolation. Headless `ct_m5_headless_reproducibility` checks byte-identical repeat output
and cross-configuration hashes for the scripted demo.

### 44. Architectural dependency boundaries — PASS

`ct::scripting` is a preserved `ct` target/alias layout linking `ct::sim` publicly and
`ct_dependency_luau` privately, with Luau headers only in `scripting/src`. No SDL3,
EnTT, filesystem or content-ingestion include appears in public scripting headers; the
scripting module excludes SDL3, EnTT and filesystem headers. `ct::campaign` links
`ct::sim` and `ct::scripting`; `ct_headless` has an explicit allowed link list including
`ct::scripting`; no new dependencies or forbidden includes were added. Boundary checks
pass within CTest.

### 45. Doxygen documentation and documentation-content compliance — PASS

`cmake --build build/dev-debug --target ct_docs` completes with zero first-party Doxygen
warnings/errors. New public headers and runtime interfaces have Doxygen contracts
covering ownership, lifetime, ordering, determinism, capabilities, limits, errors and
limitations; internal `Impl` declarations are marked `@cond INTERNAL` as documented.
First-party C++ comments contain no milestone/requirement/ADR/decision/baseline/
acceptance/history metadata; technical docs describe enduring contracts and limitations.

### 46. clang-format conformance — PASS

`ct_format` formatted 68 first-party C++ files; non-mutating `ct_format_check` reports
`68/68 first-party C++ files conform to .clang-format`. `cmake/FormatFiles.cmake` now
covers `scripting/`; third-party, generated, build and research material remain excluded.
`.clang-format` was not changed.

### 47. Debug, Release and sanitizer results — PASS

Verified platform: Apple Silicon macOS arm64, Apple Clang 21, CMake 4.5.2, Ninja 1.13.2,
Doxygen 1.19.0, clang-format 23.1.8; strict first-party warnings-as-errors passed in all
configurations. Debug, Release and ASan+UBSan builds succeeded. Main executable
`--headless`, `--help` and headless runner behavior were verified in each configuration.

### 48. Actual first-party and third-party sanitizer coverage — PASS

ASan+UBSan compile database contains 42 first-party translation units instrumented with
sanitizer flags: tests 18, tools 3, engine 1, content 8, simulation 7, content_io 1,
campaign 1, app 1, scripting 1 and platform 1. No third-party translation units were
instrumented (0); sanitizer coverage is not claimed for SDL3, EnTT or Luau. No sanitizer
diagnostic occurred in the verified runs.

### 49. CTest results — PASS

Debug CTest: **29/29 passed**. Release CTest: **29/29 passed**. ASan+UBSan CTest:
**29/29 passed**. Clean pinned offline Release CTest: **29/29 passed**. New M5 tests
`ct_m5_runtime`, `ct_m5_content`, `ct_m5_campaign`, `ct_m5_headless_demo` and
`ct_m5_headless_reproducibility` pass; all 24 prior M1–M4 tests pass unchanged, including
extended Luau probes and boundary checks.

### 50. Cross-configuration reproducibility — PASS

Byte-identical outputs across Debug, Release, ASan+UBSan and clean pinned offline
Release where checked:

- M2 deterministic core SHA256
  `737d63265ddbf8d49a7cf0c75e9534868696eb0074155f00bea198763e624d1d`.
- M3 content demo SHA256
  `5e25e07896ca57ffc4c49fc17df40e09fe23a45e6f0401343d90f7c7d64b34bb`.
- M4 base campaign SHA256
  `4f9c4b56b47e90981126966e14cfd67cbb2166d9cb55012bfc93c2e9337039ea`.
- M4 Storm Watch variant SHA256
  `81427c0ee9810c76666fecb6472931749f3f84a20444ac1a8c1a09e566341f53`.
- M5 scripted demo with trace SHA256
  `51b9107f39790bfdfa55a05492db30d24960615ce4abcafb18175405d8b8bb31`
  (106 lines, 10413 bytes; campaign fingerprint `C6AE59D9AA293DAE`, simulation
  fingerprint `3623DE55CCD5C044`, trace events 86, dropped 0, trace fingerprint
  `41FA2D2F9C8924C3`).

### 51. Offline rebuild results — PASS

Clean fresh Release build directory `/tmp/ct-m5-pinned-offline` configured with
`-DCT_DEPENDENCY_MODE=PINNED -DCT_ALLOW_DEPENDENCY_DOWNLOAD=OFF`; configuration verified
all three cached-source exact pins with no download. Strict-warning build completed,
CTest **29/29 passed**, and scripted demo output matched the required SHA256. Temporary
build directory is outside the repository; no system packages were changed.

### 52. Actual dependency versions, capabilities and provenance — PASS

| Dependency | Version | Method/location | Provenance/verification | Target | Exact pin |
|---|---|---|---|---|---|
| SDL3 | 3.4.22 | cached-source `.deps/src/sdl3` | pinned archive SHA256 `60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427` verified | `ct_dependency_sdl3 -> SDL3::SDL3` | yes |
| EnTT | 4.0.0 | cached-source `.deps/src/entt` | pinned archive SHA256 `1160aaa50e9f28dc0e250079d6bc507e1566a9ee6db5f4f968a29d357ef17a00` verified | `ct_dependency_entt` | yes |
| Luau | 0.751 | cached-source `.deps/src/luau` | pinned archive SHA256 `0a57088d6fae0e1cad01fc7de6f8dfc0dafbeece10253c240549afeedfbea1f1` verified | `ct_dependency_luau -> Luau.Compiler + Luau.VM` | yes |

Dependency policy modes `AUTO`, `SYSTEM`, `PINNED`, `OFFLINE` and
`CT_ALLOW_DEPENDENCY_DOWNLOAD` are unchanged. Luau probes cover compile/load/resume,
custom allocator, sandbox/read-only, coroutine/yield/xmove/ref/unref, line mapping and
interrupt abort behavior; no new dependencies were added.

### 53. Research-integrity regression results — PASS

`python3 verification/research-integrity/validate_research.py` reports **605 passed, 0
failed**; research-integrity regression suite **121 tests OK**; ROM synthetic regression
**34 tests OK**. M2/M3/M4 reference hashes remain unchanged and `git diff --check` is
clean after the documentation update.

### 54. Platform verification status — CONDITIONAL PASS

Apple Silicon macOS arm64 is verified (Debug, Release, ASan+UBSan, pinned offline).
Unmet criterion: Windows x86-64 and Linux x86-64 were not configured, built or tested;
cross-platform build success, deterministic equivalence and memory-accounting portability
are not claimed. Consequence: M6/M8 work on the verified macOS scope is not blocked, but
release hardening/M13 and any cross-platform acceptance require actual verification on
those platforms; portable standard C++/CMake design is not substituted for evidence.

### 55. Outstanding limitations and risks — PASS

Documented limitations and risks: in-process sandbox not OS isolation/security
certification; unknown Luau VM vulnerabilities; TOCTOU after ingestion; safepoint
budget is an approximation not exact instruction counting; memory limit covers shared VM
heap only and not compilation/host/trace storage; defaults are uncalibrated anti-abuse
bounds; arbitrary Luau `pairs`/GC/finalizer/floating-point behavior is not generally
deterministic; scripted snapshot/restore is refused rather than persisted; scripts run on
one VM heap and one session thread; host CLI grants and executable are trusted inputs;
Windows/Linux unverified; synthetic and authored-demo evidence does not prove all future
mod or converter threat cases. These risks are bounded and recorded, not silently waived.

### 56. Deferred future responsibilities — PASS

Deferred outside M5: archive extraction and package distribution/trust UI; optional
signing/curation; production-grade sandbox/security hardening and cross-platform
verification (M13); empirical budget calibration (M13 and rules-specific M8 needs);
production continuation persistence and save/migration design (M9); shared authoring
services/editor front end (M12); original-game converter (M10), Chrono Trigger profile
fidelity/conversion (M11); all M6–M13 and R7 responsibilities. No placeholder
implementations of these future systems were created.

### 57. Deviations from authorized scope — PASS

None. Work stayed within M5 host-managed event execution and Luau integration, its
typed content/ingestion boundary, campaign/headless integration, authored demo and
verification. No new dependency, second scripting language/parser, editor/debug bypass,
production persistence, gameplay/rendering/audio, original-game execution, archive
extraction, history rewrite or push occurred. M1–M4 architecture and accepted baseline
were preserved; existing non-scripted outputs and tests remain unchanged.

### 58. M6 readiness assessment — PASS

M4 is owner-accepted. M5 provides the validated content/runtime boundary, deterministic
simulation integration, host-owned state/RNG/time authority and trace/diagnostic tooling
that M6 can consume without depending on script internals. M6 remains unauthorized and
must not start until the owner explicitly authorizes it; this report makes no M6
acceptance or implementation claim.

### 59. M8 dependency readiness without authorizing M8 — PASS

M8 lists M2 and M5 as prerequisite milestones. M2 is accepted and M5 is implemented and
locally verified pending owner acceptance; M5's host authority over state/time/RNG,
capability boundary and rules-friendly runtime boundary reduce scripting leakage risk for
M8. M8 also requires resolution of `R6-DEC-015`, owner authorization and a rules-provider
contract; **M8 remains unauthorized** and no M8 code or placeholder exists.

### 60. Local commit identifiers and working-tree status — PASS

Local commits on `main` (no push, no history rewrite):

| Purpose | Commit |
|---|---|
| M4 owner acceptance and M5 authorization records | `4c0de5c2b8ce46aeee710fd4493cdf5bbc061620` |
| M5-local decisions and bounded content-format review | `208f3d90e78f7398e634492e49e6bee1c2b372fd` |
| Typed script/event definitions and source ingestion | `5fb6d559e3b374d9573ae83ed742a2bab5f6c17d` |
| Runtime, Luau embedding, campaign integration, headless and demo | `8d3ff032a15f9957861d6a4da1ddb261c48c1941` |
| Runtime/content/campaign/negative security tests and Luau probes | `a5607da4753eee352577b96d5cffcd0d16bd5ddb` |
| Runtime semantics and evidence clarification | `e02861df1511354668b1ba9849b26d9e4052ef1c` |
| Final documentation and completion report (this commit; parent `e02861d`) | this commit |

Working tree is clean after this commit; M5 owner acceptance remains pending and M6–M13
and R7 remain unauthorized.
