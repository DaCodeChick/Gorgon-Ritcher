# PKG-CBTL — Battle Scripts, Enemies, Encounters and Targeting

| Field | Value |
|---|---|
| Evidence | **E4** US ROM (pinned SHA-1) + **source-derived** (`chronotrigger` @ `f4e5f42`); no S4 runtime claims |
| Converter source | `native/ct/tools/convert/battle_enemies.py`, `battle_attacks.py`, `battle_party.py`, `btlgfx_*.py` |
| Native layout | `native/ct/src/data/battle_enemies_tables.h`, `battle_attacks_tables.h` |

## 1. Enemy kinds and records

256 enemy kinds. Each kind has a 23-byte record at `0xCC4700`
(5,888 bytes total) and a 7-byte loot record at `0xCC5E00`
(1,792 bytes). Script offsets are a u16 table of 256 entries at
`0xCC8B08`, into bank `0xCC`.

## 2. Enemy script structure (ROM-verified)

Each kind's script is **two lists** (turn and counter), each a
sequence of *parts*. A part is a list of 4-byte conditions
terminated by `0xFE`, followed by a list of actions terminated by
`0xFE` (or `0xFF`, the end of the script — one kind has no end
marker on its last list). Action lengths are fixed per action id
(16 ids, 1–16 bytes).

An independent bounded walk of all 256 scripts using only the
length table decoded **every script cleanly**: 917 parts, 929
conditions, 2,006 actions; no unknown action id, no overrun.
Two additional scripts exist at fixed places `0x8D08` and `0x8D1E`
(2 parts, 2 conditions, 2 and 6 actions).

### Conditions

22 condition kinds (`ALWAYS`, `HALF_LIFE`, `IN_STATE`, `IS_KIND`,
`PRESENT`, `FEW_ENEMIES`, `COUNTER`, `HP_AT_MOST`, `AT_LEAST`,
`AT_MOST`, `WITHIN_32/48`, `NOT_ON_THE_LEFT`, `HIT_BY_*`,
`CHANCE`, `ONLY_KIND`, `FEW_MEMBERS`, `STRUCK_DOWN`). Each
condition carries a target selector, a fighter field, and a value;
the target selector table maps 23 cartridge numbers to
`TargetChoice` values 0–15 plus eight party places (16–23).

### Actions

10 action kinds: `WALK`, `ATTACK`, `TECHNIQUE`, `ONE_OF_FOUR`,
`REPLACE`, `DIE`, `CHANGE`, `COUNT_UP`, `COUNT_FROM_ZERO`,
`RAISE`. `CHANGE`/`RAISE` actions carry a list of field changes
(pairs of field/value), decoded as `SET`/`ADD`/`TAKE` with
duplicates and no-ops dropped by the converter. The 41-entry
`BattleScriptCondition` and 23-entry `BattleScriptAction` /
`BattleScriptActionCheck` dispatch tables are ROM-verified in
`R3-DISPATCH-TABLES.md` §6.

## 3. Attacks and effects

`battle_attacks.py`: 69 steps (24 bytes each) named by the
party's techniques and plain attacks. Step kinds: `HEAL`, `CURE`,
`GIVE_STATE`, `STRIKE`, `DRAIN`, `STEAL`, `HEAL_FOR_LIFE`,
`STRIKE_AGAIN`. Effects are keyed by 17 cartridge kinds mapped to
`EffectKind` values; kinds above `0x0F` are armour effects, handled
with the armour data, not here.

## 4. Encounters and targeting

Targeting is by `TargetChoice` (see §2) plus party places 16–23.
Encounter generation itself (which kinds appear, where) has **no
dedicated converter module**: no `encounter` data path exists in
`native/ct/tools/convert/`. Encounter composition therefore
remains **unrecovered** — it is not in the enemy tables, the
place records, or the world records examined here, and its
location in the ROM has not been established. This is an open
question, not a transfer: it needs a dedicated ROM search
against battle-trigger data (candidate: field `battle` tables
referenced by PKG-WORLD), and is recorded as CBTL-CF-01.

Demonstration battles are a separate, recovered population:
`battle_party.py` extracts 3 shows (points + orders) from
`0xFDB957`/`0xFDB99C`, plus the 256-byte battle random table at
`0xFDBA61` (compare VER-020, field vs battle permutation).

## 5. Coverage and carry-forwards

| Area | State |
|---|---|
| Enemy records, loot, script structure | **recovered** (US, E4: all 256 scripts decode) |
| Condition and action semantics | **recovered** (source-derived, 22 + 10 kinds) |
| Dispatch tables | **recovered** (ROM-verified) |
| Attack steps and effects | **partially recovered** — step/effect decoding stated; damage arithmetic in PKG-BFORM |
| Encounters | **not recovered** — no converter path; location unestablished (CBTL-CF-01) |
| Demonstration battles | **recovered** — 3 shows, orders, random table |
| JP differences | **blocked** — no JP ROM (script table address differs: `0xCC8A58`) |
