# M2 — Targeted Refinement and Closure Report

**Status:** M2 targeted refinement implemented and locally verified — **M2 accepted by the owner on 2027-01-01 at revision `a44720059f0ee0ce4c75ad159f2fb781fb772468`**
**Authorization:** Owner-authorized M2 bounded refinement (2027-01-01): naming
standardization, dependency policy amendment, targeted deterministic-core refinement and
regression verification
**Accepted baseline:** `GR-REQ-BASELINE-01` — ACCEPTED — FROZEN
**Refinement starting revision:** `51346ccdc0c9dbbb1fdf022241237cb8cf26b26a`
**Scope:** M2 refinement and engineering convention amendment only. M3–M13 and R7 remain
unauthorized; no production gameplay, content, scripting, rendering, audio, persistence,
converter, editor or original-game execution work was performed.

This report records the owner-authorized bounded refinement of M2. It supersedes the
implementation descriptions in the historical
[M2 deterministic core report](M2-deterministic-core.md) where behavior changed, while
preserving that earlier report as historical evidence. All timing values below are
observed synthetic results on the verified primary platform; they are not production
performance claims or acceptance thresholds.

## 1. Local commits and repository status

Three separate local commits implement the authorized work on branch `main`:

| Change | Local commit |
|---|---|
| Comprehensive first-party naming standardization | `1d61baa53578e85cadf9f52276939e7cf5b7a77d` |
| Dependency acquisition policy amendment (R6-DEC-001 D1.4) | `089a7da9c8819d3296b545ddc7133144e0a69ffd` |
| Targeted M2 deterministic core refinement and verification | This commit (identifier in the completion report) |

Baseline M2 and earlier history were not rewritten. No push or force-push was performed.
Historical M2 implementation commit `51346ccdc0c9dbbb1fdf022241237cb8cf26b26a` remains in
history.

## 2. Comprehensive first-party naming standardization

Canonical naming now applies across first-party implementation and build infrastructure:
project `Gorgon Ritcher`; repository `Gorgon-Ritcher`; executables `gorgon-ritcher` and
`gorgon-ritcher-headless`; C++ namespaces `ct` and `ct::*`; CMake target aliases `ct::*`;
internal library targets, CMake functions/helpers, internal test targets and prefixed
source identifiers `ct_*`; CMake variables/options and preprocessor macros `CT_*`; header
directories `include/ct/` and include paths `<ct/...>`.

Header directories and headers were moved with `git mv`:

- `engine/include/gorgon/core/{assert,fixed_width,status}.hpp` →
  `engine/include/ct/core/` (the assertion header uses `#pragma once`; no separate
  macro guard file is needed).
- `platform/include/gorgon/platform/sdl_lifecycle.hpp` →
  `platform/include/ct/platform/sdl_lifecycle.hpp`.
- `simulation/include/gorgon/sim/{entity_store,logical_time,resolved_content,rng,simulation,simulation_state,trace}.hpp`
  → `simulation/include/ct/sim/`.

No existing first-party source filename required a `ct_` filename rename; no redundant
`ct_` file copies or forwarding headers were added. CMake targets/aliases are
`ct_core`/`ct::core`, `ct_platform_sdl`/`ct::platform_sdl`, `ct_sim`/`ct::sim`,
`ct_app`/`ct::app`, `ct_headless`/`ct::headless`; CMake helper
`ct_configure_first_party_target`; options `CT_ENABLE_SANITIZERS`,
`CT_WARNINGS_AS_ERRORS`; macro `CT_ASSERT`; M1/M2 test targets and CTest identifiers use
`ct_m1_*`/`ct_m2_*` (with the new `ct_m2_perf_check`/`ct_m2_perf_smoke` added by this
refinement). The main executable output is `gorgon-ritcher`; the headless executable output
is `gorgon-ritcher-headless`.

Updated references include `CMakeLists.txt`, `CMakePresets.json`, `cmake/` modules, source
and headers, compiler definitions, tests, CTest names, boundary/headless scripts, usage
strings, README and current engineering conventions. Project branding, repository
identity, historical reports/commits, requirement/ADR/baseline identifiers, third-party
sources/targets and third-party names were preserved. No compatibility aliases,
compatibility macros, forwarding headers, duplicate targets or duplicate executables were
retained.

Naming verification at commit `1d61baa`: Debug configure/build passed, CTest 12/12
passed, boundary scan clean, and no retired first-party naming remained in active
first-party files.

## 3. Dependency acquisition policy amendment

R6-DEC-001 D1.4 was amended through baseline change control to the owner-authorized
**system-first, cached-source reuse, pinned-fallback** policy. The amendment is recorded in
`docs/research/R6-implementation-entry-decisions.md` (D1.4 amendment),
`docs/research/R6-engineering-conventions.md` and the
`docs/research/R6-baseline-freeze.md` change log. Requirements, ADRs, pins and milestone
scope were otherwise unchanged.

`CT_DEPENDENCY_MODE` supports:

| Mode | Behavior |
|---|---|
| `AUTO` (default) | Compatible system/explicit local installation, explicit local source, verified cached source, verified cached archive, then pinned SHA256-verified fallback acquisition. |
| `SYSTEM` | Requires compatible installed dependencies; never downloads or silently falls back. |
| `PINNED` | Exact pinned revisions from verified cache; missing pins may be acquired only when explicitly permitted (`CT_ALLOW_DEPENDENCY_DOWNLOAD=ON`). |
| `OFFLINE` | Installed or cached dependencies only; never performs network acquisition and fails clearly when unavailable. |

Resolution order per dependency is system/local installation → explicit local source →
verified cached source → verified cached archive → pinned fallback. Compatibility
validation covers version series, API availability, CMake targets, architecture,
compile/link capability and licensing. Criteria established for installed alternatives:
SDL3 3.4.x at `>=3.4.22,<3.5`; EnTT 4.0.x at `>=4.0.0,<4.1`; Luau exactly `0.751`.
Selected targets are normalized to `ct_dependency_sdl3`, `ct_dependency_entt` and
`ct_dependency_luau`; target interfaces are preserved. Each resolved dependency reports
name, version, method, location, provenance, target and whether the exact pin was used.
Installed artifacts are reported as not SHA256-verified.

Pinned reproducibility baseline retained:

| Dependency | Version | Provenance / archive SHA256 | Resolved target |
|---|---|---|---|
| SDL3 | 3.4.22 | pinned source; `60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427` | `ct_dependency_sdl3` → `SDL3::SDL3` |
| EnTT | 4.0.0 | pinned source; `1160aaa50e9f28dc0e250079d6bc507e1566a9ee6db5f4f968a29d357ef17a00` | `ct_dependency_entt` (header-only pinned source) |
| Luau | 0.751 | pinned source; `0a57088d6fae0e1cad01fc7de6f8dfc0dafbeece10253c240549afeedfbea1f1` | `ct_dependency_luau` → `Luau.Compiler` + `Luau.VM` |

Explicit acquisition remains `cmake -P cmake/AcquireDependencies.cmake`. No system package
was installed, upgraded or modified; no elevated privileges or global CMake configuration
changes were used.

### 3.1 Observed dependency verification results

| Path | Observed result |
|---|---|
| Default `AUTO` fresh configure | Selected system SDL3 3.4.22 (`/opt/homebrew/lib/cmake/SDL3`), system EnTT 4.0.0 (`/opt/homebrew/lib/EnTT/cmake`), and cached-source Luau 0.751 (`.deps/src/luau`); selected targets normalized; exact pin reported as yes only for Luau. |
| System detection limitation | Homebrew Luau 0.751 installs CLI only (no headers/library/package configuration), so it is rejected by package discovery. `SYSTEM` with actual installs fails clearly for Luau. |
| `SYSTEM` with actual installs + controlled local Luau package fixture | SDL3 and EnTT discovered from actual Homebrew installations; synthetic Luau package fixture `/tmp/ct-fixture-system-luau` exposing `Luau::Luau` via `Luau_DIR` selected; configure/build/CTest 12/12 passed. Synthetic fixture result is distinguished from real package-manager integration. |
| Incompatible installed fixtures | SDL3 3.4.21 rejected in `SYSTEM` and skipped in `AUTO` (fallback to verified cached SDL3); Luau 0.741 rejected; SDL3 package fixture missing required headers/API rejected by compile/link capability probe. |
| Cached source reuse | `OFFLINE` and `PINNED` reuse `.deps/src/*` and pass build/CTest 12/12. |
| Cached archive reuse | Fresh cache with archives only extracted and verified all pins; configure/build/CTest passed. |
| Explicit local source | `CT_LUAU_SOURCE_DIR` explicit source override selected after system Luau rejection; build/CTest 12/12 passed; marked explicit-source/not pin-verified. |
| Pinned fallback acquisition | Controlled `file://` fixture passed; real pinned acquisition from upstream into fresh temp cache verified/extracted all three archive SHA256 values (`exact_pin=yes`) and configured. |
| Missing dependency in `SYSTEM` | Actual missing Luau configuration fails clearly; no download invoked. |
| Missing dependency in `OFFLINE` | Empty-cache `OFFLINE` fails clearly for unavailable Luau; no download invoked. |
| Clean pinned offline rebuild | Fresh Release build directory with `CT_DEPENDENCY_MODE=PINNED -DCT_ALLOW_DEPENDENCY_DOWNLOAD=OFF` configured/build/CTest 13/13 passed with all three dependencies cached-source/verified/exact_pin=yes. |
| Existing integration tests | M1 SDL3/EnTT/Luau integration tests pass with actual or fixture-resolved dependencies; boundary/link allowlist checks pass. |

Verification limitation: complete network isolation was not proven solely through proxy
settings; prohibited acquisition paths were verified not to be invoked by configuration
flow and are disabled by mode controls. Windows/Linux package-manager integrations remain
unverified.

## 4. M2 deterministic core refinement

### 4.1 Tick contract and removal of unconditional snapshot/rollback

Assessment: no accepted requirement or ADR mandates atomic rollback of every simulation
tick. Determinism requires explicit logical time/order and deterministic state evolution;
`REQ-GR-011`/`ADR-R4-014` require categorized diagnostics and explicit failure boundaries;
verification replay and transactional content operations are separate concerns. Explicit
snapshots/restore remain available and unchanged as a capability.

Before refinement, `Simulation::advance_tick()` captured entities, RNG, state, trace
bookkeeping and pending handover every tick and rolled back only on returned statuses.
After refinement:

- Ordinary ticks perform no full-state capture/rollback and no full-state copies.
- Precondition checks (reentrancy, lifecycle, pause, tick overflow) occur before mutation.
- Systems run in explicit `prepare → simulate → finalize` phase order and registration
  order.
- An RAII `TickExecutionGuard` always clears active tick execution and pending handover on
  return, failure and thrown exceptions.
- Returned system/validation errors stop the tick immediately; the logical clock does not
  advance; semantic/trace mutations already made remain in place for inspection; the
  simulation stays running and retryable. Explicit restore recovers an earlier snapshot.
- Unconsumed handover returns `validation/state.handover_unconsumed`; pending handover is
  cleared by the guard; already-applied partial mutations remain.
- Thrown exceptions propagate; partial mutations remain; RAII clears active state so later
  ticks work.
- Invalid explicit snapshot restores validate fully before mutation and leave state and
  handles unchanged. Allocation failure during restore propagates rather than being
  silently swallowed; state may be partially mutated and follows the documented fail-stop
  discard policy. The engine does not claim recovery from every resource-exhaustion case.
- Reentrant `advance_tick`, lifecycle/trace mutation calls during a tick are refused
  (`refused/simulation.reentrant`).

The failure contract is documented in public headers and verified by tests for returned
errors, injected thrown exception, unconsumed handover, reentrant calls, retry
continuation, explicit recovery, invalid restore and tick overflow.

### 4.2 Standard library and EnTT utilization

- `LogicalClock` remains the lightweight logical tick counter; `<chrono>` `steady_clock`
  is used only for real elapsed-time observation in the bounded performance check. No
  second wall-clock/duration framework or production real-time loop was introduced.
- SplitMix64 is retained unchanged with explicit seed ownership, deterministic bounded
  rejection sampling, state inspection/restoration and golden tests. Named stream lookup
  remains a small linear string lookup; no premature registry/lookup layer was added.
  Documentation now states that separately owned streams initialized with identical seeds
  produce identical sequences and that separate ownership is not statistical independence.
  Identical-seed stream equality is tested explicitly.
- EntityStore now uses EnTT directly for allocation, destruction, validity, versioned
  entity bits, component storage/access (`EntityPayload`), registry operations and
  clear/rebuild. The old custom slot table, generation counters, allocation scan,
  enumeration scan and slot wrappers were removed. A small EnTT component
  (`detail::LivePosition`) plus a vector of live handles provides O(1) deterministic
  enumeration/order and swap-remove destruction without per-query allocation/sorting.
  Public headers keep EnTT private; `simulation/src/entity_store_access.{hpp,cpp}` provides
  an internal-only access boundary for native simulation systems to reach the registry and
  validated EnTT entity resolution.
- Public `EntityId` is an engine-owned runtime handle containing the EnTT entity bits plus
  private runtime owner token and restoration epoch. Runtime tokens are not semantic state,
  snapshot data or fingerprint input.

### 4.3 Capacity, generation and handle semantics

EnTT default 32-bit `entt::entity` uses a 20-bit index mask `0xFFFFF` (1,048,575 usable
indices) and 12-bit version mask `0xFFF`; these values are static-asserted against EnTT
traits in `entity_store.cpp`. EnTT's successor operation skips version `0xFFF`, so an index
cycles through 4,095 generation values (`0..0xFFE`) before wrapping to 0. Stale-handle
protection is therefore finite; allocation exhaustion returns
`resource_exhausted/entity.capacity_exhausted`, and snapshot restoration epochs and
cross-store owner tokens provide separate runtime validity layers. Original SNES entity
limits are not engine limits.

Cross-store handles are rejected with `validation/entity.foreign_handle`; destroyed
handles are rejected with `validation/entity.stale_handle`; default invalid handles use
`validation/entity.invalid_handle`; absent payload uses `validation/entity.missing_payload`.
Snapshot restoration advances the store's restoration epoch before rebuilding, invalidating
all handles issued before the restore, including handles issued after the snapshot was
taken. Canonical snapshots (`EntityStoreSnapshot{version=1, records}`) contain only
optional payload values in explicit live order and deliberately exclude owner tokens,
restoration epochs, EnTT indices and EnTT versions, so equal semantic states in different
stores compare equal. Format version validation happens before mutation.

### 4.4 Tracing and fingerprints

- `TraceOptions{bool enabled=false, size_t max_events=1024}`; ordinary gameplay defaults
  to disabled. `configure_trace` and `clear_trace` are refused during a tick; both clear
  retained events and dropped count. `clear_trace` (and reconfigure) preserves the trace
  sequence; `initialize` resets sequence and trace.
- Bounded retention uses drop-new: when full, no event is appended and `trace_dropped`
  increments. Sequence numbers increment only for retained events. `max_events == 0`
  means unlimited (used explicitly by verification tests).
- Disabled tracing performs no event append, no label/string construction, no formatting
  allocation and no trace fingerprint computation. Enabled RNG/handover labels avoid
  forced pre-reservation so short labels stay in SSO.
- Headless runner explicitly enables bounded tracing (`{true, 1024}`) and reports
  `trace_dropped=0` for the 160-event bounded scenario.
- Trace configuration/retention never changes semantic state, RNG progression or semantic
  fingerprints. Tests compare disabled, unlimited-enabled, bounded-retention and
  cleared-trace runs for identical state fingerprints, entity snapshots, RNG snapshots
  and semantic state; trace sequence `next_trace_sequence` is a diagnostic snapshot field
  and is the only snapshot field that can differ.
- Semantic state fingerprint is now canonical `ct-state-v2`: content revision, tick, mode,
  canonical name-sorted RNG seed/state records, canonical entity snapshot version/count and
  ordered payload records, and synthetic state. Trace data, trace config and runtime
  owner/epoch/EnTT bits are excluded. Trace fingerprint remains FNV-1a 64 over canonical
  trace text and is distinct from the semantic state fingerprint.

### 4.5 Changed headless fingerprints and independent justification

The canonical representation intentionally changed from slot/generation/exhausted records
to ordered payload records (`ct-state-v2`), and EnTT's generation sequence begins at 0
whereas the old custom slot table began at 1. The headless scenario therefore reports:

| Value | Pre-refinement | Post-refinement |
|---|---|---|
| ticks / entities / counter | 8 / 4 / 14 | 8 / 4 / 14 |
| trace events / dropped | 160 / not applicable | 160 / 0 |
| state fingerprint | `699A7201F4975A80` | `649E419526010F1A` |
| trace fingerprint | `1400F2C3D64C9184` | `16E5B0104C304E87` |
| full stdout lines / SHA256 | 161 / `13457d91a19fbda390f9116f35de91c96905f1d8784f42e8f01bc76cdbe8da9f` | 161 / `aa23a4c5efb604788f7f2499fca8206c8ff7e68dcc17988dc1080bbcaf2005f9` |

An independent Python model of SplitMix64 bounded draws, the exact headless tick scenario,
the swap-remove live order, the canonical `ct-state-v2` text and FNV-1a hashing reproduced
state fingerprint `649E419526010F1A`, counter 14, updates 16, 4 entities with payloads
`[(7,10),(2,12),(5,42),(6,1)]` in live order, and independently hashed the emitted trace
text to `16E5B0104C304E87`. Output was byte-identical in Debug, Release and ASan builds.

## 5. Bounded performance and scalability observations

Tool: `tools/perf/m2_perf_check.cpp` (`ct_m2_perf_check`, CTest smoke
`ct_m2_perf_smoke --quick`). It uses `<chrono>` `steady_clock` and optional global
allocation counting (enabled only outside sanitizer builds). It has no timing thresholds
and is not a benchmarking framework. Primary host: Apple Silicon macOS 27.3 arm64, Apple
Clang 21.0.0, libc++ 220106, CMake 4.5.2/Ninja 1.13.2, Release `-O3 -DNDEBUG`.
Before/after comparison used the same harness compiled against baseline `089a7da` (old
behavior: implicit unbounded tracing and full-state snapshot every tick) and the refined
build (ordinary tracing disabled unless noted). Baseline trace mode is shown as
`implicit-unbounded`; refined bounded tracing uses `max_events=1024`.

| Scenario | Counts | Baseline `089a7da` | Refined M2 |
|---|---|---|---|
| Empty ticks | 0 entities, 500 ticks | 84.3 µs, 13 allocs, 2500 trace events | disabled: 14.1 µs, 0 allocs, 0 events; enabled-bounded: 51.1 µs, 11 allocs, 1024 retained / 1476 dropped |
| Repeated ticks (2 RNG draws, observe, entity payload update, 1 entity) | 500 ticks | 123.7–172.7 µs, 1509 allocs, 5010 trace events | disabled: 40.2 µs, 0 allocs; enabled-bounded: 67.8 µs, 6 allocs, 1024 retained / 3986 dropped |
| Entity scaling (empty ticks while entities remain alive) | 100 entities, 100 ticks | 62.1 µs, 107 allocs | 2.6 µs, 0 allocs |
| Entity scaling | 1000 entities, 100 ticks | 545.9 µs, 107 allocs | 2.6 µs, 0 allocs |
| Entity scaling | 10000 entities, 100 ticks | 4605.0 µs, 107 allocs | 2.4 µs, 0 allocs |
| Create/destroy/reuse | 5000 entities, 15000 operations | 7335.8 µs, 33 allocs | 422.0 µs, 62 allocs |
| Named RNG draws | 200000 bounded draws, 2 streams | 955.7 µs (repeated samples 714.9–1147.8), 0 allocs | 1530.1 µs (repeated samples 813.0–1541.8), 0 allocs |
| Explicit snapshot + restore | 500 entities, 200 restore + 200 capture | 2018.5 µs, 800 allocs | 3859.9 µs, 800 allocs |

Observations:

- Ordinary refined ticks have `ordinary_tick_snapshot=none`; zero allocations per measured
  empty/repeated/scaling tick and flat time across 100→10,000 live entities confirm
  removal of per-tick full-state copies and linear snapshot traversal. Baseline times
  scale with live entity count.
- Entity create/destroy/reuse is faster (~17× observed) and avoids linear slot scans;
  allocation count is higher (EnTT registry/pool allocation behavior) but bounded and non-
  timing-thresholded.
- Bounded tracing adds bounded retained memory (1024 events) and a small allocation count
  for vector growth; time remains below baseline implicit unbounded tracing in the
  measured rows. Trace retention/dropped counts are visible.
- Named RNG draws exercise unchanged `RngService` code; observed run-to-run timing
  variance on this host is large and no speedup or regression is claimed.
- Explicit snapshot restore is an observed regression (~1.9× slower) because canonical
  snapshot records and EnTT registry clear/rebuild replace the old slot-vector restore.
  Explicit snapshots are not on the ordinary tick path; no speculative optimization or
  acceptance threshold was introduced. Single-run timings are sensitive to host load;
  numbers above are observations, not guarantees.

## 6. Regression verification

### 6.1 Builds, CTest and runtime checks

| Preset | Configure / build | CTest | Notes |
|---|---|---|---|
| `dev-debug` | PASS | 13/13 PASS | 20 first-party TUs with `-std=c++23 -Werror`; first-party diagnostics clean. |
| `dev-release` | PASS | 13/13 PASS | 20 first-party TUs with `-std=c++23 -Werror`; headless output identical to Debug. |
| `dev-asan` | PASS | 13/13 PASS | 20 first-party TUs instrumented with ASan+UBSan; 0 third-party TUs instrumented; no sanitizer diagnostics observed. |

CTest names in every preset: `ct_m1_core_status`, `ct_m1_sdl3_lifecycle`,
`ct_m1_entt_integration`, `ct_m1_luau_integration`, `ct_m1_app_headless`,
`ct_m1_boundary_checks`, `ct_m2_time_ordering`, `ct_m2_rng_arithmetic`,
`ct_m2_state_entity`, `ct_m2_reproducibility`, `ct_m2_headless_runner`,
`ct_m2_headless_reproducibility`, `ct_m2_perf_smoke` — 13/13 passed in Debug, Release and
ASan.

Additional runtime checks: `gorgon-ritcher --headless` printed
`gorgon-ritcher: foundation ready (headless)` and exited 0 in Debug, Release and ASan;
`gorgon-ritcher-headless --ticks 8 --seed 42 --dump-trace` produced byte-identical stdout
across Debug/Release/ASan in addition to the CTest reproducibility command.

Boundary verification: `ct::core` remains dependency-free; `ct::platform_sdl` owns SDL3;
`ct::sim` links only `ct::core` publicly and `ct_dependency_entt` privately; public
simulation headers, headless runner and M2 tests contain no EnTT include paths;
`gorgon-ritcher-headless` links only `ct::sim`/`ct::core` and contains no SDL3/Luau/display
or audio initialization. Compile-command inspection confirmed EnTT include paths only on
`ct_sim` translation units. Boundary checks were extended only to allow authorized
standard-library `<chrono>`/`std::chrono` usage while still rejecting the historical
`chrono` non-goal token elsewhere.

### 6.2 Clean offline rebuild

Fresh Release build directory `/tmp/ct-m2-clean-pinned-offline` configured with
`CT_DEPENDENCY_MODE=PINNED -DCT_ALLOW_DEPENDENCY_DOWNLOAD=OFF`: all three dependencies
resolved from verified cached sources with exact pins, build passed, CTest 13/13 passed.

### 6.3 Research-integrity regression

- Research-integrity validator: 605 checks, 605 passed (`python3 verification/research-integrity/validate_research.py`).
- Research-integrity regression tests: 121 tests OK (`python3 -m unittest discover -s verification/research-integrity -p 'test_*.py'`).
- ROM synthetic tests: 34 tests OK (`python3 -m unittest discover -s verification/rom -p 'test_romlib.py'`).
- Whitespace validation: `git diff --check` clean.

### 6.4 Platform verification status

macOS 27.3 Apple Silicon arm64 is configured/built/tested for Debug, Release and
ASan+UBSan; headless cross-configuration output is identical. Windows x86-64 and Linux
x86-64 remain unverified under the accepted staged platform policy; no support is claimed.
Third-party sanitizer coverage, MSan/TSan/LSan and MSVC ASan were not verified.

## 7. Requirements and ADR coverage

Refinement coverage relative to the M2 roadmap and accepted baseline:

| Requirement / ADR | Coverage |
|---|---|
| `REQ-GR-003` (logical time/order) | Logical clock and explicit phase/registration order retained; no wall time in simulation; ordinary tick snapshot removed; trace optional. |
| `REQ-GR-004` (arithmetic) | Fixed-width helpers and golden tests unchanged and passing. |
| `REQ-GR-005` (semantic state/ownership) | Typed state and handover retained; EnTT-backed entity storage with engine semantic boundary, stale/foreign handle rejection, restoration epochs and canonical snapshots. |
| `REQ-GR-009` | Immutable synthetic `ResolvedContent` placeholder preserved; real M3 identity/content not implemented. |
| `REQ-GR-010` (pause/snapshot/replay) | Pause invariance, explicit snapshots, restore/replay continuation and bounded trace reproduction verified; trace config independent of semantic state. |
| `REQ-GR-011` (diagnostics/failure) | Categorized status errors for validation, refusal, resource exhaustion; explicit documented partial-mutation/fail-stop contract instead of claimed universal rollback; RAII on exceptions/reentrancy. |
| `REQ-GR-012` / `REQ-GR-013` | Headless reproducibility, repeated runs and Debug/Release/ASan output equality on verified platform; headless independence preserved. |
| `ADR-R4-001`, `ADR-R4-002`, `ADR-R4-003`, `ADR-R4-006`, `ADR-R4-014` | Responsibilities/dependency direction, deterministic logical time/RNG, semantic ownership plus bounded EnTT role, deferred profile timing, and structured diagnostics/failure boundaries remain respected; no accepted ADR was changed. |

No M3–M13, R7, content identity/package/composition, campaign lifecycle, Luau API,
gameplay, rendering, audio, persistence, converter, editor or original-game work was
performed.

## 8. Outstanding limitations, risks and M3 readiness

- Synthetic verification only: no Chrono Trigger behavior, original RNG streams, event
  scheduling, battle semantics or original-game fidelity is established; no ROMs/assets
  were accessed.
- Windows/Linux and other toolchains are unconfigured/unverified; cross-platform
  deterministic equality is not claimed.
- Internal contracts (`Status` codes, `EntityStoreSnapshot`/`SimulationSnapshot`, trace
  records/fingerprints, `ResolvedContent`) remain provisional M2 fixtures, not final
  production APIs or persistence/replay formats.
- EnTT entity capacity is 1,048,575 live indices; generation values wrap after 4,095
  reuses of an index. Stale-handle protection is finite; runtime owner tokens and
  restoration epochs are not persisted semantic identities and are not a future save
  schema.
- Ordinary-tick failure semantics retain partial mutations on returned errors/exceptions
  and treat allocation failure during explicit restore as fail-stop partial state requiring
  discard; callers needing rollback must use an explicit snapshot before the operation.
- Single-threaded simulation only; no concurrency, production real-time pacing or
  rollback-netcode framework exists.
- Timing observations are synthetic single-host samples with host-load variance and no
  thresholds; they do not establish production game performance. The explicit
  snapshot/restore path showed an observed regression and remains a candidate for later
  optimization only if authorized.
- Dependency verification cannot claim complete network isolation or real package-manager
  integration for Luau on this host; system packages are unverified for SHA256 and remain
  outside exact-pin reproducibility equivalence.

**Deviations from authorized scope:** None. Work stayed within the three authorized local
changes and bounded verification. No history rewrite, push, original game, converter/ROM
work, new dependency or M3–M13 work occurred.

**M3 readiness:** M2 now provides a leaner deterministic foundation: ordinary ticks avoid
full-state copies and mandatory tracing, EnTT owns entity/component lifecycle while
preserving semantic identity and runtime ownership boundaries, and snapshots/traces/failure
contracts are explicit and verified. M3 remains unauthorized and was not started; content
identity/resolution/composition decisions (R6-DEC-005..008) require later explicit
authorization.
