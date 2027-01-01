# M6 — Preimplementation Refinement Report

**Status:** Source-tree organization, C++23 engineering refinement and standing-convention
updates complete and verified before M6 implementation.
**Authorization:** Owner M6 implementation and engineering modernization authorization
(2027-01-01), following formal acceptance of M5 at
`afacace256c8ee6aa1818160b219d93413738ed7`.
**Accepted baseline:** `GR-REQ-BASELINE-01` — ACCEPTED — FROZEN.
**Scope:** Mechanical source-tree centralization, first-party C++23 review, focused
regression coverage, standing convention updates and the preimplementation verification
gate only. No M6 field/world feature is implemented in these commits.

## 1. Formal M5 acceptance and authorization record

Formal M5 acceptance, including its engineering refinement, was recorded at
`afacace256c8ee6aa1818160b219d93413738ed7` and committed with the M6 authorization in
`a501fd67290a9a4e89b091cd0f25419d72eaf740`. The acceptance recorded M5's verified Apple
Silicon macOS scope and its documented limitations (shared VM heap isolation, empirical
budget calibration, third-party sanitizer coverage and cross-platform verification) in
`README.md`, `docs/research/R6-owner-decisions.md`, `docs/research/R6-baseline-freeze.md`,
`docs/engineering/M5-scripting-execution.md` and
`docs/engineering/M5-engineering-refinement.md`. M1–M5 were not reopened; no demonstrated
defect required a reference-output change.

## 2. Starting and final refinement revisions

- Starting accepted baseline: `afacace256c8ee6aa1818160b219d93413738ed7` (M5 accepted).
- M5 acceptance and M6 authorization record:
  `a501fd67290a9a4e89b091cd0f25419d72eaf740`.
- Mechanical source-tree migration:
  `112f0a8a7872e5210ddc19dbbac8de280b438d1b`.
- C++23 modernization and focused regression tests:
  `513d6af891766f74e48e1278c0af1ce65d4c6ff0`.
- Standing engineering conventions:
  `87016d273ff9f59c9ca6be9d5f6ab091fe7afcd4` (starting revision for M6
  implementation).
- M6 implementation and verification revisions are recorded in
  [M6-field-world-actors.md](M6-field-world-actors.md). The working tree was clean at
  `87016d2`; no history was rewritten and nothing was pushed.

## 3. Source-tree migration

Commit `112f0a8` consolidated the previously separate module-root `include/` and `src/`
directories into the conventional repository-root tree while preserving every logical
module, CMake target, alias, namespace, executable name and public include path.

- Public headers moved from module-local include roots into `include/ct/<area>/`
  (`core`, `platform`, `content`, `content_io`, `sim`, `scripting`, `campaign`) and
  remain included as `<ct/...>`.
- Implementations and private headers moved into `src/<module>/` (`core`, `platform`,
  `app`, `content`, `content_io`, `campaign`, `scripting`, `simulation`); private
  implementation headers now sit beside their implementations. No second public include
  hierarchy was created and no private header was exposed.
- The move was mechanical: file contents were unchanged in the migration commit. Empty
  module-root source directories were removed. Tests remained under `tests/`, tools under
  `tools/`, campaigns under `campaigns/`, verification tooling under `verification/` and
  historical research records under `docs/research/`.
- `CMakeLists.txt` source lists and public include directories now use the centralized
  `include/` root and `src/` implementations with no target merge: `ct_core`,
  `ct_platform_sdl`, `ct_sim`, `ct_content_model`, `ct_content`, `ct_content_io`,
  `ct_scripting`, `ct_campaign`, `ct_headless` and `ct_app` retained their identities,
  aliases and dependency visibility.
- `Doxyfile` input now covers `include src tools tests` with the existing third-party,
  cache, build and research exclusions. `cmake/FormatFiles.cmake` scans `include`, `src`,
  `tools` and `tests`, preserving first-party-only formatting scope.
- `tests/boundary_checks.cmake` was updated from old module-directory patterns to
  `include/ct/<area>/` and `src/<module>/` rules. It enforces per-module first-party
  include-area allowlists, forbidden third-party and filesystem includes, public-header
  isolation (including keeping EnTT out of `include/ct/sim/`), dependency allowlists,
  naming restrictions and non-goal token scans. Centralizing the public include root
  therefore did not make one module's headers available as unauthorized dependencies of
  another.
- `README.md` and the owning directory-convention paragraph in `AGENTS.md` were updated
  to describe the centralized layout. Historical M1–M5 reports were not rewritten.

Verification of `112f0a8`: all targets built, existing CTest tests passed and all five
existing reference-output hashes were unchanged.

## 4. Public and private header organization

Reviewed all public headers after migration for include placement and visibility. Public
headers remain under `include/ct/<area>/`, and private headers (`content_text.hpp`,
`entity_store_access.hpp`, `entity_store_internal.hpp`) remain under `src/`. No public
header exposes EnTT, SDL3, Luau or filesystem implementation headers. No new PImpl layer,
forward-declaration indirection or alternate public include root was introduced. M6 later
added `include/ct/content/field_definition.hpp` and `include/ct/field/field_world.hpp`
following the same placement rules; its private EnTT components and runtime implementation
remain in `src/field/field_world.cpp`.

## 5. C++23 engineering review method and scope

The review covered first-party engine, simulation, content, content I/O, campaign,
scripting, platform, application, tools and test C++ sources and headers. It inspected
utility and text-processing code as well as simulation values, content validation and
runtime paths. The review applied the owner's criteria in the authorized order:
constant evaluation, standard-library-first implementation, deterministic character
classification, contracts, ownership/lifetime, numeric correctness, include hygiene,
approved dependency reuse and evidence-based optimization.

The work did not mechanically add modern syntax. Changes were limited to contracts that
could preserve behavior and all five reference outputs. No C++26 facility, compatibility
shim, new dependency, custom allocator, additional PImpl layer or blanket attribute was
introduced. The structured `Status`/`Diagnostic` error architecture was preserved; it was
not replaced with `std::expected`.

## 6. Constant-evaluation changes

Commit `513d6af` extended `constexpr` where pure contracts naturally permit constant
evaluation:

- `ct::content` strongly typed identifiers and value accessors in
  `include/ct/content/identity.hpp`: `valid()`, component/canonical value accessors and
  version component accessors (`PackageVersion`), preserving parsing contracts.
- `ct::core` fixed-width wrapping and checked arithmetic helpers in
  `include/ct/core/fixed_width.hpp`, FNV-1a state/value/hash primitives in
  `include/ct/core/hash.hpp`, and `append_canonical_text` in
  `include/ct/core/text.hpp`.
- `ct::sim::EntityId` default construction, validity and index/generation accessors, and
  its private constructor in `include/ct/sim/entity_store.hpp`.
- `ct::sim::LogicalClock` default construction, `current_tick()` and `restore()` in
  `include/ct/sim/logical_time.hpp` (definitions moved from `logical_time.cpp`).
- `ct::sim::RandomStream` constructor, `next_u64()`, `state()` and `restore_state()` in
  `include/ct/sim/rng.hpp` (SplitMix64 definitions moved from `rng.cpp`).
- `ct::sim::SyntheticState` and `SyntheticStateSnapshot` construction, accessors,
  capture and restore in `include/ct/sim/simulation_state.hpp` (definitions moved from
  `simulation_state.cpp`).

Redundant `inline` was not retained on constexpr functions. `consteval` and `constinit`
were not forced where no concrete contract required them. No claim is made that
`constexpr` improves runtime performance.

## 7. Standard-library-first replacements

- `src/content/definition.cpp` replaced a chain of `std::holds_alternative` tests over
  the content-definition variant with `std::visit` plus `std::remove_cvref_t` and
  `if constexpr`, preserving family selection and validation dispatch behavior.
- `src/scripting/event_runtime.cpp` replaced manual decimal accumulation with
  `std::from_chars` for diagnostic line-prefix parsing, replaced a manual unsigned-to-
  signed bound check with `std::in_range<std::int64_t>`, and shared one
  `Impl::context_info` extraction helper instead of duplicating context-info copying.
- `src/content_io/authored_content.cpp` used `std::min` for bounded diagnostic excerpt
  length instead of a conditional expression.
- `src/content/script_definition.cpp` and other call sites reused the shared ASCII
  predicates instead of local character ranges.

Ranges were not used to rewrite straightforward loops where a range expression would
reduce clarity or complicate lifetime/iterator behavior. No standard replacement changed
deterministic arithmetic, canonical text, diagnostics or reference output.

## 8. Character-classification decisions

A new small, dependency-free `include/ct/core/ascii.hpp` provides locale-independent
`constexpr` ASCII predicates: `is_ascii_lower`, `is_ascii_upper`, `is_ascii_alpha`,
`is_ascii_digit`, `is_ascii_control` (taking `unsigned char`) and `is_ascii_printable`
(taking `unsigned char`). These predicates use explicit byte ranges and are safe for
signed `char` values.

- Existing deterministic ASCII grammars, token boundaries, identifier rules, escape
  behavior, path validation and UTF-8 validation policy were retained unchanged.
- `<cctype>` was not substituted for explicit ASCII grammar predicates, because
  locale-sensitive classification would change accepted input and could introduce
  locale-dependent behavior. The new control/printable predicates mirror existing
  ranges without changing diagnostics or escaping.
- `ct::core::is_ascii_control` and `is_ascii_printable` accept `unsigned char` because
  their callers already treat bytes as unsigned; letter/digit predicates accept `char`
  because their comparisons are ASCII range comparisons safe for signed bytes.
- Byte classification remains byte classification; no Unicode-aware text processing was
  added.

## 9. Function and type contracts

No behavior-changing contract expansion was made. Existing `const` correctness,
`[[nodiscard]]`, scoped enumerations, strongly typed identities, defaulted comparisons
and rule-of-zero value types were retained. `noexcept` was not added to allocating
operations; `std::string` allocations and existing status/string construction paths may
throw. The existing public API contracts, ownership guarantees and documented invalidation
rules were preserved. `static_assert` coverage was added for compile-time contracts:

- ASCII predicate truth tables and boundary cases (`'a'`–`'z'`, `'A'`–`'Z'`,
  `'0'`–`'9'`, control byte `0x00`/`0x1F`/`0x7F`, printable `0x20`/`0x7E`, non-ASCII
  `0x80`), FNV-1a golden `fnv1a64("foobar")`, canonical append constant evaluation and
  invalid `ContentNamespace`/`ContentId` (tests/test_shared_utilities.cpp).
- Wrapping and checked arithmetic boundaries, and SplitMix64 seed-0 golden output
  (tests/test_m2_rng_arithmetic.cpp).
- EnTT-derived entity bit masks/shift/capacity and invalid `EntityId` accessors plus
  synthetic-state snapshot round trip (tests/test_m2_state_entity.cpp).
- `LogicalClock` tick/restore constant evaluation (tests/test_m2_time_ordering.cpp).

Runtime tests for the same contracts were retained; compile-time tests do not replace
runtime behavior tests.

## 10. Ownership, lifetime and resource management

The review retained the accepted M5 runtime teardown fix and scripting resource
boundaries. No dangling view, reference or callback was introduced. Positive changes in
`513d6af` were limited and local:

- Diagnostic collections returned by `Status` are now bound by `const&` at internal call
  sites in content, content I/O, campaign and event runtime, avoiding unnecessary copies
  while preserving diagnostic lifetimes.
- Event context extraction shares one helper and returns values without changing
  context ownership, invalidation ordering or error behavior.
- The empty anonymous namespace and duplicate/dead out-of-line definitions removed from
  simulation translation units did not own resources; removing them reduced dead
  implementation surface.
- `string_view`/non-owning reads remain scoped to their existing call lifetimes; no
  borrowed view was stored across mutation, handover or tick boundaries.

Rule-of-zero classes and value semantics were not replaced with shared ownership. No
unnecessary heap allocation, custom allocator or speculative cache was added.

## 11. Numeric correctness and deterministic behavior

Existing checked/wrapping fixed-width helpers remain authoritative. `std::in_range` and
`std::from_chars` were used where they matched the existing checked-conversion contract;
`std::numeric_limits` remained in use for boundary constants. Deterministic RNG,
FNV-1a fingerprints, canonical serialization, semantic arithmetic and diagnostic numeric
formatting were not changed. No numerical behavior was modified merely to use a
different implementation. All five existing reference-output hashes remained identical
after the change.

## 12. Include hygiene and compilation boundaries

`513d6af` added direct includes for facilities actually used: `<ct/core/ascii.hpp>` at
ASCII-classification call sites and `<algorithm>`, `<charconv>`, `<cstddef>`, `<cstdint>`,
`<system_error>` and `<type_traits>` in the files using those standard facilities. No
include was removed merely for churn. Public headers remain self-contained under their
existing dependency contracts and do not leak private or third-party headers. CMake
target visibility, private EnTT/Luau/SDL3 linkage and per-module boundary allowlists were
preserved; the migration commit's boundary updates keep the centralized include root from
weakening dependency direction.

## 13. Approved dependency reuse

The review did not reimplement SDL3 platform behavior, EnTT storage/views/lifecycle or
Luau language/VM/compiler facilities. No new dependency was introduced and dependency
pins/provenance were unchanged (SDL3 3.4.22, EnTT 4.0.0, Luau 0.751). The event runtime
continues to mediate host capabilities, deterministic scheduling, waits, resource budgets
and diagnostics rather than exposing Luau or native internals. SDL3 remains outside
platform-independent simulation, content and field code.

## 14. Performance and abstraction discipline

The review made no material performance claim and ran no exhaustive benchmark project.
The only observable changes were lower-risk copy avoidance in diagnostics and standard
facilities replacing small hand-written logic. The existing `ct_m2_perf_smoke` test
remained green. No forced inlining, compiler-specific intrinsic, speculative SIMD,
metaprogramming framework, custom allocator or premature caching was added. The review
did not undertake unrelated optimization or refactoring.

## 15. Functions and implementations deliberately left unchanged

- The structured `Status`/`Diagnostic` error model was retained unchanged rather than
  migrated to `std::expected`; changing it would alter accepted public contracts without
  demonstrated necessity.
- UTF-8 validation, canonical escaping, token/identifier diagnostics, path policy and
  security-sensitive input restrictions remain hand-written domain logic with explicit
  contracts; replacing them with locale-sensitive or generic text routines would risk
  accepting different input.
- Fixed-width wrapping/checked arithmetic helpers remain because the standard library
  does not provide the project's exact wrapping/checked contract.
- Runtime-dependent event scheduling, host callback mediation, context state machines,
  resource accounting and continuation handling were not made `constexpr` and were not
  rewritten with ranges solely for style. Their explicit lifetime/invalidation behavior
  is intentional.
- Content parser family switches and line-oriented authored-format parsing were retained
  as bounded, predictable typed parsing; no parser dependency or schema rewrite was
  introduced.
- Luau, EnTT and SDL3 integration code was left under its existing ownership and boundary
  policy; no third-party source or public-header leakage was introduced.
- Functions that can allocate or propagate exceptions were not marked `noexcept`.
- No new PImpl layer, wrapper framework or template abstraction was introduced where a
  straightforward existing contract was already clear.

## 16. Concrete defects discovered and corrected

No defect requiring a changed accepted requirement, public contract or reversed
reference hash was found. The review corrected concrete local implementation-quality
issues:

1. Repeated full copies of diagnostic vectors at internal call sites were replaced with
   `const&` bindings (ownership/lifetime hygiene, no output change).
2. Duplicated event-context-info field extraction was consolidated into one helper,
   removing drift risk between `context()` and `contexts()` output paths.
3. Manual decimal digit accumulation for diagnostic line-prefix extraction was replaced
   with `std::from_chars` with explicit range/terminator checks.
4. A manual unsigned-to-signed bound check for host integer conversion was replaced with
   `std::in_range<std::int64_t>`.
5. Hand-written local ASCII predicates duplicated across content/scripting code were
   centralized in `ct::core::ascii`, eliminating inconsistent classification copies
   while preserving the exact accepted ranges.
6. Dead empty anonymous namespaces and duplicate out-of-line definitions in simulation
   translation units were removed; implementation headers gained direct includes for
   facilities they use.

These were quality/correctness-hardening changes, not a claimed runtime performance
speedup; no performance speedup was measured or claimed.

## 17. Focused regression tests added

`513d6af` added compile-time contract checks and boundary/invalid-input cases to
`tests/test_shared_utilities.cpp`, `tests/test_m2_rng_arithmetic.cpp`,
`tests/test_m2_state_entity.cpp` and `tests/test_m2_time_ordering.cpp`, while retaining
the corresponding runtime tests. Existing M1–M5 runtime, content, campaign, headless and
reproducibility tests remained in place and passed. The M6 verification suite later
added `tests/test_m6_field.cpp` and `tests/m6_demo_check.cmake`; those belong to the M6
verification commit and are recorded separately.

## 18. Standing engineering convention updates

Commit `87016d273ff9f59c9ca6be9d5f6ab091fe7afcd4` recorded the new standing requirements
in `AGENTS.md`, `docs/research/R6-engineering-conventions.md` and the change log in
`docs/research/R6-baseline-freeze.md`:

- Repository-root `include/ct/<area>/` public headers and `src/<module>/` private
  implementations/headers while preserving logical modules, targets, aliases,
  dependency direction, boundary allowlists, namespaces, executable names and
  headless/third-party isolation.
- Comprehensive C++23 practices: appropriate `constexpr` with compile-time tests,
  standard-library-first implementation, deterministic locale-independent ASCII
  classification, justified contracts/ownership/noexcept use, include hygiene, approved
  dependency reuse, and evidence-based optimization without speculative machinery.
- Existing Doxygen, clang-format, research-corpus protection, original-game restrictions,
  requirements change control and local-commit discipline remained in force. The
  conventions are standing instructions for subsequent implementation, not one-time
  cleanup.

## 19. Preimplementation verification gate

The refinement gate completed before M6 implementation:

- Mechanical migration (`112f0a8`) and C++23 modernization (`513d6af`) built and passed
  the existing CTest suite; immediately before M6 test additions, Debug CTest passed
  **30/30**.
- All five existing deterministic reference-output SHA-256 hashes were unchanged:
  M2 `737d63265ddbf8d49a7cf0c75e9534868696eb0074155f00bea198763e624d1d`,
  M3 `5e25e07896ca57ffc4c49fc17df40e09fe23a45e6f0401343d90f7c7d64b34bb`,
  M4 base `4f9c4b56b47e90981126966e14cfd67cbb2166d9cb55012bfc93c2e9337039ea`,
  M4 variant `81427c0ee9810c76666fecb6472931749f3f84a20444ac1a8c1a09e566341f53`,
  M5 `51b9107f39790bfdfa55a05492db30d24960615ce4abcafb18175405d8b8bb31`.
- Focused compile-time tests and existing runtime tests passed.
- Doxygen (`ct_docs`), clang-format (`ct_format_check`), architectural boundary checks,
  research-integrity validator (605/605), research regression suite (121 tests),
  ROM synthetic suite (34 tests) and whitespace checks passed on the refined tree.

The M6 completion verification later re-ran the complete gate on the combined tree in
Debug, Release, ASan+UBSan and clean pinned offline Release builds; those results are in
the [M6 completion report](M6-field-world-actors.md).

## 20. Commit and working-tree disposition

The preimplementation work was committed separately in the required order:

| Purpose | Commit |
|---|---|
| Formal M5 acceptance and M6 authorization | `a501fd67290a9a4e89b091cd0f25419d72eaf740` |
| Mechanical source-tree migration | `112f0a8a7872e5210ddc19dbbac8de280b438d1b` |
| C++23 modernization and focused regression tests | `513d6af891766f74e48e1278c0af1ce65d4c6ff0` |
| Standing engineering conventions | `87016d273ff9f59c9ca6be9d5f6ab091fe7afcd4` |

M6 implementation began from `87016d2` only after this gate. No existing commit was
amended or rewritten and nothing was pushed. M7–M13 and R7 remain unauthorized.
