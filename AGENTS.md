# Gorgon Ritcher — Agent Instructions

This file consolidates standing owner-approved engineering instructions for coding
agents. It is not a requirements document and does not authorize work. The frozen
requirements baseline, accepted ADRs and explicit owner decisions remain authoritative.
Read the referenced documents before changing behavior.

## Project purpose and philosophy

Gorgon Ritcher is a modern, hardware-independent, extensible, PC-class 2D JRPG engine.
Chrono Trigger is the initial reference game, fidelity target and supported content
profile, not the architectural foundation. Preserve the game, not the machine: separate
recovered semantic content and behavior from original hardware mechanisms. The engine,
content model, campaign lifecycle and scripting runtime must remain ROM-independent and
usable for independently authored content.

## Technology stack

Use C++23 for first-party engine, providers, tools and tests. SDL3 is the platform and
presentation boundary; simulation and content code must not depend on SDL3 presentation
types. EnTT is the approved foundational entity/ECS facility. Luau is embedded only
through host-owned contexts and mediated capabilities. Do not add another language,
VM, ECS or foundational dependency without owner authorization.

## Naming, directories and targets

Follow the conventions in `docs/research/R6-engineering-conventions.md` and
`docs/research/R6-implementation-entry-decisions.md`:

- Project `Gorgon Ritcher`, repository `Gorgon-Ritcher`; executables
  `gorgon-ritcher` and `gorgon-ritcher-headless`.
- C++ namespaces `CT` and nested PascalCase `CT::*` (for example `CT::Core`, `CT::ContentIO`,
  `CT::Sim`); first-party `detail` and `Detail` namespaces are prohibited. Public headers
  under `include/ct/<area>/` included as `<ct/...>`; private implementation headers beside
  their implementations under `src/<module>/` (or an appropriate private subdirectory);
  first-party filenames, unnamespaced targets/test identifiers use `ct_*`; CMake
  variables/options and preprocessor macros use `CT_*`. See
  [C++ identifier naming conventions](#c-identifier-naming-conventions).
- Do not create a second public include hierarchy, and do not expose private
  implementation headers to simplify include configuration. Tool- and test-specific
  implementation details stay in `tools/` and `tests/`.
- CMake namespaced targets and aliases use the same PascalCase `CT::*` domain naming
  (for example `CT::Core`, `CT::ContentIO`, `CT::PlatformSDL`); do not retain lowercase
  `ct::*` aliases. Use first-party target helper `ct_configure_first_party_target`.
  Use `#pragma once` in headers.
- Keep existing CMake targets and aliases, module responsibilities, dependency
  direction, public/private visibility, headless operation, third-party isolation,
  namespaces, executable names, public API contracts and content/campaign organization
  aligned with `docs/research/R6-logical-architecture.md`. Centralizing public headers
  under `include/` does not collapse logical module boundaries; keep per-module
  first-party include allowlists and link/boundary checks effective in
  `tests/boundary_checks.cmake` and `verification/`.

## C++ identifier naming conventions

These are standing mandatory engineering requirements for all first-party C++, including
public and private headers, implementation files, tools and first-party tests. The
authoritative details, acronym vocabulary and manual-review rules are in
[`docs/engineering/cpp-naming-conventions.md`](docs/engineering/cpp-naming-conventions.md).
This section supersedes earlier active lowercase C++ namespace guidance; historical
research records and accepted milestone reports remain unchanged as historical evidence.

1. First-party C++ namespaces use PascalCase, including the root `CT` namespace
   (`CT::ContentIO`). First-party `detail` and `Detail` sub-namespaces are prohibited;
   do not replace them with equivalent catch-all namespaces such as `Internal`, `Impl`,
   `Private`, `Helpers` or `Utilities`. Private implementation mechanisms belong in
   private headers outside the public include hierarchy, translation-unit-local
   anonymous namespaces or the appropriate owning domain namespace. Namespace
   organization must not substitute for actual visibility, linkage or architectural
   dependency enforcement.
2. Classes, structs, enums, unions, concepts and type aliases use PascalCase (`EntityID`,
   `BattleSession`, `Serializable`).
3. Free functions, member functions and static member functions use PascalCase
   (`LoadROM()`, `GetEntityID()`, `CreateSession()`).
4. Named constants use PascalCase without a `k` prefix (`MaxVMHeapSize`).
5. Enumeration types and enumeration values use PascalCase (`ResourceExhausted`).
6. Ordinary variables, parameters, lambda parameters, structured bindings and mutable
   globals use lowerCamelCase (`entityID`, `participantCount`).
7. Public data members use lowerCamelCase without a trailing underscore (`currentHP`).
8. Private and protected ordinary data members use lowerCamelCase with one trailing
   underscore (`vmHeapSize_`); static class constants stay PascalCase without underscore.
9. Template type, non-type and template-template parameters use PascalCase (`ValueType`,
   `Capacity`).
10. Macros use UPPER_SNAKE_CASE (`CT_ASSERT`).
11. Header and source filenames, directory names and filesystem paths keep their
    established snake_case conventions (`battle_session.cpp`, `include/ct/core/`).
    Unnamespaced build targets retain their established conventions (`ct_core`,
    `ct_format_check`).
12. Acronyms and initialisms keep full uppercase spelling within PascalCase and
    lowerCamelCase identifiers (`LoadROM()`, `GetRNGState()`, `entityID`).
13. When an acronym begins a lowerCamelCase identifier, lowercase the entire leading
    acronym (`romPath`, `rngState`, `hostAPIVersion`).
14. Preserve official proper-name capitalization (`Luau`, `EnTT`, `FNV1a`).
15. Preserve language-mandated and external-interface identifiers (`main`, operators,
    constructors/destructors, standard customization points, required overrides, ABI or
    callback names).
16. Preserve serialized names, content identifiers, package namespaces, host API and
    capability tokens, diagnostic codes, trace names, unnamespaced build target names and
    other established external contracts.
17. First-party CMake namespaced targets and aliases use the same PascalCase domain
    naming as C++ namespaces, with root namespace `CT` (`CT::Core`, `CT::ContentIO`,
    `CT::PlatformSDL`, `CT::App`, `CT::Headless`). Do not retain lowercase `ct::*`
    aliases or inconsistent C++/CMake domain capitalization. Preserve target dependency
    graphs, public/private/interface linkage, include visibility, compile definitions and
    third-party isolation; do not rename third-party CMake targets.
18. Run naming verification before milestone completion: `ct_naming_check` must pass and
    `ct_naming_verifier_tests` must pass; naming results are part of the verification gate.
    Verification covers lowercase C++ namespace declarations, first-party `detail`/`Detail`
    namespaces and references, lowercase `ct::*` CMake targets/references and C++/CMake
    domain capitalization consistency, while distinguishing actual declarations and
    references from comments, strings, historical documents and third-party identifiers.
19. Document every legitimate naming exception with a reason in
    `verification/naming/naming_exceptions.json`; prefer narrow path/identifier/rule
    entries and review them with the code that needs them.

Examples: use `CT::ContentIO`, `EntityID`, `LoadROM()`, `GetRNGState()`,
`MaxVMHeapSize`, `entityID`, `romPath`, `rngState`, `hostAPIVersion`, `vmHeapSize_`.

Do not use snake_case first-party C++ functions or ordinary variables, lowercase
first-party namespace names, first-party `detail`/`Detail` namespaces or equivalent
catch-all namespaces, lowercase `ct::*` CMake targets/aliases or inconsistent C++/CMake
domain capitalization, `k`-prefixed constants, `m_`-prefixed data members, incorrectly
title-cased acronyms (`GetEntityId()`, `RomPath`, `HostApiVersion`), or partially
lowercased leading acronyms (`rOMPath`, `vMState`, `entityID` written as `entityId`).
Do not textually rename comments, strings, serialized tokens or external identifiers as
if they were C++ declarations.

## C++23 engineering practices

The following are standing requirements for all first-party code, including tools and
first-party tests:

- **Constant evaluation:** mark functions, constructors, predicates, operators and
  constants `constexpr` when their contracts naturally permit constant evaluation.
  `constexpr` is implicitly inline; remove redundant `inline`. Use `consteval` only when
  compile-time evaluation is required by the contract and `constinit` only for concrete
  static-initialization guarantees. Add meaningful `static_assert` tests for suitable
  utilities, including boundary and invalid-input cases; keep runtime tests. Do not
  claim `constexpr` implies runtime performance.
- **Standard-library first:** prefer equivalent or stronger C++23 standard facilities
  (`<algorithm>`, `<ranges>`, `<numeric>`, `<bit>`, `<charconv>`, `<limits>`,
  `<variant>`, `<span>`, `<string_view>`, `<optional>`, etc.) supported by the portable
  toolchain contract. Do not mechanically replace clear loops or introduce C++26
  facilities or compatibility shims. Preserve the structured `Status`/`Diagnostic`
  architecture; do not replace it with `std::expected` without owner authorization.
- **Deterministic text:** deterministic ASCII grammars use the locale-independent
  `constexpr` predicates in `include/ct/core/ascii.hpp`; retain domain-specific token,
  UTF-8, escaping, path and diagnostic-escaping policies. `<cctype>` classification is
  permitted only with `unsigned char`/`EOF` arguments and never in place of an explicit
  deterministic ASCII grammar.
- **Contracts and ownership:** apply `const`, `noexcept` (only when valid; never on
  operations that may propagate allocation failure), `[[nodiscard]]`, explicit
  constructors/conversions, scoped enumerations, strongly typed identities, rule-of-zero
  value semantics and constrained templates only where justified. Keep ownership,
  lifetime, invalidation and teardown contracts accurate; prefer `std::span` and
  `std::string_view` for safe non-owning access and avoid dangling views, references or
  callbacks and unnecessary copies or allocations.
- **Numeric correctness:** use `<limits>`, `std::in_range`, safe integer comparisons,
  `<bit>` operations and `<charconv>` where suitable; reuse checked-arithmetic helpers
  when the standard library lacks the required contract. Preserve deterministic RNG,
  fingerprint, serialization and semantic arithmetic behavior.
- **Include hygiene:** public headers must be self-contained under their dependency
  contracts and must not leak private implementation or third-party headers. Include
  directly what each file uses; remove unused or incidental transitive dependencies;
  avoid new PImpl or forward-declaration layers without concrete benefit.
- **Approved dependency reuse:** do not reimplement SDL3 platform facilities, EnTT
  storage/queries/views/lifecycle or Luau VM/compiler facilities. Keep engine-owned
  policy and mediation for determinism, security, ownership and semantic contracts, and
  keep SDL3 out of platform-independent simulation and content code.
- **Evidence-based optimization:** avoid avoidable allocations, copies, redundant work,
  poor container choices and unnecessary indirection where clearly justified or
  measured. Do not add forced inlining, speculative SIMD, unjustified compiler
  intrinsics, custom allocators, premature caching, unnecessary wrappers or speculative
  frameworks. Support material performance claims with measurements.

## Code reuse, DRY and duplication review gate

Before adding a helper, validator, parser primitive, utility or abstraction, inspect
existing first-party code for equivalent functionality. Always prefer, in order:

1. Suitable standard-library functionality.
2. Suitable functionality from approved dependencies.
3. Existing first-party implementations.
4. A new narrowly scoped reusable implementation where necessary.

Do not implement equivalent functionality under different names or in separate
translation units. Put shared implementations in the lowest appropriate architectural
layer. Preserve domain-specific contracts and diagnostics; share underlying operations
only when semantics match. Avoid circular dependencies, unnecessary wrappers,
speculative generalization and miscellaneous catch-all utility libraries.

For every implementation milestone and substantial engineering change:

- **Before implementation:** inspect existing first-party utilities, domain services,
  standard-library facilities and approved dependency functionality; identify and reuse
  the authoritative implementation where contracts fit.
- **During implementation:** keep domain-specific policy separate from reusable
  mechanisms. Do not duplicate infrastructure because a subsystem has a new domain
  purpose; evaluate consolidation when a second equivalent implementation appears.
- **Before completion:** review all added and modified first-party code for exact and
  near duplication, semantic duplication, repeated validation/parsing/ownership code,
  parallel infrastructure, standard-library or approved-dependency reimplementation,
  unnecessary wrappers, missed constexpr opportunities and boundary violations. Use
  `verification/dry/duplication_review.py` for deterministic candidate discovery, then
  inspect candidates semantically. Resolve unjustified duplication. Document significant
  intentionally retained duplication and why.
- **Completion evidence:** every milestone completion report must include a concise
  reuse/duplication review with reviewed scope, reused mechanisms, new shared
  mechanisms, discovered candidates, consolidations, intentionally retained duplication
  and verification evidence. A generic statement that DRY was followed is insufficient.

Do not mark this gate passed without inspection. Detailed procedures and criteria are in
`docs/engineering/engineering-reuse-and-duplication.md`.

## EnTT-first ECS architecture

EnTT is the actual ECS for Gorgon Ritcher, not merely an entity allocator. Trusted
native gameplay systems may use EnTT components, storage, views, queries, composition,
lifecycle and iteration directly where appropriate. Do not build a parallel custom ECS
or require bespoke component-by-component getters and setters to avoid EnTT. Retain
engine-owned boundaries where they have concrete value: session ownership, foreign and
stale handle rejection, deterministic execution and ordering, semantic snapshots,
capability-mediated script access and public API isolation.

Direct registry access is available to internal native systems through
`CT::Sim::EntityStoreAccess` (`src/simulation/entity_store_access.hpp`), which
provides the registry and validated handle resolution without exposing EnTT in public
headers. Callers must preserve `EntityStore` ownership, restoration and deterministic
live-order invariants. Arbitrary registry iteration order is never semantic authority;
encode deterministic ordering explicitly. Do not introduce production gameplay
components or systems before the relevant milestone is authorized.

## Host-authoritative simulation and scripting

The host owns logical time, RNG, semantic state, content resolution, scheduling,
continuations, events, resources, diagnostics and persistence boundaries. Luau scripts
run only in host-managed contexts and interact through the versioned host API and
capability checks. Scripts must not access native engine internals, ambient OS/filesystem/
network facilities or another session's state. Embedding changes require preserving the
host/API boundary and updating applicable public contracts and tests.

## Dependencies and reproducibility

Use the system-first, cached-source reuse, pinned-fallback policy in `third_party/README.md`
and `docs/research/R6-implementation-entry-decisions.md` (`CT_DEPENDENCY_MODE`: `AUTO`,
`SYSTEM`, `PINNED`, `OFFLINE`). Reference pins are reproducibility and fallback
references, not automatic compatibility bounds; validate the actual API, target and
representation probes. Do not commit dependency sources, build outputs or `.deps/`.
Every third-party dependency needs documented owner, purpose, licence/provenance,
version policy, update process and removal path. Preserve AGPL-3.0 and OD-R0-04
provenance discipline.

## Architectural dependency boundaries

Dependencies point inward and downward only. Core services (`CT::Core`) stay free of
platform, content, asset, ROM, SNES, scripting and presentation dependencies. Do not
bypass the link allowlists and architectural boundary checks in `CMakeLists.txt` and
`verification/`; keep headless operation free of SDL3 presentation requirements and
avoid making core depend on consumers, tools or editor front ends.

## One-time offline ROM conversion contract

ROM conversion is an independently invoked offline content-production operation, not part
of ordinary engine startup or gameplay. This is a permanent engineering boundary for all
future milestones;
[`docs/engineering/M10-converter-closure.md`](docs/engineering/M10-converter-closure.md),
[`docs/engineering/M10-offline-rom-conversion.md`](docs/engineering/M10-offline-rom-conversion.md)
and
[`docs/engineering/M10-deferred-decisions.md`](docs/engineering/M10-deferred-decisions.md)
record the current converter architecture, contracts and limitations.

- Conversion is an explicitly invoked offline operation with explicit destination and
  replacement authorization.
- Converted output is persistent, independently editable native content, not a disposable
  runtime cache.
- The engine, headless runtime and persistence must load converted native content without
  the original ROM, the converter executable, converter libraries or the upstream research
  corpus.
- Ordinary engine startup, campaign selection and gameplay must never trigger conversion,
  lazy extraction, ROM discovery or ROM-backed resource loading.
- Native content modifications must survive ordinary launches; ordinary launches must not
  modify converted packages.
- Reconversion must never silently overwrite author modifications. Existing destinations
  require explicit replacement authorization, and recovery artifacts must be preserved and
  reported accurately.
- Original-derived and independently authored content use the same runtime content
  infrastructure, validation, resolution and persistence boundaries.
- Original hardware representations remain converter-local unless independently justified
  as generic native semantics.
- Future milestones must preserve and verify these boundaries, including runtime dependency
  checks, repeated-launch checks and authored-modification protection; they must not add
  automatic conversion or converter dependencies to the runtime.

## Deterministic simulation and verification

Simulation runs on a logical clock with explicit deterministic ordering. Wall clock,
thread scheduling, render cadence, filesystem discovery order, pointer values, hash
iteration order and GC timing must not determine simulation outcomes, RNG consumption,
diagnostics or fingerprints. Preserve canonical serialization, semantic fingerprints and
deterministic reference outputs unless a demonstrated defect justifies a documented
correction. Run applicable Debug, Release, ASan+UBSan, clean pinned offline Release,
Doxygen, clang-format, research-integrity, ROM synthetic, architectural-boundary and
whitespace checks. Successful compilation is not runtime verification; do not claim
unverified platform support.

## Ownership, lifetime and resources

Use value semantics and explicit ownership/lifetime boundaries. Semantic identity and
handles are separate from memory ownership. Keep SIMD/ECS/script/entity lifetime rules
documented at public declarations, including invalidation, stale/foreign handles,
restoration epochs and destruction effects. Resource limits and accounting must be
enforced at trusted boundaries and remain cumulative across yields where specified.
Clean up retained coroutine/context resources on terminal states and destruction.

## Errors and failure contracts

Distinguish validation errors, unsupported capabilities, resource exhaustion, malformed
input, internal defects and expected refusals through structured `CT::Core::Status`
diagnostics with stable codes and categories. Validate before activation where required
and never silently apply partial input or hide failures. The accepted M2/M4/M5 tick
failure contract permits committed semantic/trace mutations to survive a later execution
failure and does not provide unconditional transactional tick rollback; do not add
speculative snapshots/rollback. Keep failure-contract statements synchronized with the
authoritative engineering records and requirements baseline (`REQ-GR-011`).

## Untrusted content, security and capabilities

Treat packages, mods, campaigns, authored data, converted content and scripts as
untrusted input. Enforce bounded defensive parsing, validation, least-privilege
capabilities and deterministic budgets in trusted engine code. Every host operation
must check capability, context lifecycle and arguments at the host boundary. Do not
claim execution-context isolation is shared-resource isolation: contexts may share a
session VM heap and one context can affect another through heap exhaustion. Document
intentional limits accurately; in-process Luau sandboxing is not OS process isolation or
proof against unknown VM vulnerabilities. Host policy grants and callbacks are trusted.

## Doxygen

Follow `docs/research/R6-engineering-conventions.md` §7.1 and `Doxyfile`. Use `///`
commands (`@brief`, `@param`, `@return`, `@throws`, `@pre`, `@post`, `@note`,
`@warning`, `@see`) for public namespaces, types, functions, constructors/destructors,
templates, aliases, constants and internal contracts with non-obvious invariants.
Document real contracts and limitations at declarations. Do not embed milestone
identifiers, research phase names, requirement/ADR/decision identifiers, acceptance
history or other development-process metadata in first-party C++ API documentation;
keep traceability in engineering/research docs. Keep `ct_docs` free of warnings.

## clang-format

Follow repository `.clang-format`. Use `ct_format` to apply and `ct_format_check` for
non-mutating verification. Do not change formatting policy or combine unrelated
stylistic rewrites with semantic changes.

## Research corpus protection

Preserve historical research records (`docs/research/R0`–`R6`) and accepted baseline/ADR
history. Do not rewrite historical records to match new architecture. Amend accepted
ADRs or the frozen baseline only through explicit owner change control and record the
change in the authoritative decision/change log; do not introduce a new requirements
management framework. Keep traceability and verification evidence in existing or
successor engineering/research documents.

## Original-game restrictions

Do not copy reconstructed upstream source, ROM data, extracted copyrighted assets,
generated original-game content, unauthorized runtime captures or original ROM/converted
copyrighted content into the repository. Upstream material is studied and cited, not
reproduced. Tests and fixtures must be independently authored or explicitly licensed,
and runtime verification must not require an original ROM.

## Requirements baseline and change control

`GR-REQ-BASELINE-01` in `docs/research/R6-requirements-baseline.md` is ACCEPTED and
FROZEN. Accepted ADRs (`docs/research/R4-ADR-register.md`,
`docs/research/R5-ADR-register.md`) and explicit owner decisions in
`docs/research/R6-owner-decisions.md` are authoritative. Do not silently amend them or
treat implementation precedent/completion reports as superseding decisions. When
standing engineering conventions change, update `AGENTS.md` and the relevant
authoritative engineering/research documentation together.

## Git restrictions

Make coherent, narrowly scoped local commits. Do not push, force-push, amend existing
commits or rewrite history unless the owner explicitly authorizes it. Do not commit build
directories, dependency caches or temporary files. Keep the working tree clean except
for the requested change.

## Milestone boundaries

Implement only explicitly authorized milestone scope. Do not start later milestones,
formal acceptance, R7 or unrelated architectural rewrites while doing refinement or
verification work. Stop at the requested deliverable; formal acceptance and next-milestone
authorization are owner decisions.

## Evidence-based reporting

Report what was actually observed: exact starting/final revisions, commands run, test
and verification results, failures and unverified items, sanitizer coverage (including
whether third-party code such as Luau is instrumented), reference-output hash
comparisons and platform limitations. Do not substitute compilation for runtime
verification or make performance/security claims without measurements or evidence.
