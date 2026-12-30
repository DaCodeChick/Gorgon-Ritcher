# PKG-STATE — Ailment Bits, State Timers, and Poison

| Field | Value |
|---|---|
| Package | PKG-STATE |
| R1 matrix row | inside row 6 |
| Status | **Partial.** Bit *values* established; the **name mapping for two bits is inferred, not source-derived** |
| Corpus | `CT@f7e8a6a` |
| Requirements | `REQ-STATE-001` … `REQ-STATE-011` |
| Closes | the loose end opened by `PKG-BARRIER`'s stacking ailment bits |

Sources: `CT@6d93df1:src/ct/include/ram.h:1781`;
`src/ct/battle/fighter_state_marks.c:61`; `state_timers.c:7-19,95-115,252-256`;
`enemy_script_run.c:120`; `enemy_script_steps.c:268`; `battle_turns.c:344`;
`attack_steps.c:255`; `member_gauges.c:141`.

## 1. Why this package exists

`PKG-BARRIER` recovered that three ailment bits — `0x40`, `0x20`, `0x04` — each reduce
damage and **stack** to ×0.16. It recorded the bits but **not what they mean**. This
package attempts that mapping.

**The result is deliberately split by confidence.** The bit values are established. The
names attached to two of them are **not**, and are marked as inferred.

## 2. The ailments byte

`ram.h:1781`:

> `fighter_ailments` `0x7E5E4B` — *"u8: in a fighter's record, second state byte: asleep,
> confused, locked, slow, poisoned, stopped"*

Six names, but the code shows **seven** used bits.

### Established values (S1)

| Bit | Name | Evidence |
|---|---|---|
| `0x02` | asleep | `fighter_state_marks.c:61` |
| `0x04` | confused | `fighter_state_marks.c:61`, `enemy_script_run.c:120`, `battle_turns.c:344` — **three independent sites** |
| `0x08` | locked | `fighter_state_marks.c:61`, `attack_steps.c:255` |
| `0x80` | stopped | `fighter_state_marks.c:61`; also `DOWN` at `state_timers.c:97`, `enemy_script_steps.c:268` |

`STOPPED_OR_ASLEEP = 0x82` (`enemy_script_steps.c:268`) corroborates `asleep = 0x02` and
`stopped = 0x80` together.

### Inferred values (S3 — **not** source-derived)

| Bit | Inferred name | Basis | Why not S1 |
|---|---|---|---|
| `0x40` | poisoned | `POISONED = 0x40` inside `BattleTimerPoison` (`state_timers.c:97`) | The enum belongs to **that routine**, not to a definition of the ailments byte. No site assigns `fighter_ailments` bit `0x40` under a name. |
| `0x20` | slow | `SLOW = 0x20` at `state_timers.c:254` and `member_gauges.c:141` | Both occurrences sit in contexts where `0x80` means **`HASTE`/`FAST`**, which belongs to `fighter_gear_help`, not `fighter_ailments`. **The same constant value may name different states in different bytes.** |
| `0x10` | loses points | `LOSES_POINTS = 0x10` at `state_timers.c:254` | Same caveat. Not among the six names in `ram.h`. |

**The `0x80` collision is the reason for the caution.** `STOPPED = 0x80` in
`fighter_state_marks.c` and `HASTE = 0x80` in `state_timers.c:254` and
`member_gauges.c:141` cannot both describe `fighter_ailments`. At least one of them
describes a different byte — most likely `fighter_gear_help`, which `PKG-HIT` and
`PKG-BARRIER` also read.

**Recording this as unresolved rather than resolving it by preference.** The bit values
used by `PKG-BARRIER`'s stacking are solid; whether `0x40` is poison and `0x20` is slow
is a reasonable inference and nothing more. **Q29.**

`REQ-STATE-001`, `REQ-STATE-002`.

## 3. What the inferred mapping would mean for `PKG-BARRIER`

**If** `0x40` = poisoned, `0x20` = slow, `0x04` = confused, then `PKG-BARRIER`'s
stacking modifiers read sensibly:

| Bit | Inferred state | Damage effect |
|---|---|---|
| `0x40` | poisoned | ×0.8 |
| `0x20` | slow | ×0.8 |
| `0x04` | confused | ÷4 |

A poisoned or slowed fighter deals less damage; a confused fighter deals a quarter. All
three stack to ×0.16.

**This is offered as a reading, not a finding.** The arithmetic is established; the labels
are not.

`REQ-STATE-003`.

## 4. State timers

`state_timers.c:7-15` assigns timer slots:

| Slot | Name | Slot | Name |
|---:|---|---:|---|
| 0 | `TIMER_STOP` | 5 | `TIMER_ROW_5_BIT_6` |
| 1 | `TIMER_POISON` | 8 | `TIMER_HP_LOSS` |
| 2 | `TIMER_SLOW` | 9 | `TIMER_MP_GAIN` |
| 3 | `TIMER_HASTE` | 10 | `TIMER_ROW_5_BIT_2` |
| 4 | `TIMER_ROW_4_BIT_6` | | |

**Slots 6 and 7 are absent from the enum.** Whether they are unused or assigned elsewhere
is not established.

`ROUNDS = 10` (`state_timers.c:19`) is the countdown limit referenced by the barrier
timers — see `PKG-BARRIER` REQ-BARRIER-008.

`REQ-STATE-004`, `REQ-STATE-005`.

## 5. Poison damage

`BattleTimerPoison` (`state_timers.c:95-…`, `C1:8997`-area). The header: *"The loss is the
most HP divided by 8 more than half his stamina. The next countdown is longer the more
stamina he has."*

The routine sets the fighter's next countdown to a base value **plus their stamina**, so
more stamina means a longer interval between ticks. It then forms a division whose divisor
is **half the stamina plus 8**, and whose dividend is the fighter's **maximum hit points**.

**Poison damage = `max_hp / (8 + stamina/2)`.** Higher stamina means less damage per
tick. The countdown between ticks also grows with stamina.

**Both the divisor and the dividend are written with `wr8`,** zero-extending into 16-bit
slots. `fighter_max_hp` is a 16-bit value but only its **low byte** is used as the
dividend — so a fighter with more than 255 maximum HP has their poison damage computed
from the wrapped value. **Maximum HP caps at 999** (`PKG-HEAL` REQ-HEAL-003), so this is
reachable: a 999-HP fighter's dividend is `999 & 0xFF = 231`.

**That is a concrete, observable consequence of the `wr8` and worth recording** — poison
on a high-HP character does not scale with their HP above 255.

`REQ-STATE-006`, `REQ-STATE-007`.

### An aliasing artifact

The **high byte of maximum hit points** is stored into a field whose name belongs to
weapon data.

The **high byte of maximum HP** is stashed into `record_weapon` — a field named for
weapon data. This is the address-aliasing pattern `GR-R1-004` describes: a field is reused
because its bytes are adjacent or its value is temporarily unneeded. **The purpose is not
established**; most likely it preserves the high byte across the arithmetic.

`REQ-STATE-008`.

## 6. Requirements

| ID | Requirement | Class | Evidence | State |
|---|---|---|---|---|
| **REQ-STATE-001** | Four ailment bits are established: `0x02` asleep, `0x04` confused, `0x08` locked, `0x80` stopped. | ESSENTIAL | three sites for confused | **S1** |
| **REQ-STATE-002** | The names of bits `0x40`, `0x20`, `0x10` are **inferred**, not source-derived. The same constant `0x80` names `stopped` and `haste` in different bytes. | ESSENTIAL (uncertainty) | §2 | **S3** |
| **REQ-STATE-003** | *If* the inferred mapping holds, `PKG-BARRIER`'s stacking bits are poison ×0.8, slow ×0.8, confused ÷4. | ESSENTIAL (conditional) | §3 | **S3** |
| **REQ-STATE-004** | Timer slots 0–5 and 8–10 are named; **6 and 7 are absent** from the enum. | ESSENTIAL | `state_timers.c:7-15` | S1 |
| **REQ-STATE-005** | `ROUNDS = 10` is the countdown limit behind the barrier timers. | ESSENTIAL | `state_timers.c:19` | S1 |
| **REQ-STATE-006** | **Poison damage = `max_hp / (8 + stamina/2)`.** | ESSENTIAL | `state_timers.c:108-110` | S1 |
| **REQ-STATE-007** | The dividend is written with `wr8`, so **only the low byte of maximum HP is used**. At the 999 cap the dividend is 231. | ESSENTIAL | `state_timers.c:110` | S1 |
| **REQ-STATE-008** | The high byte of maximum HP is stashed into `record_weapon` — an aliasing artifact. | ESSENTIAL (aliasing) | `state_timers.c:111` | S1 |
| **REQ-STATE-009** | The countdown between poison ticks grows with stamina. | ESSENTIAL | `state_timers.c:107` | S1 |
| **REQ-STATE-010** | Poison is shown to the player with `HARM = 3` as the message kind. | ESSENTIAL | `state_timers.c:97,113` | S1 |
| **REQ-STATE-011** | Bit values and timer slots are storage layout; only their effects are required. | HW-MECH | throughout | S1 |

## 7. Open questions

| ID | Question |
|---|---|
| **Q29** | **What are ailment bits `0x40`, `0x20`, and `0x10`?** The inferred mapping (poison, slow, loses-points) is not source-derived. Resolving it needs either a write site that names the bit, or execution. |
| **Q30** | Are timer slots 6 and 7 used? |
| **Q31** | Does the `wr8` on the poison dividend actually produce the 231 value in play, or is maximum HP re-normalised before the timer runs? |

## 8. Limitations

| Limitation | Effect |
|---|---|
| **The central mapping is inferred** | REQ-STATE-002/003 are marked **S3**. This package does not close the `PKG-BARRIER` loose end; it narrows it and records why it cannot be closed statically. |
| Nothing executed | Q31 needs execution or ROM. |
| `fighter_gear_help` not examined | The `0x80` collision may resolve there; that byte belongs to `PKG-HIT`/`PKG-BARRIER` and was not re-examined. |
| Only poison traced | The other timers (`SLOW`, `HASTE`, `HP_LOSS`, `MP_GAIN`) are named but their arithmetic is not recovered. |
| No harness | Not built. The poison formula is a single division; the `wr8` truncation claim is arithmetic and verifiable by hand. |