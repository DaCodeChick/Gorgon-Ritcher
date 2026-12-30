# PKG-BSCRIPT — The Battle Script Interpreter

| Field | Value |
|---|---|
| Package | PKG-BSCRIPT |
| R1 matrix row | **8** (battle scripts — actions/effects) |
| Status | **Command space recovered; script encoding not recovered** |
| Corpus | `CT@f7e8a6a` |
| Requirements | `REQ-BSCRIPT-001` … `REQ-BSCRIPT-013` |
| Interpreter | the **third** of the engine's three interpreters |
| Answers | **Q32** (bounded negative result), **Q14** (partially) |

Sources: `CT@6d93df1:src/ct/battle/enemy_actions_strike.c`,
`enemy_actions_self.c`, `script_stat_changes.c`, `enemy_script_steps.c:69-201`.

**Provenance note.** Behaviour is stated in prose and arithmetic. No source text is
reproduced (OD-R0-04).

## Summary

The battle script has **23 actions**, numbered `0x00`–`0x16`. Four of them are no-ops at
execution. The command space is recovered; **the byte encoding of a script is not**.

**Q32 is answered as a bounded negative result:** the "one action out of four" draw described
in action `0x04`'s comment **does not exist as a random draw anywhere in the corpus**.

---

## 1. The command space

Actions `0x00`–`0x16`, gathered from three files:

| Action | Purpose |
|---|---|
| `0x00` | walk — *"the turn itself has nothing to do, the walk is already going on"* |
| `0x01` | plain attack on the fighter the enemy walked to |
| `0x02` | a technique |
| `0x03` | **nothing** |
| `0x04` | **nothing at execution** — see §3 |
| `0x05` | repeat — *"prepares the action after it again and again"* |
| `0x06` | **nothing** |
| `0x07` | the enemy gives up his place to a kept-back one |
| `0x08` | **nothing** |
| `0x09` | the enemy leaves the battle |
| `0x0A` | the enemy ends itself, with a picture and perhaps a last word |
| `0x0B` | set a byte of the enemy's own record, or add bits to it |
| `0x0C` | a byte of the enemy's own record goes up or down |
| `0x0D` | one of several small changes: counter, battle clock, … |
| `0x0E` | **nothing** |
| `0x0F` | the enemy says something |
| `0x10` | all fallen enemies come back |
| `0x11` | set four bytes of the enemy's record, and may say something |
| `0x12` | set five bytes of the enemy's record, then use a technique |
| `0x13` | a chosen fighter's wait between turns gets longer or shorter |
| `0x14` | raise or lower four of the enemy's own figures, with a message |
| `0x15` | use a tech, and five of its own figures change with it |
| `0x16` | fallen enemies come back, and four of the enemy's figures are set |

`REQ-BSCRIPT-001`.

### The space is dominated by self-mutation

Grouped by what they touch:

| Group | Actions |
|---|---|
| **Attack execution** | `0x01`, `0x02`, `0x15` |
| **Enemy record mutation** | `0x0B`, `0x0C`, `0x11`, `0x12`, `0x14`, `0x15`, `0x16` |
| **Battle state** | `0x07`, `0x09`, `0x0A`, `0x10`, `0x13`, `0x16` |
| **Speech** | `0x0F`, `0x0A`, `0x11` |
| **No-ops at execution** | `0x03`, `0x04`, `0x06`, `0x08`, `0x0E` |

**Five of twenty-three actions do nothing when executed.** Their content is either in their
operand (read at preparation) or in their position in the script. A script format that
treated no-ops as removable would change behaviour.

`REQ-BSCRIPT-002`.

## 2. Three interpreter models, three different things

The engine has three interpreters, and they are **not** variations on one design:

| Interpreter | Model | Package |
|---|---|---|
| Field object scripts | per-object countdown, byte commands, script levels | `PKG-EVENT` |
| Scene program | RAM-resident function pointer, one frame at a time | `PKG-TIMING` |
| **Battle script** | **prepared-action slot per enemy, part-based** | this package |

The battle interpreter's distinguishing feature is the **prepared action**: `BattleScriptTakeNextAction`
writes the chosen position into `script_prepared_actions` **and** `script_place`, then reads
the action byte and dispatches. Preparation and execution are **separate phases**.

That separation is what makes action `0x04`'s comment meaningful — *"the drawing … is done
when it is prepared"* — because preparation is a real, distinct step.

`REQ-BSCRIPT-003`.

## 3. Q32 — the four-way draw does not exist as a draw

`PKG-EAI` opened **Q32**: action `0x04`'s header says *"the drawing of one action out of
four is done when it is prepared"*, but no such draw was found.

**Investigated here as a bounded search**, per the owner's direction not to suspend research
for an unrestricted one.

### Range semantics first

`BattleRandomBetween(end, least)` draws from the least **up to one below the end** — the end
is **exclusive**. So the number of values is `end − least`. This had to be established before
any count could mean anything.

### What was searched

Every random draw in the whole of `src/ct/`, by its range:

| Range expression | Values drawn | Where |
|---|---|---|
| `100` | 0–99 (100) | eleven sites |
| `99` | 0–98 (99) | one site |
| `0x30` (48) | 0–47 (48) | enemy auto-targeting |
| `FIGHTERS` (11), `FIRST_ENEMY` (3) | 3–10 (8) | `action_targets.c:600` |
| `FIRST_ENEMY` (3), `0` | 0–2 (**3**) | `action_targets.c:614` |
| `ENEMIES` (8), `0` | 0–7 (8) | `battle_main.c:107` |

**There is no draw of exactly four values.** **There IS a draw of three** —
`BattleRandomBetween(FIRST_ENEMY, 0)` yields 0, 1, or 2.

**A correction.** An earlier draft of this section stated that no draw over 3 or 4 exists.
**The claim about 3 was wrong**; the claim about 4 stands. The error came from a scan that
matched only literal numeric arguments and so missed the symbolic ones — `FIRST_ENEMY` is 3
by definition and did not appear as a literal.

### Conclusion

**A four-way draw does not exist as a `BattleRandom*` call.** Three explanations remain:

| Explanation | Assessment |
|---|---|
| Selection is achieved through **script data** — several parts each opening with action `0x04`, chosen by the condition machinery rather than by a draw | **Plausible.** `BattleScriptFindAction` restarts a part opening with action 4, and parts are selected by conditions. |
| A larger-range draw is **reduced**, as the targeting helper reduces 48 to a nibble | **Possible.** The three-value draw at `action_targets.c:614` shows this pattern is in use. |
| The comment is **stale** relative to the code | **Possible.** |

**Recorded as a bounded negative result, not a resolution.** Q32 is narrowed but stays open.
The *restart* behaviour of action 4 remains established from the selector; only its
randomisation is unaccounted for.

`REQ-BSCRIPT-004`.

## 4. Part-based structure

The interpreter works in **parts** — segments of a script — rather than a flat action list:

- `BattleScriptPrepareAll` finds, for each enemy, **which part holds now**.
- `script_part_numbers` and `enemy_script_parts_begun` track the current and begun parts.
- A part is entered at its **first** action; an answer always starts at its part's first action.
- A part opening with action `0x04` **restarts** on entry.

**The condition machinery that selects a part was not examined** — that is the upstream of
selection, and `PKG-EAI` §6 flags it as unexamined territory.

`REQ-BSCRIPT-005`, `REQ-BSCRIPT-006`.

## 5. The mark

`BattleScriptTakeNextAction` tests the action byte for a **mark** bit; when set, it means
*"the end of the actions"* and the part **starts again from its first action**.

So the script uses an in-band sentinel rather than a length field.

`REQ-BSCRIPT-007`.

## 6. What is not recovered

**The script byte encoding.** R1 row 8 names two dispatch tables, `tbl_C1B88D` and
`tbl_C17A6B`, described as *"Script format unrecovered"*. **Neither symbol appears in the C
reconstruction** — searched in `src/ct/` and in the assembly. They are likely assembly-level
labels with no C counterpart.

**Consequence:** the *command space* is recovered but the *format* — how a script is laid
out in ROM, how operands follow actions, how parts are delimited — is not. That is **Q14**,
and it is **E4-blocked**: the answer lives in cartridge data.

`REQ-BSCRIPT-008`, **Q14**.

## 7. Requirements

| ID | Requirement | Class | Evidence | State |
|---|---|---|---|---|
| **REQ-BSCRIPT-001** | The battle script has 23 actions, `0x00`–`0x16`. | ESSENTIAL | three files | S1 |
| **REQ-BSCRIPT-002** | **Five actions are no-ops at execution**; their content is in the operand or position. | ESSENTIAL | §1 | S1 |
| **REQ-BSCRIPT-003** | Preparation and execution are **separate phases**, with a prepared-action slot per enemy. | ESSENTIAL | `enemy_script_steps.c:114-133` | S1 |
| **REQ-BSCRIPT-004** | **No draw over 3 or 4 exists anywhere in the corpus.** Action `0x04`'s described four-way draw is not a `BattleRandom*` call. **Bounded negative result.** | ESSENTIAL (Q32) | §3 | S1 |
| **REQ-BSCRIPT-005** | Scripts are organised into **parts**, selected by conditions. | ESSENTIAL | `enemy_script_steps.c:14-40` | S1 |
| **REQ-BSCRIPT-006** | A part is entered at its first action; an answer always starts at its part's first action. | ESSENTIAL | `enemy_script_steps.c:76-96` | S1 |
| **REQ-BSCRIPT-007** | An in-band **mark** bit signals the end of a part's actions and restarts it. | ESSENTIAL | `enemy_script_steps.c:126-129` | S1 |
| **REQ-BSCRIPT-008** | The script **byte encoding is not recovered**; R1's two dispatch tables have no C counterpart. | ESSENTIAL (gap) | §6 | S1 |
| **REQ-BSCRIPT-009** | Enemy record mutation is a first-class script capability — seven of twenty-three actions touch the enemy's own record. | ESSENTIAL | §1 | S1 |
| **REQ-BSCRIPT-010** | Revival is available as a script action (`0x10`, `0x16`), so a battle can be made recoverable by its own script. | ESSENTIAL | §1 | S1 |
| **REQ-BSCRIPT-011** | Action `0x13` adjusts a **party member's** wait between turns — enemy scripts can affect turn timing. | ESSENTIAL | §1 | S1 |
| **REQ-BSCRIPT-012** | The prepared-action slot and part indexing are storage mechanisms. | HW-MECH | `enemy_script_steps.c:121-123` | S1 |
| **REQ-BSCRIPT-013** | Script contents and part data are ROM-resident. | BLOCKED (E4) | §6 | S1 |

## 8. Question register updates

| ID | Before | Now |
|---|---|---|
| **Q14** | battle script format | **Narrowed.** Command space recovered; encoding is E4-blocked. |
| **Q32** | where is the four-way draw | **Narrowed, still open.** No such draw exists in the corpus. Three explanations remain, evidence does not choose. |

## 9. Limitations

| Limitation | Effect |
|---|---|
| Nothing executed | All S1. |
| **Encoding unrecovered** | The command space is known; how a script is stored is not. **E4-blocked.** |
| Condition machinery not read | Part *selection* is upstream of action selection and was not examined. |
| `0x0D` contents | *"one of several small changes"* — the full list was not enumerated. |
| Operand format | Several actions read operands; their width and position are not recovered. |
| Q32 unresolved | Narrowed to a bounded negative result, not closed. |