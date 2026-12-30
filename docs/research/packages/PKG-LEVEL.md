# PKG-LEVEL — Experience, Level Advancement, and Growth

| Field | Value |
|---|---|
| Package | PKG-LEVEL |
| R1 matrix row | 31 (campaign progression) + inside row 6 |
| Status | **Semantics recovered** |
| Corpus | `CT@f7e8a6a` |
| Requirements | `REQ-LEVEL-001` … `REQ-LEVEL-021` |
| Connects to | PKG-PROG, `PKG-RNG` (no draws), Q23 defect disposition |

Source: `CT@6d93df1:src/ct/battle/level_gain.c` (336 lines, 8 public routines).

## Summary

Rewards are distributed after a won battle. **Battle members each receive the whole
experience, not a share; reserve members receive three quarters and can gain at most one
level per battle.** Growth in figures other than HP and MP is accumulated in
hundredths of a point so that rounding is applied once, at the end.

**No RNG is consumed anywhere in this package.** Experience and growth are entirely
deterministic given the tables. That is a useful negative result for `PKG-RNG`.

---

## 1. Caps

`CT@6d93df1:src/ct/battle/level_gain.c:6-8`:

| Constant | Value | Applied to |
|---|---|---|
| `MOST_LEVEL` | 99 | character level |
| `MOST_FIGURE` | 99 | strength, stamina, accuracy, evasion, magic, magic defence |
| `MOST_SPEED` | **50** | speed |
| `MOST_MEMBER_POINTS` | 999 (`healing.c:6`) | max hit points |

**Speed caps at 50, not 99.** And note `MOST_SPEED` is defined **twice with different
values** — 50 at `level_gain.c:8` and **16** at `battle_clocks.c:9`. Same name,
different meaning, in different files. A redesign must not assume one.

`REQ-LEVEL-001`, `REQ-LEVEL-002`.

## 2. Experience accumulation and its ceiling

`BattleAddExperience` (`level_gain.c:221-237`) stores experience in **three bytes**,
with the comment *"A number of three bytes that is meant to stop at 9999999."*

Verified arithmetically:

```
0x98 × 65536 + 0x967F = 6,291,456 + 3,710,543 = 9,999,999
```

**The ceiling is exactly 9,999,999**, and the overflow handling is deliberate rather
than a plain clamp:

When the high byte reaches `0x98` it is clamped to `0x98`, and the low word is clamped to
`0x967F` **only if it is at or above `0x9680`**. The comparison bound and the assignment
value **differ by one**, and that difference is what makes the ceiling inclusive: a value
of exactly 9,999,999 is left alone, anything above it is pulled down.

The comparison uses `0x9680` while the assignment uses `0x967F`. **The effect is that a
value of exactly 9,999,999 is left alone, and anything above it is pulled down.** The
one-off is not a typo in effect — it is what makes the ceiling inclusive.

`REQ-LEVEL-003`, `REQ-LEVEL-004`.

## 3. Spending experience

`BattleSpendExperience` (`level_gain.c:109-156`).

### One level per call

**The level-up is an `if`, not a loop.** The header is explicit: *"One level at a time;
what is left stays in hand for another call."* The multi-level behaviour comes from the
caller, `member_gains`:

The caller repeats the level-gain step **for as long as experience remains in hand**. So
multi-level advancement is a property of the caller's loop, not of the step itself.

**So battle members loop until experience is exhausted; reserve members do not** (§5).

`REQ-LEVEL-005`.

### Experience wanted comes from a table

On level-up, the next threshold is read from `experience_for_level` indexed by
`(level << 1)` — a **16-bit table entry**, so the low byte is unused. The threshold is
*not* computed from a formula.

`REQ-LEVEL-006`.

### Three separate guards, not one

I initially wrote that a fallen character is excluded by a single guard and that
`BattleAddExperience` sits inside it. **That was wrong.** There are **three** distinct
eligibility checks, on two different state bytes, at three different levels of the call
chain:

| Guard | Location | Byte tested | Effect when set |
|---|---|---|---|
| 1 | `member_gains:243` | `who_stands[member] & 0x80` | **returns immediately** — no experience banked, no levels |
| 2 | `BattleShareWithReserve:317` | `member_place_of[member] & 0x80` | reserve member passed over |
| 3 | `BattleSpendExperience:113` | `saved_states[record] & 0x80` | skips the leveling logic |

Guard 1 is what stops a non-standing battle member from receiving experience —
`BattleAddExperience(record)` at `level_gain.c:246` is **after** the `return`, not inside
guard 3 as I claimed. Guard 3 additionally covers the reserve path, which calls
`BattleAddExperience` and `BattleGainLevel` directly rather than through `member_gains`.

The header's *"For a fallen character nothing happens at all"* is accurate, but it is
enforced at three points, and **a redesign that consolidates them into one check would
change which paths are covered**.

`REQ-LEVEL-007`.

### At level 99 experience is discarded

At the level cap the incoming experience is **zeroed**, a message flag bit is set, and
the routine returns without granting anything.

and at the end of the routine, `record_experience_wanted` is set to **0** at the cap.
**Nothing more is wanted**, and the incoming experience is thrown away. This is the
**Q23 defect region**: the cap behaviour is a design decision with an observable effect
— a level-99 character's experience vanishes rather than accumulating usefully.

Assigned to **R6** for disposition, per the owner's earlier direction. **Not corrected
here.**

`REQ-LEVEL-008`.

## 4. Growth of the figures

### HP and MP grow by table steps

`BattleRaiseMostPoints` (`level_gain.c:187-211`) uses two tables of **four steps each**,
found by `growth_step`: pairs of (last level covered, points per level). HP caps at 999,
MP at 99. The routine **returns true if MP reached 99**, and the caller threads that
carry onward.

`REQ-LEVEL-009`, `REQ-LEVEL-010`.

### The other figures grow in hundredths

`grow` (`level_gain.c:29-47`):

```
figure = base + (growth_table[growth_place] × (levels − 1)) / 100
```

The header explains the design: *"The other figures are worked out from their first value
and the character's growth in hundredths of a point for each level, **so nothing is lost
by rounding**."*

**This is the deliberate design choice.** Growth is stored with two decimal places and
the division happens once, at the end — so a character who gains 3 levels does not lose
fractional growth to repeated truncation. Contrast `PKG-BFORM`'s
`scale_damage_coarsely`, which truncates at every application. **The same engine uses
both patterns, deliberately, for different purposes.**

`REQ-LEVEL-011`.

### Speed does not grow at all

Stated in the header and confirmed by absence: no `grow` call touches speed. Speed is
merely clamped to `MOST_SPEED`.

`REQ-LEVEL-012`.

### Unbounded scan in `growth_step`

`growth_step` (`level_gain.c:160-176`) is a `for(;;)` that advances by 2 through a table
until `last >= level`. **It has no exit condition other than finding a match.** It
relies on the table always containing a covering entry. A malformed table would spin
forever. Worth recording because it is the same class of unbounded loop as the
blank-flag spin-wait in `PKG-TIMING`, though here it is table-dependent rather than
hardware-dependent.

`REQ-LEVEL-013`.

## 5. Distribution — the asymmetry that matters

### Battle members get everything

`BattleShareRewards` (`level_gain.c:264-278`):

The same saved `gained` value is **restored before each of the three members**, so each
receives the whole amount rather than a division of it.

**The same `gained` value is restored before each member**, so each of the three standing
members receives the **full** experience — *"Each of the three members who still stands
gets all of the experience, **not a share**."*

`REQ-LEVEL-014`.

### Reserve members get three quarters and one level

`BattleShareWithReserve` (`level_gain.c:301-336`):

The reserve member's share is the battle's experience **multiplied by 15 then divided by
20** — three quarters.

**`×15/20` is three quarters.** Then `BattleAddExperience` and a **single**
`BattleGainLevel()` call — **not** the `do/while` loop battle members use.

The header states the consequence plainly: *"**Only one level is worked out for each,
however much experience there is; what would be left after it is lost**, though it is in
the sum of all his experience."*

**This is a genuine behavioural asymmetry.** A reserve member with a large experience
pool converts at most one level per battle; the excess is banked in the running total but
not converted. A redesign that treats both paths uniformly would change observable
behaviour.

`REQ-LEVEL-015`, `REQ-LEVEL-016`.

### Techniques come between

The order is: standing members' experience → **technique points** (`BattleLearnTechniques`)
→ reserve members. `REQ-LEVEL-017`.

### Unused return

`BattleRewardsUnusedReturn` (`level_gain.c:287-289`) is empty and *"Nothing is known to
call it."* Recorded so it is not mistaken for missing logic.

`REQ-LEVEL-018`.

## 6. Cross-subsystem notes

- **RNG:** **no draws anywhere in this package.** Verified by absence of
  `BattleRandom*` calls in `level_gain.c`. This narrows `PKG-RNG`'s consumer list.
- **Q23:** the level-99 experience discard (`REQ-LEVEL-008`) is the concrete instance of
  the level-mechanic question. Assigned to R6.
- **Arithmetic state:** `grow` and `BattleShareWithReserve` thread carry through
  `BattleMultiply`/`divide`, joining the shared-scratch pattern seen in `PKG-BFORM`,
  `PKG-HIT`, and `PKG-HEAL` — **a fourth instance**.
- **PKG-PROG:** `levels_reached`, `member_level_news`, and `spoils_to_tell` are saved
  state; the level mechanic's persistence is `PKG-PROG`'s subject.

## 7. Requirements

| ID | Requirement | Class | Evidence | State |
|---|---|---|---|---|
| **REQ-LEVEL-001** | Level caps at 99; figures at 99; **speed at 50, not 99**. | ESSENTIAL | `level_gain.c:6-8` | S1 |
| **REQ-LEVEL-002** | `MOST_SPEED` is defined twice with different values (50 and 16); they are not the same quantity. | ESSENTIAL (naming hazard) | `level_gain.c:8`, `battle_clocks.c:9` | S1 |
| **REQ-LEVEL-003** | Experience is a three-byte value ceilinged at exactly 9,999,999. | ESSENTIAL | `level_gain.c:231-236` | S1, arithmetic verified |
| **REQ-LEVEL-004** | The ceiling comparison uses `0x9680` while the assignment uses `0x967F`, making the limit inclusive. | ESSENTIAL | `level_gain.c:233-234` | S1 |
| **REQ-LEVEL-005** | A single call raises at most one level; the multi-level loop is the caller's. | ESSENTIAL | `level_gain.c:129`, `247-252` | S1 |
| **REQ-LEVEL-006** | The next level's threshold is read from a table, not computed. | ESSENTIAL | `level_gain.c:141-144` | S1 |
| **REQ-LEVEL-007** | Eligibility is enforced by **three separate guards on two state bytes** — `who_stands`, `member_place_of`, and `saved_states` — at three points in the call chain. A non-standing battle member receives nothing at all; the reserve path is guarded independently; `BattleSpendExperience` re-checks. Consolidating them would change coverage. | ESSENTIAL | `level_gain.c:113,243,317` | S1 |
| **REQ-LEVEL-008** | At level 99 incoming experience is discarded and no further experience is wanted. | ESSENTIAL (**Q23**) | `level_gain.c:116-120,153-156` | S1 |
| **REQ-LEVEL-009** | HP and MP grow in four table steps per character. | ESSENTIAL | `level_gain.c:187-211` | S1 |
| **REQ-LEVEL-010** | HP caps at 999 and MP at 99; reaching 99 MP sets a carry that propagates. | ESSENTIAL | `level_gain.c:196,205-208` | S1 |
| **REQ-LEVEL-011** | Other figures grow in **hundredths of a point**, divided once at the end so rounding is not lost. | ESSENTIAL | `level_gain.c:29-47` | S1 |
| **REQ-LEVEL-012** | Speed does not grow with level. | ESSENTIAL | header, absence of `grow` | S1 |
| **REQ-LEVEL-013** | `growth_step` scans an unbounded `for(;;)` and depends on the table always covering the level. | ESSENTIAL (robustness) | `level_gain.c:160-176` | S1 |
| **REQ-LEVEL-014** | Each standing member receives the **whole** experience, not a share. | ESSENTIAL | `level_gain.c:264-278` | S1 |
| **REQ-LEVEL-015** | Reserve members receive **three quarters** (`×15/20`). | ESSENTIAL | `level_gain.c:325-327` | S1 |
| **REQ-LEVEL-016** | Reserve members gain **at most one level per battle**; excess is banked but not converted. | ESSENTIAL | `level_gain.c:301-336` | S1 |
| **REQ-LEVEL-017** | Order: standing members' experience, then technique points, then reserve members. | ESSENTIAL | `level_gain.c:264-278` | S1 |
| **REQ-LEVEL-018** | `BattleRewardsUnusedReturn` is empty and uncalled. | INFORMATIONAL | `level_gain.c:287-289` | S1 |
| **REQ-LEVEL-019** | The level-up sequence raises HP/MP first, then the six figures, then clamps all seven, then clamps speed. | ESSENTIAL | `level_gain.c:67-95` | S1 |
| **REQ-LEVEL-020** | Carry is threaded through the growth arithmetic as a value, coupling successive `grow` calls. | ESSENTIAL (state coupling) | `level_gain.c:29-47,86-91` | S1 |
| **REQ-LEVEL-021** | No RNG is consumed anywhere in this package. | ESSENTIAL | absence of `BattleRandom*` | S1 |

## 8. Explicitly not required

- **Not required:** the growth table *contents* (ROM data, E4-blocked), the
  `experience_for_level` thresholds, or the `VER(0x25FA, 0x22B7)` address.
- **Not required:** the carry protocol or scratch-word layout. The *rounding points* are
  required (`REQ-LEVEL-011`); the mechanism carrying them is not.

## 9. Limitations

| Limitation | Effect |
|---|---|
| Nothing executed | All S1. No S4. |
| **No harness built** | The experience ceiling arithmetic was verified by hand, not by a program. It is two multiplications; the risk is low, but **this is an asymmetry with PKG-HIT and should be noted**. |
| Table contents blocked | Growth rates and experience thresholds are ROM data. The *mechanism* is recovered; the *numbers* are not. |
| Caller order into `BattleShareRewards` | Not traced. Belongs to the battle-victory path. |
| `who_stands` / `member_place_of` semantics | Assumed to mark standing and joined members from their names and use; not independently verified. |
| Guard 3 redundancy not established | Whether guard 3 is ever the *deciding* check, given guards 1 and 2 upstream, is not traced. It may be defensive. |