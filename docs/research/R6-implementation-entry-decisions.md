# R6 — Implementation-Entry Decision Brief: R6-DEC-001

## Foundational Engineering Conventions

**Status:** ACCEPTED — OWNER SELECTIONS RECORDED (2027-01-01); D1.4 AMENDED BY OWNER AUTHORIZATION (2027-01-01)
**Owner decision:** R6-DEC-001 accepted 2027-01-01 — Option 1 for D1.1–D1.6
**D1.4 amendment:** The owner authorized the M2 bounded refinement to replace the
mandatory project-managed pinned acquisition policy in D1.4 with a system-first,
cached-source reuse, pinned-fallback policy. The original D1.4 decision record is
preserved below as historical text; the amendment record is in the D1.4 section.
**D1.4 compatibility correction (M3 entry procedure, 2027-01-01):** The owner directed
that reference pins are reproducibility/fallback references, not automatic compatibility
bounds. Compatible installed/cached versions are accepted under capability- and
representation-verified compatibility boundaries; exact pins are required only in
`PINNED` mode. The correction is recorded below and in `R6-engineering-conventions.md`.
**Baseline:** `GR-REQ-BASELINE-01` — **ACCEPTED — FROZEN** (2027-01-01)
**Source candidate revision:** `65a0d1dea9bd5d20eaf228df77d4151c41dd12c2`
**Decision class:** F2 implementation-entry prerequisite
**Date:** 2027-01-01

This brief presented six independently consequential engineering choices for owner
selection. On 2027-01-01 the owner selected Option 1 for each sub-decision. The accepted
selections are recorded below and in `R6-owner-decisions.md`. Recommendations in the
analysis were proposals only and became effective only through that recorded decision.

These choices establish conventions needed for M1. They do not change the frozen
requirements baseline or any of the 30 accepted ADRs. Concrete directory names, target
names, exact dependency pins and test-framework choices may be refined during M1 within
the selected principles. No project scaffolding, build files or dependency acquisition
are created by this brief. R6-DEC-002 was accepted on 2027-01-01; M1 is authorized within
its documented scope, and M2–M13 remain unauthorized. The owner also added EnTT as an
explicitly authorized production dependency through baseline change control; the D1.4
dependency policy applies to SDL3, EnTT and Luau.

## Owner decision record (accepted 2027-01-01)

| Sub-decision | Selected option | Selected direction |
|---|---|---|
| D1.1 — Build System | **Option 1 — ACCEPTED** | CMake with CMakePresets and CTest |
| D1.2 — Project Organization | **Option 1 — ACCEPTED** | Coarse architecture-aligned targets with internal logical modules and deliberate interfaces |
| D1.3 — Compiler and Diagnostic Baseline | **Option 1 — ACCEPTED** | Validated portable C++23 subset with current reference toolchains and strict first-party diagnostics |
| D1.4 — Dependency Ownership and Acquisition | **Option 1 — ACCEPTED; AMENDED 2027-01-01** | Original: project-managed pinned acquisition with provenance and offline rebuild after acquisition. Amended: system-first, cached-source reuse, pinned-fallback policy with `CT_DEPENDENCY_MODE` (`AUTO` default, `SYSTEM`, `PINNED`, `OFFLINE`) and unchanged pins. |
| D1.5 — Reference Platforms | **Option 1 — ACCEPTED** | Staged three-platform policy with Apple Silicon macOS as primary development platform |
| D1.6 — Foundational Verification | **Option 1 — ACCEPTED** | Minimal layered CMake/CTest foundation gate |

Upstream facts used below were checked against current upstream documentation on
2027-01-01: SDL3 uses CMake with `find_package(SDL3)` / `SDL3::SDL3` targets and supports
CMake-based macOS, Windows and Linux builds; Luau uses CMake and is MIT-licensed;
C++23 library/compiler support differs across Apple Clang, upstream Clang, GCC and MSVC.
Authoritative references: <https://github.com/libsdl-org/SDL>,
<https://github.com/luau-lang/luau>, and
<https://en.cppreference.com/w/cpp/compiler_support/23>. Exact toolchain floors,
dependency versions and CMake minimums must be validated against the selected dependency
versions in M1 rather than assumed here.

Shared baseline requirements for this decision: `REQ-GR-001` (modern native C++23
engine), `REQ-GR-002` (SDL3/Luau/AGPL-3.0 technology baseline), `REQ-GR-007`
(ROM-independent execution), `REQ-GR-012` (deterministic, capability-scoped, validated
execution boundaries), `REQ-GR-013` (shared semantic authoring/runtime validity), and
`REQ-GR-058`–`REQ-GR-062` (project scope, non-goals and boundary checks). Each
sub-decision lists its additional relevant requirements and ADR dependencies.

---

## D1.1 — Build System

### Decision requested

Select the build-system and configuration approach for the C++23/SDL3/Luau project.

### Relevant baseline requirements and ADR dependencies

- **Requirements:** `REQ-GR-001`, `REQ-GR-002`, `REQ-GR-007`, `REQ-GR-012`,
  `REQ-GR-013`, `REQ-GR-058`–`REQ-GR-062`.
- **ADRs:** `ADR-R4-001` (modern native architecture), `ADR-R4-013`
  (platform/resource boundaries), `ADR-R4-014` (verification architecture),
  `ADR-R5-013` (security and validation boundaries), `ADR-R5-016` (engineering and
  verification conventions).

### Numbered alternatives

1. **CMake with CMakePresets, Ninja/Makefile or IDE generators, and CTest.**
   Use targets, imported targets and `find_package`; integrate SDL3 and Luau through
   their CMake projects; define debug/release and diagnostic presets; register minimal
   tests with CTest.
2. **Meson with Ninja.**
   Use Meson subprojects/wraps or system packages, Meson test integration, and separate
   build directories per configuration.
3. **A project-specific or Bazel/Buck-style build system.**
   Adopt a heavier hermetic build graph and custom toolchain rules for all platforms.

### Recommended option

**Option 1 — CMake with presets and CTest.**

### Rationale

CMake is the native integration path for both accepted dependencies (SDL3 and Luau are
CMake projects), supports C++23 compilation modes and modern target-based dependency
metadata, works with Xcode, Visual Studio, Ninja and Makefile generators, and has mature
preset-based reproducible configuration. CTest provides a lightweight entry point for
M1 build acceptance without selecting a production test framework. This keeps M1
maintainable and reduces integration friction on all reference platforms.

### Significant disadvantages

CMake has verbose syntax and many legacy patterns; generator and preset behavior can
differ across IDEs; dependency integration can accidentally leak third-party warnings or
global flags; CMake cache/toolchain misuse can create non-reproducible local builds.

### Portability implications

CMake supports the primary Apple Silicon macOS environment, Windows x86-64 and Linux
x86-64, including IDE generators. Preset files can encode portable compiler settings
and platform-specific toolchains without embedding OS assumptions in engine code.
Exact minimum CMake version must be set to the highest minimum required by the selected
dependencies and preset schema, not an arbitrary version.

### Maintainability implications

Target-based declarations make dependency direction visible and support simple coarse
targets initially. Presets reduce per-developer command drift. The project must avoid
premature custom CMake modules, per-file source lists that obscure structure, and
global `include_directories`/warning flags that affect third-party code.

### Verification implications

CTest can register minimal build/startup/lifecycle checks for M1. Presets can provide
repeatable configure/build/test commands for local and CI verification. Sanitizer and
warning-as-error configurations can be separate presets. The production verification
harness remains out of scope.

### Dependency and licensing implications

No additional build-system dependency beyond CMake itself and the selected generators.
SDL3 is zlib-licensed and Luau is MIT-licensed; their build artifacts remain subject to
their own license notices. The project is AGPL-3.0; build files must preserve notices
and allow offline builds after authorized dependency acquisition.

### Deferred implementation details

Exact minimum CMake version, preset schema/version, generator choice per platform,
target names, install/export policy, packaging/distribution rules, CI provider and
whether any optional build feature flags are added. M1 validates the minimum version
against SDL3, Luau and the selected C++23 toolchains.

---

## D1.2 — Conventional C++ Project Organization

### Decision requested

Approve the repository and target-organization principles for the accepted logical
architecture before M1 creates any files.

### Relevant baseline requirements and ADR dependencies

- **Requirements:** `REQ-GR-001`, `REQ-GR-007`, `REQ-GR-012`, `REQ-GR-013`,
  `REQ-GR-058`–`REQ-GR-062`.
- **ADRs:** `ADR-R4-001` (engine/simulation boundaries), `ADR-R4-013` (logical module
  and dependency boundaries), `ADR-R4-014` (verification organization),
  `ADR-R5-011` (authoring/runtime shared semantics), `ADR-R5-013` (capability and
  validation boundaries), `ADR-R5-016` (engineering conventions).

### Numbered alternatives

1. **Coarse architecture-aligned targets with internal logical modules.**
   Use a small number of coarse targets aligned to responsibility boundaries (for
   example engine core, platform integration, runtime applications/tools, shared
   authoring/headless tools, verification fixtures), with logical modules inside until
   a real dependency or ownership boundary justifies a separate target. Keep public
   headers limited to deliberate interfaces; keep implementation details private.
2. **Many small per-subsystem libraries/targets.**
   Create separate targets for nearly every logical responsibility immediately.
3. **One monolithic target with folder-only separation.**
   Put all engine, platform, tools, tests and third-party code into one build target
   relying on source-tree conventions.

### Recommended option

**Option 1 — coarse architecture-aligned targets with internal logical modules and
deliberate interface boundaries.**

### Rationale

The accepted logical architecture defines responsibility areas, not final C++ classes
or libraries. Coarse targets enforce the important dependency directions (for example
simulation/core code does not depend on SDL presentation or platform APIs; tools and
runtime share validation semantics) without creating dozens of tiny libraries or
locking in premature APIs. It leaves room for M1 to choose a concrete directory tree
while keeping engine implementation, entry points, platform integration, offline
converter, headless tools, shared authoring services, tests, synthetic fixtures,
documentation and third-party dependencies separated.

### Significant disadvantages

A coarse target can accumulate internal dependency tangles if module discipline is not
reviewed; moving from coarse to finer targets later requires care; "public" versus
"internal" headers need explicit convention to avoid accidental API commitments.

### Portability implications

Core targets must use portable C++23 and avoid OS/presentation dependencies. Platform
integration is confined to a boundary target; headless tools and tests must build and
run without a presentation device. This organization prevents macOS-specific structure
from becoming universal engine architecture and does not mirror the upstream Chrono
Trigger source tree.

### Maintainability implications

Fewer targets mean simpler builds and less boilerplate while preserving dependency
direction checks. Avoid Rust-style crate terminology and excessive fragmentation.
Internal interfaces remain private by default; only stable, justified interfaces are
exposed, and final public APIs remain deferred. Directory and target names can be
settled in M1 and are not frozen by this decision.

### Verification implications

Dependency-direction and boundary checks can inspect coarse targets and includes;
headless test targets can link core without SDL presentation/platform code; synthetic
fixtures can live in a dedicated test/fixture area. M1 acceptance can verify boundaries
without building every future subsystem.

### Dependency and licensing implications

Third-party dependency source/build integration must be isolated from first-party code
(for example a dedicated third-party area or external build targets) so warning policy,
license notices and update ownership are clear. No runtime dependency on nativeshvc
or upstream reconstructed code is permitted.

### Deferred implementation details

Exact directory names and hierarchy, number/names of targets, header include layout,
installation/export targets, whether the offline converter starts as a tool target or
subdirectory, and eventual splitting of a module into a separate target when justified.

---

## D1.3 — Compiler and Diagnostic Baseline

### Decision requested

Select the required compiler support, language-feature posture and diagnostic policy for
modern C++23 development across reference toolchains.

### Relevant baseline requirements and ADR dependencies

- **Requirements:** `REQ-GR-001`, `REQ-GR-002`, `REQ-GR-012`, `REQ-GR-058`–`REQ-GR-062`.
- **ADRs:** `ADR-R4-001` (modern native C++23 architecture), `ADR-R4-014`
  (verification and diagnostics), `ADR-R5-013` (validation boundaries),
  `ADR-R5-016` (engineering conventions).

### Numbered alternatives

1. **Validated C++23 subset with current reference toolchains.**
   Require a portable C++23 subset across Apple Clang (current Xcode on Apple Silicon),
   upstream Clang 19+, GCC 14+ and MSVC 17.14+ (VS2022 current), subject to M1
   validation against SDL3/Luau and the actual features used. No compiler extensions;
   first-party warnings-as-errors with a curated warning set; third-party warnings
   isolated; debug assertions, sanitizer configurations and static analysis available
   as non-release verification configurations.
2. **Bleeding-edge compiler floor.**
   Require only the newest upstream Clang/GCC and latest MSVC (or preview features) to
   use the broadest C++23 library surface.
3. **Broad older-compiler floor with a reduced language subset.**
   Support older Apple Clang/GCC/MSVC versions with conservative C++17/20-style
   limitations despite the C++23 baseline, or permit vendor extensions for convenience.

### Recommended option

**Option 1 — validated C++23 subset with current reference toolchains and strict
first-party diagnostics.**

### Rationale

C++23 feature availability is uneven: GCC 14 covers many core language features but
some library features arrive later (for example `std::mdspan` in GCC 16.1 and
`std::print`/`std::generator` around 14.1); Clang 18/19 cover many features but not
all; MSVC has a different feature schedule across VS2022 updates and later releases;
Apple Clang lags upstream. Requiring the full C++23 library surface on every platform
is unnecessary for M1 and would create arbitrary compiler floors. A validated portable
subset, with exact floors checked against selected dependencies in M1, satisfies the
C++23 baseline without making third-party integration fragile. Warning-as-error for
first-party code catches defects early; isolating third-party warnings avoids breaking
builds on upstream code. Candidate minimums must be revalidated in M1, not frozen by
guesswork here.

### Significant disadvantages

Features unavailable on one reference toolchain must be avoided or abstracted; maintaining
a feature matrix adds documentation overhead; warning policies can create churn if not
curated; sanitizer support differs by platform/compiler; Apple Clang's C++23 gaps may
delay certain standard-library conveniences.

### Portability implications

Disable compiler extensions (`-pedantic-errors` or equivalent `/permissive-` plus
standard conformance where supported) and use fixed-width explicit types where behavior
requires them. Test diagnostics on macOS Apple Silicon, Linux and Windows as feasible.
Do not rely on undefined behavior, implementation-specific layout or unguarded
compiler-specific intrinsics in universal services. MSVC-specific warnings and
Clang/GCC warning names must be mapped per-toolchain rather than applied globally.

### Maintainability implications

A documented warning baseline, debug assertion policy and sanitizer configuration reduce
platform-specific surprises. First-party warnings-as-errors keep quality high; third-party
code is included as external/system or via imported targets to avoid imposing the same
policy. Static analysis is a supplemental diagnostic, not a reason to freeze a single
analyzer or add heavy tooling in M1. Continuous integration expectations should include
the primary development compiler and at least one additional reference compiler where
available; release-quality coverage of all platforms is not an M1 commitment.

### Verification implications

M1 verifies configure/build clean under the selected warnings, verifies debug assertions
behave in debug and disable in release, validates a sanitizer configuration on supported
toolchain(s), and records any compiler-feature limitations. UB prevention and
portability diagnostics are exercised by build configuration, minimal tests and
documented review; sanitizer runs are diagnostic evidence, not a production security
guarantee.

### Dependency and licensing implications

No compiler adds a runtime dependency; toolchain licenses remain the user's platform
toolchain licenses. Third-party headers must be isolated from first-party warning flags
and retain their own license notices. No dependency may require a proprietary compiler
outside the selected platforms.

### Deferred implementation details

Exact minimum compiler versions after M1 validation, exact warning flag catalog per
compiler, static-analysis tool/check set, whether TSan is a routine CI configuration,
MSVC sanitizer support tier, and any language-feature allowlist. Exact CMake compiler
feature checks and CI provider are also deferred.

---

## D1.4 — Dependency Ownership and Acquisition

### Decision requested

Select how SDL3, Luau and any future justified dependencies are owned, versioned and
acquired.

### Relevant baseline requirements and ADR dependencies

- **Requirements:** `REQ-GR-001`, `REQ-GR-002`, `REQ-GR-013`, `REQ-GR-058`–`REQ-GR-062`;
  accepted technology baseline SDL3/Luau/AGPL-3.0.
- **ADRs:** `ADR-R4-011` (conversion/content separation boundaries),
  `ADR-R4-014` (verification/provenance), `ADR-R5-001` (content identity/provenance),
  `ADR-R5-002` (converted content), `ADR-R5-004` (package/capability boundaries),
  `ADR-R5-007` (package and dependency model), `ADR-R5-016` (engineering conventions).

### Numbered alternatives

1. **Project-managed pinned acquisition with reproducible manifests.**
   Pin exact upstream release versions or commits plus content/source integrity hashes
   in a project dependency manifest; acquire from upstream source into a project-managed
   cache or source area during an authorized setup step; build through CMake imported
   targets/subprojects; allow a local offline source override for developers and CI;
   record provenance, license notices and transitive dependency review. Do not
   auto-track branches or silently update.
2. **Git submodules at pinned commits.**
   Track upstream repositories as submodules in the project repository.
3. **System-installed or machine package-manager dependencies.**
   Discover SDL3 and Luau through system package managers/`find_package` without
   project-pinned versions.

### Recommended option

**Option 1 — project-managed pinned acquisition with explicit provenance and offline
build support after acquisition.**

### Rationale

It gives one authoritative, reproducible dependency version per release, preserves
source provenance and license records, works consistently across developer machines and
CI, and supports offline builds once sources are acquired. CMake's FetchContent-style
acquisition with pinned URLs/hashes or an equivalent manifest-backed local source cache
fits the recommended build system; local source overrides preserve offline development.
System dependencies remain a diagnostic/convenience path only when explicitly allowed
to match the project pin, never an uncontrolled substitute. Exact pins are recorded in
M1 after owner selection and authorized acquisition; this brief does not acquire them.

### Significant disadvantages

Dependency source acquisition needs an authorized network/setup step; large source trees
consume cache/disk; maintenance requires deliberate update review; hash/version metadata
must be kept accurate; cross-platform build options for SDL3/Luau must be reviewed to
avoid unnecessary modules.

### Portability implications

Pinned source builds must work on macOS Apple Silicon, Windows x86-64 and Linux x86-64
with supported compilers and no reliance on machine-wide package state. Optional platform
features can be disabled consistently where appropriate without changing accepted
capabilities. Transitive dependency and system-library requirements must be recorded and
checked in M1; they must not introduce hidden platform assumptions into engine code.

### Maintainability implications

A single ownership manifest and license inventory make updates, security review and
audits tractable. Dependency updates are explicit maintenance changes with review and
reproducible verification; no floating branches. Keep the dependency set minimal: only
SDL3 and Luau are accepted initially; additional production dependencies require a
concrete engineering justification and milestone authorization. No nativeshvc or
upstream reconstructed game code may be a runtime dependency.

### Verification implications

M1 verifies configured versions/hashes, a clean build from acquired sources, an offline
rebuild after acquisition, and an integration smoke check for both accepted dependencies
(minimal SDL3 lifecycle and minimal Luau compile/link embedding as justified by M1
scope). Dependency-direction checks ensure third-party code is isolated and no
unauthorized dependency is introduced. No production dependency-acquisition automation
beyond the M1 foundation is required.

### Dependency and licensing implications

SDL3 is zlib-licensed and Luau is MIT-licensed; both are compatible with the project's
AGPL-3.0 license when notices and license texts are preserved. Record exact versions,
source URLs, hashes, license texts and any transitive components. Review transitive
dependencies before adding them; do not bundle ROMs, original assets or upstream
reconstructed code. Updates require license/security review and must remain reproducible.

### Deferred implementation details

Exact SDL3/Luau versions and hashes, acquisition mechanism details (FetchContent vs
external setup script/cache), directory/cache location, minimum CMake version required by
the chosen pins, subset of SDL3 subsystems enabled, Luau library/tool targets used, and
future package-manager integration. No dependency is acquired in R6.

### D1.4 owner-authorized amendment (2027-01-01, M2 bounded refinement)

The owner authorized an amendment to the accepted dependency ownership and acquisition
policy. The mandatory project-managed pinned acquisition policy is replaced by a
**system-first, cached-source reuse, pinned-fallback policy** for SDL3, EnTT and Luau.
The pinned versions (SDL3 3.4.22, EnTT 4.0.0, Luau 0.751), archive URLs, commits and
SHA256 hashes remain unchanged as the reproducibility baseline. No requirement or ADR
is changed, and no new dependency is authorized.

#### D1.4 compatibility correction (2027-01-01, M3 entry procedure)

The owner directed a correction to this amendment: **pin the reproducibility reference,
not the project's compatibility policy.** The pins above remain exact reproducibility
and fallback acquisition references, but they are not automatically minimum compatible
versions or upper bounds. Installed or locally supplied compatible dependencies are
reused when they satisfy the actual engine requirements; the project does not download
an exact reference version solely because an installed compatible version differs.

| Dependency | Reference pin | Compatibility boundary and required capabilities |
|---|---|---|
| SDL3 | 3.4.22 | SDL3 major series 3 at `>= 3.2.0` (first stable SDL3 release; core lifecycle APIs `SDL_Init`, `SDL_Quit`, `SDL_GetError`, version macros). Compatible 3.x minor/patch releases are accepted when the compile/link capability probe succeeds; pre-3.2 releases, SDL2 and SDL4 are rejected. |
| EnTT | 4.0.0 | EnTT major series 4 at `>= 4.0.0`, verified by representation static assertions (32-bit entity, 20-bit index mask `0xFFFFF`, 12-bit version mask `0xFFF`, `0xFFFFFFFF` null sentinel) and registry/entity/component/view capability checks. Other 4.x releases are accepted when those checks succeed; earlier majors and EnTT 5.x are rejected. |
| Luau | 0.751 | Pre-1.0 release numbering is not treated as semantic version compatibility. Any reported/unknown version is accepted only with a supported compiler/VM target pair and successful compile/link checks of the required compiler/VM APIs (`luau_compile`, `luaL_newstate`, `luaL_openlibs`, `luau_load`, `lua_pcall`, `lua_tointeger`, `lua_close`). A CLI-only installation remains insufficient. |

Resolution modes (`AUTO` default, `SYSTEM`, `PINNED`, `OFFLINE`), `CT_ALLOW_DEPENDENCY_
DOWNLOAD`, explicit local source overrides and the verified cache/lock pins are unchanged.
`PINNED` remains the exact-reference mode. Only SDL3 3.4.22, EnTT 4.0.0 and Luau 0.751
were actually compiled and executed in this repository; compatibility with other
releases is established by the documented boundaries and capability probes, not by
broad equivalence claims, and remains unverified until an actual alternate version is
tested. System artifacts are never claimed to be SHA256-verified. The implementation is
in `cmake/DependencyCompatibility.cmake`, `cmake/DependencyProbe.cmake` and
`cmake/Dependencies.cmake`; verification results are recorded in the M3 report.

| Resolution mode (`CT_DEPENDENCY_MODE`) | Behavior |
|---|---|
| `AUTO` (default) | Resolve each dependency independently: compatible installed/package-discoverable dependency, then compatible explicitly supplied local installation or source location, then verified cached project-local source, then verified cached archive, then project-pinned SHA256-verified fallback acquisition. |
| `SYSTEM` | Require compatible installed dependencies. Never download, use cached sources/archives or silently fall back. Fail with the validation reason when incompatible/missing. |
| `PINNED` | Use exact project-pinned revisions from verified cached sources or archives, or acquire missing pins only when `CT_ALLOW_DEPENDENCY_DOWNLOAD` explicitly permits it. Ignore system/local alternatives. |
| `OFFLINE` | Resolve compatible installed or cached dependencies without network acquisition. Fail clearly when unavailable. |

`CT_ALLOW_DEPENDENCY_DOWNLOAD` (default `ON`) is the explicit configure-time permission
control for automatic pinned fallback acquisition in `AUTO`/`PINNED`; setting it `OFF`
with `PINNED` supports an explicitly requested offline pinned rebuild from the verified
cache. `SYSTEM` and `OFFLINE` never invoke download paths regardless of that setting.
The explicit acquisition procedure (`cmake -P cmake/AcquireDependencies.cmake`) remains
available for users who acquire dependencies before configuring.

Installed dependency discovery uses normal CMake package configuration (`find_package`,
package configuration files, `CMAKE_PREFIX_PATH`, package-specific hints, toolchain
files and explicitly supplied local locations). Compatibility is validated for version,
required API/header/target availability, architecture/compile/link capability and
capabilities; expected licenses remain the pinned zlib/MIT licenses recorded in
`third_party/README.md`. System-installed artifacts are not claimed to have SHA256
verification, and a successful build with a different compatible installed version is
not automatically equivalent to the pinned reference configuration. The project never
automatically installs, upgrades or modifies system packages or global configuration.

---

## D1.5 — Reference Platforms and Portability Priorities

### Decision requested

Approve the platform-support policy and staged validation priorities for the native
PC-class engine.

### Relevant baseline requirements and ADR dependencies

- **Requirements:** `REQ-GR-001`, `REQ-GR-002`, `REQ-GR-007`, `REQ-GR-012`,
  `REQ-GR-013`, `REQ-GR-058`–`REQ-GR-062`.
- **ADRs:** `ADR-R4-001` (native architecture), `ADR-R4-009` (logical presentation
  boundary), `ADR-R4-010` (logical audio/presentation boundary), `ADR-R5-015`
  (modern presentation capability/portability).

### Numbered alternatives

1. **Staged three-platform policy:**
   Primary development platform is Apple Silicon macOS. Initial reference platform
   goals are macOS on Apple Silicon, Windows x86-64 and Linux x86-64, with platform
   validation staged rather than promising simultaneous release quality in M1. M1 must
   build and run its foundation and headless checks on the primary macOS environment,
   keep the architecture portable, and establish CI/build validation for the reference
   platforms as environments become available. Release-quality commitments require
   later milestone verification. Other architectures/platforms are future or optional
   targets requiring explicit scope approval.
2. **macOS-only initial target with deferral of other platforms.**
   Develop only for Apple Silicon macOS initially and add other platforms later.
3. **Immediate broad matrix.**
   Commit to simultaneous release-quality support and validation for macOS, Windows,
   Linux, additional architectures (for example ARM64 Linux) and consoles/handhelds in
   early milestones.

### Recommended option

**Option 1 — staged three-platform policy with Apple Silicon macOS as primary
development platform.**

### Rationale

It matches the actual primary development environment while requiring portable design
from M1. Staging avoids pretending M1 is a release-quality multi-platform product and
avoids unnecessary macOS-only architecture. Windows and Linux remain explicit initial
reference goals, so platform-specific assumptions are caught early rather than deferred
indefinitely. A broad console/architecture matrix would add burden before core contracts
exist and is not justified by the baseline.

### Significant disadvantages

Windows/Linux validation may lag behind macOS implementation early; staged availability
of CI runners could delay full reference-platform evidence; maintaining portability
discipline requires deliberate review even when macOS is the only local environment.

### Portability implications

Universal engine services must have no macOS/Cocoa, Windows or Linux OS-specific
assumptions. Platform integration is restricted to a boundary layer using portable
abstractions (SDL3 where appropriate for windowing/input/filesystem/timing/audio
device integration); core simulation, content, persistence and authoring semantics
remain OS-neutral and headless-capable. Use explicit fixed-width integers, defined
endianness handling, portable path/line-ending conventions, predictable filesystem case
handling assumptions, and no platform conditionals in universal logic. macOS-specific
Objective-C++ or Objective-C code, if needed later, stays in the platform adapter.
64-bit little-endian assumptions may be documented for reference platforms but must not
become hidden universal content rules without explicit justification.

### Maintainability implications

A clear platform matrix and adapter boundary simplify future ports; avoid speculative
abstraction layers for unselected platforms. Continuous integration should cover primary
macOS and at least available Linux/Windows targets; missing platform CI must be recorded
as a verification gap, not concealed. Release support claims are tied to tested matrix
entries.

### Verification implications

M1 verifies configure/build/lifecycle on the primary platform and checks that headless
core/tools build without presentation platform dependency. Code-level boundary scans and
platform-independent tests support portability. Additional reference platform checks
are staged as environments are available; M1 does not claim simultaneous release
quality on all three platforms.

### Dependency and licensing implications

SDL3's supported platform matrix aligns with the initial reference targets; confirm
platform backend requirements during M1. No additional platform SDK may become a
universal engine dependency. Console or other platform support would require separate
authorization and licensing/toolchain review.

### Deferred implementation details

Exact CI matrix and runner availability, staging gates for Windows/Linux release
quality, minimum OS versions, architecture-specific optional targets, packaging/install
formats, and platform-specific backend details for presentation/audio later milestones.

---

## D1.6 — Foundational Verification and Build Acceptance

### Decision requested

Select the minimal foundational verification policy for M1 acceptance.

### Relevant baseline requirements and ADR dependencies

- **Requirements:** `REQ-GR-002`, `REQ-GR-007`, `REQ-GR-012`, `REQ-GR-013`,
  `REQ-GR-058`–`REQ-GR-062`.
- **ADRs:** `ADR-R4-014` (verification architecture and evidence discipline),
  `ADR-R5-016` (verification and engineering conventions).

### Numbered alternatives

1. **Minimal layered CMake/CTest foundation gate.**
   Verify configure/build in debug and release under the selected diagnostic policy;
   run minimal lifecycle/start-stop and headless execution smoke checks; verify
   dependency integration smoke checks for SDL3 and Luau; run dependency-direction and
   non-goal boundary checks; register tests through CTest with a small native test entry
   point (not a full test framework); check sanitizer configuration feasibility; and
   document reproducible build/test commands.
2. **Full production verification harness before M1 implementation.**
   Select and build the complete future test framework, deterministic simulation
   harness, fixture runner and layered verification infrastructure before establishing
   project foundations.
3. **Manual build-only check.**
   Require only a successful local compile/run with no automated test registration,
   boundary checks or diagnostic baseline.

### Recommended option

**Option 1 — minimal layered CMake/CTest foundation gate.**

### Rationale

M1 needs objective acceptance checks that establish a sound foundation without
prematurely building a production verification harness. CTest plus a tiny native
test executable is enough to prove test discovery, exit status and headless operation;
the deterministic simulation, content, gameplay and fidelity verification systems
remain for later milestones. Option 1 covers build configurations, diagnostics,
minimal lifecycle, dependency integration, boundaries, sanitizer feasibility and
reproducible instructions. Option 2 violates the bounded M1 scope; Option 3 gives
weak evidence and invites silent platform/dependency drift.

### Significant disadvantages

CTest is a runner/entry point, not a rich test framework; minimal smoke tests cannot
prove simulation or fidelity; sanitizer support varies by platform; early checks may
need revision as later milestones add real contracts; care is needed to avoid turning
"foundation verification" into an ad hoc production harness.

### Portability implications

Build/test commands should work through presets on the primary platform and be
adaptable to Linux/Windows CI. Headless tests must not require a display, audio device
or original content. Sanitizer configurations must be optional/conditional where the
platform toolchain lacks one, with the limitation recorded rather than hidden.
Third-party code is exempt from first-party warnings-as-errors.

### Maintainability implications

Keep M1 checks small, deterministic and documented; do not add production test
frameworks or harness abstractions before milestone requirements justify them. A
single build/check documentation path makes clean-checkout reproduction easy. Any
manual exception must be explicit and reviewable.

### Verification implications

M1 acceptance procedures will cover:

- Configure/build debug and release using the selected build presets.
- First-party warning policy passes; third-party warnings are isolated.
- Minimal executable starts and shuts down cleanly; headless mode starts without
  presentation initialization.
- Minimal dependency integration checks pass (SDL3 lifecycle and Luau embed/compile
  smoke within M1 scope).
- CTest discovers and runs the minimal foundation tests successfully.
- Dependency-direction/non-goal checks reject CT identifiers, SNES maps, upstream
  reconstructed code, nativeshvc, editor and distribution-service dependencies.
- Sanitizer configuration feasibility is checked on a supported toolchain; if a
  sanitizer is unavailable, record the exact gap.
- Reproducible build/test instructions work from a clean checkout after authorized
  dependency acquisition, including an offline rebuild check once dependencies are
  present.

These procedures are conceptual now; actual commands and test files are created only
if M1 is authorized. These checks do not constitute implementation verification, a
security proof or original-game fidelity evidence.

### Dependency and licensing implications

Use the project's build/test entry point and standard/compiler tooling where possible;
do not add a production test framework or verification dependency in M1 without
separate justification. Any test or diagnostic tool must be compatible with the
project license and recorded in the dependency/license inventory.

### Deferred implementation details

Production test framework selection, deterministic simulation/replay harness,
content/fixture schema and simulation fixtures, full CI service, sanitizer matrix
beyond feasibility, code coverage policy, fuzz testing, and release verification gates.
These belong to later milestones and the accepted verification strategy.

---

## Summary of recorded selections

| Sub-decision | Recommended option | Owner decision | Topic |
|---|---|---|---|
| D1.1 | 1 | **Option 1 — ACCEPTED** | CMake with CMakePresets and CTest |
| D1.2 | 1 | **Option 1 — ACCEPTED** | Coarse architecture-aligned targets with internal logical modules |
| D1.3 | 1 | **Option 1 — ACCEPTED** | Validated portable C++23 subset with current reference toolchains and strict first-party diagnostics |
| D1.4 | 1 | **Option 1 — ACCEPTED** | Project-managed pinned dependency acquisition with provenance and offline rebuild after acquisition |
| D1.5 | 1 | **Option 1 — ACCEPTED** | Staged three-platform policy with Apple Silicon macOS as primary development platform |
| D1.6 | 1 | **Option 1 — ACCEPTED** | Minimal layered CMake/CTest foundation gate |

The owner selections are recorded and accepted. R6-DEC-002 was accepted on 2027-01-01;
M1 is authorized within the scope recorded in [R6-M1-authorization.md](R6-M1-authorization.md).
M2–M13 remain unauthorized. EnTT is an explicitly owner-authorized production
dependency added through baseline change control; the D1.4 policy covers SDL3, EnTT
and Luau. On 2027-01-01 the owner authorized the D1.4 amendment recorded in the D1.4
section: system-first, cached-source reuse, pinned-fallback dependency resolution with
`CT_DEPENDENCY_MODE` (`AUTO` default, `SYSTEM`, `PINNED`, `OFFLINE`). The original
Option 1 record above is retained as history; the amendment changes the dependency
acquisition convention without changing the frozen requirements baseline or ADRs. The
D1.4 compatibility correction recorded above further separates reference pins from
compatibility validation without changing pins, modes, requirements or ADRs.
