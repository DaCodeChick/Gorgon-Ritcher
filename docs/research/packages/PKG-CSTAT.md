# PKG-CSTAT — Characters, Statistics, Progression, Equipment, Items, Shops and Techniques

| Field | Value |
|---|---|
| Evidence | **E4** US ROM (pinned SHA-1) + **source-derived** (`chronotrigger` @ `f4e5f42`); no S4 runtime claims |
| Converter source | `native/ct/tools/convert/items.py`, `battle_party.py` |
| Native layout | `native/ct/src/data/items_tables.h` |

## 1. Items: one space, four record shapes

242 items in a single index space, split at fixed boundaries:
weapons/armour `0x00`–`0x59`, helmets `0x5A`–`0x7A`, accessories
`0x7B`–`0x93`, used items `0x94`–`0xF1`.

| Class | Record | ROM location |
|---|---|---|
| General (weapons, armour, helmets) | 6 bytes | `0xCC06A4` (148 records) |
| Accessories | 4 bytes | `0xCC0A1C` (40 records) |
| Used items | 3 bytes | `0xCC0ABC` (94 records) |
| Weapon effects | 5 bytes | `0xCC0262` |
| Armour effects | 3 bytes | `0xCC047E` |
| Accessory effects | 4 bytes | `0xCC052C` |
| Use effects | 4 bytes | `0xCC05CC` |
| Effect table | 3 bytes × 57 | `0xCC2A05` (US) |

Every class is emitted into one `item_facts` table (price as a u16
from low/high bytes, flags, wearers, extras, strength, two bonus
nibbles). `0xFF` = none throughout. Accessory effects decode flag
bits `GIVES_STATE` (0x80), `RAISES` (0x40), `ANSWERS` (0x40 in the
uses byte). Use effects decode kind, two/three operands, cure
flags, and reach (one friend / whole party).

## 2. Techniques

117 techniques plus 7 character entries (124 records of 11 bytes
at `0xCC1BEB` US). Each technique record carries: group, how,
note, elements, three steps (with costs resolved through a cost
table indexed by step & 0x7F), and four effect bytes. Wait times
come from two tables (`waits`, and `third_waits` for techniques
≥ `FIRST_TRIPLE` = 0x66). Technique groups: 15 pairs + 15 triples
= 30 groups, with learning requirements encoded as bit-fields
over 7 characters and, for the last 5 triples, as stone triples
(each need split into character and technique-number by `OWN = 8`).

## 3. Characters

7 starting characters, 80 bytes each at `0xCC0000 + 80 * n`.
Fields include HP/MP words, level, experience words, and the
seven abilities (power, stamina, speed, accuracy, evasion,
magic, magic defence — magic is fourth in the native `Abilities`
order, not fifth as stored). Character elements are the high
nibble of byte 1.

## 4. Shops and progression

Shop inventories and progression (level tables, experience
curves) are **not** in `items.py`; they live in menu/shop data
covered by PKG-MENU / PKG-LEVEL. This package recovers the
static character/item/technique content only.

## 5. Coverage and carry-forwards

| Area | State |
|---|---|
| Items, gear, accessories, use effects | **recovered** (US, E4 sizes) |
| Techniques and groups | **recovered** |
| Starting characters | **recovered** |
| Statistics/progression curves | **carried** — PKG-LEVEL / PKG-PROG |
| Shops | **carried** — PKG-MENU |
| JP differences | **blocked** — no JP ROM (several US/JP address pairs) |
