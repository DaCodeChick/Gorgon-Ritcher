# Corpus Update — nativeshvc `9f26b1e` → `4bd88999` (6.41.4 → 6.43.1)

| Field | Value |
|---|---|
| Corpus | `nativeshvc` supplemental comparative corpus |
| Previous pin | `9f26b1e3eb14b49d5834fc88f583774237ef1b3d` — API 6.41.4 |
| Adopted pin | `4bd88999197840fb145c3bacb028a2e7639bbf5d` — API 6.43.1 |
| Branch / worktree | `main`, clean at inspection; no local changes |
| Release tags | none at HEAD; the repository's tags remain `exact-console-3.0` and its suffix tag (unrelated to the API version) |
| Authorization | Owner §3 standing corpus-maintenance authorization; OD-R0-03 / OD-R0-03A remain in force |
| Disposition | **Adopted as active comparative pin; no game-behaviour finding affected** |
| Historical citation pin | `NSHVC@9f26b1e` citations are preserved as written |

`nativeshvc` is still **research access only**: not a Gorgon Ritcher build or
runtime dependency, not executed or built, and never authority on original
game behaviour (OD-R0-03A).

## Delta

Six commits between the two pins, all dated 2026-12-29/30:

| Version | Head commit | Subject | API change |
|---|---|---|---|
| 6.41.5 | `b4615c2` | Keep a paused game's picture under Cathode | none |
| 6.42.0 | `975f2ff` | Fix Cathode flicker on phones; draw less for the same picture | shader function added |
| 6.42.1 | `e83289e` | Draw tile layers as rectangles on every GPU; points once | none |
| 6.42.2 | `5608826` | Run Cathode's beam apart from the game; draw far less | none |
| 6.43.0 | `648ae43` | Hold phones to 60; test the beam once at launch; `settings.txt` | none (documented setting) |
| 6.43.1 | `4bd8899` | Accumulate Mode 7 texels for an Adreno GPU | none |

Changes concentrate in the renderer and engine:

- `src/engine/` — Cathode, composition, picture shaders, shader sources,
  settings, frame loop.
- `src/render/` — Metal, Direct3D 11/12, Vulkan, null backends and generated
  shader headers; new `rr_scan.h`; window and pick helpers.
- `src/host/` — Android, iOS, Linux, macOS, Windows, null host changes
  (frame pacing, 60 Hz phone policy, beam testing, settings path).
- `tests/`, `tools/`, `cmake/`, `CMakeLists.txt` — test scenes and shader
  build tooling.

**Documentation** (`docs/api.md`, +73/−12 lines): records the version history
above and the 6.42 shader function `nshvc_image_between`; describes the 6.43
`settings.txt` `beam` option; updates rendering-pipeline description and
platform behaviour. No new section heading was added.

**Public C header** (`include/nshvc/nshvc.h`, +3/−2 lines): the version
macros move from 6.41.4 to 6.43.1, and one comment line documents the 6.42
shader-language function. **No C declaration was added, changed or removed.**

**Licensing/provenance:** `LICENSE` and `NOTICE` are unchanged. No new
third-party component is stated in the delta. `README.md` changes four lines
describing phone pacing and Cathode beam behaviour.

**Tracked files:** 277 at the new pin (271 at the previous pin), reflecting
new/renamed shader sources and test scenes.

## Compatibility check at the new pin

- The Chrono Trigger native port in the primary corpus (`CT@21d4d3d`,
  release 1.5) states it targets nativeshvc 6.43.0. The available comparative
  pin is 6.43.1, a patch release under the same documented API stability
  rules.
- The set of distinct `nshvc_*` symbol tokens referenced by
  `CT@21d4d3d:native/ct/src` is still **75**; all 75 occur in the 6.43.1
  public header. The header-token set gained one name, `nshvc_image_between`,
  which is a shader-language helper, not a C entry point. None was removed.
- As recorded in R0S §4, symbol presence and the stability policy are
  **S1** statements only. They do not prove behavioural compatibility, and
  that compatibility question remains **S6 — unresolved**. Nothing in this
  delta changes that status.

## Revision-impact assessment

| Area | Affected? | Reason |
|---|---|---|
| R2/R3 game-behaviour findings | no | nativeshvc has no authority on original game behaviour; no source or converter changed |
| Game-side semantics or requirements | no | all changes are engine/render/host/tooling or docs |
| Presentation/platform comparative evidence | yes, refreshed | 6.42–6.43 rendering, frame-pacing, mobile policy and Cathode changes update comparative material only |
| Licensing/provenance findings | no | LICENSE and NOTICE unchanged; still AGPL-3.0 |
| Verification assumptions | no | nativeshvc is never built, linked or executed; ROM/integrity checks do not use it |
| Historical citations | preserved | `NSHVC@9f26b1e` citations resolve at that commit |

## New comparative observations relevant to R4 (not game requirements)

These are engine facts about downstream nativeshvc, not recovered game
behaviour:

1. **Frame pacing varies by platform:** phones are held to 60 pictures per
   second, and from 6.43 the beam is disabled there. The engine tests beam
   capability once at launch on other platforms.
2. **Beam presentation has its own clock** (6.42.2): it runs apart from game
   updates and no longer depends on how fast the game draws.
3. **Tunable presentation setting:** `settings.txt` in the save folder
   (6.43) supports `beam=auto|on|off`.
4. **Rendering throughput changes** (tile layers as rectangles, fewer
   sample rows, point drawing once, dedup of untouched pictures) are
   engine-side performance work with stated no-API-change status; they are
   not constraints the Gorgon Ritcher engine must copy.

No Gorgon Ritcher architectural decision is derived from these engine
implementation changes.
