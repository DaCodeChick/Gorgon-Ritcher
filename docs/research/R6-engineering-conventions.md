# R6 — Engineering Conventions and Project Boundaries

**Baseline:** `GR-REQ-BASELINE-01` — **ACCEPTED — FROZEN** (2027-01-01)
**Date:** 2027-01-01

These conventions govern how implementation should be organized once explicitly authorized.
They are conceptual boundaries, not scaffolding: R6 creates no project files, build targets,
directories, class hierarchy, final dependency libraries, public APIs, Luau APIs or formats.

## 1. Language and platform conventions

- **C++23** is the implementation language for native engine, providers, tools and tests unless
  a later accepted decision explicitly replaces a component. Use standard-library facilities
  and conventional modern C++ ownership/error idioms rather than adopting another ecosystem's
  source layout or terminology.
- **Owner-authorized naming convention (post-M2 acceptance refinement):** The canonical
  C++ namespace for Gorgon Ritcher is `ct` (`ct::core`, `ct::platform`, `ct::sim`, and
  nested namespaces). The M1 implementation initially used `gorgon`; the owner first
  authorized renaming the C++ namespace to `ct` before M2, then extended the convention
  across all first-party implementation and build infrastructure during the M2 bounded
  refinement. `ct` is an implementation naming convention and does not imply that the
  universal engine is restricted to Chrono Trigger. No compatibility alias is retained.
  The canonical first-party naming is: project name `Gorgon Ritcher`; repository name
  `Gorgon-Ritcher`; main executable `gorgon-ritcher`; headless verification executable
  `gorgon-ritcher-headless`; C++ namespaces `ct` / `ct::*`; CMake target aliases `ct::*`;
  internal library targets, CMake functions/helpers, internal test targets and
  identifiers, and prefixed first-party source filenames `ct_*`; project CMake variables
  and options `CT_*`; preprocessor macros and include guards `CT_*`; header directory
  namespace `include/ct/` and include paths `<ct/...>`. Project branding, repository
  identity, historical records, requirement/ADR/baseline identifiers, third-party code
  and third-party CMake targets retain their existing names. First-party headers
  currently use `#pragma once` instead of include-guard macros.
- **SDL3** is the platform/presentation boundary for window, input, filesystem paths where
  appropriate and platform lifecycle; simulation and content services must not depend on SDL
  presentation types. Platform services are injected through explicit boundaries so headless
  execution works without a window, GPU or audio device.
- **EnTT** is an explicitly owner-authorized foundational production dependency and
  implementation facility for entity-oriented responsibilities. It must not become the
  governing architecture: domain state, content identity, continuations, persistence and
  presentation remain separately owned, and raw EnTT handles are never semantic, persistent,
  content or unrestricted script identities. EnTT does not establish deterministic ordering
  or save semantics. Final component/system design belongs to later milestones.
- **Luau** is embedded only through host-owned contexts and mediated capabilities. Engine core
  timing, RNG, state, event and content semantics remain host-owned; Luau cannot call native
  engine internals or bypass capabilities. Final Luau API/IR and embedding details remain F3.

## 2. Conventional C++ project organization

Use conventional C++ organization by responsibility and dependency direction rather than Rust
crate terminology or the upstream decompilation/source tree. Logical areas from
`R6-logical-architecture.md` map to coherent source groups with explicit public headers at the
boundary and implementation details kept internal. Exact directory names, target names and
module mechanisms are not fixed in R6; R6-DEC-003 resolves them at M1.

- Dependencies point inward and downward only as permitted by the logical architecture.
- Core services must not include CT assets/identifiers, ROM structures, SNES maps/registers,
  upstream reconstructed code, nativeshvc, editor front ends or central distribution services.
- Headers expose minimal ownership/interface contracts; implementation-only libraries and
  details do not leak through public boundaries.
- Presentation, editor, authoring-tools and provider code consume core contracts; core never
  depends on those consumers. Logical boundaries do not require dynamic libraries, processes,
  services or plugins.
- **Centralized source-tree organization (owner authorization, 2027-01-01):** first-party
  engine and application sources live under repository-root `include/` and `src/`. Public
  first-party headers are placed under `include/ct/<area>/` and preserve canonical
  `<ct/...>` include paths; private implementation headers sit beside their implementations
  under `src/<module>/` or an appropriate private subdirectory. Do not introduce a second
  public include hierarchy or expose private headers to simplify includes. Tool- and
  test-specific implementation details remain in `tools/` and `tests/`. Centralization must
  preserve existing CMake targets and aliases, module responsibilities, dependency direction,
  public/private visibility, headless operation, third-party isolation, namespaces,
  executable names, public API contracts and content/campaign organization. Per-module
  first-party include allowlists and link/boundary checks remain effective despite the common
  public include root.

## 3. Dependency ownership and build requirements

- Every third-party dependency must have a documented owner, purpose, licence/provenance,
  version-support policy, update process and removal path. Prefer the standard library and
  already-approved stack (C++23, SDL3, EnTT, Luau) before adding anything else.
- **Owner-authorized dependency acquisition policy (R6-DEC-001 D1.4 amendment, 2027-01-01):**
  Dependencies use a system-first, cached-source reuse, pinned-fallback policy selected
  through `CT_DEPENDENCY_MODE`: `AUTO` (default; compatible system/explicit local
  installation, explicit local source, verified cached source, verified cached archive,
  then pinned SHA256-verified fallback acquisition), `SYSTEM` (compatible installed
  dependencies only; never downloads or silently falls back), `PINNED` (exact pinned
  sources/archives; missing pins acquired only when `CT_ALLOW_DEPENDENCY_DOWNLOAD` is
  enabled) and `OFFLINE` (installed or cached dependencies only; never downloads). The
  pinned versions SDL3 3.4.22, EnTT 4.0.0 and Luau 0.751 remain the reproducibility
  reference and fallback acquisition versions; they are not automatic compatibility
  floors or ceilings. Compatibility is established from the actual required APIs,
  targets, representation guarantees and compile/link/execution verification: SDL3 3.x
  at `>= 3.2.0` subject to capability checks; EnTT 4.x at `>= 4.0.0` subject to entity
  representation and API checks; Luau with a supported compiler/VM target pair and
  required API compile/link checks (no conventional semantic-version range for the
  pre-1.0 dependency). Exact pins are required only in `PINNED` mode. Installed
  candidates are validated for version compatibility, API, targets, compile/link and
  architecture; system artifacts are not claimed to be SHA256-verified. The project
  never automatically installs, upgrades or modifies system packages or global
  configuration. The explicit `cmake -P cmake/AcquireDependencies.cmake` procedure
  remains supported.
- Dependency provenance must be compatible with AGPL-3.0 and project source-provenance rules;
  generated or vendored code needs explicit review before use.
- The build system must be reproducible on supported reference platforms, support headless
  targets/tests, expose warnings as errors where practical, make deterministic test runs
  repeatable, and keep presentation/editor dependencies optional for core targets.
- Build-system choice, target layout and reference platform priorities are implementation-entry
  prerequisites (R6-DEC-001/002), not selected in R6. Do not create build files or scaffolding
  to satisfy this document.

## 4. Portability, diagnostics and error propagation

- No undefined behavior, uninitialized state, host overflow or floating-point accident may
  determine required fixed-width semantics; use explicit checked/wrapping/truncating helpers
  where recovered behavior requires them. Floating point is permitted where deterministic
  semantics do not depend on exact binary behavior.
- Error propagation must distinguish validation errors, unsupported capabilities, resource
  exhaustion, malformed input, internal defects and expected refusal. Public boundaries return
  explicit status/diagnostic information; no silent partial activation or hidden fallback.
- Diagnostics are structured, stable enough for tests, actionable and categorized by subsystem
  and severity. Security-sensitive errors must not leak private paths/state or bypass policy.
- Resource ownership and lifetime follow explicit C++ conventions (value semantics, clear
  ownership handles, deterministic destruction); actor/content identity lifetime is separate
  from memory ownership and follows semantic state rules.

## 5. Determinism, threading and concurrency boundaries

- The simulation core is deterministic on a logical clock. Thread scheduling, wall time,
  render frame cadence and audio device timing must not change simulation ordering, RNG
  consumption or state outcomes.
- Concurrency is a platform/performance implementation detail; parallel work must not mutate
  simulation-owned semantic state concurrently without an explicit deterministic join/order
  contract. Many-core scalability must preserve replay determinism.
- Presentation, audio, file I/O and tools may use concurrency behind their boundaries; they
  exchange serializable/owned messages or bounded snapshots with simulation rather than
  sharing mutable semantic state.
- Deterministic versus presentation-only operations must be identifiable in code ownership,
  tests and diagnostics. Wall-clock limits in scripts are diagnostic only; deterministic
  instruction/memory/object accounting governs simulation.

## 6. Security-sensitive boundaries

- Treat packages, mods, campaigns, converted content, authored data and scripts as untrusted
  content by default regardless of signing/curation. Mandatory validation, safe extraction,
  least-privilege capabilities, deterministic budgets, failure isolation and trust-boundary
  enforcement live in trusted engine/provider code.
- No content, script, editor, tool or debug path may bypass capabilities or access ambient
  filesystem, network, OS or private cross-mod state without mediated grants.
- Security-sensitive serialization/parsing uses bounded, defensive input handling; never rely
  on unchecked lengths, paths, recursion or host exceptions for security decisions.
- Optional platform layers (signing, curation, reputation, OS sandboxing) are additive and
  never a proof of safety or a substitute for mandatory protections.

## 7. Documentation, ADR maintenance and provenance

- Historical research records (R0–R5) remain available and are not rewritten to match new
  architecture. Accepted ADRs are amended only by explicit owner review; new decisions use
  bounded owner decision records, not silent edits.
- Every implementation milestone maintains requirement/ADR references, verification evidence
  labels, unresolved F4 register entries and decisions in the existing research records or
  successor engineering docs. Do not introduce a new requirements-management framework.
- Do not copy reconstructed upstream source, ROM data, extracted copyrighted assets or
  generated original-game content into the repository. Upstream material is studied and cited,
  not reproduced; every dependency and artifact follows AGPL-3.0 and OD-R0-04 source-provenance
  discipline.
- Tests and fixtures must be independently authored or explicitly licensed; no original ROM,
  converted copyrighted content or unauthorized runtime capture is committed.

## 8. Implementation-entry decisions for owner review

R6 identifies genuinely necessary entry decisions without manufacturing new ADRs:

1. **R6-DEC-001 (F2):** foundational engineering conventions, with six sub-decisions
   D1.1–D1.6 covering build system, conventional project organization, compiler and
   diagnostic baseline, dependency ownership/acquisition, reference platforms and
   foundational verification/build acceptance. The numbered option brief is
   `R6-implementation-entry-decisions.md`; the owner accepted Option 1 for all six
   sub-decisions on 2027-01-01 (see `R6-owner-decisions.md`).
2. **R6-DEC-002 (F2):** explicit owner authorization of M1 Project Foundations, its
   bounded scope and acceptance evidence. The owner accepted R6-DEC-002 on 2027-01-01
   (see `R6-M1-authorization.md` and `R6-owner-decisions.md`). M1 is authorized;
   M2–M13 remain unauthorized.

R6-DEC-003 (internal module/resource/error conventions) is an M1-local design decision within
the accepted architecture. No additional baseline-blocking architectural decision remains.

**Post-M1 owner actions (2027-01-01):** M1 — Project Foundations was accepted as PASS at
commit `8fef7150b9e60acf319b38e1e10c749acce46669`; the canonical C++ namespace was
renamed from `gorgon` to `ct`; and M2 — Deterministic Core was owner-authorized under
the frozen baseline and roadmap. The owner provisionally accepted M2 at commit
`51346ccdc0c9dbbb1fdf022241237cb8cf26b26a` subject to a bounded naming standardization,
dependency-policy amendment and deterministic-core refinement; the full first-party
naming convention above is part of that refinement. M2-local decisions and implementation
records are kept in the engineering documentation. M2 was accepted by the owner at commit
`a44720059f0ee0ce4c75ad159f2fb781fb772468` on 2027-01-01; M3 — Content Identity,
Resolution and Composition is authorized; M4–M13 and R7 remain unauthorized.

### 7.1 Mandatory Doxygen documentation convention (owner amendment, 2027-01-01)

Doxygen-compatible source documentation is mandatory for existing and subsequent
first-party implementation. Use consistent `///` documentation comments with applicable
`@brief`, `@param`, `@tparam`, `@return`, `@retval`, `@throws`, `@pre`, `@post`, `@note`,
`@warning` and `@see` commands. Document applicable first-party namespaces, public
classes/structs, public enumerations, public functions/methods, constructors and
destructors whose behavior requires explanation, public templates and template
parameters, public type aliases with non-self-evident semantics, public constants with
semantic significance, internal interfaces with non-obvious contracts and important
implementation invariants. Documentation must state real contracts and limitations:
semantic responsibilities, parameter expectations, return and error semantics,
ownership, object lifetime, handle validity, reference/iterator invalidation, mutation,
thread-safety assumptions, deterministic behavior, ordering guarantees, resource
requirements, exception behavior, preconditions/postconditions and relevant limitations.
Do not invent guarantees, restate trivial implementation, duplicate declaration and
definition documentation or use comments in place of clear code. Document public
contracts at declarations; use implementation comments for non-obvious decisions,
invariants and algorithms. Documentation is part of implementation completeness for all
subsequent milestones.

A repository-root `Doxyfile` configures HTML generation for first-party C++ source and
headers. Third-party sources, `.deps/`, build directories, generated files, reference
corpora, original-game material and unrelated research artifacts are excluded. HTML
output goes to an ignored build directory (not committed). The optional `ct_docs` CMake
target discovers Doxygen through normal CMake/system tooling (`find_package(Doxygen)`);
Doxygen is never downloaded, installed or made mandatory for ordinary engine
compilation, Graphviz is not required, and generated HTML is never committed.

### 7.2 Mandatory clang-format convention (owner amendment, 2027-01-01)

All first-party C++ source and header files must conform to the repository-owned
`.clang-format` configuration. The existing repository-root `.clang-format` (LLVM-based
style with the project's 2-space, Allman-brace, 120-column conventions and naming
preserved) is authoritative; it is not replaced with an unrelated style. Formatting
applies to engine, platform, simulation, content, application, headless tools,
first-party tests, first-party performance tools and subsequent content/gameplay
modules. Third-party dependencies, `.deps/`, generated files, build outputs, reference
corpora, original-game material and historical research evidence are excluded;
non-C++ files are not reformatted.

Explicit CMake targets `ct_format` (may modify applicable first-party source files) and
`ct_format_check` (non-mutating, using the equivalent of `clang-format --dry-run
--Werror`) discover clang-format from the system or an explicitly supplied executable
location. clang-format is never downloaded or installed; ordinary engine builds must
not fail when it is unavailable, and explicit format requests must give a clear
diagnostic. The configuration uses options requiring clang-format 17 or newer; the
verified version is recorded in the engineering documentation. Broad mechanical
formatting changes remain separate from semantic changes, and all subsequent milestone
implementations must conform before completion.

### 7.3 Standing API documentation content convention (owner amendment, 2027-01-01)

First-party source documentation describes enduring technical contracts. Development
milestones, requirement identifiers, research phases, architectural decision identifiers
and historical implementation metadata belong in external engineering and traceability
documentation, not API documentation.

Doxygen documentation must describe the actual enduring contract of each documented
declaration: applicable purpose, usage, parameter and return semantics, ownership, object
lifetime, reference/iterator/handle invalidation, mutation behavior, thread-safety
assumptions, deterministic behavior, ordering guarantees, error conditions, exception
behavior, preconditions, postconditions, resource requirements and implementation
limitations. Do not invent guarantees or replace contract documentation with boilerplate
that restates the declaration name. Synthetic test or demonstration content may be
identified as such without milestone numbers or development-phase terminology.

All existing and subsequent first-party C++ documentation comments must exclude references
to implementation milestones (M1–M13), research phases (R0–R7), requirement identifiers,
ADR identifiers, owner decision identifiers, baseline identifiers, milestone acceptance
criteria, historical implementation revisions, temporary implementation objectives,
verification campaign history, future milestone scheduling and development-phase-specific
terminology. This convention applies to every first-party C++ source and header file.
Project management, architectural traceability and historical implementation information
remains in engineering documentation, research documentation, requirements and
traceability registers, architecture decision records and change-control records.

## 9. Standing C++23 engineering practices (owner authorization, 2027-01-01)

The following requirements apply to all first-party C++, including engine, providers,
simulation, content, scripting, campaign, platform, application, tools and first-party tests.

- **Constant evaluation:** use `constexpr` for functions, constructors, predicates,
  operators and constants whose contracts naturally allow constant evaluation. `constexpr`
  is implicitly inline; do not keep redundant `inline`. Use `consteval` only when
  compile-time evaluation is required by the intended contract and `constinit` only for
  concrete static-initialization guarantees. Do not force runtime-dependent operations into
  `constexpr` abstractions. Add meaningful compile-time tests (`static_assert`) for suitable
  utilities, including boundary and invalid-input cases, while preserving runtime tests.
- **Standard-library first:** prefer standard-library facilities with equivalent or stronger
  contracts across `<algorithm>`, `<ranges>`, `<numeric>`, `<bit>`, `<charconv>`, `<cctype>`,
  `<limits>`, `<utility>`, `<type_traits>`, `<concepts>`, `<span>`, `<string_view>`,
  `<optional>`, `<variant>`, `<expected>`, `<memory>`, `<functional>`, `<array>`, `<chrono>`
  and related C++23 headers. Use algorithms/ranges where they improve clarity, correctness or
  maintainability without mechanically replacing clear loops. Do not introduce C++26-only
  facilities or unnecessary compatibility shims. Preserve the established structured
  `Status`/`Diagnostic` architecture; do not replace it with `std::expected` without
  demonstrated necessity and owner authorization.
- **Deterministic character classification:** do not use locale-sensitive `<cctype>`
  classification where it would change accepted input, add locale dependence or weaken an
  explicit deterministic ASCII grammar. Use reusable locale-independent `constexpr`
  predicates from `include/ct/core/ascii.hpp` for ASCII content grammars; any `<cctype>` use
  must satisfy the `unsigned char`/`EOF` argument requirements. Byte classification is not
  Unicode-aware processing. Preserve ASCII grammar, UTF-8 validation, identifier, token,
  diagnostic-escaping, canonical serialization, path-validation and security-restriction
  contracts while sharing genuinely equivalent primitives.
- **Function and type contracts:** apply `const` correctness, `noexcept` (only where valid,
  never on operations that may propagate allocation failure), `[[nodiscard]]`, explicit
  constructors/conversions, scoped enumerations, strongly typed identities, defaulted special
  members, rule-of-zero ownership, concepts/constrained templates, value semantics and
  comparison operators where justified by the contract. Avoid blanket attributes, gratuitous
  templates or abstraction.
- **Ownership, lifetime and resources:** review RAII, ownership, borrowed views, invalidation,
  callback captures, move/copy behavior, exception safety, destruction order, teardown,
  avoidable allocation/copies and redundant shared ownership. Prefer value semantics and
  explicit ownership; use `std::span`/`std::string_view` only with safe lifetime contracts; do
  not introduce dangling views, references or callbacks. Preserve accepted runtime teardown
  and scripting resource boundaries.
- **Numeric correctness:** review signed/unsigned arithmetic, conversions, overflow/underflow,
  narrowing, shifts, masks, parsing and range checking. Prefer `<limits>`, `std::in_range`,
  safe integer comparisons, `<bit>` and `<charconv>`; reuse checked-arithmetic utilities where
  no equivalent standard contract exists. Preserve deterministic RNG, fingerprints,
  serialization and semantic arithmetic behavior; do not change numerical behavior merely for
  a different implementation.
- **Include hygiene:** public headers must be self-contained under documented dependency
  contracts with direct includes for what they use; remove unused or incidental transitive
  includes; avoid excessive coupling, unnecessary implementation exposure, third-party header
  leakage in public headers and circular dependencies. Do not add PImpl or forward-declaration
  layers without concrete benefit.
- **Approved dependency reuse:** reuse SDL3, EnTT and Luau within established architectural
  boundaries. Do not reimplement EnTT storage, queries, views, component management or
  lifecycle, reimplement Luau language/VM/compiler facilities, or introduce SDL3 into
  platform-independent simulation/content code. Retain engine-owned policy and mediation for
  determinism, security, ownership and semantic contracts.
- **Performance and abstraction discipline:** inspect avoidable allocations, copies, redundant
  work and unsuitable containers; prefer straightforward implementations with measurable or
  clearly justified benefits. Do not introduce forced inlining, unjustified compiler
  intrinsics, speculative SIMD, unnecessary metaprogramming, custom allocators without
  demonstrated need, speculative frameworks, unnecessary wrappers or premature caching.
  Support material performance claims with measurements; avoid unrelated optimization
  campaigns.
