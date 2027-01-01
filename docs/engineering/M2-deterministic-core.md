# M2 — Deterministic Core Implementation Report

> **Historical record:** This report records the original M2 implementation at
> `51346ccd`. The owner-authorized M2 targeted refinement (naming, dependency policy and
> deterministic-core refinement) supersedes changed implementation behavior; see
> [M2-refinement.md](M2-refinement.md). The original evidence below is retained unchanged
> as historical engineering evidence.

**Status:** M2 IMPLEMENTED — LOCAL VERIFICATION EVIDENCE RECORDED — AWAITING OWNER REVIEW
**Authorization:** Owner M2 authorization (2027-01-01), following formal M1 acceptance and
the owner-authorized `ct` C++ namespace rename
**Accepted baseline:** `GR-REQ-BASELINE-01` — ACCEPTED — FROZEN
**Starting revision:** `2f4fc1247f063a9e3b9ad8cf8565d0e6000e457c` (branch `main`)
**Scope:** M2 only. M3–M13, R7, converter/editor work, original-game execution and
production gameplay/content/persistence systems were not authorized or started.

This report records observed M2 results on the verified primary platform. It distinguishes
internal synthetic determinism from original-game equivalence: M2 does not establish
Chrono Trigger fidelity, original RNG/profile behavior, final save/trace/replay schemas or
cross-platform deterministic equivalence.

## 1. M2 acceptance disposition

**PASS** on the verified primary reference platform (Apple Silicon macOS).

The M2 acceptance criteria in `docs/research/R6-implementation-roadmap.md` §M2 are
supported by the observed implementation and tests recorded below: deterministic logical
time and explicit ordering, pause and snapshot/replay trace reproduction, semantic state
ownership with stale-reference/handover checks, fixed-width arithmetic boundary tests,
structured diagnostics without partial mutation, a headless runner, and preservation of
M1 and architectural boundaries. R6-DEC-004 is resolved by bounded M2-local implementation
decisions under the accepted architecture without amending the frozen baseline or accepted
ADRs. Windows x86-64 and Linux x86-64 remain unverified under the accepted staged platform
policy and do not block M2, but support must not be claimed for them. Owner acceptance of
this report remains required before M3 authorization.

## 2. Namespace rename completion

The owner-authorized rename of the canonical C++ namespace from `gorgon` to `ct` was
completed and committed as a distinct change **before** M2 implementation:

- `6ee8090d660eb340c9e40183930d265e36ff61c8` — initial rename across engine, platform,
  app, tests, current docs and boundary checks.
- `2f4fc1247f063a9e3b9ad8cf8565d0e6000e457c` — completion of the two remaining test-file
  references; this is the M2 starting revision.

Verification after the rename (before M2 files were added): Debug, Release and ASan
configure/build passed; CTest 6/6 passed in each preset; research validator 605/605;
research regression tests 121/121; ROM synthetic tests 34/34; `git diff --check` clean; no
retired C++ namespace remained in first-party C++ files. CMake target names/aliases
(`gorgon::core`, `gorgon::platform_sdl`), the `gorgon` executable, `GORGON_ASSERT`, project
and repository names, requirement/ADR identifiers and historical records were retained.
No compatibility alias exists; M2 uses `ct::core` and `ct::sim`.

## 3. Implemented deliverables

- `engine/include/gorgon/core/fixed_width.hpp`: explicit wrapping u8/u16/u24/u32/u64
  arithmetic, u32/i32 clamping, truncating i32 division and half-away-from-zero i32
  rounding with validation diagnostics and no host-overflow dependence.
- `simulation/include/gorgon/sim/` and `simulation/src/`: coarse `gorgon::sim` library
  implementing logical time/phases, explicit system ordering, deterministic SplitMix64 RNG
  streams, typed synthetic state and handover, immutable synthetic resolved-content
  boundary, EnTT-backed entity lifecycle with engine-owned generational handles,
  atomic tick rollback, snapshots, canonical trace text/fingerprint and semantic state
  fingerprint.
- `tools/headless/main.cpp`: `gorgon_headless` deterministic runner with bounded synthetic
  scenario, CLI argument validation, trace dump and fingerprints.
- `tests/test_m2_common.hpp`, `tests/test_m2_time_ordering.cpp`,
  `tests/test_m2_rng_arithmetic.cpp`, `tests/test_m2_state_entity.cpp`,
  `tests/test_m2_reproducibility.cpp`, `tests/headless_runner_check.cmake`: bounded M2
  tests registered with CTest.
- Updated `CMakeLists.txt` (new targets, tests, configure-time link-allowlist assertions)
  and `tests/boundary_checks.cmake` (simulation/headless dependency, EnTT-public-header,
  retired-namespace and non-goal scans).
- Updated `README.md`, `third_party/README.md` and this report.

No M3+ content identity/package/composition system, campaign lifecycle, Luau API/script
runner, field/battle/actor gameplay, renderer, audio, persistence/save schema, converter,
editor or CT profile code was created.

## 4. Repository and build-target organization

| Target | Type | Sources | Linking / boundary | Output |
|---|---|---|---|---|
| `gorgon::core` (`gorgon_core`) | static library | `engine/src/status.cpp`, public headers under `engine/include/gorgon/core` (now including `fixed_width.hpp`) | No platform or third-party links; configure-time assertion enforces empty link list | `build/<preset>/lib/libgorgon_core.a` |
| `gorgon::platform_sdl` (`gorgon_platform_sdl`) | static library | `platform/src/sdl_lifecycle.cpp` | Public `gorgon::core`, private `SDL3::SDL3`; unchanged M1 boundary | `build/<preset>/lib/libgorgon_platform_sdl.a` |
| `gorgon::sim` (`gorgon_sim`) | static library | `simulation/src/{entity_store,logical_time,rng,simulation,simulation_state,trace}.cpp`, public headers under `simulation/include/gorgon/sim` | Public `gorgon::core`, private `EnTT::EnTT`; configure-time allowlist asserts only those two dependencies; public headers, headless runner and M2 tests have no EnTT include path | `build/<preset>/lib/libgorgon_sim.a` |
| `gorgon_headless` | executable | `tools/headless/main.cpp` | Links only `gorgon::sim` (transitively `gorgon::core`); configure-time allowlist and boundary scan exclude SDL3/EnTT/Luau | `build/<preset>/bin/gorgon_headless` |
| `gorgon` | executable | `app/main.cpp` | Unchanged M1 app linking `gorgon::platform_sdl`/`gorgon::core` | `build/<preset>/bin/gorgon` |
| M1 test executables (4) | test executables | `tests/test_{core,sdl3,entt,luau}.cpp` | Unchanged M1 links and tests | `build/<preset>/bin/` |
| M2 test executables (4) | test executables | `tests/test_m2_{time_ordering,rng_arithmetic,state_entity,reproducibility}.cpp` | `gorgon::sim`, `gorgon::core` only | `build/<preset>/bin/` |

`tests/boundary_checks.cmake` (CTest `gorgon_m1_boundary_checks`) now scans `simulation/`
and `tools/` in addition to M1 directories, including tests. It rejects forbidden non-goal
tokens, SDL3/Luau includes in simulation and headless files, EnTT includes in public
simulation headers, SDL3/EnTT/Luau includes in headless tools, and the retired C++
namespace. `gorgon_core` remains dependency-free; `gorgon_sim` and `gorgon_headless` have
new configure-time link allowlist assertions. M1 targets and aliases are unchanged.

Compile-command inspection (Debug, Release, ASan) confirmed 18 first-party translation
units per preset with `-std=c++23` and the first-party warning policy. EnTT's include path
is present only on `gorgon_sim` compilation units (target-private) and absent from
`gorgon_headless`, M2 tests, core/platform/app; only `entity_store.cpp` includes
`<entt/entt.hpp>`. No SDL3 or Luau include path or linked symbol appears in
`gorgon_headless`; `otool -L` shows only `libc++.1.dylib` and `libSystem.B.dylib`.

## 5. M2-local engineering decisions and rationale (R6-DEC-004 resolution)

R6-DEC-004 asks for a concrete deterministic tick/sub-phase contract, pause/suspension
boundaries, snapshot representation and trace/replay journal schema. M2 resolves these as
bounded internal contracts rather than production formats:

- **Logical time contract:** Completed-tick counter starts at 0. `advance_tick()` executes
  one logical tick at index `current_tick()` with exact phase order
  `prepare -> simulate -> finalize`; systems execute in registration order within each
  phase. The clock increments only after all phases, handover checks and trace appends
  succeed. `kMaxTick` overflow is refused (`resource_exhausted/time.tick_overflow`) with
  no mutation. No wall time, render cadence, frame rate or SNES refresh rate enters the
  contract; profile-specific timing remains a future policy.
- **Pause/suspension boundary:** `pause()`/`resume()` are explicit; a paused simulation
  refuses `advance_tick()` (`refused/simulation.paused`) without advancing time, changing
  state or adding trace events. Pause state is part of snapshots. There is no production
  suspension/script-continuation machinery in M2.
- **Execution ordering:** Phase order and per-phase registration order are explicit and
  stored in ordered vectors; duplicate system names are rejected; registration/RNG
  addition closes at `initialize`; reentrant lifecycle/registration/API calls during a
  tick are refused. Entity processing order is the explicit ascending slot-index order of
  `alive_entities()`, not EnTT storage order. No memory address, hash iteration, thread
  scheduling, wall clock or component insertion order affects results.
- **Failure atomicity and diagnostics:** Every tick takes an internal snapshot of entities,
  RNG streams, synthetic state, clock, trace history and pending handover. Any system
  error or invariant violation (including unconsumed handover) rolls all of it back and
  returns a structured `ct::core::Status` diagnostic (`validation`, `refused`,
  `resource_exhausted`, etc.). Invalid snapshot restores validate before mutation.
  Diagnostics are stable test-facing codes, not a final public API contract.
- **RNG:** Named independent streams use SplitMix64 (`state += 0x9E3779B97F4A7C15`,
  standard mixing constants). Bounded generation uses unbiased rejection sampling with
  threshold `(2^64 - bound) % bound`; bound 0 is a validation error and bound 1 returns 0
  without advancing state. Streams capture as canonical name-sorted records with seed and
  state; restore validates count, canonical order, names and seeds before mutating. No
  standard-library distribution behavior is used. No Chrono Trigger RNG tables, widths or
  stream rules are embedded; original-profile RNG semantics remain a later compatibility
  policy.
- **Semantic state:** `Simulation` owns logical clock, RNG service, entity store, typed
  `SyntheticState` (`counter`, `updates`, overflow-checked deltas), optional immutable
  `ResolvedContent` placeholder (`revision`, `initial_counter`), trace and pending
  handover. There is no universal mutable state dictionary, global mutable state, WRAM/
  SRAM layout or premature save schema. `ResolvedContent` is only the M2 immutable
  boundary; M3 owns real content identity/resolution/composition.
- **Handover:** `SyntheticHandover{from_tick, sequence, value}` is a bounded synthetic
  cross-phase handover. It can be staged only in `prepare` for the current tick with a
  nonzero sequence and no pending handover, consumed only in `simulate`, and must be
  consumed by tick end. This is not a production event/script continuation system.
- **EnTT/entity lifecycle:** EnTT is a private implementation facility of `EntityStore`.
  Public identity is engine-owned `EntityId{uint32 index, uint32 generation}`; raw EnTT
  entities are never exposed. Destruction invalidates the handle; free slots are reused
  at the lowest index with generation incremented by 1; `max_generation` defaults to
  `UINT32_MAX` (option value 0 normalizes to 1). A slot is permanently retired
  (`exhausted`) at the generation limit rather than wrapping, so old `(index,generation)`
  handles cannot revive within that store's contract. Slot index capacity is bounded by
  the uint32 index space and exhaustion is diagnosed. A synthetic optional `EntityPayload`
  component is stored via EnTT only for verification and is not a gameplay schema.
- **Snapshot/trace/fingerprint:** Snapshots capture only semantic state: content revision,
  completed ticks, paused flag, entity slots/options/payloads, canonical RNG stream
  records, synthetic state and next trace sequence. They exclude trace history and EnTT
  memory layout. Restore clears trace and restores the next sequence; replay continuation
  reproduces identical later events. State fingerprints are canonical FNV-1a 64 over
  semantic fields only, never raw object memory, pointers, padding or EnTT storage.
  Trace records are canonical structured events (tick start/completion, phase start,
  system executed, observation, RNG draw label, handover staged/consumed) rendered with
  deterministic escaping; trace fingerprints hash canonical trace text. These are
  verification fixtures, not final production trace, replay or save formats.

## 6. Requirements and ADR coverage

M2 roadmap coverage:

| Requirement | M2 coverage |
|---|---|
| `REQ-GR-003` | Logical tick clock, explicit phases/order, trace records, snapshot-based continuation/replay; no wall/render time. |
| `REQ-GR-004` | Fixed-width wrapping add/sub/mul, clamp, truncating division and half-away rounding helpers with boundary/overflow tests. |
| `REQ-GR-005` | Typed semantic state ownership, synthetic handover contract, stable generational entity identity with stale-handle invalidation. |
| `REQ-GR-009` | Immutable synthetic `ResolvedContent` boundary only; real content resolution/composition deliberately left to M3. |
| `REQ-GR-010` | Deterministic pause, snapshot restore, trace comparison and replay continuation without presentation or disk-save formats. |
| `REQ-GR-011` | Categorized validation/refusal diagnostics and full rollback/no partial mutation on failure paths. |
| `REQ-GR-012` | Identical synthetic outcomes, traces and fingerprints across repeated runs and pause/replay scenarios on the verified platform; cross-platform equivalence not claimed. |

Supporting boundary requirements exercised: `REQ-GR-001` (responsibility/ownership
boundaries), `REQ-GR-002` (headless simulation independent of platform lifecycle, bounded
EnTT role), `REQ-GR-007` (no CT/ROM/hardware dependencies), `REQ-GR-013` (headless tool
organization foundation only), and `REQ-GR-058`–`REQ-GR-062` (scope/non-goal/boundary
checks).

Accepted ADRs exercised at foundation level only: `ADR-R4-001` (explicit responsibility
and dependency boundaries), `ADR-R4-002` (logical deterministic time, ordering, fixed-width
semantics and RNG), `ADR-R4-003` (semantic state ownership and bounded EnTT role),
`ADR-R4-006` (profile-specific timing/constraints deferred; no CT profile), and
`ADR-R4-014` (structured diagnostics and explicit failure boundaries). No accepted ADR or
normative requirement was silently amended; M3+ obligations remain open. R6-DEC-007/
R6-DEC-008-style production content/trace format decisions were not prematurely resolved.

## 7. Headless simulation execution

Build and run (replace `dev-debug` with `dev-release` or `dev-asan`):

```sh
cmake --preset dev-debug
cmake --build --preset dev-debug
ctest --preset dev-debug
./build/dev-debug/bin/gorgon_headless --ticks 8 --seed 42 --dump-trace
./build/dev-debug/bin/gorgon_headless --help
```

`gorgon_headless` options: `--ticks N` (default 8), `--seed N` (default 42),
`--dump-trace`, `--help`/`-h`. It validates unsigned decimal arguments; invalid or unknown
arguments print usage to stderr and exit 2. It registers a synthetic scenario with
`field` and `battle` RNG streams, `stage-input` (prepare), `apply-input` (simulate) and
`observe-state` (finalize) systems, creates/destroys entities, stages/consumes typed
handovers, updates synthetic state and emits observations. It initializes content
revision `synthetic-m2-headless-v1` counter 10 and runs entirely without SDL3, Luau,
display, audio, ROM or converted content.

## 8. Synthetic trace and reproducibility results

Observed on Apple Silicon macOS:

| Command | Result |
|---|---|
| `gorgon_headless --ticks 8 --seed 42 --dump-trace` | exit 0; 160 trace events; 4 alive entities; synthetic counter 14; `state_fingerprint=699A7201F4975A80`; `trace_fingerprint=1400F2C3D64C9184`; 161 output lines including summary; output SHA256 `13457d91a19fbda390f9116f35de91c96905f1d8784f42e8f01bc76cdbe8da9f` |
| Same command in Debug, Release and ASan binaries | stdout byte-identical in all three presets on this host/toolchain |
| `gorgon_headless --ticks 0 --seed 0` | exit 0; 0 trace events; 0 entities; counter 10; `state_fingerprint=04480BD185E45DCE`; `trace_fingerprint=CBF29CE484222325` (FNV-1a of empty canonical trace) |
| CTest `gorgon_m2_headless_reproducibility` | executes `--ticks 8 --seed 42 --dump-trace` twice and compares full stdout; checks summary/fingerprint fields present; passed in all presets |

The trace begins with `seq=0 tick=0 phase=tick kind=tick_started label=tick value=0` and
ends at `seq=159 tick=7 phase=tick kind=tick_completed label=tick value=0`; event ticks are
zero-based tick indices and sequence numbers are monotonic. RNG golden values were
independently generated with a Python SplitMix64 reference and embedded in tests for
seeds 0, 42, 100, 123456789 and 200, including bounded draws. Equivalent repeatability
tests in `gorgon_m2_reproducibility` compare traces, trace text, trace fingerprints, state
fingerprints, snapshots and entity/RNG/state values across repeated runs, pause invariance,
different-seed divergence, snapshot restore/replay continuation and invalid-snapshot
atomicity. This demonstrates internal synthetic determinism and same-platform Debug/
Release/ASan output equality only; it is not evidence of original-game equivalence or
cross-platform determinism.

## 9. Build, CTest, diagnostics and sanitizer results

Toolchain/environment for these observed runs:

| Item | Observed value |
|---|---|
| Host platform | macOS 27.3, arm64 (Apple Silicon) |
| Compiler | Apple clang 21.0.0 |
| C++ standard library | Apple libc++ 220106 |
| CMake / Ninja | CMake 4.5.2 / Ninja 1.13.2 |
| Presets | `dev-debug`, `dev-release`, `dev-asan` |

Results:

| Preset | Configure | Build | CTest | Notes |
|---|---|---|---|---|
| `dev-debug` | PASS | PASS | PASS 12/12 | First-party diagnostics clean; `-Werror` enabled; 18 first-party TUs with `-std=c++23` |
| `dev-release` | PASS | PASS | PASS 12/12 | Same first-party checks; headless stdout identical to Debug |
| `dev-asan` | PASS | PASS | PASS 12/12 | ASan+UBSan flags on all 18 first-party TUs; third-party `-fsanitize` count 0; no sanitizer diagnostics in build/CTest logs |

CTest test names and outcomes in each preset: `gorgon_m1_core_status`,
`gorgon_m1_sdl3_lifecycle`, `gorgon_m1_entt_integration`,
`gorgon_m1_luau_integration`, `gorgon_m1_app_headless` (regex `foundation ready`),
`gorgon_m1_boundary_checks`, `gorgon_m2_time_ordering`,
`gorgon_m2_rng_arithmetic`, `gorgon_m2_state_entity`, `gorgon_m2_reproducibility`,
`gorgon_m2_headless_runner` (regex `gorgon_headless: deterministic core`) and
`gorgon_m2_headless_reproducibility` — all passed (12/12) in Debug, Release and ASan.

M2 test coverage summary:

- `gorgon_m2_time_ordering`: clock initialization/advance/restore/overflow; lifecycle
  refusals and state transitions; registration validation, duplicates and closed
  registration; fixed phase and registration ordering; trace sequence/tick checks;
  handover stage/consume phase/tick/sequence/pending/unconsumed invariants; reentrant
  `advance_tick`/`pause` refusal; tick overflow; injected failure rollback compared
  bit-for-bit against a control run and subsequent successful retry.
- `gorgon_m2_rng_arithmetic`: all fixed-width helpers including overflow/underflow,
  invalid ranges, division by zero/result out of range, half-away rounding; independent
  SplitMix64 golden sequences; bounded draws and state progression; invalid/unit bounds;
  stream naming/duplication, independent stream progression, state inspection/restoration,
  canonical snapshots and tamper rejection.
- `gorgon_m2_state_entity`: synthetic state delta/overflow/capture/restore; immutable
  resolved-content revision distinction and failed-initialize retry; entity create/destroy/
  validity; invalid and stale handle rejection for every operation; generation increments,
  slot reuse, permanent retirement at small generation limit and allocation of a new slot
  after exhaustion; payload lifecycle; canonical alive order independent of insertion order;
  snapshot validation/restore atomicity, options mismatch and tampered-slot rejection;
  isolated entity stores and simulation instances.
- `gorgon_m2_reproducibility`: repeated scenario equality (trace/trace text/fingerprints/
  state/entities/snapshots), RNG/observation content, different-seed divergence, pause
  invariance, snapshot/replay continuation with trace clearing, invalid content/RNG/entity
  restore atomicity, and paused-snapshot restoration.

M1 regressions: all 6 original tests continue to pass; `gorgon --headless` from Release
and ASan still prints `gorgon: foundation ready (headless)` and exits 0; SDL3, EnTT and
Luau dependency integration tests still pass. Sanitizer scope is first-party only
(ASan+UBSan on Apple Clang); third-party code is not instrumented and MSan/TSan/LSan or
MSVC ASan were not verified. No compiler diagnostics appeared for first-party targets.

## 10. Research-integrity, whitespace and platform status

Final regression results recorded after M2 implementation and documentation updates:

- Research-integrity validator: **605 checks, 605 passed, 0 failed, 0 skipped, 0 blocked**
  (`python3 verification/research-integrity/validate_research.py`).
- Research-integrity regression tests: **121 tests OK**
  (`python3 -m unittest discover -s verification/research-integrity -p 'test_*.py'`).
- ROM synthetic tests: **34 tests OK**
  (`python3 -m unittest discover -s verification/rom -p 'test_romlib.py'`).
- Whitespace validation: `git diff --check` clean.

| Platform | Configured | Compiled | Executed | Tested | Status / basis |
|---|---|---|---|---|---|
| macOS 27.3 Apple Silicon arm64 | Yes | Yes | Yes | Yes | Verified primary platform for Debug, Release, ASan+UBSan and headless reproducibility |
| Windows x86-64 | No | No | No | No | Planned reference platform; unverified; MSVC branches unexecuted |
| Linux x86-64 | No | No | No | No | Planned reference platform; unverified |
| Other platforms/architectures | No | No | No | No | Outside verified scope; unverified |

No platform-specific assumptions were added to simulation semantics. The verified
platform matrix is unchanged from M1; no support is claimed for unconfigured/uncompiled/
untested platforms. No dependency versions, pins, acquisition scripts or licenses changed
in M2; no network access is required by simulation execution. The M1 offline rebuild proof
remains applicable because dependency pins/acquisition did not change; a clean offline
rebuild was not repeated solely for added M2 targets.

## 11. Outstanding limitations and risks

- **Synthetic verification only:** M2 proves the modeled deterministic foundation; it
  does not prove Chrono Trigger behavior, original RNG streams, event scheduling, battle
  semantics or any original-game fidelity. No ROM/original content is accessed.
- **Platform portability unverified:** Windows, Linux, other compilers/standard libraries
  and cross-platform deterministic equality are unverified. Debug/Release/ASan equality
  is observed only on Apple Silicon macOS/Apple Clang/libc++.
- **Provisional internal contracts:** `Status`/diagnostic codes, `SimulationSnapshot`,
  trace records/fingerprints and `ResolvedContent` are M2 verification/ownership
  boundaries, not final public, persistence, replay or content APIs. Snapshot/trace format
  versioning and migrations are deferred.
- **Entity lifetime limits:** Generation counters are finite (`uint32`, default max
  `UINT32_MAX`; option 0 normalizes to 1) and retired at exhaustion rather than wrapped;
  slot indices are bounded by uint32 capacity. These limits are explicit, not unlimited
  identity protection. Allocation failures are not converted into diagnostics in M2.
- **Single-threaded deterministic execution:** No parallel ECS or worker execution exists;
  concurrency remains outside M2. Real-time presentation pacing is intentionally absent.
- **RNG scope:** SplitMix64 is the M2 foundational engine RNG, not an original-profile RNG
  implementation. Original-profile stream behavior/persistence belongs to later profile/
  persistence work; no cryptographic RNG is claimed or required.
- **EnTT privacy:** EnTT's include path is private to `gorgon_sim` compilation units;
  only `entity_store.cpp` includes EnTT. Public simulation headers, headless runner and
  M2 tests have no EnTT include dependency. EnTT storage ordering is never a gameplay
  contract; M2 uses explicit slot ordering.
- **Sanitizer/dependency limits:** Sanitizer coverage is first-party ASan+UBSan only;
  third-party libraries are not instrumented. No CI/multi-platform harness, production
  packaging or coverage gate exists.
- **Deferred M3+ obligations:** R6-DEC-005..008 content identity/package/composition and
  resolved-content trace formats remain unresolved and belong to M3; production gameplay,
  persistence, profile integration, tools and editor remain unauthorized.

## 12. Deviations from authorized scope and M3 readiness

**Deviations:** None. Work stayed within M2 and the accepted `ct` namespace rename. M3–M13,
R7, original-game execution, converters, ROM acquisition, visual/audio captures, new
dependencies and pushes were not performed.

**M3 readiness:** M2 provides a working, tested deterministic simulation foundation with
explicit ownership, ordering, RNG, entity lifecycle, diagnostics, snapshots/traces and a
dependency-isolated headless runner on the verified primary platform. M3 content
identity/validation/package resolution/composition can build on the immutable
`ResolvedContent` boundary and `gorgon::sim`/`gorgon::core` targets without introducing
SDL3 or Luau into simulation. M3 is **not authorized** and was not started; its deferred
design decisions (R6-DEC-005..008) require resolution within the accepted architecture, and
secondary platforms remain unverified.
