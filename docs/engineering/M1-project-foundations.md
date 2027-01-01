# M1 — Project Foundations Foundation Report

**Status:** M1 IMPLEMENTED — VERIFICATION EVIDENCE RECORDED
**Authorization:** R6-DEC-002 — M1 Implementation Authorization (2027-01-01)
**Accepted baseline:** `GR-REQ-BASELINE-01` — ACCEPTED — FROZEN
**Starting revision:** `9c2252c4d0d9cf85da244719abc6f24ccad2bda9` (branch `main`)
**Scope:** M1 only. M2–M13, R7, converter/editor work, original-game execution and
further research remain unauthorized.

> **Post-acceptance namespace amendment:** The owner later authorized renaming the
> canonical C++ namespace from `gorgon` to `ct` (M1 originally used `gorgon` at commit
> `8fef7150b9e60acf319b38e1e10c749acce46669`). Current code and C++ namespace references
> in this document use `ct`. CMake target names and aliases (`gorgon::core`,
> `gorgon::platform_sdl`), the `gorgon` executable, project macros, repository/project
> names and the recorded M1 results are unchanged.

This report records observed M1 results. It does not claim original-game fidelity,
production verification, deterministic simulation or cross-platform support that was
not actually configured, compiled, executed or tested.

## 1. M1 acceptance disposition

**PASS** on the verified primary reference platform (Apple Silicon macOS).

All ten M1 acceptance criteria in `docs/research/R6-M1-authorization.md` §8 and the
supplemental EnTT integration requirements are satisfied by observed results recorded
below. Windows x86-64 and Linux x86-64 remain unverified, as expected under the accepted
staged three-platform policy D1.5; they are not M1 failures and do not block M2, but
must be verified in later work before support is claimed. No foundation-blocking defect
remains. Final owner acceptance of this closure report is required before M2.

## 2. Implemented deliverables

- Target-based CMake build with CMakePresets (`dev-debug`, `dev-release`, `dev-asan`)
  and CTest registration.
- Coarse architecture-aligned targets: dependency-free `gorgon::core`, SDL3-isolating
  `gorgon::platform_sdl`, and minimal `gorgon` executable.
- Project-managed pinned acquisition for SDL3 3.4.22, EnTT 4.0.0 and Luau 0.751 with
  SHA256 verification, provenance documentation, retained license notices and offline
  rebuild support.
- Controlled SDL3 lifecycle startup/shutdown boundary and headless-capable executable
  with `--headless`, `--help` and unknown-option error handling.
- Foundational `Status`/`Diagnostic` error reporting and `GORGON_ASSERT` debug
  assertion policy.
- Strict first-party C++23 diagnostics isolated from third-party builds and
  first-party ASan/UBSan preset.
- Minimal CTest-registered integration tests for core status, SDL3 lifecycle, EnTT
  registry/entity/component operations, Luau compile/VM execution, app headless mode
  and dependency-direction/non-goal boundary checks.
- Reproducible build instructions (`README.md`), dependency documentation
  (`third_party/README.md`) and upstream license texts (`third_party/licenses/`).

No excluded M2–M13 feature, placeholder subsystem, production ECS architecture, schema,
renderer/audio engine, final Luau API interface, converter, editor or original-game
content was created.

## 3. Repository and build-target organization

| Target | Type | Sources | Linking / boundary | Output |
|---|---|---|---|---|
| `gorgon::core` (`gorgon_core`) | static library | `engine/src/status.cpp`, public headers under `engine/include/gorgon/core` | No platform or third-party links; configure-time assertion enforces empty `LINK_LIBRARIES` | `build/<preset>/lib/libgorgon_core.a` |
| `gorgon::platform_sdl` (`gorgon_platform_sdl`) | static library | `platform/src/sdl_lifecycle.cpp`, public header `gorgon/platform/sdl_lifecycle.hpp` | Public `gorgon::core`, private `SDL3::SDL3`; SDL3 include is private to implementation | `build/<preset>/lib/libgorgon_platform_sdl.a` |
| `gorgon` | executable | `app/main.cpp` | Links `gorgon::platform_sdl` and `gorgon::core`; does not include SDL3/EnTT/Luau headers | `build/<preset>/bin/gorgon` |
| `gorgon_m1_test_core` | test executable | `tests/test_core.cpp` | `gorgon::core` | `build/<preset>/bin/` |
| `gorgon_m1_test_sdl3` | test executable | `tests/test_sdl3.cpp` | `gorgon::platform_sdl`, `SDL3::SDL3` | `build/<preset>/bin/` |
| `gorgon_m1_test_entt` | test executable | `tests/test_entt.cpp` | `EnTT::EnTT` | `build/<preset>/bin/` |
| `gorgon_m1_test_luau` | test executable | `tests/test_luau.cpp` | `Luau.Compiler`, `Luau.VM` | `build/<preset>/bin/` |

`tests/boundary_checks.cmake` runs as CTest test `gorgon_m1_boundary_checks`. It rejects
forbidden non-goal tokens (`nativeshvc`, `libretro`, `snes`, `wram`, `vram`, `oam`,
`spc700`, `chrono`, `emulator`, `editor`, `steamworks`, `steam_api`, `itchio`, `gog`) in
first-party sources and project CMake files, forbids
platform/third-party includes in core, EnTT/Luau includes in platform, and dependency
includes in app. A configure-time guard prevents `gorgon_core` from acquiring links.

Third-party sources are integrated only through upstream CMake targets from
`.deps/src/{sdl3,entt,luau}` and are not modified. SDL3 is built as a static library;
upstream tests, install, CLI and docs options are disabled. Generated build outputs live
under `build/`, and acquired sources/archives under `.deps/`; both are git-ignored.

## 4. Dependency inventory

| Dependency | Version / pinned revision | Source archive | SHA256 (verified) | License | Upstream CMake target | Integration result |
|---|---|---|---|---|---|---|
| SDL3 | 3.4.22, commit `4efb4a0d95e8187a77f2574d197e6843e483c5bf` | <https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22.tar.gz> | `60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427` | zlib | `SDL3::SDL3` (static) | Configured, compiled, linked; lifecycle test and app passed |
| EnTT | 4.0.0, commit `85c6bba014049b5de8fad49d25424df2f1f6a8c1` | <https://github.com/skypjack/entt/archive/85c6bba014049b5de8fad49d25424df2f1f6a8c1.tar.gz> | `1160aaa50e9f28dc0e250079d6bc507e1566a9ee6db5f4f968a29d357ef17a00` | MIT | `EnTT::EnTT` | Configured; header-only integration test passed |
| Luau | 0.751, commit `658989e5a686c2983fc47bbf28c20a4733aef232` | <https://github.com/luau-lang/luau/archive/658989e5a686c2983fc47bbf28c20a4733aef232.tar.gz> | `0a57088d6fae0e1cad01fc7de6f8dfc0dafbeece10253c240549afeedfbea1f1` | MIT | `Luau.Compiler`, `Luau.VM` | Configured, compiled, linked; compile/load/run test returned 42 |

Acquisition method: `cmake -P cmake/AcquireDependencies.cmake` reads
`cmake/Dependencies.lock.cmake`, downloads archives into `.deps/archives/` only when
absent, verifies each SHA256, and safely extracts one top-level directory into
`.deps/src/<name>`. Re-running after acquisition was observed to verify and report all
three already acquired. Actual archive hashes matched the manifest values above.
Licenses compatible with AGPL-3.0; exact upstream texts are retained in
`third_party/licenses/`. SHA256 pins are recorded in `cmake/Dependencies.lock.cmake`;
provenance and update procedures are documented in `third_party/README.md`.

## 5. M1-local engineering decisions

- **Targets and layout:** `engine/`, `platform/`, `app/`, `tests/`, `cmake/`,
  `third_party/` only; no speculative subsystem directories or public APIs. Names are
  M1-local: `gorgon::core`, `gorgon::platform_sdl`, `gorgon`.
- **Presets/output:** Ninja generator with `dev-debug`, `dev-release`, `dev-asan`
  presets; per-preset binary directory `build/<preset>`, binaries in `bin/`, libraries
  in `lib/`; compile commands exported. No global compiler flags, include paths or
  definitions are set.
- **Diagnostics:** first-party targets explicitly request C++23 without extensions
  (`CXX_STANDARD 23`, `CXX_STANDARD_REQUIRED ON`, `CXX_EXTENSIONS OFF`). Apple Clang
  uses `-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror`;
  MSVC branch is defined (`/W4 /permissive- /utf-8 /WX`) but unverified. Warnings and
  sanitizers are applied privately to first-party targets only.
- **Sanitizers:** `dev-asan` enables ASan+UBSan on first-party targets with
  `-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all`;
  MSVC branch uses `/fsanitize=address` (unverified). Third-party code is not compiled
  with these flags.
- **Error/assertion conventions:** `ct::core::Status` carries one `Diagnostic`
  (`category`, `code`, `message`) on error and none on success; `GORGON_ASSERT` wraps
  `<cassert>`. This is a minimal M1 foundation, not a final error/API contract.
- **Startup/shutdown:** `ct::platform::SdlLifecycle` owns SDL initialize/quit,
  refuses duplicate initialize with `platform.already_initialized`, propagates
  `SDL_GetError()` as `platform.sdl_init_failed`, shuts down idempotently and in its
  destructor. App handles options, initializes lifecycle, reports readiness, shuts down.
- **Headless default:** the executable has no windowed path in M1; headless behavior is
  default and can be requested explicitly with `--headless`. `--help`/`-h` exit 0;
  unknown arguments exit 2.
- **Dependency integration policy:** static SDL3, upstream targets only, upstream
  tests/install/CLI disabled, explicit acquisition step, local `.deps` cache, no
  fetching during configure.
- **Tests:** plain executable smoke tests with exit-code failures, registered with
  CTest; no third-party test framework added. Boundary/non-goal constraints are checked
  by a CMake script test and configure-time core-link assertion.

## 6. Requirements and ADR coverage

As mapped in the accepted M1 authorization §4–§5:

- `REQ-GR-001` (modern native C++23 foundation) and `REQ-GR-002`
  (C++23/SDL3/EnTT/Luau/AGPL-3.0 baseline): exercised by first-party C++23 targets,
  dependency integration smoke tests, license notices and project license.
- `REQ-GR-007` (ROM-independent execution boundary): M1 build/execution/tests use no
  ROM or original-game content; boundary scan excludes non-goal tokens.
- `REQ-GR-012` (deterministic, capability-scoped, validated execution boundary
  foundation only): only the dependency/interface boundary foundation is present; no
  simulation or security system implementation is claimed.
- `REQ-GR-013` (shared semantic authoring/runtime organization boundary): coarse
  engine/platform/app separation provides the foundation only.
- `REQ-GR-058`–`REQ-GR-062` (scope, non-goal and boundary checks): boundary checks,
  excluded-scope structure and no original-game/converter/editor dependencies.

ADRs exercised at foundation level only: `ADR-R4-001`, `ADR-R4-009`, `ADR-R4-010`,
`ADR-R4-011`, `ADR-R4-013`, `ADR-R4-014`, `ADR-R5-013`. No ADR or baseline requirement
is claimed implemented beyond M1 scope; EnTT is a bounded implementation facility, not
a governing architecture, and no raw EnTT handle is treated as content/save/Luau
identity or persisted layout.

## 7. Build and execution instructions

```sh
cmake -P cmake/AcquireDependencies.cmake
cmake --preset dev-debug
cmake --build --preset dev-debug
ctest --preset dev-debug
./build/dev-debug/bin/gorgon --headless
./build/dev-debug/bin/gorgon --help
```

Repeat the configure/build/test commands with `dev-release` or `dev-asan` for those
presets. The build requires Ninja and CMake >= 3.28; acquisition requires network access
only on first run. Detailed requirements and instructions are in `README.md`.

## 8. Actual configuration and compilation results

Observed toolchain and environment:

| Item | Observed value |
|---|---|
| Host platform | macOS 27.3 (build 26C62), arm64 (Apple Silicon) |
| Compiler | Apple clang version 21.0.0 (clang-2100.5.3.3) |
| C++ standard library | Apple libc++ `_LIBCPP_VERSION` 220106; `__cplusplus` 202302L |
| SDK | MacOSX SDK 27.3 at `/Applications/Xcode.app/Contents/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk` |
| CMake | 4.5.2 |
| Build generator | Ninja 1.13.2 |
| Presets | `dev-debug`, `dev-release`, `dev-asan` |

Results:

| Preset | Configure | Build | CTest | Notes |
|---|---|---|---|---|
| `dev-debug` | PASS | PASS (330 build steps) | PASS 6/6 | `-Werror`, C++23 first-party flags present on all 7 first-party translation units |
| `dev-release` | PASS | PASS (330 build steps) | PASS 6/6 | Clean configure/build/test performed offline (see §11) |
| `dev-asan` | PASS | PASS (330 build steps) | PASS 6/6 | ASan+UBSan on all 7 first-party translation units; third-party `-fsanitize` count 0 |

Failed configurations: none. Failed builds: none. First-party compiler diagnostics:
clean (no first-party warnings or errors; `-Werror` enforced). Compile-command
inspection confirmed 7 first-party entries in each preset with `-std=c++23` and
`-Werror`; 436 third-party entries have no `-Werror` (warning policies separated).
No compiler warnings were present in the captured debug/release build logs.

An initial CTest run failed `gorgon_m1_boundary_checks` because its file scan matched
the project header name `sdl_lifecycle.hpp` as an SDL dependency include and its
recursive CMake glob included `.deps/src/sdl3/CMakeLists.txt`. The boundary script was
corrected to match dependency include paths and restrict build-file scanning to project
CMake files; the final repeated suites passed everywhere as recorded above. No
first-party or third-party build failure occurred.

## 9. Actual startup and shutdown results

Direct execution of the debug and release `gorgon` binaries was observed:

| Command | Observed output | Exit status |
|---|---|---|
| `./build/dev-debug/bin/gorgon` | `gorgon: foundation ready (headless default)` | 0 |
| `./build/dev-debug/bin/gorgon --headless` | `gorgon: foundation ready (headless)` | 0 |
| `./build/dev-release/bin/gorgon --headless` | `gorgon: foundation ready (headless)` | 0 |
| `./build/dev-debug/bin/gorgon --help` | `Usage: gorgon [--headless] [--help]` | 0 |
| `./build/dev-debug/bin/gorgon --invalid-option` | `gorgon: unknown option: --invalid-option` and usage on stderr | 2 |

The executable initialized SDL3 (`SDL_Init(0)`) without a window or display and shut
down cleanly via `SdlLifecycle::shutdown()`/destructor. The SDL3 lifecycle test also
verified duplicate-initialize refusal (`refused` category), explicit shutdown, and
re-initialization after shutdown.

## 10. Dependency integration-test results

- **SDL3 (`gorgon_m1_sdl3_lifecycle`):** compiled against SDL3 headers with
  `SDL_MAJOR_VERSION == 3` static assertion; lifecycle initialize/shutdown and re-init
  checks passed. No window or renderer/audio engine was created.
- **EnTT (`gorgon_m1_entt_integration`):** tested registry construction, entity
  creation, `valid()` before destruction, `emplace<int>`, `get<int>`, component mutation,
  and `valid()` false after `destroy()`. Passed. This establishes dependency
  integration only, not ECS architecture, determinism or semantic persistence.
- **Luau (`gorgon_m1_luau_integration`):** compiled source `return 40 + 2` with
  `luau_compile`, created a `luaL_newstate` VM, loaded bytecode with `luau_load`,
  called with `lua_pcall` and verified result 42. Passed. No gameplay/Luau API or
  ECS interface was added.

## 11. CTest, diagnostic and sanitizer results

Final CTest results for each preset:

| Preset | Total | Passed | Failed | Skipped | Blocked |
|---|---:|---:|---:|---:|---:|
| `dev-debug` | 6 | 6 | 0 | 0 | 0 |
| `dev-release` | 6 | 6 | 0 | 0 | 0 |
| `dev-asan` | 6 | 6 | 0 | 0 | 0 |

Test names: `gorgon_m1_core_status`, `gorgon_m1_sdl3_lifecycle`,
`gorgon_m1_entt_integration`, `gorgon_m1_luau_integration`,
`gorgon_m1_app_headless` (requires regex `foundation ready`),
`gorgon_m1_boundary_checks`.

Sanitizer configuration feasibility: supported and verified on Apple Clang. The
`dev-asan` preset compiled all first-party targets with ASan+UBSan and
`-fno-sanitize-recover=all`; all 6 tests passed with no sanitizer diagnostics. Only
first-party targets receive sanitizer flags. Separate MSan/TSan/LSan presets were not
added or verified. Boundary checks passed in every preset, confirming no forbidden
non-goal tokens, dependency-direction violations or core dependency links.

## 12. Offline rebuild verification results

Procedure actually executed after acquisition:

1. Temporarily moved `.deps/archives` to `.deps/archives.hidden` so archives could not
   be read by the build.
2. Removed `build/dev-release`.
3. Configured, built and tested `dev-release` with `http_proxy`, `https_proxy` and
   `ALL_PROXY` set to unreachable `http://127.0.0.1:9`.
4. Restored `.deps/archives`.

Observed: configure PASS (14.4 s), build PASS (330 steps), CTest PASS 6/6. Therefore
after acquisition, a fresh clean build directory works solely from `.deps/src/` without
network acquisition and without the downloaded archives. Required local dependency
state: `.deps/src/sdl3`, `.deps/src/entt`, `.deps/src/luau`. Re-running
`cmake -P cmake/AcquireDependencies.cmake` is idempotent and verifies hashes.

## 13. Platform verification matrix

| Platform | Configured | Compiled | Executed | Tested | Status / basis |
|---|---|---|---|---|---|
| macOS 27.3 on Apple Silicon (arm64) | Yes | Yes | Yes | Yes | Verified primary platform for debug, release and ASan/UBSan presets |
| Windows x86-64 | No | No | No | No | Planned reference platform; not verified. MSVC branches exist in CMake but are unexecuted. |
| Linux x86-64 | No | No | No | No | Planned reference platform; not verified. No Linux toolchain/SDL backend build or test was run. |
| macOS Intel (x86-64) | No | No | No | No | Not in the accepted initial reference platform set; unverified and not claimed. |
| Other platforms/architectures/cross-builds | No | No | No | No | Outside current M1 scope; unverified and not claimed. |

Portable-looking source and preprocessor branches do not establish Windows or Linux
support. No claim of support is made for platforms not actually configured, compiled
and tested.

## 14. Research-integrity regression results

Re-run after M1 documentation and implementation changes:

- Research-integrity validator: **605 checks executed, 605 passed, 0 failed, 0 skipped,
  0 blocked** (`python3 verification/research-integrity/validate_research.py`).
- Research-integrity regression tests: **121 tests ran, OK**
  (`python3 -m unittest discover -s verification/research-integrity -p 'test_*.py'`).
- ROM synthetic tests: **34 tests ran, OK**
  (`python3 -m unittest discover -s verification/rom -p 'test_romlib.py'`).
- Whitespace validation: `git diff --check` clean (exit 0).

Narrow validator/test updates were made solely to reflect the owner-authorized
R6-DEC-002 acceptance and EnTT addition through baseline change control. Research
integrity validation is distinct from M1 production implementation verification and
original-game fidelity verification.

## 15. Outstanding limitations and risks

- **Unverified secondary platforms:** Windows x86-64 and Linux x86-64 have not been
  configured, compiled or tested. MSVC diagnostic/sanitizer branches and non-Apple SDL3
  build options are unverified. Plan a staged platform-validation milestone before
  claiming support.
- **Sanitizer coverage:** only ASan+UBSan on Apple Clang was exercised. MSan/TSan/LSan
  and MSVC ASan are unverified; Apple SDK/runtime sanitizer behavior may differ from
  other platforms.
- **No CI or production verification harness:** M1 has local presets and six minimal
  smoke/boundary tests only, as intended. There is no automated multi-platform CI,
  packaging, install flow or coverage gate.
- **Foundation interfaces are provisional:** `Status`, `Diagnostic`, `GORGON_ASSERT`
  and `SdlLifecycle` are minimal M1 conventions, not final public APIs.
- **No simulation/fidelity/security claims:** EnTT and Luau smoke tests establish
  compile/link/basic runtime integration only. Determinism, semantic identity, save
  format stability, sandboxing, budget enforcement, content validation, rendering,
  audio and Chrono Trigger fidelity are not implemented or verified in M1.
- **Dependency maintenance:** SDL3, EnTT and Luau versions are pinned and static;
  updates require the documented provenance/hash/license procedure and re-verification.
- **Upstream build scope:** SDL3/Luau/EnTT are built with upstream options and
  third-party warning policy isolated; future toolchains or updates may reveal new
  compatibility issues.

## 16. Deviations from authorized scope

None. All work stayed within M1 and the accepted D1.1–D1.6/R6-DEC-002 scope, including
bounded EnTT dependency integration without ECS actor systems or final component
hierarchies. Research-integrity tooling changes were limited to recording R6-DEC-002
and EnTT acceptance. No push, history rewrite, M2 work, R7 activity, original-game
execution, converter execution, ROM acquisition, captures or additional production
dependencies occurred.

## 17. M2 readiness assessment

The verified primary platform now has a working, clean, reproducible C++23 foundation
with pinned dependencies, strict first-party diagnostics, sanitizer feasibility,
headless startup/shutdown, dependency smoke tests, boundary checks and offline rebuild
proof. This provides a reliable engineering foundation for M2 consideration on the
verified platform. M2 is **not authorized** and was not started; later milestone work
must include staged Windows/Linux verification before claiming those platforms, and
must preserve the accepted EnTT architectural and semantic boundaries.
