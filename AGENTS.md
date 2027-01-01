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
- C++ namespaces `ct` and nested `ct::*`; public headers under `include/ct/<area>/`
  included as `<ct/...>`; first-party filenames and internal targets/test identifiers
  use `ct_*`; CMake variables/options and preprocessor macros use `CT_*`.
- CMake aliases `ct::*`; use first-party target helper
  `ct_configure_first_party_target`. Use `#pragma once` in headers.
- Keep module responsibilities and dependency direction aligned with
  `docs/research/R6-logical-architecture.md`. Keep implementation details out of public
  headers.

## Code reuse and DRY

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

## EnTT-first ECS architecture

EnTT is the actual ECS for Gorgon Ritcher, not merely an entity allocator. Trusted
native gameplay systems may use EnTT components, storage, views, queries, composition,
lifecycle and iteration directly where appropriate. Do not build a parallel custom ECS
or require bespoke component-by-component getters and setters to avoid EnTT. Retain
engine-owned boundaries where they have concrete value: session ownership, foreign and
stale handle rejection, deterministic execution and ordering, semantic snapshots,
capability-mediated script access and public API isolation.

Direct registry access is available to internal native systems through
`ct::sim::detail::EntityStoreAccess` (`src/simulation/entity_store_access.hpp`), which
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

Dependencies point inward and downward only. Core services (`ct::core`) stay free of
platform, content, asset, ROM, SNES, scripting and presentation dependencies. Do not
bypass the link allowlists and architectural boundary checks in `CMakeLists.txt` and
`verification/`; keep headless operation free of SDL3 presentation requirements and
avoid making core depend on consumers, tools or editor front ends.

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
input, internal defects and expected refusals through structured `ct::core::Status`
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
