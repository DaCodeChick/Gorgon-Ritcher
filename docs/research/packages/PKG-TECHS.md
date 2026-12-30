# PKG-TECHS — Technique Lists, Costs, and MP Payment

| Field | Value |
|---|---|
| Package | PKG-TECHS |
| R1 matrix row | inside row 6; connects to PKG-MENU |
| Status | **Cost and payment semantics recovered**; list construction deferred to `PKG-MENU` |
| Corpus | `CT@f7e8a6a` (code byte-identical to `6d93df1`) |
| Requirements | `REQ-TECH-001` … `REQ-TECH-012` |
| Closes | PKG-BFORM §8 "tech-specific scaling" obligation |

Source: `CT@6d93df1:src/ct/battle/tech_lists.c` (469 lines, 12 public routines).

## Summary

The §8 obligation was recorded as "tech-specific scaling". **On inspection, `tech_lists.c`
contains no damage scaling.** It builds menu lists and handles MP cost. The scaling of a
technique's *effect* is elsewhere — `PKG-TECHS` as scoped here covers cost and payment.

**Principal finding: MP-saving gear rounds its halving UP, so an odd cost saves less than
the nominal fraction.** A cost of 3 becomes 2, not 1.

---

## 1. Cost lookup

`cost_of_part` (`tech_lists.c:10-20`):

The helper multiplies the tech number by the size of a tech record to locate that record,
reads the relevant cost-index byte from it, **masks off bit 7**, and uses the result as an
index into the separate cost table. The byte at that index is the cost.

The high byte of the caller's input is carried through into the returned value's high byte,
so the function returns a packed pair rather than a bare cost.

The tech's 11-byte record holds a **cost-table index** at bytes 5, 6, and 7 for the first,
second, and third participant (`BattleTechCostFirst/Second/Third`,
`tech_lists.c:243,255,267`). **Bit 7 of that byte is masked off** with `& 0x7F`, so the
high bit carries a flag rather than an index.

The cost is then read from a separate `tech_costs` table — **a two-level indirection**:
tech record → index → cost.

`REQ-TECH-001`, `REQ-TECH-002`.

## 2. MP-saving gear rounds up

`BattleSaveMp` (`tech_lists.c:320-337`):

Two accessory identities are recognised — `0xA2` and `0xA3`:

| Accessory | Operation |
|---|---|
| `0xA2` | cost is **halved, rounding up** — `(cost div 2) + (cost mod 2)` |
| `0xA3` | the same halving **applied twice** |
| any other | cost unchanged, and the carry is set **only if** the accessory identity is **above `0xA3`** |

`(cost div 2) + (cost mod 2)` is **ceiling division by 2**. So the halving rounds in the
player's disfavour: an odd cost loses part of its saving.

`(cost >> 1) + (cost & 1)` is **ceiling division by 2**. So:

| Cost | Truncation would give | Actual | Saving lost |
|---:|---:|---:|---:|
| 4 | 2 | 2 | — |
| **3** | 1 | **2** | 1 |
| 7 (A3) | 1 | 2 | 1 |

**The rounding is in the player's disfavour.** An accessory described as halving the cost
saves less than half whenever the cost is odd. This is observable and must be preserved —
it is not a defect to correct, since the header states it: *"each half rounded up."*

`REQ-TECH-003`.

### The double application is not a compounding error

Applying the ceiling twice could in principle exceed a single ceiling of the quarter.
**Verified by enumeration over 0–255: `ceil(ceil(x/2)/2) == ceil(x/4)` holds for every
value.** So the two-step form is equivalent to one step, and no anomaly exists there.

Recorded because the identity was **checked, not assumed** — it is the kind of thing that
often fails at boundaries.

`REQ-TECH-004`.

### A carry side condition

In the `else` branch, `r.c = LO(a) > QUARTER_MP` — **the carry is true only for accessory
IDs above `0xA3`**. Neither the halving nor the quartering branch sets a carry. A caller
reading the carry without checking which branch ran would misread it.

`REQ-TECH-005`.

## 3. Payment and underflow detection

`BattlePayMp` (`tech_lists.c:371-391`):

Payment reads the character's current MP, applies the **gear reduction at this point**
(not when the cost is displayed or the tech is chosen), and subtracts. The subtraction's
borrow is returned as the carry, and the header states the carry is **false when more was
taken than there was** — so underflow is signalled rather than trapped, and the
subtraction wraps on borrow.

Two findings:

1. **The gear reduction is applied at payment time**, not when the cost is displayed or
   when the tech is selected. So the displayed cost and the charged cost can differ.
2. **The header states the carry is `false` if more was taken than there was** — underflow
   is signalled through the carry. `sub16` wraps on borrow, so **MP can be overdrawn**,
   with the caller able to detect it.

Whether the game actually allows negative MP depends on the caller, which is not traced
here.

`REQ-TECH-006`, `REQ-TECH-007`.

## 4. Technique participation

`BattleTechCharacters` (`tech_lists.c:277-…`): the tech's **first** byte names a group of
three characters; **255 means nobody**. The group's number is multiplied by three to form
the carry.

So participation is **group-based, not per-character**: a tech defines which *trio* may
use it, and the trio is looked up rather than listed.

`REQ-TECH-008`.

## 5. What this package does not cover

The majority of `tech_lists.c` is **menu list construction**:

| Routine | Subject |
|---|---|
| `BattleListSingleTechs` (`C1:C96A`) | which techs a member can use alone |
| `BattleListDoubleTechs` (`C1:CA1A`) | which double techs are available |
| `BattleListTripleTechs` (`C1:CCCB`) | the one triple tech the party can use |

These build the battle menu. They belong to **`PKG-MENU`**, not here. Recording the
boundary explicitly so the §8 obligation is not marked closed by omission.

`REQ-TECH-009`.

## 6. Requirements

| ID | Requirement | Class | Evidence | State |
|---|---|---|---|---|
| **REQ-TECH-001** | A tech's cost is a two-level indirection: record byte → `tech_costs` index. | ESSENTIAL | `tech_lists.c:243,255,267` | S1 |
| **REQ-TECH-002** | Bit 7 of the cost-index byte is masked off; it is a flag, not part of the index. The same mask appears in `BattleTechCharacters`, confirming the convention. | ESSENTIAL | `tech_lists.c:18,287` | S1 |
| **REQ-TECH-003** | **MP-saving gear rounds UP.** A cost of 3 becomes 2, not 1. | ESSENTIAL | `tech_lists.c:327-332` | S1 |
| **REQ-TECH-004** | Applying the ceiling twice equals a single ceiling of the quarter, for every cost 0–255. | ESSENTIAL | `tech_lists.c:329-331` | S1, **verified by enumeration** |
| **REQ-TECH-005** | The carry is set only in the no-gear branch, and only for accessory IDs above `0xA3`. | ESSENTIAL | `tech_lists.c:334` | S1 |
| **REQ-TECH-006** | Gear reduction is applied **at payment time**, so displayed and charged cost can differ. | ESSENTIAL | `tech_lists.c:384` | S1 |
| **REQ-TECH-007** | MP underflow is signalled through the carry; the subtraction wraps on borrow. | ESSENTIAL | `tech_lists.c:386-389` | S1 |
| **REQ-TECH-008** | Technique participation is group-based: byte 0 names a trio; 255 means nobody. | ESSENTIAL | `tech_lists.c:277-…` | S1 |
| **REQ-TECH-009** | Menu list construction is `PKG-MENU`'s subject, not this package's. | BOUNDARY | `tech_lists.c:68,168,406` | S1 |
| **REQ-TECH-010** | **`tech_lists.c` contains no damage scaling.** The §8 "tech-specific scaling" note was misplaced. | CORRECTION | whole file | S1 |
| **REQ-TECH-011** | Shift-and-add multiply and the scratch layout are hardware mechanisms. | HW-MECH | `cost_of_part` | S1 |
| **REQ-TECH-012** | Cost table *contents* are ROM data. | BLOCKED (E4) | `tech_costs` | S1 |

## 7. Correction to the coverage matrix

**`PKG-BFORM` §8 listed "Tech-specific scaling → `tech_lists.c`". That location is wrong.**
The file contains menu construction and MP cost, with no damage scaling. Where technique
*effects* are scaled is **not established** and remains an open question (see §8).

The obligation is therefore closed as *"examined; the noted subject is not in this file"*,
**not** as *"recovered"*.

## 8. Open questions

| ID | Question |
|---|---|
| **Q24** | Where is a technique's damage or effect scaled? `tech_lists.c` does not do it. Candidates: `techs.c`, the tech-step handler in `attack_kinds.c`, or a per-tech data field. |
| **Q25** | Can MP actually go negative in play, or does a caller always prevent it? `BattlePayMp` signals underflow but the guard is elsewhere. |

## 9. Limitations

| Limitation | Effect |
|---|---|
| Nothing executed | All S1. The rounding-up identity **was** verified by enumeration. |
| List construction not analysed | Deferred to `PKG-MENU`; §7 records that explicitly. |
| Tech effect scaling unresolved | **Q24 open.** The §8 obligation's stated subject was not found here. |
| Caller of `BattlePayMp` not traced | Whether underflow is reachable in play is Q25. |
| `tech_costs` contents blocked | ROM data (E4). |