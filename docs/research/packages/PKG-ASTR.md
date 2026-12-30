# PKG-ASTR — Attack-Kind Formulas and Shared Scratch Roles

| Field | Value |
|---|---|
| Package | PKG-ASTR |
| R1 matrix row | inside row 6 (battle logic) |
| Status | **All ten attack kinds recovered**, including the enemy-side ones |
| Corpus | `CT@f7e8a6a` (code byte-identical to `6d93df1`) |
| Requirements | `REQ-ASTR-001` … `REQ-ASTR-020` |
| Closes | PKG-BFORM §8 "enemy-side formulas" obligation |

Sources: `CT@6d93df1:src/ct/battle/attack_strength.c:63-208`;
`share_of_number.c:35-60,158-169`; `battle_arithmetic.c:29`.

## Summary

All ten attack-kind formulas are recovered, including the four enemy-side ones. The
substantive finding is **not** the arithmetic but the **two distinct roles `battle_kept_number`
plays**, and a **false lead that had to be withdrawn**.

---

## 1. A withdrawn claim — read this first

While tracing these functions I found that kinds 3, 4, and 6 read `battle_kept_number`
**without writing it in their own bodies**, and prepared to report that as a stale-state
dependency analogous to `battle_product_high`.

**That claim is wrong and was withdrawn before publication.** The cause of the error: I
searched for writes within each function and **did not follow the helper calls**.

`share_of_number.c`'s share helpers are **side-effecting by design** — every one of them
writes `battle_kept_number`:

| Helper | Line | Write |
|---|---|---|
| `BattleFifthOf` | `share_of_number.c:42` | `wr16(battle_kept_number, HI(last))` |
| `BattleThreeTenthsOf` | `:60` | `wr16(battle_kept_number, HI(last))` |
| `BattleTenthOfWord` | `:165` | `wr16(battle_kept_number, last)` |

Eight writes total across the file. So the reads in kinds 3, 4, and 6 are **fresh**: a
helper computed the value immediately beforehand.

**Lesson recorded:** a missing write in a function body is not evidence of stale state
until every call it makes has been checked. This is the same class of error as the
`magnitude.c` stale-divisor bug — asserting a mechanism without completing the trace.

## 2. The two real roles of `battle_kept_number`

| Role | Kinds | Behaviour |
|---|---|---|
| **Save slot** | 1, 5 | The damage product is stored here so it **survives the RNG draw**, then restored. |
| **Bound source** | 2, 3, 4, 6 | A share helper writes it, and it supplies the random extra's upper bound. |
| **Both** | 7 | Used as a divisor, then overwritten by a share helper to supply the bound. |

### The save-slot pattern (kinds 1 and 5)

The sequence is four steps:

1. compute the damage product and **store it in `battle_kept_number`**;
2. divide the attacker's strength by 3, leaving the quotient in the working product slot —
   this is the **random bound**;
3. draw the random extra bounded by that quotient plus 1;
4. **restore the damage product** from `battle_kept_number`.

The middle division is **not** discarded — it produces the bound, which the RNG draw then
clobbers. `battle_kept_number` exists to hold the product across that clobber.

The middle `divide` is **not** discarded — it computes the bound into
`battle_product_or_quotient`, which the RNG draw then clobbers. `battle_kept_number`
exists to hold the product across that clobber. **The save/restore bracket is the
semantic content**, not the divide.

`REQ-ASTR-001`.

### The bound-source pattern (kinds 2, 3, 4, 6)

A fifth-of helper computes the scale from the enemy's attack figure and, as a side effect,
**writes its discarded high portion into `battle_kept_number`**. The draw is then bounded
by that stored value plus 2. **The bound and the scale come from the same computation.**

The random bound and the scale `y` come from **the same computation**. The bound is the
helper's discarded high portion; the scale is its low portion.

`REQ-ASTR-002`.

## 3. The ten kinds

Let `AP` = `attack_step[9]` (the step's attack power byte), `W` = weapon power.

| Kind | Name | Formula | Random bound |
|---|---|---|---|
| 1 | strength + weapon | `AP × (strength×12 + W×5) / 18` | `strength/3 + 1` |
| 2 | accuracy + weapon | `AP × (accuracy×8 + W×8) / 18` | `kept + 1`, kept = 3/10 of accuracy |
| 3 | level + magic | `AP × (level×12 + magic×12) / 15` | `kept + 1`, kept = 3/10 of magic |
| **4** | **enemy attack** | `AP × (attack×2) / 18` | `kept + 2`, kept = attack/5 |
| **5** | **strength + level²** | `AP × (strength×16 + level²/5) / 20` | `level/3 + 1` |
| **6** | **lost hit points** | `lost × stamina × AP / 140` | `kept + 1`, kept = lost/10 |
| **7** | **twice strength** | `AP × (strength×2 + W_other) / 18` | `kept + 1`, kept = 3/10 of strength |
| — | own element | (`by_own_element`) | — |
| 9, 10 | dead code | unreachable per upstream's header | — |

**Kinds 4, 5, 6, and 7 are the enemy-side formulas** — the §8 obligation this package
closes. Kind 5 uses `level × level`, which at the maximum level 99 gives 9801 and **fits
in `u16` without overflow**; that boundary should be recorded rather than assumed.

`REQ-ASTR-003` … `REQ-ASTR-009`.

## 4. Every kind consumes exactly one RNG draw

`random_extra` (`attack_strength.c:~55`) calls `BattleRandomBetween(most, 0)` and stores
the result in `random_spread`. **All ten kinds reach it.** The draw is **unconditional** —
contrast `PKG-HEAL`'s remainder-gated draw and `PKG-SPOILS`' short-circuited draw.

That makes attack strength the **most predictable** consumer in the battle RNG stream:
one draw per attack, no data-dependent skipping.

`REQ-ASTR-010`.

## 5. Waking behaviour differs by kind

`BattleWakeTarget(y, true)` is called by kinds **1, 2, 4, 5, 6, and 7**. It is **not**
called by kind 3:

Kind 3's own comment records the exception: *"Kind 3: magic, from level and magic power.
**It wakes nobody.**"*

**Magic does not wake the target.** And kind 7 calls it but **discards the carry** —
`(void)BattleWakeTarget(y, true);` — then starts with `carry = false`, whereas kinds
1, 2, 4, 5, and 6 thread `woken.c` into their arithmetic.

So there are **three** distinct waking/carry behaviours across seven kinds. A
implementation that standardises on one would be wrong for kinds 3 and 7.

`REQ-ASTR-011`, `REQ-ASTR-012`.

## 6. `attack_power_times_strength` is the shared core

The helper multiplies the step's attack-power byte by the value stored in
`battle_kept_number`, then divides by its single parameter. **The divisor is the only
thing that varies between callers**, which is why the formula table in §3 is compact.

`AP × kept / divisor`. **Kinds 1, 2, 5, and 7 route through it**; kinds 3, 4, and 6
inline the same shape with different divisors (15, 18, 140). The divisor is the only
parameter, which is why the formula table above is compact.

`REQ-ASTR-013`.

## 7. Share helpers are approximations, not exact divisions

`BattleFifthOf`'s own comment: *"1/4 less 1/8, 1/16, 1/128 and 1/256 of it, with 8 bits
of fraction, which are cut off at the end."*

**These are binary-fraction approximations of a fifth, a third, and a tenth** — not exact
division. A `x/5` implemented as true division would differ. The comments state the
approximation explicitly, so this is documented intent, not a defect.

**This matters for the random bound**, which is derived from these helpers: the bound is
an approximate fraction, and so is the scale.

`REQ-ASTR-014`.

## 8. Requirements

| ID | Requirement | Class | Evidence | State |
|---|---|---|---|---|
| **REQ-ASTR-001** | Kinds 1 and 5 save the damage product in `battle_kept_number` to survive the RNG draw, then restore it. The save/restore bracket is the semantic content. | ESSENTIAL | `attack_strength.c:86-90,155-160` | S1 |
| **REQ-ASTR-002** | Kinds 2, 3, 4, 6 take the random bound from a share helper's output in `battle_kept_number`; bound and scale come from one computation. | ESSENTIAL | `share_of_number.c:42,60,165` | S1 |
| **REQ-ASTR-003** | Kind 1: `AP × (strength×12 + W×5) / 18`; bound `strength/3 + 1`. | ESSENTIAL | `attack_strength.c:79-91` | S1 |
| **REQ-ASTR-004** | Kind 2: `AP × (accuracy×8 + W×8) / 18`. | ESSENTIAL | `attack_strength.c:94-101` | S1 |
| **REQ-ASTR-005** | Kind 3: `AP × (level×12 + magic×12) / 15`. | ESSENTIAL | `attack_strength.c:104-121` | S1 |
| **REQ-ASTR-006** | **Kind 4 (enemy):** `AP × (attack×2) / 18`; bound `attack/5 + 2`. | ESSENTIAL | `attack_strength.c:124-137` | S1 |
| **REQ-ASTR-007** | **Kind 5 (fists):** `AP × (strength×16 + level²/5) / 20`; bound `level/3 + 1`. | ESSENTIAL | `attack_strength.c:140-162` | S1 |
| **REQ-ASTR-008** | **Kind 6 (lost HP):** `lost × stamina × AP / 140`; bound `lost/10 + 1`. | ESSENTIAL | `attack_strength.c:165-186` | S1 |
| **REQ-ASTR-009** | **Kind 7:** `AP × (strength×2 + other weapon power) / 18`. | ESSENTIAL | `attack_strength.c:196-208` | S1 |
| **REQ-ASTR-010** | **Every kind consumes exactly one unconditional RNG draw.** | ESSENTIAL | `random_extra` | S1 |
| **REQ-ASTR-011** | **Kind 3 does not wake the target.** Kinds 1, 2, 4, 5, 6, 7 do. | ESSENTIAL | `attack_strength.c:104` | S1 |
| **REQ-ASTR-012** | Kind 7 wakes the target but **discards the carry**, unlike kinds 1, 2, 4, 5, 6. | ESSENTIAL | `attack_strength.c:202` | S1 |
| **REQ-ASTR-013** | Kinds 1, 2, 5, 7 route through `attack_power_times_strength`; 3, 4, 6 inline the same shape with divisors 15, 18, 140. | ESSENTIAL | `attack_strength.c:44-52` | S1 |
| **REQ-ASTR-014** | Share helpers are **binary-fraction approximations**, not exact division; documented in their own comments. | ESSENTIAL | `share_of_number.c:31,50` | S1 |
| **REQ-ASTR-015** | `level × level` in kind 5 reaches 9801 at level 99 and **fits `u16`**; the boundary is tight but not exceeded. | ESSENTIAL | `attack_strength.c:149` | S1, bound checked |
| **REQ-ASTR-016** | `BattleMultiply` writes `battle_product_or_quotient` and `battle_product_high` but **never** `battle_kept_number`. | ESSENTIAL | `battle_arithmetic.c:29-46` | S1 |
| **REQ-ASTR-017** | Kind 6 writes a `u8` read into a `u16` slot (`wr16(battle_factor_or_divisor, rd8(attack_step + 9))`), zero-extending it. | ESSENTIAL | `attack_strength.c:174` | S1 |
| **REQ-ASTR-018** | A missing write in a function body is **not** evidence of stale state until all helper calls are checked. | ESSENTIAL (method) | this package §1 | S1 |
| **REQ-ASTR-019** | Shift-and-add multiply/divide, far-call conventions, and the scratch layout are hardware mechanisms. | HW-MECH | throughout | S1 |
| **REQ-ASTR-020** | The three waking/carry behaviours must be preserved per kind, not standardised. | ESSENTIAL | §5 | S1 |

## 9. Explicitly not required

- **Not required:** `attack_step[9]` as an offset, the scratch layout, the shift-add
  implementations, or `struct handed_on` as a return convention.
- **Required:** the formulas, the truncation points, the draw count, and the per-kind
  waking behaviour.

## 10. Cross-subsystem notes

- **RNG:** REQ-ASTR-010 completes the consumption taxonomy — unconditional (attack
  strength), remainder-gated (healing), unconditional-but-scaled (draining),
  short-circuited (spoils). **Four patterns, one stream.**
- **Shared arithmetic state:** REQ-ASTR-001/002 document `battle_kept_number`'s roles;
  joins `battle_product_high` (`PKG-HIT` REQ-HIT-016) and the carry threading in
  `PKG-BFORM`, `PKG-HEAL`, `PKG-BARRIER`, `PKG-LEVEL`.
- **`PKG-EAI`:** kinds 4–7 are what enemies use; the *script* that selects them is
  `enemy_actions_strike.c`, not yet examined.
- **Mathematical equivalence caveat (per owner direction):** REQ-ASTR-014's equivalence
  holds only over the operand domain the helpers were written for — `u16` input, 8 bits
  of fraction discarded, `u8` output. Outside that domain the approximation is not
  claimed to match exact division.

## 11. Limitations

| Limitation | Effect |
|---|---|
| Nothing executed | All S1. **No harness built** — unlike PKG-HIT. The formulas are read, not measured. |
| `by_own_element` not detailed | The "other" kind is listed in the table but not derived. |
| Kinds 8/9/10 | Recorded as dead code per upstream's header, not independently re-verified here. |
| Script selection not traced | Which kind an enemy uses comes from `enemy_actions_strike.c` / `PKG-EAI`. |
| `other_record` provenance | Kind 7 reads `other_record`; its population is not traced. |