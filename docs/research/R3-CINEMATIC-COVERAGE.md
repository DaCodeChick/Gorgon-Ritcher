# R3 Cinematic, Campaign and Ending Coverage

Cinematic content has no dedicated R3 package; this note makes
its coverage explicit so the absence of a package name does not
hide a gap.

## Containers (ROM-verified structure)

- **Scene program** at `0xC31313`: one packed block, 34,175 bytes
  unpacked (2 parts), holding scene scripts, sprite lists, and
  small tables. Addresses inside it are written as US places
  (`START = 0x3000`); the Japanese program is shifted by three
  recorded offsets (`MOVED`). JP applicability is source-derived
  only.
- **73 packed art pieces** at `0xFE0000` (u24 table, all distinct).
- Scene parts are extracted by 13 modules (`scene_core`,
  `scene_craft`, `scene_flight`, `scene_future`, `scene_planes`,
  `scene_program`, `scene_quilt`, `scene_race`, `scene_race_land`,
  `scene_staff`, `scene_title`, `scene_turning`, `scene_whirl`).

## What is recovered vs not

| Area | State |
|---|---|
| Scene organization, frame ownership, frame tasks | **recovered** — PKG-CINEMA |
| Scene dispatch (`SceneScriptCommands`, 16 entries) | **ROM-verified** — R3-DISPATCH-TABLES §5 |
| Scene program container | **recovered** (E4: unpacks, 34,175 bytes) |
| Individual scenes (title, staff roll, flight, race, endings) | **not examined** — PKG-CINEMA REQ-CINEMA-011 limitation stands |
| Ending selection and ending-specific references | **not recovered**; the ending's indexed place remains JP/runtime-blocked (PKG-CEVT §8) |
| Campaign transitions | **partially recovered** — `$FF` scene handovers identified as traversal boundaries (PKG-CEVT §10) |
| Restored/remaster presentation | **dispositioned** — `restored/` is localization re-presentation (PKG-CEVT §5) |

## Disposition

Cinematic coverage is **partial**: containers and dispatch are
verified, individual scenes and ending selection are not
recovered. Ending selection requires JP/runtime evidence that
is unavailable; individual scene recovery is statically
possible and is carried as CIN-CF-01 (scene parts) with
destination PKG-CINEMA continuation. This is not a closure
blocker for R3's US static scope, but it is recorded as an
open obligation, not silently dropped.
