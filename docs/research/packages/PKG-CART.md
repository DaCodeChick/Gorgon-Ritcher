# PKG-CART — Sprites, Animation, Palettes and Visual Effects

| Field | Value |
|---|---|
| Evidence | **E4** US ROM (pinned SHA-1) + **source-derived** (`chronotrigger` @ `f4e5f42`); no S4 runtime claims |
| Converter source | `native/ct/tools/convert/field_figures.py`, `field_moving.py`, `btlgfx_figures.py` |
| Native layout | `native/ct/src/data/field_figures_tables.h`, `field_moving_tables.h` |

## 1. Figures: tiles, poses, animations, looks

The cartridge has four lists of 256 places in bank E4: tiles,
poses, animations' poses, and their times. A *look* record names an
entry of each.

| Measure | ROM-observed value |
|---|---:|
| Figure tile pointers (`0xE42000`) | 256 entries; 248 figures used, entries 248–255 are zero |
| Pose-set pointers (`0xE42300`) | 256 entries; 231 pose sets used, entries 231–255 are zero |
| Tile pointer banks | D2–DA, DF–E1 (packed figures); first 7 character figures are **unpacked** raw tiles in D2–D5 |
| Pose pointer banks | DC–DE, E1, E3 |
| Figures 7–247 decompress | 241/241, sizes are multiples of 32 bytes (128–multi-KB) |
| Animation pose offsets (`0xE42600`, 193 entries) | monotonic, `0x3000`–`0xA540`; 25 distinct pose-list lengths |
| Animation time offsets (`0xE42800`, 192 entries) | monotonic, `0xA800`–`0xCB97` |
| Figure colours | 253 entries × 24 bytes at `0xE40000` |

### Pose layout

A pose set is a sequence of poses, each `sprites × 10` bytes:
`sprites × 4` tile words followed by `sprites × 2` signed offset
bytes (x, y per sprite). Sprite counts by size: 4, 8, 12, 24
(size 0, 1, 2, 3). Tiles are listed in rows of 16 (rows of 8 when
there are only four sprites side by side); each tile word carries
a tile number (11 bits) and a flip bit `0x4000`. A pose set is
emitted **once per size it is used in**, because the row layout
depends on size.

### Looks

Three look tables: 7 character looks (5 bytes each at `0xE4F000`),
256 person looks (5 bytes at `0xE4F023`), 256 enemy looks (10
bytes at `0xE4F600`). Look bytes name: palette index, pose-set
index, animation index, and a flags byte (low 2 bits = size, upper
6 bits = palette variant). Enemy looks carry two extra bytes used
by the battle display (`enemy_bodies`: two signed offsets plus
three flag bytes).

## 2. Moving tiles and colours

`field_moving.py` covers what moves by itself in a place:

- **Moving tile sheets**: for each of 64 tile sets, two sheets
  (the second lies over the first's latter half), taken from the
  last two sheet indices of each set's 8-sheet assignment. Only
  sets actually used by place records are unpacked.
- **Moving tiles** (`0xFDF290` starts, base `0xFDF310`): 64 sets ×
  12 slots, each cycling through 8 pictures. A slot is either
  absent (`0x80` marker → all-zero row) or carries a tile word, a
  picture count, per-picture times, and per-picture sheet
  addresses. Start offsets are monotonic (last 1707).
- **Moving colours** (`0xFDF9C7` starts, base `0xFDFA77`): 88 sets
  × 6 slots. Slot kinds: `< 0x10` = rest (1 byte); otherwise the
  high nibble is the kind (1 = in order, 8 = by list) and the low
  nibble + 1 is the step count. Colour sources are u16 lists read
  from `0xF60000`-based offsets. Start offsets are monotonic
  (last 1160). One trailing `AT_REST` set is appended by the
  converter for the ending picture, which has no moves of its own.

## 3. Palettes

Figure colours are 24 bytes per entry (8 colours × RGB555). Place
palettes (PKG-CFIELD §6) are 210 bytes per place. Palette identity
is by index in both cases; no palette is shared by name.

## 4. Battle-gfx figures (summary)

`btlgfx_figures.py` (64 lines) handles battle display figures
from the enemy-look records above; detailed recovery is carried
to PKG-CBTL.

## 5. Coverage and carry-forwards

| Area | State |
|---|---|
| Figure tiles, poses, animations, looks | **recovered** (US, E4 cardinalities) |
| Moving tiles and colours | **recovered** (structure + monotonic starts) |
| Pose-set duplication per size | **recovered** |
| Animation timing semantics | **partially recovered** — time tables verified monotonic; frame-step interpretation not re-derived |
| Battle-gfx figures | **carried** — PKG-CBTL |
| JP differences | **blocked** — converter states figures are identical in both versions; unverified (no JP ROM) |
