# R3 Dispatch Tables — Recovery and ROM Verification

| Field | Value |
|---|---|
| Evidence class | **E4 — ROM content** for entry values; **source-derived** for handler bodies, lengths, and index semantics |
| ROM | US, SHA-1 `de5822f4f2f7a55acb8926d4c0eaa63d5d989312` |
| Corpus | `chronotrigger` @ `f4e5f42` |
| Harness | `verification/rom/romlib.py` (23 synthetic tests passing) |

## Method (what was and was not checked)

For each table: the entry count, order, and handler names were read from
the assembly `dw lo16(...)` list; each handler's address was taken from
its `%at($US, $JP)` directive. Every ROM `lo16` entry was then compared
with the handler's low 16 bits, requiring the handler's bank to equal
the table's bank (the bank is context, not stored in the entry).
Boundary was established from the next handler address, and whether
that address is itself a symbol.

**Verified across all 11 tables: every entry matched its assembly
entry, 0 mismatches, 0 unknown symbols, 782 entries total** (sum of
the per-table entry counts: 256 + 20 + 122 + 16 + 33 + 16 + 23 + 23
+ 41 + 224 + 8; the analyzer derives this total mechanically and
asserts entries == matches per table). An earlier draft stated
1,416, which was an aggregation error — no such total exists in
the analyzer output. The ROM
therefore contains exactly the tables the assembly describes. No raw
table or handler code is reproduced here; that would be an extracted
game-content artefact. Where this record names a handler, the name is
a research identifier from the corpus, not a claim about original
copyrighted code.

Entry width is uniformly **2 bytes (`lo16`)**; the table's bank is
implied by the dispatching code, never stored. Indices are byte values
in the dispatching instruction, not offsets into a general array.

## 1. Field-event command dispatch (`EventCommand`)

| Property | Value |
|---|---|
| Address | `0xC05D6E` (file offset `0x05D6E`) |
| Entries | 256 (one per byte value) |
| Distinct handlers | 225 |
| Entry width | 2 bytes (`lo16`) |
| Bank context | `0xC0` |
| Index calculation | byte value of the command, directly |
| End | `0xC05F6E`, the next handler (symbol `EventReturn`) |
| Valid domain | 0–255 by construction |

**Default / unused:** 32 entries point at `EventUnusedCommand`
($01, $3A, $3D, $3E, $45, $46, $6E, $70, $74, $78, $79, $85, $86, $93,
$9B, $A2, $A3, $A4, $A5, $BE, $BF, $C5, $C6, $DB, $E9, $EF, $F5, $F6,
$F7, $FB, $FC, $FD). These have **no defined operand length** in the
converter model and are treated as unknown, never decoded. The
complement is exactly the 224 implemented commands (219 fixed-length
plus the 5 variable-length $4E, $2E, $88, $F1, $FF).

**Duplicates:** exactly one handler is shared — `EventUnusedCommand`,
for all 32 unused ids. Every implemented command id has its own
handler entry, even where handler bodies call shared helpers. The
`$FF` special dispatch (§2) and the variable-length families are
separate mechanisms, not duplicates within this table.

**Regional applicability:** the `%at` directive names the same handler
for US and JP here; the table is verified against the US ROM only.
JP applicability is inferred from the shared `%at` directive, not
ROM-verified.

## 2. Field-event special dispatch (`EventSpecialCommand`)

| Property | Value |
|---|---|
| Address | `0xC0400E` |
| Entries | 20, for `$FF` subcommands `$90`–`$A3` |
| Distinct handlers | 17 |
| Index calculation | `(subcommand − 0x90) * 2` |
| End | `0xC04036`, next handler `EventSpecialCommandAfter` |
| Default | subcommands `$A0`–`$A3` → `EventUnusedCommand`; subcommands below `$90` are **scene** commands (§5), not this table |

Shipped-data check (`verification/rom/analyze_field_scripts.py`):
of 320 `$FF` instructions statically reachable, 245 had subcommands in
`$90`–`$9F` and 15 distinct values; none above `$A3`; `$9D`
(`EventAllowPush`) never occurs in place scripts — it is used by the
game's own scripts, not place scripts. All 20 entries verified against
the ROM.

## 3. Battle-gfx screen-presentation dispatch (`BattleGfxScreenOpcode`)

| Property | Value |
|---|---|
| Address | `0xCD16B5` |
| Entries | 122 |
| Distinct handlers | 121 |
| Entry width | 2 bytes (`lo16`) |
| Bank context | `0xCD` |
| End | `0xCD17A9`, next handler |
| Index calculation | opcode byte, `dw lo16(...)` over 122 entries |
| Default | none declared in the listing; ids 122–255 are outside the table and unindexed by this dispatch |

One duplicate handler appears twice; both occurrences verified.
Note the table's first handler is also the listing's entry handler —
the table is a screen-script opcode dispatch, not the field-event
dispatch, and must not be conflated with it.

## 4. Text-control tables

### 4a. Menu text (`tbl_C2EFD4`)

| Property | Value |
|---|---|
| Address | `0xC2EFD4` |
| Entries | 16 (control ids `0x01`–`0x10`) |
| Distinct handlers | 13 |
| Entry width | 2 bytes (`lo16`) |
| Index calculation | `(id − 1) * 2` |
| End | `0xC2EFF4` (next handler) |

### 4b. World text (`TextCode`)

| Property | Value |
|---|---|
| Address | `0xC25903` |
| Entries | 33 (control ids `0x01`–`0x21`) |
| Distinct handlers | 15 |
| Entry width | 2 bytes (`lo16`) |
| Index calculation | `(id − 1) * 2` |
| End | `0xC25945` (next handler) |

Both tables contain handler groups (e.g. `WorldTextNewLine` /
`WorldTextNewLine` shared entries) and every entry was verified
against the ROM. Text-control ids are **not** field-event commands;
they are consumed by text rendering only.

## 5. Scene-script dispatch (`SceneScriptCommands`)

| Property | Value |
|---|---|
| Address | `0xC30B74` |
| Entries | 16 |
| Distinct handlers | 16 |
| Entry width | 2 bytes (`lo16`) |
| Index calculation | `subcommand * 2`, for `$FF` subcommands `0x00`–`0x0F` |
| End | **`0xC30B94` — one byte before the next handler address `0xC30B95`** |

**Boundary caution (source-derived, flagged):** the next handler is
one byte after the table end. The gap byte is neither part of the
table nor of the handler entry; it is not evidence of a 17th entry.
The 16-entry size is established by the assembly list, and all 16
verified. Shipped-data traversal stops at `$FF` subcommands below
`$90` rather than decoding them through this table, because these
commands hand control to scene scripts outside the place-script
stream; treating them as ordinary instructions would misclassify
the stream.

## 6. Battle dispatch tables

| Table | Address | Entries | Distinct | End |
|---|---|---|---|---|
| `BattleScriptActionCheck` | `0xC1B85F` | 23 | 17 | `0xC1B88D` (= next table) |
| `BattleScriptAction` | `0xC1B88D` | 23 | 23 | `0xC1B8BB` |
| `BattleScriptCondition` | `0xC1B80D` | 41 | 35 | `0xC1B85F` (= `BattleScriptActionCheck`) |

All entries verified against the ROM. `BattleScriptActionCheck` and
`BattleScriptCondition` reuse handlers (17 and 35 distinct of 23 and
41); duplicates are verified, not assumed.

## 7. Battle-gfx script dispatch (`BattleGfxScriptCommand`)

| Property | Value |
|---|---|
| Address | `0xC17A6B` |
| Entries | 224 |
| Distinct handlers | 115 |
| Entry width | 2 bytes (`lo16`) |
| End | `0xC17C2B` (next handler) |

All 224 entries verified. This table is distinct from the
field-event `EventCommand` table despite the similar size.

## 8. Sound song request (`SoundSongRequestTable`)

| Property | Value |
|---|---|
| Address | `0xC70AD9` |
| Entries | 8 |
| Distinct handlers | 2 |
| Entry width | 2 bytes (`lo16`) |
| End | `0xC70AE9` — **not a named symbol** |

The end address is not a `%at` symbol; the boundary rests on the
assembly list length (8 entries) and the verified entries only.

## Coverage summary

| Population | Count | Basis |
|---|---|---|
| Field-event dispatch entries (all) | 256 | E4 ROM-verified |
| Implemented (has a defined length) | 224 | 219 fixed + 5 variable; source-derived length model |
| Unused / no length | 32 | ROM-verified entries → `EventUnusedCommand` |
| Statically reachable from candidate entry points (§PKG-CEVT) | 220 distinct ids | E4, bounded traversal |
| Implemented but never statically reached | 4 ($3B, $3C, $5D, $7B) | E4 negative result, population-specific |
| Gameplay-observed | **unverified** | Population 7 requires original-game execution — not authorised |

The 4 never-reached commands are real handlers
($3B `EventIfDashPressed`, $3C `EventIfConfirmPressed`,
$5D `EventAddByte`, $7B `EventJumpBySpeed`) absent from the 488
candidate place scripts under both strict and converter-style
traversal. This does **not** show they are unused in the game: they
may occur in the game's own scripts, in the 8 skipped or 17
non-candidate script blocks, or in fragments the strict model
stops at. Only the stated population is claimed.
