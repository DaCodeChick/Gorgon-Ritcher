# Third-Party Dependencies

Gorgon Ritcher has three owner-authorized production dependencies. The pinned versions
remain the reproducibility baseline and fallback acquisition references. Dependency
resolution uses the owner-authorized **system-first, cached-source reuse, pinned-fallback**
policy recorded in `docs/research/R6-implementation-entry-decisions.md` (R6-DEC-001 D1.4
amendment and compatibility correction, 2027-01-01) and `docs/research/R6-baseline-freeze.md`.
No dependency was added or version-bumped by those amendments. **Pin the reproducibility
reference, not the compatibility policy:** compatible installed or local versions are
reused when they satisfy the engine's actual API, target and representation requirements;
exact pins are mandatory only in `PINNED` mode.

| Dependency | Version | Pinned revision | Source | License | Purpose |
|---|---|---|---|---|---|
| SDL3 | 3.4.22 | `4efb4a0d95e8187a77f2574d197e6843e483c5bf` | <https://github.com/libsdl-org/SDL/releases/tag/release-3.4.22> | zlib | Platform and multimedia lifecycle boundary |
| EnTT | 4.0.0 | `85c6bba014049b5de8fad49d25424df2f1f6a8c1` | <https://github.com/skypjack/entt/releases/tag/v4.0.0> | MIT | Bounded entity-oriented implementation facility; private to the simulation target implementation |
| Luau | 0.751 | `658989e5a686c2983fc47bbf28c20a4733aef232` | <https://github.com/luau-lang/luau/releases/tag/0.751> | MIT | Sandboxed scripting VM and compiler integration |

## Pins, resolution modes and provenance

`cmake/Dependencies.lock.cmake` is the single source of truth for pinned versions,
commit identities, archive URLs and SHA256 hashes. `ct_dependency_*` helpers in
`cmake/DependencyCache.cmake` manage the project-local cache and
`cmake/DependencyProbe.cmake` validates installed package candidates.

`CT_DEPENDENCY_MODE` selects resolution behavior independently for each dependency:

| Mode | Behavior |
|---|---|
| `AUTO` (default) | Compatible installed dependency through normal CMake package discovery, or compatible explicitly supplied local installation; then compatible explicit local source (`CT_<NAME>_SOURCE_DIR`); then verified cached project-local source; then verified cached archive; then project-pinned SHA256-verified fallback acquisition. |
| `SYSTEM` | Require compatible installed dependencies. Never download, use cached pinned sources/archives or silently fall back. Fail clearly with the validation reason. |
| `PINNED` | Use exact project-pinned revisions from verified cached sources or archives. Ignore system/local alternatives. Missing pins are acquired only when `CT_ALLOW_DEPENDENCY_DOWNLOAD=ON` permits it. |
| `OFFLINE` | Resolve compatible installed, explicitly supplied local or cached dependencies without network acquisition. Fail clearly when unavailable. |

`CT_ALLOW_DEPENDENCY_DOWNLOAD` (default `ON`) is the configure-time permission control for
automatic pinned fallback acquisition in `AUTO` and `PINNED`. `SYSTEM` and `OFFLINE`
never invoke network acquisition regardless of this setting. An explicitly requested
offline pinned rebuild is configured with:

```sh
cmake -S . -B build/pinned-offline -G Ninja \
  -DCT_DEPENDENCY_MODE=PINNED -DCT_ALLOW_DEPENDENCY_DOWNLOAD=OFF
```

This requires verified cached sources or archives (or the explicit acquisition step
below while archives are available locally). Automatic fallback acquisition is reported
with a status message stating the dependency, pinned version and source URL.

### Installed dependency discovery and compatibility validation

Standard CMake package discovery is used: `find_package()` configuration packages,
package configuration files, `CMAKE_PREFIX_PATH`, package-specific hints such as
`SDL3_DIR`, `EnTT_DIR` and `Luau_DIR` (or `unofficial-luau_DIR`), package root variables,
toolchain files and explicitly supplied local prefixes. No package-manager-specific
installation directory is hardcoded. The project never installs, upgrades or modifies
packages, requests elevation or edits global CMake configuration.

Reference pins are reproducibility and offline fallback references, not automatically
minimum compatible versions. Compatibility is established from actual required APIs,
targets, entity-representation guarantees and compile/link/execution verification:

| Dependency | Reference pin | Compatibility boundary | Required capability checks |
|---|---|---|---|
| SDL3 | 3.4.22 | SDL3 major series 3 at `>= 3.2.0` (first stable SDL3 release); pre-3.2, SDL2 and SDL4 rejected | Exports `SDL3::SDL3` (or `-shared`/`-static`); C++23 compile/link check against `<SDL3/SDL.h>` with `SDL_VERSION_ATLEAST(3, 2, 0)` and calls to `SDL_GetError()`, `SDL_Init(0)`, `SDL_Quit()`; M1 lifecycle test executes initialization/shutdown |
| EnTT | 4.0.0 | EnTT major series 4 at `>= 4.0.0`; earlier majors and EnTT 5.x rejected | Exports `EnTT::EnTT`; compile check asserts 32-bit `entt::entity`, index mask `0xFFFFF`, version mask `0xFFF`, `0xFFFFFFFF` null sentinel; registry create/valid/emplace/get/view/destroy capability check; M2 entity tests execute lifecycle/snapshot behavior |
| Luau | 0.751 | No conventional semantic-version range and no exact `0.751` gate (pre-1.0 release numbering is independent) | Exports `Luau::Compiler` + `Luau::VM`, `Luau.Compiler` + `Luau.VM`, `Luau::Luau`, or `unofficial::luau::Luau.Compiler` + `unofficial::luau::Luau.VM`; C++23 compile/link check using `<luacode.h>`, `<lua.h>`, `<lualib.h>` and `luau_compile`, `luaL_newstate`, `luaL_openlibs`, `luau_load`, `lua_pcall`, `lua_tointeger`, `lua_close`; M1 integration test compiles/loads/executes a script |

An installed package is accepted only after validation in an isolated probe scope using
these checks; missing build/development headers or libraries still fail. Package version
metadata for SDL3 and EnTT is required and checked against the boundary; Luau version
metadata is reported when supplied and is not required. The compile/link checks also
reject incompatible architectures or broken link interfaces. Expected upstream licenses
are the documented zlib (SDL3) and MIT (EnTT, Luau) licenses; automatic package-manager
license auditing is not performed, so an installed package must be the corresponding
upstream project with an acceptable license.

**Verified versions and unverified assumptions:** only the reference pins (SDL3 3.4.22,
EnTT 4.0.0, Luau 0.751) have been actually compiled and executed in this repository.
Compatibility boundaries are policy decisions backed by API/representation probes and
documented upstream compatibility expectations; they are not a claim that other releases
are fully equivalent or verified. SDL3 follows a backward-compatible 3.x API/ABI policy;
EnTT requires a 4.x release preserving the verified entity representation; Luau is
accepted only under the capability checks above. Known incompatible inputs include
SDL3 `< 3.2.0`, SDL2, SDL4, EnTT `< 4.0.0`, EnTT `5.x`, CLI-only Luau installations and
packages lacking the required APIs/targets. Other versions remain unverified until an
actual alternate release is tested.

Explicit local source overrides (`CT_SDL3_SOURCE_DIR`, `CT_ENTT_SOURCE_DIR`,
`CT_LUAU_SOURCE_DIR`) are accepted only in `AUTO` and `OFFLINE`, are not SHA256-verified
against the project pin, and report `exact_pin=no`. SDL3 and EnTT source versions are
read from their version headers and checked against the same compatibility boundaries and
API/representation probes; the Luau upstream tree does not report a version, so it is
reported as an explicit source tree and its compiler/VM API and link compatibility are
validated by the M1 integration test build.

### Cache layout and verification

Local layout (git-ignored; never commit):

- `.deps/archives/` — verified downloaded archives, named by dependency and version.
- `.deps/src/sdl3/`, `.deps/src/entt/`, `.deps/src/luau/` — extracted pinned sources.
- `.deps/verified/<name>.stamp` — records the pinned version and verified archive
  SHA256 for a successfully extracted source tree. A stamp verifies the archive hash
  and extraction, not a cryptographic hash of the mutable source tree.
- `.deps/staging/` — temporary extraction directory removed after each acquisition.
- `build/<preset>/` — generated build outputs and third-party build artifacts.

Resolution reports for each dependency print: name, actual selected version, method,
location, available provenance information (including pin URL/SHA256 for pinned
artifacts or package configuration provenance for installed packages), selected CMake
target, and whether the exact project pin was used. System-installed packages are never
reported as SHA256-verified.

Minimal imported interface targets normalize the link interface without wrapper
libraries: `ct_dependency_sdl3`, `ct_dependency_entt` and `ct_dependency_luau`.
Pinned SDL3 and Luau sources build through their upstream CMake targets (`SDL3::SDL3`,
`Luau.Compiler`, `Luau.VM`); pinned EnTT is used as a header-only interface from its
extracted `src/` directory. Upstream sources are not modified or forked.

## Explicit acquisition and offline builds

Users who prefer to acquire dependencies before configuring can run the existing
explicit procedure from the repository root:

```sh
cmake -P cmake/AcquireDependencies.cmake
```

It downloads missing pinned archives, verifies each SHA256 hash, reuses verified cached
archives or sources, extracts under `.deps/src/`, and writes the verification stamps.
Add `-DCT_ALLOW_DEPENDENCY_DOWNLOAD=OFF` to verify/reuse the existing cache without
network acquisition. After pinned sources are verified, a clean build directory can be
configured with `CT_DEPENDENCY_MODE=PINNED -DCT_ALLOW_DEPENDENCY_DOWNLOAD=OFF` (or
`OFFLINE`) without network access.

## License notices

Applicable upstream license texts are retained under `third_party/licenses/`:

- `SDL3-LICENSE.txt` — zlib license.
- EnTT-LICENSE.txt — MIT license.
- Luau-LICENSE.txt — MIT license.

These licenses are compatible with the project's AGPL-3.0 license. Keep the notices
with distributions that include the corresponding dependency. Document any additional
transitive dependency and license review before adding or updating a dependency.

## Update procedure

1. Obtain owner authorization for the dependency addition or update where required by
   the baseline change-control policy.
2. Select a stable upstream release or exact commit; never track a moving branch.
3. Verify the commit identity/tag, license and CMake target compatibility.
4. Download the source archive, verify its SHA256 independently, and update
   `cmake/Dependencies.lock.cmake` with version, commit, URL and hash.
5. Update `third_party/licenses/` if the upstream license text changed.
6. Run the documented clean acquisition, debug/release/sanitizer builds, CTest,
   boundary checks, dependency-mode checks and offline rebuild verification; record the
   results.
7. Commit the manifest, license/documentation changes and any required code changes.

Do not commit downloaded dependency sources, archives, build artifacts or local
generated files. Do not treat system-installed packages as equivalent to the pinned
reference configuration; use the selected `CT_DEPENDENCY_MODE` and report provenance.
