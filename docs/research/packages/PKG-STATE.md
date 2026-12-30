# PKG-STATE — Ailment Bits, State Timers, and Poison

| Field | Value |
|---|---|
| Package | PKG-STATE |
| R1 matrix row | inside row 6 |
| Status | **Partial.** Bit *values* established; the **name mapping for three bits is inferred and unresolved** |
| Corpus | `CT@f7e8a6a` |
| Requirements | `REQ-STATE-001` … `REQ-STATE-011`, plus `007A`/`007B` appended during the dividend correction |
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

### Inferred values — **S6, unresolved** (corrected from S3)

| Bit | Working name | Basis | Why this is not established |
|---|---|---|---|
| `0x40` | poisoned | `POISONED = 0x40` inside `BattleTimerPoison` (`state_timers.c:97`) | The enum belongs to **that routine**, not to a definition of the ailments byte. No site assigns `fighter_ailments` bit `0x40` under a name. |
| `0x20` | slow | `SLOW = 0x20` at `state_timers.c:254` and `member_gauges.c:141` | Both occurrences sit in contexts where `0x80` means **`HASTE`/`FAST`**, which belongs to `fighter_gear_help`, not `fighter_ailments`. **The same constant value may name different states in different bytes.** |
| `0x10` | loses points | `LOSES_POINTS = 0x10` at `state_timers.c:254` | Same caveat. Not among the six names in `ram.h`. |

### Why S6 and not S3 or S5

An earlier revision of this section labelled these mappings **S3**. **That was wrong.**
The evidence states are defined in `VERIFICATION-REGISTER.md`, and **S3 means
"upstream-reported verification"** — upstream's own equivalence, build, or check results.
An inference drawn from this project's own reading of the corpus is not an upstream report
and cannot be S3, whatever its confidence.

The correct state is **S6 — unresolved behavioural question**, defined as *"insufficient
evidence even to state a testable claim."* That fits precisely: the `0x80` collision below
means the evidence does not even support a testable assertion about these three bits.

**S5 was considered and rejected.** S5 is *"a specific claim that static reading cannot
settle"* and requires a **specified confirming activity**. No such activity is specified
here — the confirmation path is either further source tracing across routines that may
simply not name these bits, or ROM content data (class E4). Registering these as S5 would
assert a test that cannot currently be stated.

**What remains S1** is the *fact of the uncertainty*: that the corpus names four bits and
does not name three others, and that the same constant `0x80` appears with two different
meanings in two different contexts. That is directly readable.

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

**The intended quotient is `max_hp / (8 + stamina/2)`.** Higher stamina means less damage
per tick, and the countdown between ticks also grows with stamina.

**But that formula is not the complete effective dividend.** See §5A — the dividend is
assembled from three components, only one of which the poison routine initialises.

**The dividend is written completely; the divisor is not.** The routine makes **two**
byte-width stores that together form the full 16-bit maximum HP: one to the dividend's low
byte, one to its **high byte** through a differently-named slot at the next address.

**Maximum HP reaches the division in full.** A 999-HP fighter's dividend is **999**.

**The divisor is the value written one byte wide** — half the stamina plus 8, into the low
byte only. That value never exceeds `(255 >> 1) + 8 = 135`, so it **fits** in the byte that
is written; the exposure is the divisor's **upper byte**, which is left as whatever was there.

The routine's own header says this, and names the divisor: *"Only the low byte of the divisor
is set; the high byte is what was there."*

`REQ-STATE-006`, `REQ-STATE-007` — **both corrected; see §5A.**

## 5A. The complete dividend construction — corrected

**An earlier revision of this package stated that only the low byte of maximum HP reaches
the division, so a 999-HP fighter's dividend is 231. That is incomplete and was corrected
on review: a byte-width write does not establish the effective dividend.**

### What the routine actually initialises — corrected twice

**An earlier revision of this section said the poison path writes the dividend one byte wide
and leaves its upper byte stale. That is wrong, and the error propagated into a published
consequence.**

The path makes **two** byte-width stores:

| Store | Address | What it is |
|---|---|---|
| dividend low byte | `0x7E0028` | `max_hp` low byte |
| **dividend high byte** | `0x7E0029` | `max_hp` **high byte** |

The second store reaches the dividend's upper byte **through a slot named for something else
entirely** — a fighter-record field alias. Reading the code by name, one sees a single
byte-width write to the dividend and concludes the upper byte is untouched. **Reading it by
address shows the opposite.**

This is the same aliasing hazard recorded in `PKG-RNG` REQ-RNG-018, where the RNG clears its
divide operands through record-named bytes. **Two subsystems, same pattern, same trap.**

The one genuinely byte-width operand is the **divisor**.

### What `BattleDivide` consumes

`battle_arithmetic.c:55-93`. Its own header states the mechanism:

> *"The dividend has a second word above the one the callers set. It is the upper half of
> the last product, **or whatever the last division left there, and nobody clears it**."*

The routine clears exactly two slots on entry — the quotient and the remainder. It then
runs thirty-two steps in which it shifts **three** values: the dividend, `battle_product_high`,
and the remainder.

So the division the poison routine actually performs is:

```
( battle_product_high : max_hp )  ÷  ( stale_hi_byte : (stamina>>1)+8 )
```

| Word | Initialised by the poison routine? |
|---|---|
| Dividend, 16-bit — `max_hp` | **yes, completely** |
| Divisor, low byte | **yes** — at most 135 |
| **Divisor, high byte** | **no — stale** |
| **`battle_product_high`** — the divide's upper word | **no — stale** |

**The dividend is fully determined by the fighter. Two *other* words are not**, and they sit on
opposite sides of the operator. My earlier framing placed one stale word *inside* the dividend;
the stale words are one above the dividend and one in the divisor.

### Two consequences I had not recorded

**1. The zero-guard now behaves correctly.** `BattleDivide` returns 0 when the 16-bit
dividend is zero. Because the dividend **is** fully written, that guard tests the fighter's
real maximum HP — a fighter at 0 takes the zero path, and a fighter at 256, 512 or 768 does
**not**. The earlier claim that these values might take the zero path on a stale byte was an
artefact of the error above and is withdrawn.

The divisor's zero-guard likewise never trips: `(stamina >> 1) + 8` is at least 8.

**2. Poison damage is not a function of the fighter alone.** The nominal formula depends on
maximum HP and stamina. The effective result also depends on prior battle arithmetic. Two
fighters with identical maximum HP and stamina can take different poison damage depending on
what ran before them.

**This is the same shared-arithmetic-state pattern as `battle_product_high` in `PKG-HIT`**,
and it strengthens rather than weakens that finding: here the *documented* behaviour of the
arithmetic routine is to consume an uncleared upper word.

### What is still not established

| Question | Status |
|---|---|
| Which values the stale high byte actually holds in play | **Not traced.** Depends on the whole preceding battle. |
| Whether the high byte is usually zero | **Not established.** |
| Whether this is reachable often | **Not established.** |

**So the corrected claim is narrower than the original and weaker:** the low byte of maximum
HP is the only fighter-determined part of the dividend. Everything else about the effective
**Q31 is closed as far as static analysis allows.** It is no longer "does the `wr8` produce
231" — that premise was wrong. **The dividend is complete.** What remains is: *are the divisor's
high byte and `battle_product_high` nonzero when the tick runs?* That is **E3** — it depends on
what executed earlier in the frame — and is carried by **VER-043**.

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
| **REQ-STATE-002** | The names of bits `0x40`, `0x20`, `0x10` are **not established**. The same constant `0x80` names `stopped` and `haste` in different bytes. **Three** bits are unresolved, not two. | ESSENTIAL (uncertainty) | §2 | **S6** |
| **REQ-STATE-003** | *If* the working names hold, `PKG-BARRIER`'s stacking bits are poison ×0.8, slow ×0.8, confused ÷4. | ESSENTIAL (conditional) | §3 | **S6** |
| **REQ-STATE-004** | Timer slots 0–5 and 8–10 are named; **6 and 7 are absent** from the enum. | ESSENTIAL | `state_timers.c:7-15` | S1 |
| **REQ-STATE-005** | `ROUNDS = 10` is the countdown limit behind the barrier timers. | ESSENTIAL | `state_timers.c:19` | S1 |
| **REQ-STATE-006** | **Poison damage = `max_hp / (8 + stamina/2)`.** | ESSENTIAL | `state_timers.c:108-110` | S1 |
| **REQ-STATE-007** | **Corrected twice.** The poison routine initialises the **dividend completely** — both bytes, the high byte through an aliasing slot. It writes the **divisor** one byte wide. **Two stale words remain: the divisor's high byte and `battle_product_high`.** An earlier revision placed a stale word *inside* the dividend; that was wrong and is withdrawn. | ESSENTIAL | `state_timers.c:108-111`; `ram.h:146-164` | S1 |
| **REQ-STATE-007A** | **Withdrawn.** The claim that a maximum-HP low byte of zero might not take the zero path rested on a stale dividend high byte. The dividend **is** fully written, so the guard tests real maximum HP and behaves correctly. | WITHDRAWN | `battle_arithmetic.c:69-71` | S1 |
| **REQ-STATE-007B** | **Poison damage is not a function of the fighter alone** — two stale words feed the divide, one above the dividend and one inside the divisor. **Whether either is nonzero at runtime is E3-blocked.** | ESSENTIAL | §5A; VER-043 | S1 |
| **REQ-STATE-008** | The high byte of maximum HP is stashed into `record_weapon` — an aliasing artifact. | ESSENTIAL (aliasing) | `state_timers.c:111` | S1 |
| **REQ-STATE-009** | The countdown between poison ticks grows with stamina. | ESSENTIAL | `state_timers.c:107` | S1 |
| **REQ-STATE-010** | Poison is shown to the player with `HARM = 3` as the message kind. | ESSENTIAL | `state_timers.c:97,113` | S1 |
| **REQ-STATE-011** | Bit values and timer slots are storage layout; only their effects are required. | HW-MECH | throughout | S1 |

## 7. Open questions

| ID | Question |
|---|---|
| **Q29** | **What are ailment bits `0x40`, `0x20`, and `0x10`?** The inferred mapping (poison, slow, loses-points) is not source-derived. Resolving it needs either a write site that names the bit, or execution. |
| **Q30** | Are timer slots 6 and 7 used? |
| **Q31** | **Reopened.** Not "does the `wr8` produce 231" but "**what does the assembled dividend evaluate to in play**" — the stale dividend high byte and `battle_product_high` are both untraced. |

## 8. Limitations

| Limitation | Effect |
|---|---|
| **The central mapping is unresolved** | REQ-STATE-002/003 are marked **S6**, corrected from S3 — S3 denotes upstream-reported verification, which this is not. This package does not close the `PKG-BARRIER` loose end; it narrows it and records why it cannot be closed statically. |
| Nothing executed | Q31 needs execution or ROM. |
| `fighter_gear_help` not examined | The `0x80` collision may resolve there; that byte belongs to `PKG-HIT`/`PKG-BARRIER` and was not re-examined. |
| Only poison traced | The other timers (`SLOW`, `HASTE`, `HP_LOSS`, `MP_GAIN`) are named but their arithmetic is not recovered. |
| No harness | Not built. The poison formula is a single division; the `wr8` truncation claim is arithmetic and verifiable by hand. |