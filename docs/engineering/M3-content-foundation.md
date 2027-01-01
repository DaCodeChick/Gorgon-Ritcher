# M3 — Content Identity, Resolution and Composition Report

**Status:** Implemented and locally verified — milestone-local disposition **PASS**;
**owner acceptance pending** (not declared on the owner's behalf). **M4 remains
unauthorized.**
**Authorization:** Owner M3 implementation authorization (2027-01-01), following owner
acceptance of M2 and the authorized engineering convention amendments and dependency
compatibility correction.
**Accepted baseline:** `GR-REQ-BASELINE-01` — ACCEPTED — FROZEN.
**Scope:** M3 content identity, typed synthetic definitions/references, deterministic
package/dependency resolution, explicit composition, immutable resolved content,
provenance inspection, M2 consumption integration, and bounded verification only. M4–M13
and R7 remain unauthorized; no production schemas, campaign lifecycle, gameplay,
scripting interfaces, rendering, audio, persistence, converter, editor or original-game
work was performed.

This report records the M3 implementation and its milestone-local decisions
`R6-DEC-005`–`R6-DEC-008` under the existing change-control process. No accepted
requirement or ADR was changed. Results below distinguish implemented behavior, actually
verified behavior, synthetic verification, documented compatibility boundaries and
unverified assumptions.

## 1. M2 owner acceptance record

M2 — Deterministic Core was accepted by the owner on 2027-01-01 at revision
`a44720059f0ee0ce4c75ad159f2fb781fb772468`, including refinement commits
`1d61baa53578e85cadf9f52276939e7cf5b7a77d`,
`089a7da9c8819d3296b545ddc7133144e0a69ffd` and
`a44720059f0ee0ce4c75ad159f2fb781fb772468`, with the reported verification results and
documented limitations for the verified primary platform and synthetic scenarios. The
acceptance is recorded in `docs/research/R6-owner-decisions.md` §7,
`docs/research/R6-baseline-freeze.md` §5, `docs/research/R6-engineering-conventions.md`
and `docs/engineering/M2-refinement.md`, and was committed locally as `da7896d`. M2 was
not reopened.

## 2. Starting and final repository revisions

- M2 accepted baseline: `a44720059f0ee0ce4c75ad159f2fb781fb772468`.
- Revision immediately before M3 implementation: `4096c9ae90bdc4362d4bbe609f8252cccffb9be6`
  (commit 5, dependency compatibility correction).
- Final revision: the M3 implementation commit described in §35 (full identifier in the
  completion report). History was not rewritten and nothing was pushed.

## 3. Engineering convention amendment records

Local commit `da7896dec92b912a3d30a37108a38b8d62eff474` recorded M2 acceptance and the
authorized convention amendments in `R6-owner-decisions.md` §7,
`R6-engineering-conventions.md` §7.1–7.2, `R6-baseline-freeze.md` §5 and
`M2-refinement.md`. The implementation commits were:

| Change | Local commit |
|---|---|
| M2 acceptance and convention records | `da7896dec92b912a3d30a37108a38b8d62eff474` |
| Doxygen coverage, `Doxyfile` and `ct_docs` | `d209776ecfb38067adddb9cce5f98b83bdedf1bd` |
| `.clang-format` conformance tooling and README | `58d1174dd13b61ce309168ce4a138a9a0dca8c7f` |
| Mechanical formatting-only changes | `9785771d3691c5cef886651e80c8aeb8c24f5f86` |
| Dependency compatibility policy correction (R6-DEC-001 D1.4) | `4096c9ae90bdc4362d4bbe609f8252cccffb9be6` |
| M3 implementation and verification | This commit (§35) |

## 4. Doxygen documentation coverage and configuration

The repository-root `Doxyfile` covers first-party C++ in `engine/`, `platform/`,
`content/`, `simulation/`, `app/`, `tools/` and `tests/`. It excludes `third_party/`,
`.deps/`, `build/`, `verification/`, `docs/`, `.git/` and `.freebuff/`. HTML output goes
to git-ignored `build/doxygen/html`; Graphviz is not required and generated HTML is not
committed. Doxygen is discovered with `find_package(Doxygen)`; ordinary builds do not
require it. `ct_docs` is optional and fails with a clear message if Doxygen is missing.

Configuration uses `///` comments, `EXTRACT_ALL=NO`, `WARN_IF_UNDOCUMENTED=YES`,
`WARN_IF_DOC_ERROR=YES`, `WARN_IF_INCOMPLETE_DOC=YES` and
`WARN_AS_ERROR=FAIL_ON_WARNINGS`. Existing public headers were documented in commit
`d209776`; every new M3 public namespace, type, constant, enumeration, function and
method in `content/include/ct/content/` has Doxygen documentation for responsibilities,
ordering, lifetime, error codes, failure and ownership contracts. Test fixture helpers
are documented where Doxygen extracts them.

## 5. Documentation generation results

`cmake --build build/dev-debug --target ct_docs` with Doxygen 1.19.0 passed with
`WARN_AS_ERROR=FAIL_ON_WARNINGS`. An initial M3 run reported two undocumented test helper
functions in `tests/test_m3_support.hpp`; those were documented and generation then
completed with no first-party warnings. Generated HTML was left in the ignored build
directory only.

## 6. `.clang-format` configuration and conformance results

The repository-owned `.clang-format` (LLVM-based, 2-space indentation, Allman braces,
120-column limit, project include grouping, naming preserved) was extended in commit
`58d1174` with documentation and tooling; it uses `RemoveBracesLLVM` and therefore
requires clang-format 17 or newer. Verification used clang-format 23.1.8. Commit
`9785771` contains mechanical formatting changes only, separate from semantic changes.

`cmake --build build/dev-debug --target ct_format` formatted 53 first-party C++ files
including all M3 additions; `cmake --build build/dev-debug --target ct_format_check`
(non-mutating `--dry-run --Werror` equivalent) reported
`53 first-party C++ files conform to .clang-format`. Third-party dependencies, `.deps/`,
build outputs, generated files, reference corpora, historical evidence and non-C++
files are excluded by `cmake/FormatFiles.cmake`. M3 C++ was formatted before the M3
commit; no formatting-only change was mixed into the M3 semantic commit.

## 7. Formatting and documentation tooling commands

```sh
cmake --build build/dev-debug --target ct_docs         # optional HTML documentation
cmake --build build/dev-debug --target ct_format       # modifies first-party C++ files
cmake --build build/dev-debug --target ct_format_check # non-mutating conformance check
```

Doxygen and clang-format can be supplied with `-DDOXYGEN_EXECUTABLE=<path>` and
`-DCT_CLANG_FORMAT=<path>`; neither is downloaded, installed or required for ordinary
engine compilation, and explicit requests fail with a clear diagnostic when unavailable.

## 8. Dependency compatibility policy changes

Commit `4096c9ae90bdc4362d4bbe609f8252cccffb9be6` implemented the owner-authorized
R6-DEC-001 D1.4 correction in new `cmake/DependencyCompatibility.cmake`, revised
`cmake/DependencyProbe.cmake` and `cmake/Dependencies.cmake`, and updated
`R6-implementation-entry-decisions.md`, `R6-engineering-conventions.md`,
`R6-baseline-freeze.md`, `third_party/README.md` and `README.md`. Reference pins remain
reproducibility and fallback references, not automatic compatibility floors or ceilings.
`CT_DEPENDENCY_MODE` (`AUTO` default, `SYSTEM`, `PINNED`, `OFFLINE`) and
`CT_ALLOW_DEPENDENCY_DOWNLOAD` are retained. `PINNED` requires exact verified revisions;
other modes validate compatible versions through documented ranges, CMake targets and
compile/link/representation probes. Installed artifacts remain reported as not
SHA256-verified. Pins were not changed:

| Dependency | Reference pin | Provenance / archive SHA256 | Resolved target |
|---|---|---|---|
| SDL3 | 3.4.22 | `60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427` | `ct_dependency_sdl3` → `SDL3::SDL3` |
| EnTT | 4.0.0 | `1160aaa50e9f28dc0e250079d6bc507e1566a9ee6db5f4f968a29d357ef17a00` | `ct_dependency_entt` (header-only pinned source) |
| Luau | 0.751 | `0a57088d6fae0e1cad01fc7de6f8dfc0dafbeece10253c240549afeedfbea1f1` | `ct_dependency_luau` → `Luau.Compiler` + `Luau.VM` |

## 9. Justified minimum dependency versions and compatibility boundaries

- **SDL3 `>=3.2.0,<4.0.0`.** Required public APIs are the SDL3 lifecycle calls used by
  `ct::platform_sdl` (`SDL_Init(0)`, `SDL_Quit`, `SDL_GetError`) and header
  `SDL_VERSION_ATLEAST(3,2,0)`, with target `SDL3::SDL3` and actual compile/link probes
  in `DependencyProbe.cmake`. The 3.2.0 lower bound is the documented minimum 3.x API
  level used by the integration contract, not a derived patch floor from the 3.4.22
  reference pin; newer major version 4 is excluded because compatibility is unverified.
  No patch minimum above 3.2.0 is imposed. Only actual installed SDL3 3.4.22 was
  compiled/executed; 3.2.0, 3.4.21 and 3.5.0 acceptance were synthetic package-fixture
  selection tests; 3.1.0, 4.0.0, header-version mismatch and missing-API fixtures were
  rejected.
- **EnTT `>=4.0.0,<5.0.0`.** Required facilities are registry creation/destruction,
  validity, versioned entity bits, component storage/access, views/iteration and entity
  traits. Static assertions in `DependencyCompatibility.cmake`/entity integration check
  the accepted entity representation (entity size, 20-bit index mask `0xFFFFF`, 12-bit
  version mask `0xFFF`, version shift 20 and null sentinel), plus a compile/link
  registry/view/component probe. EnTT 4.0.0 is the actual installed and verified
  version; 4.1 and 4.2 acceptance were synthetic fixtures, and 3.1, 5.0, representation
  mismatch and missing-API fixtures were rejected. The 5.0 upper bound excludes an
  unverified major representation/API boundary, not an arbitrary minor-series pin.
- **Luau (no conventional semver gate).** Compatibility requires the compiler/VM CMake
  targets (`Luau.Compiler` + `Luau.VM` or `Luau::Luau`), headers/libraries and a
  compile/link API probe covering `luau_compile`, `luaL_newstate`, `luaL_openlibs`,
  `luau_load`, `lua_pcall`, `lua_tointeger` and `lua_close`. Actual cached/pinned Luau
  0.751 passed build and M1 integration execution; synthetic package fixtures for 0.850,
  0.999 and versionless packages passed selection, while missing-API/link fixtures were
  rejected. A CLI-only installation (the actual Homebrew Luau on this host) is
  insufficient. No compatibility claim is made for every Luau release; runtime semantic
  behavior was actually exercised only with 0.751.
- **Compatibility policy modes.** `AUTO` prefers compatible installed/cached sources then
  pinned fallback; `SYSTEM` requires installed dependencies and never downloads; `PINNED`
  requires exact verified reference revisions; `OFFLINE` resolves local/cached
  dependencies without network acquisition. Alternate-version acceptance results above
  are synthetic selection/probe evidence, not compilation/execution against those
  versions; compatibility with untested releases remains unverified.

## 10. Actual dependency verification and provenance

Observed during M3 verification (no dependency was downloaded, installed or upgraded):

- `AUTO` configure in Debug, Release and ASan builds selected system SDL3 3.4.22
  (`/opt/homebrew/lib/cmake/SDL3`, system-installed, `exact_pin=no`, SHA256 not
  verified), system EnTT 4.0.0 (`/opt/homebrew/lib/EnTT/cmake`, `exact_pin=no`, SHA256
  not verified), and cached-source Luau 0.751 (`.deps/src/luau`, archive SHA256
  `0a57088d6fae0e1cad01fc7de6f8dfc0dafbeece10253c240549afeedfbea1f1` verified,
  `exact_pin=yes`).
- A fresh Release build directory `/tmp/ct-m3-pinned-offline-release` configured with
  `-DCT_DEPENDENCY_MODE=PINNED -DCT_ALLOW_DEPENDENCY_DOWNLOAD=OFF` selected SDL3 3.4.22,
  EnTT 4.0.0 and Luau 0.751 from verified cached sources with their pinned archive
  SHA256 values, all `exact_pin=yes`; build completed and CTest passed 20/20.
- Existing dependency integration tests (`ct_m1_sdl3_lifecycle`,
  `ct_m1_entt_integration`, `ct_m1_luau_integration`) and allowlist/link-boundary checks
  passed in every configuration.
- The bounded compatibility sweep recorded at commit `4096c9ae` rejected incompatible
  fixtures (SDL3 3.1.0/4.0.0/header-version/API missing; EnTT 3.1/5.0/representation/API
  missing; Luau API/link missing), accepted synthetic compatible fixtures as listed in
  §9, and verified cached `AUTO`, explicit local Luau source `OFFLINE`, and cached-source
  pinned offline configurations. Complete network isolation was not proven by packet
  capture; prohibited acquisition paths were verified not to be invoked and are disabled
  by mode controls.

## 11. M3 implementation disposition

**PASS** against the M3 acceptance criteria and exit conditions on the verified primary
platform and synthetic fixtures, with documented limitations and deferred future
functionality (§31–§32). This is a milestone-local implementation disposition only;
owner acceptance is pending and is not declared here. M4 remains unauthorized.

## 12. Actual M3 acceptance criteria and results

| Acceptance criterion (accepted roadmap) | Result | Evidence |
|---|---|---|
| Reference and alias diagnostics reject ambiguity | PASS | Canonical identity parsing rejects malformed delimiter/shorthand forms; duplicate packages/definitions/operations/namespaces and reference family, existence and visibility ambiguity produce deterministic diagnostics. M3 supports canonical identities only and rejects implicit alias shorthand (R6-DEC-005); no implicit alias precedence exists. Covered by `ct_m3_identity`, `ct_m3_resolution`, `ct_m3_composition`. |
| Dependency cycles and unsatisfied constraints fail deterministically | PASS | Missing required dependency, mismatch/unsatisfied version constraint, incompatible present optional dependency and cycles with deterministic cycle path are diagnosed; repeated and differently ordered inputs produce identical diagnostics. Covered by `ct_m3_resolution`. |
| Overlapping composition rejected or explicitly resolved with contributor attribution | PASS | Independent un-ordered modifiers on one identity fail `content.composition_conflict` naming both packages and contributors; dependency-ordered modifier chains apply in order with complete per-step history; duplicate contributors are retained. Covered by `ct_m3_composition`, demo. |
| Resolved trace reproduces the same graph | PASS | Repeated and permuted catalog/profile/vector orders produce identical package records, definitions, provenance, semantic/provenance fingerprints and text; demo reproducibility CTest and Debug/Release/ASan byte comparison pass. |
| Malformed path/identity inputs fail safely | PASS | Invalid identifiers, labels, references, operations, versions, duplicate declarations and unsafe origin locators fail validation; configurable resource limits fail with `resource_exhausted/content.limit_exceeded`; failed resolution leaves `out` and catalog unchanged. Covered by identity, resolution, composition and resolved-content tests. |
| Exit conditions: R6-DEC-005–008 resolved; deterministic resolution/composition/trace tests pass; no CT-specific identifiers required | PASS | R6-DEC-005–008 are resolved in §16–§20; synthetic fixtures and demo use only authored namespaces and identities. |

## 13. Applicable requirements and ADR coverage

M3 roadmap requirements: **REQ-GR-008** (scoped semantic identities, namespace ownership,
visibility and traceable references), **REQ-GR-027** (logical package/manifest model
without central service), **REQ-GR-028** (deterministic dependency resolution with
constraints, closure and explicit failure), **REQ-GR-029** (explicit composition with
conflict detection, contributor attribution and no last-wins), and **REQ-GR-030**
(immutable reproducible resolved graph and trace). Supporting baseline requirements
exercised within scope: **REQ-GR-009** (immutable resolved content consumed by
simulation; profile transition/hot reload remains deferred), **REQ-GR-011** (categorized
diagnostics and explicit failure, failed resolution leaves valid output unchanged) and
**REQ-GR-013** (shared native semantic model and headless operation without editor).

| ADR | Coverage in M3 |
|---|---|
| `ADR-R4-011` | Semantic typed content identities/definitions separate from storage, hardware, provenance and runtime handles; provenance metadata is separate from identity. |
| `ADR-R4-013` | Coarse dependency boundaries: `ct::content_model` (identity/immutable model) and `ct::content` (composition/package/resolution) link only `ct::core`/`ct::content_model`; simulation consumes only `ct::content_model`; content targets have no SDL3/EnTT/Luau/filesystem includes. |
| `ADR-R5-001` | Namespaced scoped identities, ownership, visibility through declared dependencies, strict canonical grammar and typed references; aliases deferred with no implicit precedence. |
| `ADR-R5-002` | Optional source provenance and package origin records kept out of semantic identity, semantic text and revision; authored content requires no original provenance. |
| `ADR-R5-003` | Explicit add/replace/overlay/disable/remove vocabulary; typed family checks; dependency-reachability conflict rule; contributor attribution; no implicit last-wins. |
| `ADR-R5-004` | Private-constructor immutable `ResolvedContent`, sorted canonical graph, semantic and provenance fingerprints/traces and profile reproducibility. |
| `ADR-R5-005` | Transport-neutral logical package manifest and catalog; M3 is in-memory only and requires no central service; archive/transport formats remain deferred. |
| `ADR-R5-006` | Deterministic dependency-first resolution, version constraints, optional dependency rules, profile root selection and explicit cycle/mismatch failures. |
| `ADR-R5-007` | M3-scoped structural validation and resource limits for untrusted manifests/identities/references; full threat model, archive extraction/trust and sandbox policy remain R6-DEC-021 future work. |

No accepted requirement or ADR was changed. Final family schemas, editable
representations and conversion provenance mappings remain deferred (`R6-DEC-010`,
`R6-DEC-017`).

## 14. Content identity implementation

`content/include/ct/content/identity.hpp` / `content/src/identity.cpp` implement strong
types `ContentNamespace`, `ContentFamily`, `ContentLocalName`, `ContentId`, `PackageId`,
`ContributorId`, `PackageVersion`, `ContentReference` and `SourceOrigin`. Canonical
`ContentId` text is `<namespace>:<family>/<local-name>`. Namespace/family components are
dot-separated tokens; local, package and contributor identifiers are single tokens
matching `[a-z][a-z0-9_]*`; versions are unsigned 64-bit `major.minor.patch` without
redundant leading zeros; constraints are one clause (`any`, `=`, `>`, `>=`, `<`, `<=` or
bare equality) with strict rejection of whitespace/multi-clause syntax. Identity is
independent of storage paths, numeric resource ids, hardware addresses, EnTT handles,
pointers, allocation order and discovery order. Values provide validity, equality,
ordering and `std::hash` specializations; malformed parses leave output unchanged and
report bounded diagnostics. No implicit alias syntax or alias precedence exists in M3
(R6-DEC-005); cross-family references are rejected during resolution. `SourceOrigin` is
optional provenance with a bounded kind and safe relative forward-slash locator and is
not part of identity.

## 15. Content definition and reference model

`content/include/ct/content/definition.hpp` / `definition.cpp` define the closed
`SyntheticDefinition` variant with two bounded M3 verification schemas:
`synthetic.trait` (`label`, signed 64-bit `magnitude`) and `synthetic.option` (`label`,
signed 64-bit `value`, optional typed `ContentReference` to a `synthetic.trait`). Labels
must be non-empty, bounded and free of ASCII control bytes. Structural validation checks
identity validity, identity-family/payload-family agreement, labels and reference shape;
resolution additionally checks target existence, expected family, visibility and final
availability. These synthetic families are explicitly M3 verification schemas, not
production character/item/map/dialogue/audio schemas or a universal property dictionary;
future family-specific editable native schemas can replace/extend the model without
changing identity or resolution machinery.

## 16. Deterministic resolution implementation

`content/include/ct/content/resolver.hpp`, `content/src/resolver.cpp` and
`package.{hpp,cpp}` implement `PackageCatalog`, `ContentPackage`, `PackageDependency`,
`ContentProfile`, `ResolutionOptions` and `resolve_content`. The algorithm validates the
profile name/roots, sorts and deduplicates roots, traverses dependencies depth-first in
sorted dependency order (dependency-first postorder), validates required/optional
dependency presence and version constraints, detects cycles with deterministic paths,
assigns namespace ownership with conflict diagnostics, collects/sorts base definitions
by identity, counts references and history against limits, computes dependency closures
for visibility, validates base and operation references, validates operations and
overlap ordering, applies operations in deterministic dependency-first package order and
finally validates active references and builds sorted immutable records/traces.
Standard containers (`std::vector`, `std::map`, `std::set`) and sorting are used; no
custom graph framework or filesystem/discovery enumeration is used. Catalog insertion
order, profile root order, package vector declaration order and container iteration order
do not affect results. Failed resolution never publishes a result.

## 17. Dependency and contributor relationship handling

Packages declare one contributor, owned namespaces, required or optional dependencies
with one version constraint, definitions and operations. Required absent dependencies
fail `content.missing_dependency`; an absent optional dependency is skipped and recorded
`selected=0`; a present dependency whose version fails the constraint fails
`content.dependency_version_mismatch` for required and optional declarations. Cycles fail
`content.dependency_cycle` with the deterministic path. Duplicate package identity is
rejected on catalog insertion and duplicate dependency declarations are rejected during
validation. Contributor identifiers are attribution, not unique keys: multiple packages
may share a contributor and every history entry is retained with package/version
attribution. Dependency choices are recorded in sorted package records and the
provenance trace. No package downloader, remote repository, install/update/remove
lifecycle or distribution service exists.

## 18. Content composition implementation

`content/include/ct/content/composition.hpp` / `composition.cpp` and resolver apply
explicit operations: package-owned definitions add new content; typed trait/option
replacements replace payloads; typed overlays change only present fields (option overlay
can keep, set or clear the trait reference, and setting plus clearing is rejected);
`DisableOperation` and `RemoveOperation` deactivate an identity. Operations target a
visible base identity owned by a declared dependency; self-targeting one's own
definition is rejected. Operation payload family must match the target definition family
and never changes the target identity. At most one operation per target may appear in a
package; multiple packages may modify one target only when every pair is ordered by
explicit dependency reachability, otherwise resolution fails
`content.composition_conflict` naming the target, packages, contributors and operation
kinds. There is no implicit last-wins or discovery-order precedence. Disabled/removed
definitions disappear from active resolved definitions, remain inspectable in provenance
with status, later operations on them fail `content.operation_target_unavailable`, and
active references to them fail `content.reference_disabled`/`content.reference_removed`.
Composition rules are typed per synthetic family; no universal merge algorithm, no Luau
composition hooks and no production family hooks are introduced.

## 19. Immutable resolved-content representation

`content/include/ct/content/resolved_content.hpp` / `resolved_content.cpp` define
`ResolvedContent` with a private constructor friend to `resolve_content`, deleted copy
and move operations, and immutable sorted package, definition and provenance vectors.
Consumers hold `std::shared_ptr<const ResolvedContent>`; `find`, `find_trait`,
`find_option` and `provenance` use binary search and return pointers owned for the
object lifetime. No global content registry or singleton exists; independent resolved
content sets coexist without cross-contamination, and simulation holds shared ownership.
Semantic text (`ct-content-semantic-v1`) covers only active identities and typed
definition values/references; provenance text (`ct-content-trace-v1`) covers profile,
selected package/version/contributor/namespace/dependency/origin records, active
definitions and full composition history including disabled/removed records. FNV-1a 64
fingerprints are separate for semantic and provenance text; `revision()` is
`ct-content-v1-<16 uppercase hex>` from the semantic fingerprint. Formats are M3-local
inspection/reproducibility formats, not final save, persistence or authoring formats.

## 20. M2 integration changes

The obsolete synthetic header `simulation/include/ct/sim/resolved_content.hpp` was
deleted. `Simulation::initialize` now takes
`std::shared_ptr<const ct::content::ResolvedContent>` plus an explicit simulation
`initial_counter`; null content returns `validation/content.missing` with state
unchanged (retryable) and an empty revision defensively returns
`content.empty_revision`. The simulation retains shared ownership, exposes a raw const
pointer, records `content_revision` in `SimulationSnapshot`, uses the revision in the
canonical `ct-state-v2` state fingerprint, and never constructs/resolves content or
accesses the filesystem. `ct_sim` links publicly to `ct::core` and `ct::content_model`
and privately to EnTT; `ct_headless` links only to `ct::sim`, `ct::content` and
`ct::core` with no SDL3/Luau/display/audio. M2 tests now build real M3 resolved-content
fixtures; headless and performance tools construct content through M3 identity/catalog/
resolution APIs. M2 tick, ordering, RNG, entity ownership, snapshot/restore, trace and
headless behavior passed regression tests.

## 21. Provenance and contributor inspection

`ResolvedPackageRecord` exposes identity, version, contributor, sorted owned namespaces,
sorted dependency choices with optional/selected flags and optional `SourceOrigin`.
Each `ResolvedDefinition` carries its complete ordered `CompositionHistoryEntry` list
(`add`, `replace`, `overlay`, `disable`, `remove` with contributor, package and version);
`DefinitionProvenance` preserves the same history and final status for inactive
identities; `ResolvedContent::provenance` and `provenance_records` provide inspection.
Authored packages need no source origin; optional `SourceOrigin` is validated
structurally (kind token and safe relative locator) with no filesystem access and stays
outside semantic identity/text/revision. Semantically equivalent content with different
contributors/packages/versions/profile/origin has equal semantic fingerprint/revision but
different provenance fingerprint/text. Provenance is not a source-control system or
forensic database.

## 22. Validation and diagnostic behavior

The existing `ct::core::Status`/diagnostic convention is reused (validation,
resource_exhausted categories; `content.*` diagnostic codes). Diagnostics identify the
affected identity/namespace/family, package and contributor, dependency/constraint,
missing reference/target, conflicting packages/operations, cycle path or refused reason;
long untrusted input is excerpted in messages. Covered codes include malformed
identities/components, definitions, references, labels, versions/constraints, profiles,
origins, operations, duplicate/not-owned namespaces/definitions/operations/dependencies,
missing/incompatible dependencies, cycles, namespace conflicts, reference unresolved/
not-visible/family-mismatch/disabled/removed, operation target missing/not-visible/
family-mismatch/unavailable, composition conflicts and `content.limit_exceeded`.
`resolve_content` writes `out` only on success; returned errors leave previously valid
content and the catalog unchanged (verified), and a fresh output remains null. Allocation
failure propagates as standard exception with no universal recovery claim; no competing
error framework was introduced.

## 23. Security and resource boundaries

Externally authored manifests, identifiers, labels, references, operations and origin
locators are validated before activation. Malformed tokens, control bytes, duplicate
declarations, unowned namespaces, family mismatches, malformed operations/references,
unsafe origin locators (`..`, absolute paths, backslashes, colons, empty segments,
disallowed bytes), dependency cycles and unsatisfied constraints are rejected with
bounded messages. `ContentLimits` provides configurable modern anti-abuse bounds:
component/identifier lengths (namespace 128, family 64, local name 128, package 64,
contributor 64, version 64, label 128, origin kind 32, locator 256, profile 128 bytes),
per-package counts (namespaces 64, definitions 1024, dependencies 128, operations 1024),
and resolution caps (selected packages 1024, total definitions 4096, total references
16384, history entries per identity 64). Defaults are engineering bounds for untrusted
input, not historical hardware limits; tests exercise tightened limits and raised parser
limits. Version parsing checks overflow; no arithmetic truncation or unbounded echo
occurs. Content targets include no filesystem, SDL3, EnTT or Luau headers; manifests are
in-memory logical values. No archive extraction, package signing/trust system, Luau
sandbox or mod security framework is implemented (deferred future scope, R6-DEC-021).

## 24. ROM-free headless demonstration instructions and results

Build/run the synthetic authored demo (links only `ct::content`, `ct::content_model` and
`ct::core`; no SDL3, Luau, display, audio device, network, ROM or original assets):

```sh
cmake --build build/dev-debug --target ct_m3_content_demo
./build/dev-debug/bin/ct_m3_content_demo
```

CTest runs `ct_m3_content_demo` and `ct_m3_content_demo_reproducibility` (two runs
compared byte-for-byte by `tests/m3_demo_check.cmake`). The demo resolves three packages
from three contributors (`core_campaign`/`core_team` in `starlight.core`,
`expansion_pack`/`mod_team` in `starlight.expansion`, `cosmetic_pack`/`art_team` in
`starlight.cosmetic`), a two-edge dependency chain, cross-package option-to-trait
references, addition, explicit replacement and ordered overlays, and prints package,
definition and contributor history records plus semantic/provenance fingerprints. It
then demonstrates refusal of an invalid identity (`content.invalid_namespace`), an
independent overlapping modification (`content.composition_conflict`, preserving the
published revision) and an unresolved reference (`content.reference_unresolved`).

Observed demo results (Debug/Release/ASan byte-identical): 25 lines, 2161 bytes, SHA256
`5e25e07896ca57ffc4c49fc17df40e09fe23a45e6f0401343d90f7c7d64b34bb`;
`revision=ct-content-v1-72C3CD389114668B`, semantic fingerprint
`72C3CD389114668B`, provenance fingerprint `405B596597718D56`; final Ember trait is
`Ember II` magnitude `25` with history `add:core_team:core_campaign@1.0.0`,
`overlay:mod_team:expansion_pack@1.2.0`,
`overlay:art_team:cosmetic_pack@1.0.0`. This is bounded synthetic verification, not an
M4 campaign or Chrono Trigger equivalence proof.

## 25. Debug, Release and sanitizer build results

Verified primary host: Apple Silicon macOS 27.3 arm64, Apple Clang 21.0.0.21000503,
CMake 4.5.2, Ninja 1.13.2, Doxygen 1.19.0, clang-format 23.1.8. All first-party targets
compile with C++23 and strict `-Werror` diagnostics; third-party warning policies are not
applied globally.

| Preset | Configure / build | CTest | Notes |
|---|---|---|---|
| `dev-debug` | PASS | 20/20 PASS | Debug first-party targets; all M1/M2/M3 tests. |
| `dev-release` | PASS | 20/20 PASS | Release first-party targets; headless/demo output byte-identical to Debug. |
| `dev-asan` | PASS | 20/20 PASS | ASan+UBSan applied to 32 first-party TUs (app 1, content 6, engine 1, platform 1, simulation 7, tests 13, tools 3); 0 third-party entries instrumented; no sanitizer diagnostics observed. |

Third-party dependencies are not instrumented or sanitizer-claimed; MSan/TSan/LSan and
MSVC ASan were not run. `gorgon-ritcher --headless` printed
`gorgon-ritcher: foundation ready (headless)` and exited 0 in all three configurations.

## 26. CTest results

All 20 registered CTest checks passed in Debug, Release, ASan+UBSan and the clean pinned
offline Release build:

- M1: `ct_m1_core_status`, `ct_m1_sdl3_lifecycle`, `ct_m1_entt_integration`,
  `ct_m1_luau_integration`, `ct_m1_app_headless`, `ct_m1_boundary_checks`.
- M2: `ct_m2_time_ordering`, `ct_m2_rng_arithmetic`, `ct_m2_state_entity`,
  `ct_m2_reproducibility`, `ct_m2_headless_runner`, `ct_m2_headless_reproducibility`,
  `ct_m2_perf_smoke`.
- M3: `ct_m3_identity`, `ct_m3_resolution`, `ct_m3_composition`,
  `ct_m3_resolved_content`, `ct_m3_m2_integration`, `ct_m3_content_demo`,
  `ct_m3_content_demo_reproducibility`.

`ct_m3_identity` covers valid/invalid identities, namespace isolation, equality,
ordering/hash, invalid bounds, versions/constraints, source origins and reference shape.
`ct_m3_resolution` covers canonical resolution, cross-family/unresolved/not-visible/
disabled/removed references, dependencies, optional dependencies, cycles, deterministic
diagnostics/permutations, duplicate/namespace/profile errors, limits and structural
validation. `ct_m3_composition` covers add/replace/overlay/disable/remove, conflict refusal
with preservation, dependency-ordered chains, invalid operation refusals, provenance
separation and shared contributors. `ct_m3_resolved_content` covers immutability,
independent sets, stable lookup pointers, failed-resolution publication, empty/inactive
graphs and semantic/provenance separation. `ct_m3_m2_integration` covers bound-content
ticks, phases, tracing, null/mismatched binding, equivalent-content reproducibility,
RNG/snapshot/restore and entity handle lifetime across restore.

## 27. Cross-configuration reproducibility results

- Headless runner `gorgon-ritcher-headless --ticks 8 --seed 42 --dump-trace` output was
  byte-identical in Debug, Release and ASan builds: 161 lines, 11946 bytes, SHA256
  `737d63265ddbf8d49a7cf0c75e9534868696eb0074155f00bea198763e624d1d`;
  `content_revision=ct-content-v1-DD3EF34AD9B2CB80`, `ticks=8`,
  `trace_events=160`, `trace_dropped=0`, `entities=4`, `counter=14`,
  `state_fingerprint=5DE60C0C7BCBA5AD`, `trace_fingerprint=16E5B0104C304E87`.
- The revised headless state fingerprint differs from the M2 refinement value
  (`649E419526010F1A`) because `ct-state-v2` now includes the real M3 content revision;
  the trace fingerprint and synthetic tick/entity/counter behavior are unchanged.
- M3 demo output was byte-identical across the three configurations (25 lines, 2161
  bytes, SHA256 `5e25e078…` as in §24). `ct_m2_perf_check --quick` reported `summary=ok`
  in all three configurations. This establishes verified-configuration determinism only,
  not cross-platform equivalence.

## 28. Offline rebuild results

A fresh Release build directory `/tmp/ct-m3-pinned-offline-release` configured with
`-DCT_DEPENDENCY_MODE=PINNED -DCT_ALLOW_DEPENDENCY_DOWNLOAD=OFF` resolved SDL3 3.4.22,
EnTT 4.0.0 and Luau 0.751 from verified cached sources with exact pins, built all
targets, and passed CTest 20/20 without network acquisition. A second fresh
default-build-type pinned-offline directory also configured/built/tested 20/20. No
download or system package modification was performed during M3 verification.

## 29. Research-integrity regression results

Run after M3 documentation updates:

- `python3 verification/research-integrity/validate_research.py` — 605/605 checks passed.
- `python3 -m unittest discover -s verification/research-integrity -p 'test_*.py'` — 121
  tests passed.
- `python3 -m unittest discover -s verification/rom -p 'test_romlib.py'` — 34 tests
  passed.
- `git diff --check` — clean. Counts remain the previous reference results; research
  verification was not altered to obtain passing results.

## 30. Platform verification status

Apple Silicon macOS arm64 is the only configured, built and tested platform (Debug,
Release and ASan+UBSan; Debug/Release/ASan cross-configuration equality). Windows x86-64
and Linux x86-64 remain reference targets only, unconfigured and unverified; no
cross-platform build success or deterministic equivalence is claimed. Dependency
compatibility beyond the actual installed SDL3 3.4.22/EnTT 4.0.0 and cached Luau 0.751
was tested only through synthetic package fixtures/probes, not actual compilation against
alternate versions.

## 31. Outstanding limitations and risks

- Synthetic M3 verification only: no Chrono Trigger conversion, original identifiers,
  assets, runtime behavior or fidelity claim; no ROM/converter/editor work occurred.
- M3 logical package ingestion is in-memory only; no manifest/archive file format,
  filesystem loader, checksum/signature/integrity policy, extraction pipeline, package
  install/update/remove lifecycle or remote distribution client exists. The roadmap
  deliverable "safe local loading without a central service" is met at the validated
  transport-neutral in-memory catalog boundary, with on-disk ingestion deferred.
- No alias syntax/precedence in M3; canonical IDs only and malformed shorthand rejected.
  Future alias support needs its own explicit resolution and diagnostics.
- Content limits are configurable anti-abuse defaults with independent modern
  justification; tightening can reject otherwise valid large content. Allocation failure
  propagates; `out` preservation is guaranteed for returned resolution errors, not
  universal recovery from `std::bad_alloc`.
- Semantic/provenance trace text and FNV-1a 64 fingerprints are M3-local reproducibility
  and inspection formats, not cryptographic hashes, final save/lock formats or human
  authoring representations. Hash collision is theoretically possible.
- Resolution is single-threaded; immutable content supports concurrent reads but no hot
  reload, profile transition, alias overlay or multi-version solver exists. Catalog
  stores one version per package; there is no SAT-style choice among multiple versions
  and no pre-release/build version metadata.
- Diagnostics stop at the first returned failure rather than accumulating all errors;
  messages are deterministic for canonical inputs.
- Cross-platform determinism, Windows/Linux support, real package-manager integration
  for Luau, third-party sanitizer coverage, MSan/TSan/LSan and actual alternate
  dependency-version compilation/execution remain unverified assumptions.
- Family-specific production schemas, composition hooks, Luau integration, conversion
  provenance mapping, final trace/profile file formats and security/trust hardening are
  intentionally absent and deferred to later authorized milestones.

## 32. Deferred decisions and responsibilities

`R6-DEC-005`–`R6-DEC-008` are resolved for M3 as recorded in §14–§20:

- **R6-DEC-005:** canonical `<namespace>:<family>/<local-name>` identity grammar,
  token/component rules, version/constraint grammar, typed expected-family references
  and diagnostic forms; no implicit aliases/shorthand in M3; future alias precedence
  remains a later extension.
- **R6-DEC-006:** transport-neutral in-memory `ContentPackage` manifest/catalog, one
  version per package, dependency version constraints and optional flags, duplicate
  package rejection; final archive/manifest/on-disk/integrity formats and transport
  ingestion policy remain deferred.
- **R6-DEC-007:** explicit typed add/replace/overlay/disable/remove vocabulary,
  family-matching checks, dependency-reachability overlap rule, no last-wins,
  contributor history retention and inactive-target semantics; family-specific
  production operation vocabularies and scripting hooks remain deferred.
- **R6-DEC-008:** immutable canonical semantic/provenance trace text, separate FNV-1a
  fingerprints/revision and logical root-selection `ContentProfile`; final profile/lock
  serialization, session manifest format and persistence representation remain deferred.

Remaining deferred responsibilities include `R6-DEC-009`/`R6-DEC-010` (M4 campaign
bootstrap and editable family schemas), `R6-DEC-011`/`R6-DEC-021` (Luau host API and
security/trust), `R6-DEC-016` (persistence/migration), `R6-DEC-017` (conversion
provenance) and later presentation/gameplay/profile decisions. They were not
implemented or resolved by M3.

## 33. Deviations from authorized scope

None. Work stayed within M3 content identity, resolution, composition, immutable resolved
content, provenance, M2 integration, bounded demo and verification. No M4–M13/R7,
production campaign/save/gameplay/rendering/audio/editor/converter work, original-game
execution, ROM/asset acquisition, new dependency, history rewrite or push occurred.
Alias syntax was intentionally not introduced, consistent with the M3 brief and
R6-DEC-005; on-disk package ingestion was intentionally not introduced because no M3
format is selected and content targets forbid filesystem access.

## 34. M4 readiness assessment

M3 provides the content foundation M4 requires as a dependency: typed semantic
identities/references, deterministic dependency-first resolution, explicit typed
composition with contributor provenance, immutable resolved content consumed by the
simulation, and reproducible traces. M4 is **not authorized** and was not started. M4
readiness is conditional on explicit owner acceptance of M3, explicit M4 authorization,
and M4-local decisions (including campaign manifest/bootstrap `R6-DEC-009` and authored
content representation/ingestion `R6-DEC-010`); M4 would need campaign bootstrap/loader
and state progression beyond the M3 in-memory logical package model.

## 35. Local commit identifiers and working-tree status

Local commits on `main` (no push, no history rewrite):

| Purpose | Commit |
|---|---|
| M2 acceptance and convention amendments | `da7896dec92b912a3d30a37108a38b8d62eff474` |
| Doxygen documentation and tooling | `d209776ecfb38067adddb9cce5f98b83bdedf1bd` |
| `.clang-format` configuration and tooling | `58d1174dd13b61ce309168ce4a138a9a0dca8c7f` |
| Mechanical formatting-only changes | `9785771d3691c5cef886651e80c8aeb8c24f5f86` |
| Dependency compatibility policy correction | `4096c9ae90bdc4362d4bbe609f8252cccffb9be6` |
| M3 implementation and verification | This commit (full identifier in completion report) |

Working tree after the M3 commit is clean on `main`; no commit was pushed. M3 owner
acceptance remains pending, and M4–M13 and R7 remain unauthorized.
