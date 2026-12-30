# PKG-CINEMA — Scenes and Cinematics

| Field | Value |
|---|---|
| Package | PKG-CINEMA |
| R1 matrix row | 27 |
| Status | **Structure recovered; individual scenes not examined** |
| Corpus | `CT@f7e8a6a` |
| Requirements | `REQ-CINEMA-001` … `REQ-CINEMA-011` |

Sources: `CT@6d93df1:src/ct/scene/scene_main.c`, `scene_tasks.c`, `scene_part_lists.c`,
`src/ct/system/object_script_commands.c:52-60`.

**Provenance note.** No source is reproduced (OD-R0-04).

## Summary

A scene is a **self-contained program that runs from its first frame to its last and then returns
to the game**. Its work is organized as **frame tasks** — two lists, one for every frame and one
for every vertical blank — and those lists are **written by a different interpreter**.

37 files, 333 routines.

---

## 1. A scene owns the frame, then gives it back

`scene_main` *"runs a scene from its first frame to its last and then goes back to the game."*
Before the scene is set up, work RAM and the picture registers are put in order.

**Scenes are a separate mode, not an overlay on the field.** They begin by establishing their own
state and end by returning control.

`REQ-CINEMA-001`.

## 2. Sound is silenced by default

A scene **silences music and sounds — unless the scene is to leave them alone.**

**The default is silence, and keeping audio is the exception.** That is the opposite of the
intuitive design, and a port that made audio persist by default would need every scene to opt out.

`REQ-CINEMA-002`.

## 3. Frame tasks: two lists

The scene's per-frame work is a set of **tasks**, held in two lists:

| List | Runs |
|---|---|
| frame tasks | **every frame** |
| vblank tasks | **every vertical blank** |

Both support **add and remove**. Documented frame tasks include running the first and second
object's script, running a routine of the scene program for an object's script, and **letting the
field's sound system do its frame's work**.

**That last one is significant:** a scene task calls into the **field's** sound system. Scenes are
not sealed off from the rest of the engine.

`REQ-CINEMA-003`, `REQ-CINEMA-004`.

## 4. The lists are written by another interpreter

**This is the package's principal finding.** The object/scene script interpreter's commands
`$FA`, `$F9`, `$F8` and `$F7` add and remove routines from **exactly these lists**:

| Command | Effect |
|---|---|
| `$FA` | a routine runs **every frame** from now on |
| `$F9` | it no longer does |
| `$F8` | a routine runs in **every vertical blank** from now on |
| `$F7` | it no longer does |

So **interpreter #2 of the reconciled model drives the scene system's task lists.** A script —
not the scene program itself — decides what runs each frame.

**Consequence for the model.** Interpreters #2 (object/scene) and row 27 (scenes) are **not peers
and not duplicates**; they are **producer and executor**. Any port that merged them would lose the
indirection that lets content schedule work.

`REQ-CINEMA-005`, `REQ-CINEMA-006`.

## 5. Scenes wait for the vertical blank

Scene setup includes **waiting for the start of a vertical blank**.

That is the same scanline discipline recovered in `PKG-TIMING` (frame deadline at scanline 72)
and the gates in `PKG-RENDER`. **Scenes are governed by the same timing model as the rest of the
engine**, not a separate one.

`REQ-CINEMA-007`.

## 6. Where a scene has no steady work

There is a routine that **"stands where a scene has no steady work of its own"** — a documented
idle/default.

**Worth recording so a port does not invent obligations for it**: an empty task is an expected
state, not a missing implementation.

`REQ-CINEMA-008`.

## 7. Drawing is sprite-based, including numbers

`scene_part_lists.c` places **lists of sprites** into a sprite table around a point that **may lie
beyond the screen**, and reserves the next free place. Numbers are drawn as **sprites of up to five
digits**.

**Numbers are sprites, not text glyphs** — a different facility from `PKG-MENU`'s text pipeline,
which draws glyphs into tiles. **Two number-rendering paths exist in the engine.**

`REQ-CINEMA-009`.

## 8. Picture handling is its own pipeline

`picture_formats`, `picture_loading` and `picture_to_tiles` form a format → load → tile path, with
`turning_picture` and `whirl_*` (five files) covering a rotation/whirl transition.

The whirl family is the largest single named effect, at five files.

`REQ-CINEMA-010`.

## 9. Requirements

| ID | Requirement | Class | Evidence | State |
|---|---|---|---|---|
| **REQ-CINEMA-001** | A scene runs from first to last frame and **returns control to the game**; setup orders work RAM and picture registers. | ESSENTIAL | `scene_main.c` | S1 |
| **REQ-CINEMA-002** | **Sound is silenced by default**; keeping it is the scene's exception. | ESSENTIAL | `scene_main.c` | S1 |
| **REQ-CINEMA-003** | Work is organized as **frame tasks** in **two lists** — every frame, and every vblank — each with add and remove. | ESSENTIAL | `scene_tasks.c` | S1 |
| **REQ-CINEMA-004** | A scene task calls into the **field's** sound system; scenes are not sealed from the engine. | ESSENTIAL | `scene_tasks.c` | S1 |
| **REQ-CINEMA-005** | **The object/scene script interpreter writes those lists** — commands `$FA`/`$F9`/`$F8`/`$F7`. | ESSENTIAL | `object_script_commands.c:52-60` | S1 |
| **REQ-CINEMA-006** | Interpreters #2 and row 27 are **producer and executor**, not peers. Merging them would lose content-driven scheduling. | ESSENTIAL | §4 | S1 |
| **REQ-CINEMA-007** | Scenes **wait for the vertical blank**, sharing `PKG-TIMING`'s timing discipline. | ESSENTIAL | `scene_main.c` | S1 |
| **REQ-CINEMA-008** | An **empty steady task** is an expected state, not a missing implementation. | ADVISORY | `scene_main.c` | S1 |
| **REQ-CINEMA-009** | **Numbers are drawn as sprites** (up to five digits) — a second number-rendering path, distinct from `PKG-MENU`'s glyph pipeline. | ESSENTIAL | `scene_part_lists.c` | S1 |
| **REQ-CINEMA-010** | Picture handling is a **format → load → tile** pipeline; the whirl transition spans five files. | ESSENTIAL | §8 | S1 |
| **REQ-CINEMA-011** | The individual scenes (title, staff roll, flight, race, endings) were **not examined**. | LIMITATION | §10 | — |

## 10. Limitations

| Limitation | Effect |
|---|---|
| **Structure only** | Of 333 routines, this package recovers the *organization*. The title, race, flight, staff-roll and ending scenes were **not examined**. |
| Nothing executed | All S1. |
| Task list mechanics | Add/remove exist; the list's ordering and capacity are not recovered. |
| Picture formats | The format set is not enumerated. |
| Scene data | Scene definitions are ROM-resident — **E4-blocked**. |