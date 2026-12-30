# PKG-PALETTE — Animated Colours

| Field | Value |
|---|---|
| Package | PKG-PALETTE |
| R1 matrix row | 17 |
| Status | **Recovered within OD-R2-06 scope** |
| Corpus | `CT@f7e8a6a` |
| Requirements | `REQ-PALETTE-001` … `REQ-PALETTE-008` |

Sources: `CT@6d93df1:src/ct/field/palette_animation.c`, `event_palettes.c`, `colour_fades.c`,
`sprite_palettes.c`, `include/ram.h:866-904`.

**Scope, per OD-R2-06.** Which colour changes, when, and by what rule is **content** and is
recovered. The CGRAM write that applies it is `HW-MECH` and is not.

**Provenance note.** No source is reproduced (OD-R0-04).

## Summary

Animated colour is a set of **slots**, each with a **kind**, a frame clock, and data. When a slot's
clock comes round, **the routine of its kind** advances it. There are **two selection rules** and
**at least four independent animation records**.

---

## 1. Slots with kinds

Each animated colour occupies a **slot** holding:

| Field | Role |
|---|---|
| **kind** | selects which routine advances it |
| **frame counter** | when it next steps |
| remaining bytes | the kind's own data, beginning with the first colour |

**Every frame, the engine moves all colours that move**; each slot counts frames, and when its
clock comes round its step advances and **its kind's routine** works on the shown palette.

So this is a **kind-dispatched animator**, not a uniform fade engine. Different slots animate
differently and on independent clocks.

`REQ-PALETTE-001`, `REQ-PALETTE-002`.

## 2. Two selection rules

Two step behaviours are documented, and they differ in **which picture comes next**:

| Rule | How the next picture is chosen |
|---|---|
| **Timed by size** | the step times the size of a picture, taken from **an address stored in the slot**; a colour count of **0 is special** |
| **Picked from a list** | the step **picks a number from the slot's list**, and that picture is copied |

The headers distinguish colours that go through their pictures **in order** from those whose
pictures come **in the order of a list**.

**The distinction matters for fidelity.** Sequential playback and list-driven selection produce
different sequences from the same asset, and a port that unified them would change every animated
effect that uses the other rule.

A colour count of **0** is treated specially by the timed rule; **what it means is not
established** from the reconstruction.

`REQ-PALETTE-003`, `REQ-PALETTE-004`.

## 3. Twelve slots, and where their setup comes from

The engine refers to **twelve slots**. On entering a map, the map's record names a **script with
six entries, covering the first six slots**; **the remaining six are set up differently**.

**So a map's palette setup is partial by design** — half the slots come from the map's own record
and half from elsewhere. A port that initialized all twelve from the map record would be wrong.

`REQ-PALETTE-005`.

## 4. At least four independent animation records

`palette_animations` and `palette_animation_2`, `_3`, `_4` sit at `0x7E0520`, `0x7E052C`,
`0x7E0538`, `0x7E0544` — **exactly 12 bytes apart**.

**A discrepancy, recorded.** The reconstruction annotates the first as `u8[12]` while its own
comment says *"eight animations of the palettes, 12 bytes each"*. Those cannot both be right.
Under **`GR-R1-017`** the arithmetic governs: the **address spacing establishes 12 bytes per
record**, and four such records exist consecutively.

**What the "eight" refers to is not established** — most plausibly eight animations *within* a
record, but that is inference.

`REQ-PALETTE-006`.

## 5. Related but separate

`colour_fades.c` handles **stops** ("stops all moving colours") and preparation on map entry.
`sprite_palettes.c` handles **sprite** palettes, which are a separate set from the map's.

**Map colours and sprite colours are animated by different facilities.** Noted because a port that
unified them would couple two systems the original keeps apart.

`REQ-PALETTE-007`.

## 6. Requirements

| ID | Requirement | Class | Evidence | State |
|---|---|---|---|---|
| **REQ-PALETTE-001** | Animated colour is **slot-based**; each slot holds a kind, a frame counter and data. | ESSENTIAL | `palette_animation.c:34,127-128` | S1 |
| **REQ-PALETTE-002** | Advancement is **kind-dispatched** on **independent per-slot clocks**. | ESSENTIAL | `palette_animation.c:127-128` | S1 |
| **REQ-PALETTE-003** | **Two selection rules** — timed by picture size from a slot address, or picked from the slot's list. | ESSENTIAL | `palette_animation.c:208,225` | S1 |
| **REQ-PALETTE-004** | A colour count of **0** is special to the timed rule. **Its meaning is not established.** | ESSENTIAL (open) | `palette_animation.c:208` | S1 |
| **REQ-PALETTE-005** | **Twelve slots**, but a map's record sets up only the **first six**; the rest come from elsewhere. | ESSENTIAL | `palette_animation.c:61` | S1 |
| **REQ-PALETTE-006** | **At least four** animation records, **12 bytes apart**. The `u8[12]` annotation and the "eight animations" comment **contradict**; the spacing governs. | ESSENTIAL | `ram.h:866-904` | S1 |
| **REQ-PALETTE-007** | **Map and sprite palettes are separate facilities**; colour fades stop all moving colours. | ESSENTIAL | `sprite_palettes.c`, `colour_fades.c` | S1 |
| **REQ-PALETTE-008** | CGRAM application is `HW-MECH`; the palette bitmaps are **E4-blocked** content. | HW-MECH / E4 | OD-R2-06 | S1 |

## 7. Limitations

| Limitation | Effect |
|---|---|
| Nothing executed | All S1. |
| **Kinds not enumerated** | The dispatch is established; the *set* of kinds was not read. |
| "Eight animations" | Contradicts the size annotation; unresolved under `GR-R1-017`. |
| Colour count 0 | Special-cased; meaning not established. |
| Event palettes | `event_palettes.c` not read in depth; scripted colour changes are its subject. |