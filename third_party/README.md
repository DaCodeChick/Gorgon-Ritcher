# Third-Party Dependencies

Gorgon Ritcher has three owner-authorized production dependencies. Their source archives
are acquired by an explicit project-managed step and are not committed to this
repository. M2 resolved no new dependencies and changed no pinned versions.

| Dependency | Version | Pinned revision | Source | License | Purpose |
|---|---|---|---|---|---|
| SDL3 | 3.4.22 | `4efb4a0d95e8187a77f2574d197e6843e483c5bf` | <https://github.com/libsdl-org/SDL/releases/tag/release-3.4.22> | zlib | Platform and multimedia lifecycle boundary |
| EnTT | 4.0.0 | `85c6bba014049b5de8fad49d25424df2f1f6a8c1` | <https://github.com/skypjack/entt/releases/tag/v4.0.0> | MIT | Bounded entity-oriented implementation facility; private to the M2 simulation target implementation |
| Luau | 0.751 | `658989e5a686c2983fc47bbf28c20a4733aef232` | <https://github.com/luau-lang/luau/releases/tag/0.751> | MIT | Sandboxed scripting VM and compiler integration |

## Pins, acquisition and offline builds

`cmake/Dependencies.lock.cmake` is the single source of truth for versions, commit
identities, archive URLs and SHA256 hashes. `cmake/AcquireDependencies.cmake` verifies
the SHA256 hash of each source archive and extracts it under `.deps/src/`.

Run from the repository root:

```sh
cmake -P cmake/AcquireDependencies.cmake
```

Local layout (git-ignored; never commit):

- `.deps/archives/` — verified downloaded archives, named by dependency and version.
- `.deps/src/sdl3/`, `.deps/src/entt/`, `.deps/src/luau/` — extracted pinned sources.
- `.deps/staging/` — temporary extraction directory removed after each acquisition.
- `build/<preset>/` — generated build outputs and third-party build artifacts.

After acquisition, CMake configures and builds directly from `.deps/src/` without
network access. The project uses upstream CMake targets: `SDL3::SDL3` (static build
selected), `EnTT::EnTT` and `Luau.Compiler` / `Luau.VM`. Upstream sources are not
modified or forked.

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
   boundary checks and offline rebuild verification; record the results.
7. Commit the manifest, license/documentation changes and any required code changes.

Do not commit downloaded dependency sources, archives, build artifacts or local
generated files. Do not use system-installed packages as an unpinned substitute.
