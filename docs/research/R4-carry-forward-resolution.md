# R4 Carry-Forward Resolution

| Field | Value |
|---|---|
| Phase | R4 — architecture research |
| Evidence | **S1 / S2** static source semantics + **E4** US ROM aggregate content (`de5822f4…9312`, 4,194,304 bytes); no S4 runtime claim |
| Active corpus pins | `CT@21d4d3d294a559fdac7b7f01661db0d1b462fdd7` (v1.5), `NSHVC@4bd88999197840fb145c3bacb028a2e7639bbf5d` (6.43.1) |
| Reproducible harness | `verification/rom/analyze_r4_carryforwards.py` (deterministic aggregate output) |
| Scope | US static evidence. Japanese parity and gameplay-observed behaviour remain blocked where stated. |

This record reconciles the R3 carry-forward register
([R3-CARRY-FORWARD.md](R3-CARRY-FORWARD.md)) for R4 architecture research. It
does not declare R3's CONDITIONAL PASS unconditional. It resolves, dispositions,
or narrows each row against the evidence now available, and records the exact
blocked remainder.

## 1. Evidence discipline and measurement method

- The US ROM was opened read-only and identified by SHA-1 before analysis. No
  original-game code, upstream converter, or corpus program was executed.
- Aggregate counts marked **E4** come from
  `verification/rom/analyze_r4_carryforwards.py --rom … --corpus …`. The script
  prints counts, ranges, and state-row names only; it prints no script bytes,
  dialogue text, save bytes, graphics, or raw tables. Two runs produced
  byte-identical JSON (`cmp`).
- Behaviour descriptions marked **S1/S2** come from the pinned reconstruction at
  `CT@21d4d3d`. They are static implementation facts and derived semantics, not
  gameplay observation.
- `NSHVC@4bd88999` was used only as comparative presentation/platform material.
  No architectural requirement in this record depends on it.
- The 488-script field-event population is the same conservative/structural
  candidate population used by R3 (place-record-referenced scripts, excluding
  the seven US skip indices). **155,200** strict structural instructions were
  visited. Counts are instruction counts, not executed-call counts.

## 2. Register-level disposition summary

The R3 register has **18 rows**, not 18 unresolved questions. Verification
identifiers grouped in one register row remain grouped below; their individual
constraints are preserved in [R3-CARRY-FORWARD.md](R3-CARRY-FORWARD.md) and in
§13. Each row has one R4 disposition from the closed vocabulary: `resolved`,
`partial`, `dispositioned`, `closed`, or `blocked`.

### 2.1 Disposition register

| Row | Disposition | Basis / blocked remainder |
|---|---|---|
| CEVT-CF-01 | resolved | US static menu/world/help text semantics recovered; JP text path remains CEVT-CF-06. |
| CEVT-CF-03 | resolved | 1,585/1,585 memory operands classified; state identities by semantic ownership (§4); runtime call behaviour remains CEVT-CF-07. |
| CEVT-CF-04 | resolved | US static inter-object call/continuation semantics recovered; runtime nesting/execution remains CEVT-CF-07. |
| CEVT-CF-05 | resolved | US static scene handover/ownership recovered; runtime ending selection/JP remains CIN-CF-01/CEVT-CF-06. |
| CEVT-CF-06 | blocked | Japanese ROM unavailable; JP dialogue/dispatch/usage. |
| CEVT-CF-07 | blocked | Original-game execution is not authorized. |
| CEVT-CF-08 | resolved | US static field-side transformation/joining rules recovered; per-piece visual quality is not a gameplay semantic; JP comparison remains CFIELD-CF-01. |
| CEVT-CF-09 | blocked | Japanese ROM unavailable for byte comparison. |
| CBTL-CF-01 | resolved | US static encounter composition recovered; JP/runtime variation remains blocked. |
| CIN-CF-01 | partial | Static scenes/handover relations recovered; runtime ending selection and JP ending content blocked. |
| CFIELD-CF-01 | partial | Passability/side joining recovered; JP place `0x58` and JP comparison blocked. |
| CART-CF-01 | resolved | US static field/battle animation timing/completion recovered; runtime observation remains CEVT-CF-07. |
| CAUD-CF-01 | dispositioned | Driver-level semantics not pursued; outside authorized depth. |
| VER-011 | resolved | Bounded US state-ownership disposition (§5); no per-address proof; JP parity unverified. |
| VER-001…006 | blocked | Building/running the reference corpus is not authorized. |
| VER-012 | resolved | US save-list inspected statically; JP/runtime save equivalence unverified. |
| VER-020 | closed | US field/battle permutation identity established in R3; not outstanding. |
| VER-022…026, 030–035, 038, 041 | blocked | Runtime or JP evidence not authorized. |

### 2.2 Disposition counts

| Disposition | Rows | Meaning |
|---|---:|---|
| resolved | 9 | US static scope: CEVT-CF-01, 03, 04, 05, 08; CBTL-CF-01; CART-CF-01; VER-011; VER-012 |
| partial | 2 | CIN-CF-01 (ending runtime/JP), CFIELD-CF-01 (JP place `0x58`) |
| dispositioned | 1 | CAUD-CF-01 (driver-level semantics out of authorized depth) |
| closed | 1 | VER-020 (previous US permutation resolution) |
| blocked | 5 | CEVT-CF-06, CEVT-CF-09, CEVT-CF-07, VER-001…006, VER-022…026/030–035/038/041 |
| **Total** | **18** | One disposition per R3 register row |

No R3 row that was blocked is upgraded to US equivalence by a passing synthetic
check or by static source reading.

## 3. CEVT-CF-01 — Menu text controls

**Status: resolved for US static scope.** Three distinct text facilities exist;
they are not one interpreter with different tables.

| Facility | Evidence | Control space | Execution / presentation | Shared concepts | Distinct responsibility |
|---|---|---|---|---|---|
| Menu fixed-text writer | `CT@21d4d3d:src/ct/menu/text_codes.c`, `text_numbers.c` | 16-entry table `tbl_C2EFD4` in `src/ct/menu/text_codes.c`: `0` end/nothing, `1` NewLine, `2` GoTo, `3` Number, `4` Insert, `5` Name, `6` Palette, `7` Tile, `8` Blanks, `9` Mode, `10` Attributes, `11` Hex, `12` NumberBelow, `13–15` Nothing. Bytes `< 0x10` are codes; `≥ 0x10` are tiles. | Writes directly to the menu tile map and its attributes. Immediate and bounded by a per-call letter quota (`how & 0x7F`); `0` terminates. No pause, page wait, button wait, per-letter budget, or insert list. Ends by resetting mirroring/palette attributes while retaining priority/high tile bits. | Numbers, names, attributes, text-pointer advance. | Fixed-layout menu fields, window commands and in-place substitution; no scheduler yield. |
| World dialogue/text reader | `CT@21d4d3d:src/ct/world/text_codes.c` (R2/PKG-WORLD; 33-entry `TextCode`, `$01–$21`) | Codes include stop, pause with length, new line/page/button wait, 8/16/24-bit numbers, names/inserts, attributes, character/item/craft substitutions. Bytes `0x21+` are common-word indices; upper values are letters. | Step-based: draws up to `text_letters_per_call` letters per step, stops and yields to caller; inserts supplied through an insert list. | Numeric formatting, names/inserts, attributes. | Dialogue stream pacing, common-word expansion, caller-driven waits/pages, substitution state. |
| Menu help-text program | `CT@21d4d3d:src/ct/menu/help_text.c` | Variable-width letter program in bank `$CC`; task `2*8`; line bytes `0x0080`, speed `1`. | Draws letters bit by bit into work RAM via a menu task and queues a transfer; distinct from both tile-map writers. | Variable-width glyphs. | Task-driven help line rendering; separate glyph/line pipeline. |

**Conclusion.** Shared concepts (number formatting, names, attribute bytes) do
not establish a shared interpreter. Menu text is immediate tile-map writing with
a call-level quota; world text is a yielder with its own control stream; help
text is a task-driven glyph renderer. R4 must keep separate text semantics for
the three facilities while allowing a shared lower-level string/number service
in a native design. No unification is mandated.

Remaining blocked boundary: JP-specific menu kana/voicing-mark path and JP text
content (CEVT-CF-06 / CEVT-CF-09).

## 4. CEVT-CF-03 — Memory-operand state identity

**Status: resolved for US static scope; the remainder is a justified
state-ownership disposition.** Source: `CT@21d4d3d:src/ct/field/event_memory.c`
and `event_values.c`. The `$48–$4E` commands are 24-bit raw-address operations.

| Command | Semantics | Effective width | Structural uses | State effect |
|---|---|---:|---:|---|
| `$48` `EventReadByte` | 24-bit address, then event-variable number; reads one byte into the variable. | 1 byte read; 1 byte variable write | 389 | Copies an arbitrary state byte into event scratch/variable state. |
| `$49` `EventReadWord` | 24-bit address, then variable; reads a word (little-endian) into the variable. | 2 bytes read; 2 bytes variable write | 122 | Copies an arbitrary state word into event scratch/variable state. |
| `$4A` `EventWriteByte` | 24-bit address, then immediate byte. | 1 byte write | 658 | Direct byte mutation of guest state. |
| `$4B` `EventWriteWord` | 24-bit address, then immediate word. | 2 byte write | 178 | Direct word mutation of guest state. |
| `$4C` `EventWriteVariableByte` | 24-bit address, then variable; writes the variable's low byte. | 1 byte write | 70 | Indirect byte write. |
| `$4D` `EventWriteVariableWord` | 24-bit address, then variable; writes a word. | 2 byte write | 148 | Indirect word write. |
| `$4E` `EventCopyBlock` | 16-bit target, bank byte, length word, inline bytes. Length includes its own 2 bytes; copied byte count is `length − 2`. Bank rule: bank `$7E` targets `$7E`; any other bank value targets `$7F`. | variable block write | 20 | Script-local constants copied into work state. |
| **Total** | | | **1,585** | **0 unclassified addresses** |

`$4E` copied blocks total **204 bytes** (range 3–48 bytes per command). The
address mirror rule rewrites low-bank addresses with offset `< $2000` to
`$7E:0000 + offset` before classification (e.g. `$00:2142` is WRAM `$7E:2142`).

### 4.1 Recovery coverage

- **1,585 / 1,585** operand sites classify into all **34** converter memory
  places; **187** distinct normalized addresses occur.
- The touched converter whitelist covers **3,117 bytes**. **3,109** of those
  bytes have at least one matching state-CSV row; the remaining 8 bytes have no
  state-CSV row. **1,197** are inside a US save block;
  **1,807** are claimed by more than one state area (aliased in the CSV sense).
- Width, persistence, and alias counts are aggregate structural properties, not
  proof that every address is live in one gameplay session.

### 4.2 Logical state identities touched by script operands

| Place(s) / touched bytes | Ops | Command mix | Logical identity / ownership in the touched state | Saved bytes | Aliased bytes |
|---|---:|---|---|---:|---:|
| `$002142` (1) | 3 | `$48`×3 | Unmapped raw/mirror-adjacent address; no RAM row (3 reads only) | 0 | 0 |
| `$7E0105` (5) | 48 | `$48` 22, `$49` 20, `$4A` 4, `$4B` 2 | Left-exit/entry record (`left_place_number`, `left_x/y`, `left_facing`); place-entry handover | 5 | 0 |
| `$7E0110` (2), `$7E011E` (1), `$7E0350` (1), `$7E04FB` (1), `$7E1E10` (1), `$7F1521` (1) | 304 | mostly `$4A` | Field/menu/system control flags: `menu_forbidden`, `pause_forbidden`, `no_fade_in`, `window_shape_work_50`, `song_volume`, `song_change_mark`/sound set, line/map layers | 0 | 1 |
| `$7E01FA` (1), `$7E0380` (4) | 16 | `$48`/`$49`/`$4A` | `battle_song`; scene result/race points/text-place scratch | 0 | 0 |
| `$7E0200` (8) | 37 | `$4C` 13, `$4D` 24 | Message/text-number work bytes; overlaps battle message/technique and field money scratch | 0 | 3 |
| `$7E027E` (51) | 185 | `$48` 15, `$49` 6, `$4A` 26, `$4B` 122, `$4C` 15, `$4E` 1 | World travel/guidance/place signs/walker places/craft kind/epoch position; saved subset is world-travel state | 19 | 3 |
| `$7E0520` (60), `$7E0BD7` (2), `$7E0BE0` (1) | 115 | `$4A` | Palette animation/slots and colour effect; map main/sub-layer flags and colour mixing; overlaps battle graphics/unpack buffers | 0 | 60 |
| `$7E1100` (128), `$7E1600` (128), `$7E1680` (128) | 73 | `$48` 51, `$4A` 22 | Per-object tables (`object_type`, `object_kind`, positions/facing, animation), overlapping battle command window, scene buffer, battle item list, held items | 0 | 384 |
| `$7E1D1A` (4), `$7E1D2A` (2), `$7E1D37` (4), `$7E1DF9` (1) | 94 | `$4A`, few `$4B` | Scroll limits, ground push, layer drift, background waves, battle field places, figure tiles, list attributes | 0 | 11 |
| `$7E2000` (1024) | 53 | `$48` 12, `$4B` 3, `$4C` 24, `$4E` 14 | Screen palettes/window colours (shared presentation state), overlapping field palette/animation scratch | 0 | 798 |
| `$7E2600` (560) | 347 | `$48` 131, `$49` 89, `$4A` 1, `$4C` 3, `$4D` 123 | Persistent member records (HP/MP/stats/equipment/techniques), overlapping battle HP/accessory views | 560 | 3 |
| `$7E2830` (7) | 4 | `$4C` 4 | Counted techniques | 7 | 0 |
| `$7E2837` (32) | 8 | `$48` 4, `$4C` 4 | Known/group techniques | 32 | 24 |
| `$7E2980` (9) | 129 | `$48` 126, `$4E` 3 | Party membership/roster and related setup; saved | 9 | 0 |
| `$7E29AC` (1), `$7E29AE` (1), `$7E2A21` (1) | 65 | `$4A` | Fixed battle orders, current song/members-joined, battle formation/scene marks | 2 | 1 |
| `$7E2C23` (48) | 1 | `$4E` | Character/member names | 48 | 42 |
| `$7E2C53` (3) | 7 | all `$48–$4E` | Party money | 3 | 0 |
| `$7F0000` (512) | 31 | `$48` 19, `$4A` 3, `$4B` 3, `$4C` 6 | Story progress, opened chests, second-bank area; persistent campaign flags | 512 | 92 |
| `$7F0400` (384) | 65 | `$4A` 52, `$4B` 13 | Tile-slot speeds/pictures/lists; overlaps scene unpack buffer and world scripts; transient | 0 | 384 |

**Ownership / lifetime classification.** Persistence and semantic importance are
independent properties. Unsaved state can be essential to arithmetic behavior,
RNG consumption, interpreter continuations, scheduler ordering, cross-subsystem
communication, battle/scene handovers, animation completion, temporary gameplay
effects and other observable behavior. State is classified by semantic
responsibility, ownership, lifetime, access behavior and observable
consequences—not by whether a save block contains it. Labels such as "scratch"
or "work" in the source state rows are names, not proof that a state is
semantically discardable.

- **Persistent semantic state:** campaign state covered by the eight save blocks
  (§5): 2,100 bytes, 205 aliased inside. Script operands touch 1,197 of those
  bytes (member records, techniques, party, money, names, story/chests, world
  travel, small carry-over flags). These become semantic campaign fields.
- **Transient semantic state:** unsaved state with an observable role, such as
  RNG indices apart from the saved between-battle index, event object
  continuations and call stacks, per-place object/pose/animation state, battle
  clock/action state, scene tasks and frame state, and handover/transfer values.
  It is owned and modelled by its domain even though normal campaign saves do
  not persist it.
- **Intentional shared state:** named cross-subsystem roles such as member
  records shared by field/menu/battle, party membership, story/chest flags,
  battle handover records, palettes/ground, and scene/field entry state. These
  become typed owners plus explicit handover interfaces.
- **Context-dependent storage reuse:** the same original bytes carry different
  semantic states in different execution modes; for example the bulk of the
  cross-area aliases are field/object state in one phase and battle-graphics,
  menu or world state in another. The semantic states are kept; the address
  overlap is not.
- **Incidental implementation scratch:** reusable temporaries with no
  observable role beyond the operation that uses them (e.g. a temporary fetch
  decoded by `$48/$49` into an event variable). Only state in this category may
  be dropped without a semantic model.
- **Unresolved alias behavior:** bytes whose semantic role has not been
  established. No native field is created from an address. They remain open,
  and any later recovered observable role becomes semantic state under its
  owning domain.

`$48/$49` writes to the event variable area are interpreter execution state,
not guest entity state; they are included in the instruction count and scoped to
event execution state.

## 5. VER-011 — Aliased state classification and disposition

**Status: resolved as a bounded state-ownership disposition.**

### 5.1 Metric correction and current counts

The R1 figure ("53,727 of 88,718 declared bytes") is reproducible only when each
CSV row is expanded by `count` alone (ignoring element width) and the JP file is
excluded: 9 US area files, **88,718** distinct byte addresses, **53,727**
claimed by more than one area. With element widths applied (the byte-accurate
reading), the same 9 US area files give **90,397** distinct bytes and **57,977**
aliased bytes (57,981 including the JP file). That is a methodology correction
to the earlier metric, not a contradiction of the aliasing finding; the
qualitative conclusion (pervasive, non-partitional filing areas) is unchanged.
Across all ten files, **63** fields carry the phrase "for the moment" (411 bytes:
world 23, field 20, battle 11, menu 6, sound 2, btlgfx 1), matching R1's field
count.

### 5.2 US save-block ownership from ROM

The save-block list is ROM content at `$FF:FA7B` (8 entries × 5 bytes: u16
offset, bank byte, u16 length; low-bank `< $2000` entries mirror `$7E:0000`).
The list resolves to **8 ranges, 2,100 unique bytes**:

| Range | Bytes | Logical ownership (state rows inside) | Aliased bytes inside |
|---|---:|---|---:|
| `$7E:2400–$7E:29AF` | 1,456 | bag items/counts, member records, technique counts/known, party, battle setup/options, game/message/button settings, save counters, New Game+ counter, fixed battle orders, between-battle RNG index, current song/members joined | — |
| `$7E:2C23–$7E:2C55` | 51 | character/member names, party money, kept cursor bytes | — |
| `$7E:2C7C–$7E:2C99` | 30 | kept menu cursors | — |
| `$7E:0400–$7E:040F` | 16 | play-time frames/digits, play-time stop, field button settings | — |
| `$7E:0100–$7E:010F` | 16 | place number, arrival column/row/facing, left-exit record, last-entry record, line-interrupt flag | — |
| `$7F:0000–$7F:01FF` | 512 | story progress, chests opened, second-bank state | — |
| `$7E:027E–$7E:027F` | 2 | world travel mode (before/current) | — |
| `$7E:0290–$7E:02A0` | 17 | world epoch/dactyl positions/status, saving-forbidden flags | — |
| **Total** | **2,100** | | **205** |

The saved ranges are the authoritative persistence ownership boundary for the
original game, not a native save format. Some saved bytes are storage overlaps
with another subsystem's row (e.g. a field screen flag and `battle_setup_flags`
fall inside saved blocks). Being saved does not prove semantic ownership, and
being unsaved does not prove low importance; a native design preserves
semantics, not the block layout.

### 5.3 Disposition for remaining aliases

VER-011 is resolved as a bounded state-ownership disposition. It does **not**
claim that non-saved bytes are semantically unimportant. The six categories from
§4 apply:

- **Saved aliased bytes (205):** persistent semantic state; where two areas name
  one saved byte with different roles, source evidence decides which role is
  persistent (e.g. member records vs battle HP views; names vs visual name
  views). Duplicated labels for one logical state need no separate native
  fields. A source label such as "scratch" inside a save block does not prove
  the byte is discardable if an observable role exists.
- **Cross-subsystem handover bytes (not necessarily aliased in CSV):** transient
  semantic state. Battle handover (`battle_party_places` 15 bytes,
  `battle_enemy_records` 96 bytes, `battle_square_walls` 512 bytes,
  `battle_setup_flags`, `battle_options`) and field scene entry state become
  typed handover/context values, not shared RAM.
- **Script-whitelisted state (3,117 bytes; 1,807 aliased):** mapped by logical
  identities in §4.2. Each recovered role is persistent, transient semantic
  state, or handover state as appropriate. Presence in the converter whitelist
  or in a save block does not by itself decide its category.
- **Remaining non-saved aliases (57,977 − 205 = 57,772 byte-accurate US bytes):**
  dispositioned for native-layout purposes as context-dependent storage reuse
  or unresolved alias behavior, **not** as proven incidental scratch. Evidence
  for context-dependent reuse is the cross-mode alias structure (`btlgfx+field`
  11,158; `btlgfx+field+menu` 9,061; `btlgfx+field+world` 6,574; `field+menu`
  5,568; `field+world` 5,273), and field/menu/battle/scene/world phases are
  mutually exclusive except through explicit handover. No native field is
  created from these addresses. Every transient semantic role recovered by
  CEVT-CF-03, CBTL-CF-01, CART-CF-01, CEVT-CF-04/05 or related records is
  represented under its owning domain whether or not it is saved. Bytes with no
  recovered role remain unresolved; a later proven observable role is added to
  the semantic state catalogue rather than dismissed because it is unsaved.

This closes VER-011 as a bounded ownership disposition, not a per-address proof
of every byte and not a claim that unsaved state is incidental.

## 6. CEVT-CF-04 — Inter-object invocation and continuation

**Status: resolved for US static scope.** Source:
`CT@21d4d3d:src/ct/field/event_functions.c`, `event_run.c`,
`event_party_formation.c`, `event_player_control.c`.

- **Object identity:** place-local object index in a **64-object** table
  (`LEVEL_BYTES = 0x80` words per level = 64 objects; objects loop by two-byte
  record stride but indices used are the slot indices `0…63`). Each object's
  script starts with a 16-entry function-pointer row (`function_start`:
  `object_index * 16 + function_number * 2`).
- **Call operand encoding:** the second byte after a call command carries the
  requested level in its high nibble (`what >> 4`) and the function number in
  its low nibble (`what & 0x0F`). `$02–$04` name an object slot directly;
  `$05–$07` name a party place (byte `0,2,4` indexes the `leader_object` table;
  an empty place is skipped). Commands are 3 bytes long.
- **Execution state:** each object has `object_script_level` (`0…7`, 7 = idle)
  and eight saved-position slots (`level * 0x80 + object`). A call can preempt,
  defer, or drop; this is a **call stack**, not a scheduler priority queue.
  Scheduler cadence is separate (PKG-TIMING/PKG-EVENT).

| Command | Count | Semantics |
|---|---:|---|
| `$02` `EventCall` | 3,391 | Fire-and-continue. Ignored if target functions off/out of play/script switched off. Requested level `<` target's current level → preempt immediately: save caller position, switch to function start. Same level → call lost. Less urgent level → save function start in that level slot if empty, for deferred execution. |
| `$03` `EventCallWaitStart` | 260 | Retry each frame until target is valid/functions enabled and requested level is more urgent than target's current level; then begin and advance. Invalid target advances immediately (skip). |
| `$04` `EventCallWaitEnd` | 3,565 | Two-phase: first phase waits for function start as `$03`; on start sets caller's `object_awaits_call` flag and stays at command. Second phase (`EventAwaitObject`) continues waiting until target becomes invalid or its current level is no longer more urgent than the requested level (target level ≥ requested); it then clears the wait flag and advances. |
| `$05` `EventCallMember` | 1,023 | `$02` with party-place object lookup; empty place skipped. Observed operands: `0` 331, `2` 400, `4` 292. |
| `$06` `EventCallMemberWaitStart` | 145 | `$03` with party-place lookup; empty place skipped. Observed: `0` 99, `2` 32, `4` 14. |
| `$07` `EventCallMemberWaitEnd` | 816 | `$04` with party-place lookup; empty place skipped only before the call has begun (after beginning, the object is taken as-is). Observed: `0` 232, `2` 242, `4` 342. |
| `$00` `EventReturn` | not a call | Clears the current level's saved slot; scans toward higher (less urgent) levels for a non-zero saved position and resumes it. At level 7 it stays at the command (rest). A saved position of 0 means "nothing saved". |

Across 9,200 call instructions, **61** distinct object operands occur for
`$02–$04`, and requested levels `0…6` occur (level histogram:
0: 248, 1: 1,494, 2: 359, 3: 2,042, 4: 3,062, 5: 660, 6: 1,335; level 7 never
appears as a requested level). Commands can be statically counted, but which
calls execute, how deep nesting reaches, and how many simultaneous objects wait
are **runtime-dependent** and remain blocked (CEVT-CF-07).

**Continuation/lifecycle rules established statically:** object participation
invalidates calls (out-of-play bit `object_type & 0x80`, script-delay top bit,
`object_functions_off`); waiting callers release when the target becomes invalid;
place entry/restart resets saved slots and sets level 7; a target's function
table and saved stack are per-object, place-local state. A native design must
preserve the four observable call modes and invalidation behavior; it need not
copy the 8×128 layout.

## 7. CEVT-CF-05 — Scene handovers

**Status: resolved for US static scope.** Source:
`CT@21d4d3d:src/ct/field/event_special_scenes.c`, `event_run.c`,
`screen_shapes.c`, `src/ct/system/scene_loader.c`, `src/ct/scene/scene_main.c`,
`src/ct/scene/scene_tasks.c`, `src/ct/system/scene_frame.c`.

### 7.1 Initiation and ownership

`$FF EventSpecialScene` (operand byte) has three branches:

| Operand | Count (488-script population) | Action |
|---|---:|---|
| `< $80` | 36 commands (13 distinct scene numbers) | Fade screen to black while the field continues; switch off transfers; call `SystemSceneStartEntry(number)`. |
| `$80–$83` | 39 (`80`:1, `81`:16, `82`:19, `83`:3) | Tunnel entry variants, **not** scene program starts; remain field-owned. |
| `$90+` | 245 commands, 15 distinct values | `EventSpecialCommand` subcommand family operates on the field; not a handover. |

Scene numbers reachable by `$FF` `< $80` (after `SCENE_MASK = 0x1F`):
`0, 1, 2, 3, 4, 6, 7, 9, 10, 11, 13, 14, 15` (13 scenes). Observed per-scene
counts: scene 0: 4 commands/4 scripts/4 places; 1: 8/4/4; 2: 2/2/2; 3: 12/6/6;
4: 1/1/1; 6: 1/1/1; 7: 1/1/1; 9: 2/2/2; 10: 1/1/1; 11: 1/1/1; 13: 1/1/1;
14: 1/1/1; 15: 1/1/1. **Scene 5** is started by the field effect path
`FieldEffectToScene` (`screen_shapes.c:365`) with number `$85` (`KEEP_PICTURE |
scene 5`) after `FieldPrepareBattle`/blank waits. Scenes 8 and 12 are not
referenced by `$FF` in this candidate population; no other `SystemSceneStartEntry`
call site exists in the source tree (status of unused/skipped/JP content is not
asserted).

Flag bits: `0x20` `NO_MUSIC` (29 commands), `0x80` `KEEP_PICTURE` (effect-11
start only here), and bit `0x40` occurs on 16 commands whose scene numbers are
0, 1 or 3; `0x40` is not a global scene-loader flag but is consumed
scene-specifically (e.g. race `WATCHED`/`ONLY_THE_BIKES`, warp `SHORT_FORM`).
`SceneClearAll` preserves the old picture when `KEEP_PICTURE` is set and avoids
silencing music when `NO_MUSIC` is set.

### 7.2 Execution ownership, completion, return

`SystemSceneStartEntry` → `SystemSceneStart` → `SceneRun`. The loader points the
frame/line interrupt jumps at service handlers, sets `scene_number`, unpacks the
scene program into work RAM at `$3000` (packed table entry 2), and enters
`SceneRun`. `SceneRun` clears scene RAM/registers (or preserves the picture),
dispatches setup at `(scene_number & 0x1F)*2` in the scene program, sends
colours, waits a blank, runs frame work, enables the scene NMI, and repeats
steady work until `scene_over_or_bank_start != 0`. It then turns off NMI/HDMA,
darkens, stops sound, and calls `FieldEnter()` — a fresh field-place entry.

**It is a terminal handover, not a call/return into the field event stream.**
The field event interpreter, object scripts, queue and call-stack positions do
not continue across the scene; the scene has its own program and its own object
slots run by `SceneObjectA/B` as frame tasks. Scene tasks use a 16-entry
frame-task list and an 8-entry vblank-task list, with add/remove and replace
operations; the scene script interpreter (`SceneScriptCommands`) writes those
lists. Scene task scheduling and field event
scheduling are distinct mechanisms with distinct state.

**What remains:** which scene a player reaches, and the command-order
consequences inside scene content, depend on field-script branches and runtime
state (blocked: runtime observation). Scene content is recovered as static
structure in CIN-CF-01; JP scene-program relocation/parity remains blocked.

## 8. CART-CF-01 — Animation timing and sequencing

**Status: resolved for US static scope.** Sources:
`CT@21d4d3d:src/ct/field/event_object_animation.c`,
`object_poses_run.c`, `object_poses.c`, `object_shown.c`,
`src/ct/btlgfx/fighter_animation.c`, `src/ct/btlgfx/script_animations.c`,
`native/ct/tools/convert/field_figures.py`.

### 8.1 Field object animation model

- **Data shape (S1):** 192 look animation sets. Each set has four facing
  subsequences and four steps per animation; a step's pose is `0xFF` at the end
  of a pose list, and a step's duration is a u8 frame count with `0` marking
  end/unused.
- **State per object:** `object_animation` (looped/current), `object_counted_animation`
  (play), `object_animation_kind` ∈ {movement-following 0, loop 1, counted 2,
  still 3}, `object_animation_step` (u8; `0xFF` = restart marker), `object_pose_ticks`
  (u8 frame countdown), `object_animation_turns` (`0` not begun, `1` done, else
  times+1), and `object_pose_lists` / `object_pose_times` pointers chosen from
  the look record.
- **Tick:** `ObjectAnimationTick` runs for objects as they are shown each frame
  (via `show_object`; objects outside the view do not tick, and a non-zero
  counted-play count on an object that leaves the view is clamped to `2` by
  `ObjectShownCheck`). If `pose_ticks` is nonzero it decrements and returns
  unless it reaches 0. On expiry the object is queued: type 0 at the front,
  other non-hidden types at the back (party types 1/2 at the front once when
  `party_placed_flag == 2`), duplicate queue entries are rejected, and a
  successful queue increments the step. The duration of the new step is read;
  `0` means end: the first step's duration is taken and the animation restarts
  (step 0), except counted play decrements `turns` by 2 (from >2) and restarts;
  with `turns` at 1 or 2 it becomes 1 ("done") and the step is decremented so
  the last valid pose stays. `EventPlayAnimation` sets `turns = 2`;
  `EventPlayAnimationTimes` sets `turns = N + 1`.
- **Modes and commands:** `$AA EventLoopAnimation` sets looped animation and
  starts at the beginning; `$B3/$B4` seed animation 0 (stand) / 1 (walk);
  `$AC EventShowStillPicture` fixes a pose; `$AE EventResetAnimation` returns to
  movement-following pose 0. `$AB` plays once and **stalls the calling script each
  frame until `turns == 1`**; `$B7` plays N times identically; both end by
  returning to the prior looped animation or to movement-following (`$FF` = no
  loop). `ObjectAnimateWalk` chooses stand/walk/run from movement speed unless
  the mode is an explicit loop/still/counted play. Still objects return to the
  loop when movement resumes.
- **Queue/render coupling:** `ObjectPosesRun` builds queued poses until the
  frame's rendering line limit (`pose_line_limit`, a throughput deadline) is
  reached. `ObjectPoseLookUp` uses the facing list + `(animation<<2)+step`;
  `0xFF` ends a non-counted loop, takes the first pose and sets the restart
  marker. `ObjectPoseLookUp` in counted mode accounts for remaining turns at
  end-pose visits.
- **Observable timing unit:** frame counts in the field frame loop (fixed
  60 Hz-derived field cadence in original hardware terms). The scanline cut-off
  is an incidental per-frame rendering budget, not an animation duration.

### 8.2 Battle figure animation (distinct from field)

- Party fighters use per-pose step lists and per-step durations from the same
  `pose_data` family; `find_member_animation` selects the look's animation row
  and pose; `animate_member` searches forward (wrapping to step 0) for a nonzero
  duration, computes **`frames = max(1, duration / 5)`** (integer division by
  `PACE = 5`), and stores the next frame wait. Only one picture is built per
  animation round; fighters that could not build get priority next round.
- Enemy fighters use eight-frame lists (`FRAMES = 8`, `MOST_FRAMES = 4` steps
  per animation), load frame times through a fifth-duration lookup table at
  animation load (`enemy_time_fifths`), and advance with the same countdown
  pattern. Missing pictures defer and increment the wait, preserving the same
  fairness mechanism.
- Script-side animation (`BattleGfxScriptStartAnimation`, `Play`,
  `PlayOnce`): `PLAY_ON` loops and continues the script immediately; `PLAY_ONCE`
  starts once and holds the script until the fighter/sprite animation counter
  clears, with per-target mark handling (a second `PlayOnce` for all targets in
  one action does not restart). This is a synchronization contract between
  action scripts and presentation, not merely decoration.
- **No hardware timing obligation:** animation capacity/fairness (one picture
  per round, scanline budget) must be modelled as a scheduling policy if
  original pacing is to be preserved; it is not a requirement to emulate a
  scanline counter or a SNES PPU.

| Animation command | Count | Distinct operands |
|---|---:|---:|
| `$AA` LoopAnimation | 6,058 | 67 |
| `$AB` PlayAnimation | 715 | 46 |
| `$AC` StillPicture | 2,730 | 229 |
| `$AE` ResetAnimation | 1,036 | 52 |
| `$B3` LoopStanding | 294 | 44 |
| `$B4` LoopWalking | 304 | 32 |
| `$B7` PlayAnimationTimes | 261 | 30 (times: 14 distinct values) |

## 9. CEVT-CF-08 / CFIELD-CF-01 — Field-side scenery and passability

**Status: resolved for US static/converter scope; JP place `0x58` blocked.**
Evidence: `CT@21d4d3d:native/ct/tools/convert/field_sides.py`,
`field_side_patches.py`, and the side modules imported by them; PKG-CFIELD.

- **Three representations kept distinct.**
  1. **Original ROM content:** 512 place records, 201 decompressed layouts,
     ground/over tile sets and sheets, palette data (PKG-CFIELD §§1–6). Original
     gameplay displays a 16-tile view; no side art exists in the cartridge.
  2. **Converter-generated intermediate/authoring data:** side modules
     (`field_side_*`) and `field_side_patches.py` (304 side-patch entries, 1 end
     patch entry; `COPIED` has 4 overlay entries over 2 places). These are
     converter tables, not upstream script patches and not original game data.
  3. **Converted presentation data:** generated `side_sets`, `side_tiles`,
     `side_looks`, `side_art`, `side_over_art`, `place_rooms` and per-place side
     references emitted for a wide-window presentation.
- **Joining semantics recovered statically:** (a) a uniform-colour rim extends
  in its own shade; (b) otherwise pieces are taken from the same-art maps and
  placed so adjacent tiles either coexist in some place or are cut along the
  least-difference line into new tiles; (c) `COPIED` scripts/layers overlay map
  areas before side derivation; (d) coast/sea/hut/room/sky special generators
  handle exceptional shapes; deterministic pseudo-random choice is used by the
  wide-side generators (`field_sides.py`, `scene_planes`-style quilting lives
  separately in scenes). Per-piece visual joining quality is **not measured**
  and remains an aesthetic/converter validation question, not a gameplay
  semantic. The engine must not reproduce the converter's internal
  representation or random algorithms; it needs only the expressed wide-view
  presentation capability and optional converted content.
- **Passability:** already recovered in PKG-CFIELD §3 (two ground levels,
  shape/push/door/height rules, leader interaction); no new US semantic gap was
  found. R3's CFIELD-CF-01 remains blocked only for the JP-specific place data
  (`place 0x58` differs in the unavailable Japanese ROM) and JP comparison.

## 10. CBTL-CF-01 — Encounter composition and generation

**Status: resolved for US static scope.** Source:
`CT@21d4d3d:src/ct/field/event_map_change.c`, `event_characters.c`,
`battle_handover.c`, `battle_return.c`, `place_requests.c`,
`src/ct/battle/battle_setup.c`, `enemy_records.c`, `src/ct/btlgfx/...`.

### 10.1 The finding

There is **no dedicated encounter table or encounter-generation algorithm** in
the engine. Encounters are **field-script-driven compositions of enemy objects**:

1. **Placement/creation.** Field event scripts create enemy objects with
   `$83 EventLoadEnemy` (`1,471` occurrences in `264` scripts/places; `237`
   distinct enemy-kind operands in range `0–250`; `722` distinct
   kind/place-operand pairs). The command sets the object's type to `TYPE_ENEMY`
   (5), loads looks/graphics from the 10-byte enemy look records, assigns the
   battle sprite slot from the third command byte, and with the high bit of
   that place byte sets `TYPE_ENEMY_2` (6; the "apart"/second kind). Enemy kinds
   `≥ 0xF8` use ROM figure tiles directly and large objects complete setup in a
   second pose step. Scripts also set the object's map position/facing and drive
   its movement/behaviour scripts; there is no separate encounter-placement
   record consumed by battle setup.
2. **Trigger.** Battles enter only through field event `$D8 EventBattle`
   (`522` occurrences in `192` scripts/places; `62` distinct setup/options byte
   pairs). It stores two immediate bytes (`battle_setup_flags`, `battle_options`),
   sets field request bit `BATTLE_FLAGS` (`0x21`), disables player control, and
   stalls the calling script each frame until the request completes. The main
   loop's field request handler (`place_requests.c`) calls `FieldPrepareBattle`
   and runs the battle; `FieldEffectToScene` is the only other
   `FieldPrepareBattle` call site (preparing the scene transition). No random
   step-encounter path, encounter-rate table, or world-map encounter command
   exists in the engine source.
3. **Candidate discovery.** `FieldFindEnemies` scans place objects from the last
   object down to index 2 (object 0 is the place; party objects are first),
   accepting objects that are drawn or marked for battle, type 5 or 6, and
   inside view columns `1–14` and rows `1–13` relative to the view's tile
   corner. Up to **12** candidates are
   stored, terminated by `$80` (`CANDIDATES = 12`). If none exist, the battle
   is skipped and the party is gathered.
4. **Formation construction.** `FieldTellBattleEnemy` chooses at most **6**
   (`CHOSEN = 6`) candidates, in scanned order. For each candidate with a
   battle-sprite slot below `0xC0` it derives the slot from `object_first_tile`
   (`VRAM >> 3`, two slots per unit, minus 4), records the object under that
   slot in `battle_slot_objects`, and writes a **12-byte** battle enemy record:
   tile column/row relative to view corner, sub-tile pixel x/y (`& 0x0F`), enemy
   kind (`object_kind`), pose (or 0 for size bits `≥ 3`), flags (`object_size
   & 3`, `0x40` for type 6, `0x80` for drawing state), palette index
   (`object_palette >> 1`), and tile graphics bank/address. Eight battle enemy
   slots are cleared first (`0xFFFF` at field kind offset) and slot-object entries
   are initialized to `0xFFFF`.
5. **Battle handover context.** `FieldPrepareBattle` → `FieldTellBattle` copies:
   - **ground:** a 16×16 tile slice from both map property planes at the view
     corner into `battle_square_walls`, plus 512 bytes of shown palettes;
   - **party:** up to 3 members, 5 bytes each (tile column/row relative to view
     corner, sub-tile x/y, pose), and party sprite depth flags modified by
     `battle_setup_flags & 0x10`;
   - **enemies:** the formation above;
   - **picture:** map tile-map addresses, layer visibility/blending/mixing value,
     fixed colour, background mode 9, and 12 scroll positions (start/home).
   The field's RAM region `$0920–$1E00` (0x14E0 bytes: objects, settings,
   scripts) is saved to bank `$7F` before battle and restored after; the game
   keeps leader arrival position/facing for the return.
6. **Battle initialization.** `BattleSetUp` copies the party from saved records
   (equipment/defence/stats), builds enemy records from the 23-byte enemy-kind
   record table (`BattleMakeEnemyRecord`), initializes the 8-slot formation list
   from `battle_formation`, command/item/equipment lists, clocks, gauges,
   status marks and loot flags; `BattleListFighters` counts the party and marks
   held-back enemies; `draw_order_of_fighters` and `draw_order_of_enemies`
   construct randomized order arrays using the battle RNG streams. Demonstration mode is flagged by `battle_setup_flags & 0x20`
   (`DEMONSTRATION`).
7. **Flags actually used by content.** Setup byte bits observed (522 triggers):
   bit0 39, bit1 260, bit2 15, bit3 2, bit4 301, bit5 4, bit7 254 (no bit6).
   Options byte bits: bit4 6, bit5 9, bit6 244, bit7 128. Source roles recovered:
   setup bit1 (`0x02`) → battle window layout (`battle_open_close`); bit2
   (`0x04`) → enemies-only actors / free party squares (`action_actors`,
   `fighter_boxes`, common CSV); bit4 (`0x10`) → party depth/priority; bit5
   (`0x20`) → demonstration; bit7 (`0x80`) → menu-turn behavior; bit0 → party
   pose path. Options bit5 (`0x20`) → losing is allowed; bit6 (`0x40`) → music
   stays on; bit7 (`0x80`) → party stays apart after battle. Other read sites
   use the kept/cleared copies; no generic `encounter` object exists.
8. **Return.** `FieldReturnFromBattle` restores field memory and scripts, places
   fighters back from battle lists (`FieldPlaceFighters`), runs place script
   `0x86`, reloads map/tiles/windows/letter map, and regathers followers unless
   `STAY_APART`; loss without `LOSING_IS_ALLOWED` enters game-over, broken-off
   battle may re-enter the place depending on flags.

### 10.2 What this establishes and what remains open

- **Established:** encounter composition is a script-and-object mechanism, not
  a hidden data table. Enemy kind data (23-byte records, 7-byte loot), looks,
  scripts, battle rules and presentation tables are separate data-driven inputs.
  Formation size/order, on-screen positional filter, slot mapping, type-2
  marker, flag bits, field ground/palette/picture handover and post-battle
  restoration are recovered semantic responsibilities.
- **Conditional/regional variation:** variation is encoded by field-script
  branches and object placement (e.g. 62 distinct setup/option pairs; many
  enemy kinds/pairs), but which branches execute and how encounters differ by
  region/revision cannot be measured without runtime execution and a JP ROM.
  Do not invent a central encounter schema; content needs an encounter
  descriptor or script capability that can express enemy-object placement,
  kind references, trigger conditions, setup/options flags and formation
  selection. That is a content-model requirement for R4, not a finalized schema.
- **Conversion obligation:** an offline converter must retain enemy object
  placement/kind/palette/graphics-slot semantics, field-trigger scripts, setup
  and options bytes, 6-of-12 candidate rule and 8-slot mapping, 16×16 ground/palette
  and picture context, party placement, and post-battle restoration. It must not
  fabricate an encounter table from the absence of one upstream.
- **Blocked:** JP parity, execution-conditioned encounter frequency/sequence,
  runtime proof.

## 11. CIN-CF-01 — Cinematic and ending content

**Status: partially resolved.** Static scene structure and scene-start
relationships are recovered; ending selection execution and JP/runtime parity
remain blocked.

- **Per-scene static content recovered (S1/S2 + E4 containers):** the scene
  program is a packed program (`CT@21d4d3d:native/ct/tools/convert/scene_program.py`,
  `scene_core.py`, `scene_race*.py`, `scene_flight.py`, `scene_craft.py`,
  `scene_future.py`); it contains scripts for two scene objects, sprite lists,
  tables, and 73 packed art pieces (documented in PKG-CINEMA). Scene files
  recover distinct scene behaviours: title (pendulum picture, title sprites,
  wave ground), bike race (course/speeds/steering/boosts/points, rival/watched
  form, bumps, ground/bikes/sprites/uploads/views), flight/ending (ground/
  landscapes day/night, moon, balloons, fireworks, flyer, names, scroll/
  star-fall, full staff roll in flight), craft (rock/cabin/sparks/turns/ground
  scroll/window), future-refused (lights, colours, exit), warp (turning ground/
  window/flashes; short form flag), turning picture/stars, whirl (pattern +
  four figures), staff roll scenes 12/13 (drifters/letters/maps/music/task),
  fades/transfers/numbers/text/sound/task/part lists. Explosion of all
  per-frame numeric content is not claimed; the scene source files and
  converter modules are the static evidence.
- **Scene start/selection:** `$FF` `< 0x80` in field event scripts is the only
  field-driven scene entry; observed scene references in the US candidate
  population are listed in §7.1. No central ending-selector function exists:
  branching on campaign state lives in field event scripts before `$FF`.
  Scenes 10/11/14/15 are the flight/ending family and scene 13 the staff-roll
  scene in field scripts; `the_end.py` also patches the ending place 0x58/0x5A
  script references and differs in JP. Scene 5 (`$85`) is the effect-11 scene.
  Scenes 8 and 12 are not reached from this population's `$FF` commands; this
  remains a static population statement, not a proof of dead content in
  unused/skipped/JP data.
- **Handover completion:** scene tasks set `scene_over_or_bank_start`; `SceneRun`
  shuts down and calls `FieldEnter()`. The field event script does not resume.
- **Blocked remainder:** exact ending chosen at runtime (branch conditions and
  gameplay state), ending sequence observation, JP ending differences, and any
  runtime-only scene state. CIN-CF-01 is therefore partial until authorized
  runtime evidence and JP supply exist.

## 12. VER-012 — RNG state persistence (newly answered in US static scope)

**Status: resolved for US static scope.** R3 marked this blocked on save
inspection; the authorized US ROM supplies the save-block list statically.

- The ROM save list includes `$7E:2400–$7E:29AF`; `$7E:29AD`
  (`draw_place_between_battles`, battle RNG index carried between battles) is
  saved. It is the **only** RNG field in a save block (verified against all
  random/draw/seed state rows).
- Not saved: field RNG index `$7E:01F8`, scene RNG state `$7E:0386`/`$7E:039B`,
  active battle draw indices `$7E:0026`/`$7EB3E6`. The field stream is seeded
  from the low byte of `play_time_frames` (`$7E:0400`), which is inside a saved
  block, at each place entry; its index itself is not saved. Active battle
  indices are seeded from `draw_place_between_battles` at battle start; only the
  between-battle index is written back at battle end (R2 PKG-RNG asymmetry).
- **Architecture consequence:** persistence keeps semantic play-time state and
  the between-battle RNG index for original content; field/scene/active-battle
  indices are re-derived/reset according to stream rules, not blindly serialized.
  JP/runtime save equivalence remains unverified; no native SRAM layout is
  implied.

## 13. Remaining blocked/dispositioned items (unchanged)

| Item(s) | Status | Exact missing evidence |
|---|---|---|
| CEVT-CF-06, CEVT-CF-09 | Blocked | Japanese ROM (JP dialogue, dispatch applicability, command usage, three same-address lists byte comparison). |
| CEVT-CF-07 | Blocked | Original-game execution for gameplay-observed command coverage. |
| CAUD-CF-01 | Dispositioned — not pursued | Driver-level SPC700/DSP semantics out of authorized depth; structural music/sample content only. |
| VER-001…006 | Blocked | Building/running reference corpus for equivalence, byte-exact rebuild, routine equivalence, driver equivalence, coverage, false-negative rate. |
| VER-022…026, 030–035, 038, 041 | Blocked | Runtime observability/execution. |
| CIN-CF-01 remainder | Blocked | Runtime ending selection/sequence; JP ending content. |
| CFIELD-CF-01 remainder | Blocked | JP place `0x58` and JP map/position comparison. |
| VER-020 | Closed | US field/battle permutation byte identity already established in R3. |

## 14. Consequences for R4 architecture

Architecture recommendations in [R4-architecture-research.md](R4-architecture-research.md)
may rely on the US static findings above, with these qualifications:

1. Do not model original text as one interpreter; keep menu/world/help semantics
   distinct and localisation-capable.
2. Do not model state as an address map; retain semantic state domains and
   explicit handover/ownership rules. Persistence and semantic importance are
   independent: model transient semantic state under its owner even when it is
   unsaved. Only proven incidental implementation scratch is discarded; unresolved
   aliases remain open and create no per-address native fields.
3. Model inter-object calls as explicit actor-scoped function/level
   continuations with invalidation; do not assume Luau coroutines reproduce them.
4. Model scene entry as a terminal ownership handover, with scene-local tasks,
   objects and script families, and a fresh field entry on return.
5. Keep encounter composition script/object-driven and formation data-driven;
   do not hardcode an invented encounter schema or CT maxima into unrelated
   authored content.
6. Preserve animation timing semantics as logical frame counts and explicit
   wait/completion rules; treat throughput gates as scheduling policy, not
   emulated hardware counters.
7. Keep wide-screen field-side data as optional converted presentation content,
   separate from original map/passability data.
8. Keep JP/runtime-dependent claims explicitly open; no architecture decision
   may silently assume JP parity or observed ending selection.
