# Third-Party Dependencies

Gorgon Ritcher has three owner-authorized production dependencies. The pinned versions
remain the reproducibility baseline. Dependency resolution uses the owner-authorized
**system-first, cached-source reuse, pinned-fallback** policy recorded in
`docs/research/R6-implementation-entry-decisions.md` (R6-DEC-001 D1.4 amendment,
2027-01-01) and `docs/research/R6-baseline-freeze.md`. No dependency was added or
version-bumped by that amendment.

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

An installed package is accepted only after validation in an isolated probe scope:

- **SDL3:** package reports a version in the compatible series `3.4.x` with version
  `>= 3.4.22` (and `< 3.5`), exports `SDL3::SDL3` (or `SDL3::SDL3-shared` /
  `SDL3::SDL3-static`), and compiles/links a C++23 check against `<SDL3/SDL.h>` with
  `SDL_VERSION_ATLEAST(3, 4, 22)` and `SDL_GetError()`.
- **EnTT:** package reports a version in the compatible series `4.0.x` with version
  `>= 4.0.0` (and `< 4.1`), exports `EnTT::EnTT`, and compiles/links a C++23 check using
  `<entt/entt.hpp>`, `<entt/config/version.h>` and basic registry/entity/component
  operations.
- **Luau:** package reports version `0.751` exactly and exports one supported target
  combination: `Luau::Compiler` + `Luau::VM`, `Luau.Compiler` + `Luau.VM`,
  `Luau::Luau`, or `unofficial::luau::Luau.Compiler` + `unofficial::luau::Luau.VM`
  (vcpkg package `unofficial-luau`). It compiles/links a C++23 check against
  `<luacode.h>`, `<lua.h>` and `<lualib.h>` using `luau_compile`, `luaL_newstate` and
  `lua_close`.

The compile/link checks also reject incompatible architectures or broken link
interfaces. Expected upstream licenses are the documented zlib (SDL3) and MIT (EnTT,
Luau) licenses; automatic package-manager license auditing is not performed, so an
installed package must be the corresponding upstream project with an acceptable
license. Only the pinned versions (SDL3 3.4.22, EnTT 4.0.0, Luau 0.751) have been
evaluated; accepting another version within the stated series is an API/link
compatibility decision, not a claim that it is equivalent to the pinned reference
configuration.

Explicit local source overrides (`CT_SDL3_SOURCE_DIR`, `CT_ENTT_SOURCE_DIR`,
`CT_LUAU_SOURCE_DIR`) are accepted only in `AUTO` and `OFFLINE`, are not SHA256-verified
against the project pin, and report `exact_pin=no`. SDL3 and EnTT source versions are
read from their version headers and checked against the compatible series; the Luau
upstream tree does not report a version, so it is reported as an explicit source tree
and its API/link compatibility is validated by the M1 integration test build.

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
