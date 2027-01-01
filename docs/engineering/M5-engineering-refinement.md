# M5 — Engineering Refinement Report

**Status:** Bounded engineering refinement complete, locally verified and accepted with
M5 by the owner on 2027-01-01 at `afacace256c8ee6aa1818160b219d93413738ed7`. M7–M13 and
R7 remain unauthorized.
**Starting revision:** `4a06dc6a531c78e60af0dca1239ac55a8fef0c4d`.
**Accepted baseline:** `GR-REQ-BASELINE-01` — ACCEPTED — FROZEN.
**Scope:** Standing agent instructions, bounded first-party DRY consolidation, EnTT-first
architecture assessment, bounded M5 runtime review, tick-failure reconciliation,
regression tests and verification. No accepted decision or frozen baseline provision was
changed.

## 1. Starting revision

The refinement started at clean revision
`4a06dc6a531c78e60af0dca1239ac55a8fef0c4d`, after the recorded M5 completion report.
No history was rewritten and nothing was pushed.

## 2. AGENTS.md creation and covered conventions

Created repository-root `AGENTS.md` as concise, actionable instructions for coding
agents, referencing authoritative research and engineering documents rather than
reproducing them. It covers all requested standing conventions:

1. Project purpose and architectural philosophy.
2. C++23, SDL3, EnTT and Luau technology stack.
3. Naming, directory and target conventions.
4. Standard-library-first and approved-dependency-first engineering.
5. Mandatory code reuse and DRY, including the required preference order.
6. EnTT-first ECS architecture and internal native access.
7. Host-authoritative simulation and scripting.
8. Dependency compatibility, acquisition and reproducibility.
9. Architectural dependency boundaries.
10. Deterministic simulation and verification.
11. Ownership, lifetime and resource management.
12. Error handling and failure contracts.
13. Untrusted-content security and capability enforcement.
14. Doxygen documentation conventions.
15. clang-format requirements.
16. Research corpus protection.
17. Original-game source and asset restrictions.
18. Requirements baseline and change control.
19. Git restrictions and milestone authorization boundaries.
20. Evidence-based reporting and verification.

It contains no transient milestone status, test counts, temporary objectives or current
commit hashes.

## 3. Confirmed duplicated implementations

Confirmed genuine first-party duplication:

- `content/src/identity.cpp::diagnostic_excerpt()`,
  `content/src/definition.cpp::label_excerpt()`,
  `content/src/resolver.cpp::diagnostic_excerpt()` and
  `content/src/campaign_definition.cpp::excerpt()` implemented the same bounded 48-byte
  `\xHH` diagnostic escaping and ellipsis truncation.
- `content/src/definition.cpp::valid_label_chars()` and
  `content/src/campaign_definition.cpp::valid_label_chars()` duplicated ASCII control
  rejection.
- `content/src/identity.cpp` token validation, `content/src/script_definition.cpp`
  dot-token/identifier classification, `content/src/campaign_definition.cpp` campaign
  input validation and source-path allowed-character checks duplicated ASCII
  classification and lowercase token rules.
- `content/src/resolver.cpp::valid_profile_name()` and
  `content/src/campaign_definition.cpp::valid_profile_name()` were identical.
- Reference-shape checks were duplicated between
  `content/src/definition.cpp::validate_reference_shape()` and
  `content/src/campaign_definition.cpp::valid_reference_shape()`.
- FNV-1a 64 hashing was independently implemented in `simulation/src/simulation.cpp`,
  `simulation/src/trace.cpp`, `content/src/resolved_content.cpp`,
  `campaign/src/campaign_session.cpp` and `scripting/src/event_runtime.cpp` (incremental
  context ledger mixing).
- Canonical single-line text escaping was duplicated in
  `simulation/src/simulation.cpp::append_canonical_text()`,
  `simulation/src/trace.cpp::append_escaped()` and
  `content/src/resolver.cpp::append_canonical_text()`.
- Checked signed 64-bit addition overflow logic was duplicated in
  `simulation/src/simulation_state.cpp` and `campaign/src/campaign_session.cpp`.

## 4. Consolidated utilities and locations

- `engine/include/ct/core/hash.hpp`: dependency-free FNV-1a 64 utility with
  `Fnv1a64` incremental hashing and `fnv1a64()`.
- `engine/include/ct/core/text.hpp`: dependency-free canonical text escaping
  `append_canonical_text()`.
- `engine/include/ct/core/fixed_width.hpp`: added checked signed 64-bit addition
  `checked_add_i64()`.
- `content/src/content_text.hpp` (content-private helper header): shared bounded
  diagnostic excerpt, ASCII predicates, lowercase token/dotted-token validation,
  profile-name validation, control-byte validation, path-segment character predicate and
  reference family/target shape predicates.
- `content/src/identity.cpp`, `definition.cpp`, `campaign_definition.cpp`,
  `resolver.cpp` and `script_definition.cpp` now use those helpers.
- `simulation/src/simulation.cpp`, `trace.cpp`, `simulation_state.cpp`,
  `content/src/resolved_content.cpp`, `campaign/src/campaign_session.cpp` and
  `scripting/src/event_runtime.cpp` now use the core hash/text/checked-add utilities.
- Existing identifier grammars, input bounds, escaping/truncation semantics, diagnostic
  codes/messages, canonical serialization, fingerprints and deterministic outputs were
  preserved. All reference output hashes are unchanged.

## 5. Domain-specific validation differences preserved

- `content/src/script_definition.cpp::token_excerpt()` replaces non-printable bytes with
  `?` and leaves backslash literal; it is intentionally distinct from the `\xHH`
  diagnostic excerpt used by identity/definition/resolver/campaign diagnostics.
- `scripting/src/event_runtime.cpp::bounded_excerpt()` replaces controls with spaces
  without ellipsis for bounded runtime diagnostics; `append_canonical()` escapes spaces
  and every backslash as hex for unambiguous execution-ledger text. These are distinct
  contracts from `core::append_canonical_text()` and the content diagnostic excerpt.
- Numeric parsers remain separate where contracts differ:
  `identity.cpp::parse_component()` (strict unsigned 64-bit, no leading zeros),
  `content_io/src/authored_content.cpp::parse_i64()`/`host_api` parsing (signed/unsigned
  field-specific errors) and `tools/headless/main.cpp::parse_u64()` (CLI token parsing).
- `content_io/src/authored_content.cpp::valid_path_component()` enforces the broader
  printable path policy for authored input, distinct from script-source relative path
  validation and source-origin locator validation.
- Campaign input validation retains its exact identifier grammar and diagnostic message
  while reusing shared lowercase-token and ASCII predicates.
- Reference validation preserves the separate expected-family and target-identity
  diagnostics in `definition.cpp` while reusing the shared shape predicates and combined
  shape check in `campaign_definition.cpp`.

## 6. Duplication review findings deliberately left unchanged

- Domain-specific excerpt/escaping functions listed in item 5 were not merged because
  their escaping, truncation and diagnostic contracts differ.
- Numeric parsers and path validators were not wrapped or merged because their types,
  bounds, leading-zero rules, error categories/messages and security policies differ.
- `EntityStore` public typed component accessors are retained as public engine-facing
  convenience contracts; they do not replace direct EnTT use by trusted native systems.
- No speculative generic utility library or unnecessary wrapper layer was introduced.

## 7. ECS architectural assessment

EnTT is confirmed as the actual ECS foundation, not merely an entity allocator. The
existing entity store owns an `entt::registry`, stores typed components (`LivePosition`),
and maintains deterministic live-order and snapshot semantics. The internal
`ct::sim::detail::EntityStoreAccess` boundary exposes mutable/const registry access plus
validated handle resolution, which supports future trusted native systems using EnTT
storage, views, queries, composition and lifecycle directly without leaking EnTT into
public headers or building a parallel ECS. Deterministic ordering must remain explicit
because registry iteration order is not semantic authority. No production gameplay
components or systems were added.

## 8. Changes to native EnTT access

No changes were made to `EntityStoreAccess` or native EnTT access behavior. The
existing internal boundary was reviewed and judged sufficient for authorized future
native systems; the refinement documents its use and deterministic invariant
responsibility in `AGENTS.md`.

## 9. M5 runtime review findings

- All nine host operations (`time`, `counter`, `flag`, `set_counter`, `set_flag`,
  `actor`, `random`, `wait`, `emit`) check capability, context phase/state and budget
  at the host boundary before callbacks.
- Context lifecycle enforcements and terminal states were verified; queued/waiting/
  running transitions, cancellation, actor invalidation and terminal non-resumption are
  covered by existing tests.
- Execution contexts and sessions have separate capability masks, state, actors, waits,
  RNG ownership and VM instances. Context isolation does not imply shared-heap resource
  isolation.
- The single session VM heap uses a tracking allocator and shared limit. Suspended
  contexts retain allocations and can cause another context to fail with
  `script.memory_budget_exhausted`; this was verified by a new regression test.
- Cumulative safepoint and host-call accounting across yields, per-resume limits, nested
  event depth/context accounting and per-context ledger hashes were reviewed and remain
  intact.
- Luau is built with C++ exception unwinding and guarded against longjmp builds; a new
  throwing-host-callback regression verifies controlled `script.runtime_error` failure
  while unrelated contexts continue.
- Sandbox globals/library removals and read-only host tables remain in place; no
  capability bypass or ambient native access was found.
- Scheduling remains deterministic id-ordered, rotated and bounded per tick; nested
  emits append to the same-tick worklist with depth and target-grant enforcement.
- Source ingestion and diagnostics remain bounded through validated relative paths,
  source/compiled-byte limits and bounded compile/runtime diagnostic excerpts.

## 10. Concrete defects corrected

- **Dangling simulation callback after runtime destruction:** `EventRuntime::create`
  registered a simulation system capturing a raw `Impl*`. Destroying the runtime while
  leaving the owning simulation alive left a dangling callback for subsequent ticks. The
  callback now checks a shared lifetime token that expires on runtime destruction and
  becomes a no-op, preserving empty-runtime tick behavior safely. A regression test
  destroys the runtime and advances the simulation.
- **Loading-lifetime documentation inaccuracy:** corrected documentation and public
  header text to distinguish one-time bytecode compilation from per-context top-level
  module setup on first resume, and to document that failed ticks/runtime teardown do not
  imply rollback.
- **Resource-isolation documentation inaccuracy:** documented the shared VM heap
  limitation and verified that failure isolation is not per-context memory isolation.

## 11. Shared VM resource-isolation guarantees and limitations

Guaranteed: one VM per scripted session; separate context capability masks, actors,
waits and host ledger state; a failing, cancelled or invalidated context is terminal and
does not stop unrelated contexts or sessions; every host operation is checked in native
code; allocation over the configured limit fails with a bounded deterministic
`script.memory_budget_exhausted` diagnostic.

Limit: contexts in one session share the single VM allocation domain. There is no
per-context memory ceiling; a suspended context retaining heap objects can reduce memory
available to another context and cause that context to fail from shared-heap exhaustion.
Cancellation releases the context's VM thread reference, but memory reclamation follows
Luau garbage collection. `luau_compile` internal allocations, host vectors, source
storage, trace retention and diagnostic strings are outside the VM allocator and bounded
separately. In-process sandboxing is not OS process isolation or proof against unknown
VM vulnerabilities.

## 12. Tick-failure contract reconciliation

- `docs/research/R6-deferred-decisions.md` `R6-DEC-004` is an F3, M2-local deferred
  decision (`Owner approval required: no`) to define the deterministic tick/sub-phase
  contract, pause/suspension boundaries, snapshot representation and trace/replay schema.
  It does not require transactional tick rollback.
- `docs/research/R6-owner-decisions.md` §7 explicitly accepted the documented M2
  limitations, including **“partial semantic mutations after failed ticks”**, and states
  M2 is not reopened.
- `docs/engineering/M2-refinement.md` documents partial mutation retention on returned
  errors/exceptions and states callers needing rollback must take an explicit snapshot;
  no universal rollback exists.
- `docs/engineering/M4-campaign-lifecycle.md` §17 preserves the accepted M2 simulation
  failure contract for post-tick failures and records no owner decision required.
- `docs/engineering/M5-scripting-execution.md` §29–§30 explicitly states host mutations
  commit synchronously and are not rolled back when a script later fails, with failures
  isolated and terminal for the affected context.
- `REQ-GR-011` requires validation before activation, structured deterministic
  diagnostics and failure without silent partial application; its validation criterion
  specifies invalid inputs produce categorized diagnostics and no partial activation.
  Pre-mutation validation paths satisfy this, and failed ticks emit explicit diagnostics
  rather than silent application.

Conclusion: the authoritative decision records explicitly permit the implemented
late-failure partial-mutation behavior for M2–M5; no unresolved normative contradiction
requires a new owner decision. No speculative per-tick snapshot or rollback was added.
Formal M5 acceptance remains an owner decision.

## 13. Outstanding owner decisions

No additional owner decision is required by this refinement. Formal M5 acceptance and
any M6–M13/R7 authorization remain owner decisions; the two previously accepted
conditional deferrals (empirical budget calibration and cross-platform verification)
remain deferred.

## 14. Regression tests added

- New `ct_shared_utilities` test executable (`tests/test_shared_utilities.cpp`) covering
  FNV-1a golden/incremental/byte boundaries, canonical escaping, checked int64 overflow,
  diagnostic excerpt escaping/truncation boundaries, malformed identities, label/control
  validation, campaign input/profile validation, reference shape diagnostics, script
  source path/entry/capability/trigger token boundaries and preserved distinct excerpt
  behavior.
- Extended `ct_m5_test_runtime` with:
  - runtime destruction followed by simulation advancement (dangling callback fix),
  - throwing host callback controlled failure and unrelated context continuation,
  - suspended-context shared-heap exhaustion of another context and cancellation.

## 15. Complete verification results

All checks passed on Apple Silicon macOS arm64 with Apple Clang 21.0.0.21000503:

- Debug build and CTest: **30/30 passed**.
- Release build and CTest: **30/30 passed**.
- ASan+UBSan build and CTest: **30/30 passed**, no sanitizer diagnostic observed.
- Clean pinned offline Release build (`CT_DEPENDENCY_MODE=PINNED`,
  `CT_ALLOW_DEPENDENCY_DOWNLOAD=OFF`) and CTest: **30/30 passed**; all three cached
  pinned sources verified with no download.
- Doxygen (`ct_docs`): completed with zero warnings.
- clang-format (`ct_format_check`): **72/72 first-party C++ files conform**.
- Research-integrity validator: **605 passed, 0 failed**.
- Research-integrity regression suite: **121 tests OK**.
- ROM synthetic regression suite: **34 tests OK**.
- Architectural dependency/boundary checks: passed (included in CTest
  `ct_m1_boundary_checks`).
- Whitespace checks: `git diff --check` clean.

Actual sanitizer coverage from `build/dev-asan/compile_commands.json`: **43/43
first-party translation units instrumented** (tests 19, tools 3, engine 1, content 8,
simulation 7, content_io 1, campaign 1, app 1, scripting 1, platform 1). **0/187
third-party translation units instrumented**; SDL3, EnTT and Luau (including Luau VM and
compiler) are not sanitizer-instrumented. Windows and Linux remain unverified.

## 16. Reference-output hash comparison

All five reference outputs were recomputed in Debug, Release, ASan+UBSan and clean pinned
offline Release and matched their existing SHA-256 values byte-for-byte:

| Reference output | SHA-256 (all four configurations) |
|---|---|
| M2 deterministic headless runner | `737d63265ddbf8d49a7cf0c75e9534868696eb0074155f00bea198763e624d1d` |
| M3 content demo | `5e25e07896ca57ffc4c49fc17df40e09fe23a45e6f0401343d90f7c7d64b34bb` |
| M4 base campaign | `4f9c4b56b47e90981126966e14cfd67cbb2166d9cb55012bfc93c2e9337039ea` |
| M4 Storm Watch variant | `81427c0ee9810c76666fecb6472931749f3f84a20444ac1a8c1a09e566341f53` |
| M5 scripted demo with trace | `51b9107f39790bfdfa55a05492db30d24960615ce4abcafb18175405d8b8bb31` |

M5 demo remains 106 lines / 10413 bytes with campaign fingerprint
`C6AE59D9AA293DAE`, simulation fingerprint `3623DE55CCD5C044`, 86 trace events and
trace fingerprint `41FA2D2F9C8924C3`.

## 17. Dependency and architectural boundary compliance

No dependency, dependency policy or CMake option was added or changed. `ct_core` remains
dependency-free. `ct_content_model` still has no third-party dependency; content-private
helpers remain in `content/src/`. Scripting still links Luau privately and simulation
publicly. Boundary allowlist checks passed in all configurations; temporary pinned build
artifacts remain under `/tmp`, outside the repository. No platform, original-game,
network, filesystem or process-isolation code was introduced.

## 18. Outstanding risks and limitations

Documented risks remain: shared-session VM heap is not per-context memory isolation;
in-process Luau sandbox is not an OS security boundary or production certification;
Luau/SDL3/EnTT are not sanitizer-instrumented; Windows and Linux are unverified;
execution limits are uncalibrated anti-abuse defaults; arbitrary Luau programs have
inherent nondeterminism from table iteration/GC/floating-point behavior; tick failures
retain already-committed mutations without universal rollback; runtime operations are
single-threaded and non-reentrant. No future milestone functionality was added.

## 19. Local commit identifiers

Local commits on `main` (no push, force-push, amend or history rewrite):

| Purpose | Commit |
|---|---|
| Add repository-root agent instructions | `f8655b88d3ff4d2303562dd7c6dc9d738cb92dc1` |
| Consolidate shared first-party utilities and focused tests | `9eb10eb3e9658cfc58a4ed7e8748f40ebf2624cb` |
| Harden M5 runtime teardown, isolation documentation and tests | `c24a841fecd1e12d968de9520e751ab8eae7117f` |
| Record M5 engineering refinement report and README link | this commit (parent `c24a841fecd1e12d968de9520e751ab8eae7117f`) |

## 20. Final revision and working-tree status

The final revision of this refinement is this report commit, whose parent is
`c24a841fecd1e12d968de9520e751ab8eae7117f`. The working tree was verified clean after
this commit. Formal M5 acceptance was granted subsequently at
`afacace256c8ee6aa1818160b219d93413738ed7`; see the owner decision record for the
subsequent engineering modernization and M6 authorization. At the time of this report,
work stopped here.
