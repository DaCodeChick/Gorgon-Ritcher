# PKG-SCROLL — Map Scrolling

| Field | Value |
|---|---|
| Package | PKG-SCROLL |
| R1 matrix row | 18 |
| Status | **Recovered within OD-R2-06 scope** |
| Corpus | `CT@f7e8a6a` |
| Requirements | `REQ-SCROLL-001` … `REQ-SCROLL-008` |

Sources: `CT@6d93df1:src/ct/field/map_scroll_{frame,edges,limits,pixels}.c`.

**Scope, per OD-R2-06.** The scrolling *model* is content and is recovered. The video addresses it
produces are `HW-MECH` and are not.

**Provenance note.** No source is reproduced (OD-R0-04).

## Summary

Scrolling is **incremental**: each frame draws only the **new edge column or row** of each layer
that needs one. **Layer 2 can run at half speed** — parallax — selected by a single flag bit.

---

## 1. Incremental edge drawing, not a full redraw

For each of the four directions there is a routine that **draws the new right / left / lower column
or row of each layer that needs one**. Only the newly exposed edge is generated; the rest of the
layer is already on screen.

**"Each layer that needs one"** is load-bearing: layers are updated **conditionally**, not
uniformly. A port that redrew all layers every frame would do more work *and* could differ in
observable output where a layer's content is not stable.

`REQ-SCROLL-001`.

## 2. Parallax is binary, and it is a flag bit

Every edge-drawing routine has a variant for *"a map where layer 2 goes at half the speed"*, and the
choice is made by testing **bit `0x80`** of `layer2_at_half_speed`:

```
half_speed = (layer2_at_half_speed & 0x80) != 0
```

**Three things follow.**

1. **Parallax is all-or-nothing.** There is no speed value — the byte's low seven bits are not
   consulted for speed. A port exposing a configurable parallax factor would be adding a feature.
2. **Only layer 2 participates.** Layer 1 and the main layer scroll together; the effect is a
   two-tier depth cue, not a multi-plane one.
3. **The flag lives in the map's own state**, so parallax is a **per-map property**, not global.

`REQ-SCROLL-002`, `REQ-SCROLL-003`.

## 3. Scrolling has a phase machine

The frame routine's header describes movement in terms of numbered phases, beginning from a
position tied to **the half of the screen the leader stands in**, moving the first pixel, and
continuing until it stops at each [boundary].

**Scrolling is not a single continuous transform** — it proceeds in phases with a defined start
condition. That matters because a port that interpolated continuously would lose the phase
structure the rest of the engine (waits, gates, script triggers) is written against.

`REQ-SCROLL-004`.

## 4. Limits and pixel stepping are separate concerns

Row 18 splits across four files: `frame` (the phase machine), `edges` (which columns/rows to draw),
`limits` (how far a layer may travel), and `pixels` (sub-tile stepping).

**The separation is the finding.** Position, extent and resolution are modelled independently, so
a layer can be limited without being pixel-quantized, and vice versa.

`REQ-SCROLL-005`.

## 5. Video addresses are `HW-MECH`

The frame routine's last step is to **work out the video addresses for the edges anew**. Per
OD-R2-06 that is recorded and **not recovered**.

Noted because it marks the recovered boundary: *how far and in which phase the map moves* is
content; *where that puts the tiles in video memory* is machine.

`REQ-SCROLL-006`.

## 6. Requirements

| ID | Requirement | Class | Evidence | State |
|---|---|---|---|---|
| **REQ-SCROLL-001** | Scrolling draws only the **new edge column or row**, and only for **layers that need one**. | ESSENTIAL | `map_scroll_edges.c` | S1 |
| **REQ-SCROLL-002** | **Layer 2 can run at half speed**; selected by **bit `0x80`** of `layer2_at_half_speed`. | ESSENTIAL | `map_scroll_frame.c:30,357,377` | S1 |
| **REQ-SCROLL-003** | Parallax is **binary** — the byte's other seven bits are not a speed. **Only layer 2** participates. | ESSENTIAL | §2 | S1 |
| **REQ-SCROLL-004** | Scrolling runs as a **phase machine** with a start condition tied to the leader's screen half. | ESSENTIAL | `map_scroll_frame.c:73` | S1 |
| **REQ-SCROLL-005** | **Position, extent and pixel stepping are modelled separately** (frame / limits / pixels). | ESSENTIAL | four-file split | S1 |
| **REQ-SCROLL-006** | Video address formation is `HW-MECH` and not recovered. | HW-MECH (OD-R2-06) | `map_scroll_frame.c:343` | S1 |
| **REQ-SCROLL-007** | The scroll **limits** themselves are not enumerated. | LIMITATION | §7 | — |
| **REQ-SCROLL-008** | Nothing executed; the phase machine's full state list is not recovered. | LIMITATION | §7 | — |

## 7. Limitations

| Limitation | Effect |
|---|---|
| Nothing executed | All S1. |
| Limits not enumerated | How far each layer may travel was not read. |
| Phase machine not fully traced | The header describes phases; the complete state list is not recovered. |
| Address formation descoped | Per OD-R2-06, not a gap. |