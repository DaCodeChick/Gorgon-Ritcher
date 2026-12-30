# PKG-CFIELD — Field and World Maps, Tiles, Collision and Traversal

| Field | Value |
|---|---|
| Evidence | **E4** US ROM (pinned SHA-1) + **source-derived** (`chronotrigger` @ `f4e5f42`); no S4 runtime claims |
| Converter source | `native/ct/tools/convert/field_places.py`, `field_sides.py`, `world_script.py` |
| Native layout | `native/ct/src/data/field_places_tables.h`, `native/ct/src/field/field_map.h` |

## 1. Place records (ROM-verified cardinalities)

512 records of 14 bytes at `0xF60000`. Field layout (source-derived):

| Offset | Field |
|---|---|
| 0–3 | bytes (ground set, over set, palette, and one more index) |
| 4 | u16 layout index |
| 8 | u16 field-script number |
| 10–13 | left/top/right/bottom bounds (left's high bit is a flag) |

ROM-observed populations:

| Measure | Value |
|---|---:|
| Layout indices used | 197 distinct (max 200 of 201) |
| Ground tile-set indices used | 54 (0–53 except 16) |
| Over tile-set indices used | 19 (0–18 except 3) |
| Palette index max | 87 |
| Script numbers used | 497 distinct (496 by records 0–495, plus 24 by records 496–511) |

The 14-byte record is the join key for everything below: a place is
identified by its record, and its layout, tile sets, palette, and
script are all indices into other tables. `0xFF` means "none" for
the tile-set and palette fields.

## 2. Layouts: three layers, one ground grid

201 layout pointers at `0xF61E00`; **all 201 decompress** (522–18,720
bytes). Four layouts (10, 30, 141, 172) are not referenced by any
place record; the converter substitutes an empty layout for them.
Each layout is:

1. **Six setting bytes** — layer sizes (16/32/48/64 tiles per side,
   two bits each), layer-3 presence, layer independence / half-speed
   flags, per-layer drift (in 16ths of a dot), screen settings, mixing.
2. **Layer tile grids** — one byte per tile for layers 1 and 2 (and
   layer 3 when present), row by row.
3. **Ground properties** — three bytes per layer-1 tile, run-length
   encoded (high bit of the first byte marks a run, with a following
   count byte; `0` means 256). Five layouts end a few tiles early;
   the converter pads them with closed ground (`0, 0, 0`).

Layers 1 and 2 get a **ninth bit** from the ground property's shape
byte (`shape >> layer & 1`), which is part of the tile number in
`layout_tiles` — tile identity is not the raw byte alone.

## 3. Ground kinds and collision semantics

Each ground property triple expands to a 12-byte `MapGround`:

| Byte | Meaning |
|---|---|
| shape | `GroundShape` (which part of the tile is walkable) |
| push_way | 0=up, 1=down, 2=left, 3=right (from `first >> 2 & 3`) |
| push_step | 0, 8, 16, or 32 (half a dot, one, or two) |
| door | door opens when the leader comes to it |
| upper_in_front | upper part drawn before layers 1–2 high tiles |
| square_closed | no square for battle ground effects |
| levels[2] | two `GroundLevel` entries (passability per height) |
| lower_in_front | as upper, for the lower part |
| closed_to_objects | closed to all who are not the leader, and to pushed things |

Identical `MapGround` values are deduplicated into `ground_kinds`;
layouts reference kinds by index. Collision is therefore **per-tile
ground data**, not a separate collision map: passability is carried
by the two `GroundLevel` entries, and shape/push/door flags ride on
the same record.

### Passability semantics (recovered)

A tile has **two grounds**; a `GroundShape` says where each is:
`GROUND_FIRST` (all first), `GROUND_SECOND` (all second),
`GROUND_SLOPE` + 22 slanting lines, half/quarter shapes
(`GROUND_LEFT_HALF` … `GROUND_UPPER_LEFT`), and `GROUND_LADDER`
(all first; up/down there moves a dot a frame, never two). Shapes
above 63 are treated as first.

Each `GroundLevel` is a `height` (0 = closed, 3 = any, 1/2 = two
storeys) plus an `apart` flag. `MapHeightCloses` decides:
`apart` ground is open to a leader on any height *but* `HEIGHT_ANY`;
otherwise `HEIGHT_CLOSED` is closed to all, `HEIGHT_ANY` open to
all, and storey heights are open only to a leader on the same
height or on `HEIGHT_ANY`. `MapGroundAtSpot` resolves the exact
spot (low bytes count) and returns depth priorities; `MapStepTaken`
then applies exits, doors, height, and push on arrival. Doors are
remembered per place entry (16 remembered doors, plus one chest).

## 4. Tile sets and sheets (ROM-verified)

| Table | Address | Entries | ROM result |
|---|---|---|---|
| Ground tile sets | `0xF62100` | 64 | Every *used* set decompresses to exactly **4,096 bytes** (512 tiles × 4 cells × u16); unused sets are zeroed/dangling |
| Over tile sets | `0xF621C0` | 32 | Every *used* set decompresses to exactly **2,048 bytes** (256 tiles × 4 cells × u16); unused sets are zeroed or pointer 0 |
| Sheets | `0xF62220` | 224 | 220 distinct pointers; ground sheets are 4-plane, over sheets 2-plane |

A tile is four cells (upper-left, upper-right, lower-left,
lower-right). Sheet assignment is per tile set: 8 sheet indices per
ground set at `0xF61C00`, `0xFF` = none.

## 5. Exits and chests (ROM-verified)

| Table | Address | Entry | ROM result |
|---|---|---|---|
| Exits | `0xE50000` | 7 bytes, cumulative starts (513 entries) | Monotonic; 814 exits total; max 13 per place |
| Chests | `0xF50000`, starts `0xF5F000` | 4 bytes, cumulative starts | Monotonic; 249 chest entries total |

An exit carries its first tile, extent (to the right or down),
destination place, destination column/row, and facing. A chest
entry whose first word is 0 is an **alias**: it stands for another
place's chest list, resolved by following the second word's place
index (the converter walks this chain). Chest `holds` encodes
kind by high bits: `0x8000` item (index × 2), `0x4000` money,
otherwise an item index masked to 9 bits.

## 6. Colours

Place palettes at `0xF624C0`, 210 bytes per place (1–15 palettes of
7, 16 colours each), count derived from the maximum palette index
used (87 in the US ROM).

## 7. Field-side scenery (from `field_side_patches.py`)

Places narrower than a wide window need scenery beside their
layers. Two rules serve most places: a rim of one colour extends
with it; otherwise pieces are cut from other maps with the same
art and joined so meeting tiles stand side by side somewhere in
the game, or are cut into each other along the line where they
differ least. `field_side_patches.py` is the data table for the
second rule. **This is map presentation, not script patching** —
see PKG-CEVT §4.

## 8. World maps (summary, detail in PKG-WORLD)

Worlds use the separate 8-record table at `0xC6FD00` (23-byte
records, ROM-verified in `R3-SUPPLEMENTAL-ROM.md` §3 and
`R3-FIELD-EVENT-RECONCILIATION.md` §3) with `PLACES`/`SCRIPTS`
pointer arrays at `0xC6FFC0`/`0xC6FFE0` (10 slots each; slots 8–9
are zero). World scripts are a different interpreter family from
field events and are not covered by the field-event harness.

## 9. Coverage and carry-forwards

| Area | State |
|---|---|
| Place records, layouts, tile sets, sheets, exits, chests, colours | **recovered** (US, E4 cardinalities) |
| Ground-kind decoding | **recovered** (12-byte `MapGround` expansion) |
| `GroundLevel` passability semantics | **partially recovered** — via `PKG-WORLD` / `walk_ground.c`; not re-derived here |
| Field-side joining rules | **partially recovered** — rules stated; per-piece joining quality not measured |
| World-map traversal | **carried** — `PKG-WORLD` |
| JP differences | **blocked** — no JP ROM; converter takes place data from the Japanese version (place 0x58 differs) |

PKG-CFIELD is **substantively started, not closed**: passability
semantics, field-side joining, and JP behaviour remain open.
