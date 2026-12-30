# PKG-BFORM — Battle Formulas

| Field | Value |
|---|---|
| Package | PKG-BFORM |
| R1 matrix row | **New subdivision** (R2-REC-1) inside row 6 |
| R1 depth | never separately stated — R1 row 6 was `B`, turn scheduling only |
| Status | **Attack-strength and damage pipeline recovered; remainder in progress** |
| Corpus | `CT@6d93df1` |
| Requirements | `REQ-BFORM-001` … `REQ-BFORM-016` |

## Why this package exists

R1 filed battle logic as one `B`-tier row of 447 routines and examined only turn
scheduling (`GR-R1-012`). Damage, healing, states and experience were named in the
row's description but never investigated. **The owner's "battle formulas" category
exposed a real gap**: a numerical subsystem with no stated depth. See
`R2-semantic-recovery.md` §2, R2-REC-1.

## Scope of this document

**Recovered here:** the attack-strength computation (`BattleAttackStrength`, all ten
kinds), the arithmetic primitives it rests on, and the damage application pipeline
(`BattleDamageTarget`).

**Not yet recovered:** healing, hit chance in full, experience and level gain, state
durations, thief mechanics, and enemy-side formula variants. Those remain in this
package and are listed in §8.

---

## 1. The arithmetic primitives — and a finding about them

`CT@6d93df1:src/ct/battle/battle_arithmetic.c` (93 lines) implements multiplication
and division **bit by bit, in work RAM, through carry**, because the 65816's native
multiply does not produce a 16-bit product in one instruction.

| Primitive | Routine | Method |
|---|---|---|
| `BattleMultiply` | `C1:C90B` | 16 steps; a bit of the divisor selects whether the multiplicand is added to the product's upper half |
| `BattleDivide` | `C1:C92A` | 32 steps; the dividend shifts up into a remainder and the divisor is subtracted when it fits |

**Both are `HW-MECH`.** A modern engine has `*` and `/`. Recreating shift-and-add
would be recreating the machine. Their *observable* content is limited to two things
below.

### Finding: division has an implicit upper word that nobody clears

`BattleDivide`'s own header states it (`battle_arithmetic.c:53-61`):

> The dividend has a second word above the one the callers set. It is the upper half
> of the last product, or whatever the last division left there, and nobody clears it.

The word is `battle_product_high` at `7E002E`
(`CT@6d93df1:config/ct/ram/battle.csv:40`) — described there as *"upper half of the
battle's product; **a division counts it to the dividend**"*.

**This is deliberate, not a defect.** The layout is contiguous:

| Address | Symbol | Role |
|---|---|---|
| `7E0028` | `battle_factor_or_dividend` | dividend low word (`battle.csv:35`) |
| `7E002A` | `battle_factor_or_divisor` | divisor (`battle.csv:37`) |
| `7E002C` | `battle_product_or_quotient` | product low / quotient (`battle.csv:39`) |
| `7E002E` | `battle_product_high` | product high / **division's implicit upper word** (`battle.csv:40`) |

The consequence is a **real semantic**: after `BattleMultiply`, calling
`BattleDivide` divides the *full 32-bit product*, not merely its low half. That is
exactly what the damage formulas do, and it is how they avoid truncating an
intermediate product.

**The hazard is that it is implicit.** Any division *not* immediately following a
multiply inherits whatever `battle_product_high` happened to hold — from an earlier
multiply or an earlier division. Whether that matters for any given call site is
unresolved and is `REQ-BFORM-013`.

`REQ-BFORM-001` (the 32-bit-product division), `REQ-BFORM-013` (the hazard).

### Finding: division by zero returns zero, silently

`battle_arithmetic.c:71-76`:

Division tests **both** operands and returns zero if **either** is zero. The zero-divisor
guard therefore also covers a zero dividend.

A zero divisor yields quotient 0 and remainder 0 — **no trap, no error**. Classified
`INCIDENTAL` as a mechanism but its *behaviour* is `ESSENTIAL`, because callers
depend on it: a zero stat divides to zero rather than crashing.

`REQ-BFORM-002`.

## 2. The attack-strength computation

`CT@6d93df1:src/ct/battle/attack_strength.c:290-355` (`C1:E0F5
BattleAttackStrength`), 459-line file.

### The ten kinds

| Kind | Basis | Helper |
|---|---|---|
| 1 | strength and weapon | `by_strength` |
| 2 | accuracy and weapon | `by_accuracy` |
| 3 | level and magic | `by_magic` |
| 4 | an enemy's attack figure | `by_enemy_attack` |
| 5 | strength and the square of the level | `by_fists` |
| 6 | the hit points the attacker has lost | `by_lost_points` |
| 7 | twice the strength | `by_doubled_strength` |
| 8 | — | *(unreachable — see below)* |
| 9 | strength and weapon | `by_strength_and_weapon` *(unreachable)* |
| 10 | a named field | `by_named_field` *(unreachable)* |
| other | the attacker's own element used as an index | `by_own_element` |

### A documented original defect — upstream's own words

The reconstruction's header (`attack_strength.c:305-310`) records a defect **the
upstream authors found and did not fix**, because it is in the original:

> The tests for kinds 8, 9 and 10 are the wrong way round: only 8 gets to the code
> for 9 and 10, so that code never runs, 8 leaves the product of the last sum in
> place, and all other numbers are worked out from the attacker's own element as if
> that were an index, which cannot have been meant.

The code confirms it (`attack_strength.c:322-333`):

The dispatch chain tests kinds 0–7 first. Kind **8** is excluded from the fall-through, so
it reaches no handler. Kinds **9** and **10** appear as further branches but are **placed
after** the "any other kind" catch-all, which makes them **unreachable**. Kinds 11 and
above fall into the catch-all.

**Kinds 9 and 10 are dead code.** Any attack of kind 9 or 10 falls into the
`kind != 8` branch and is computed by `by_own_element` with the kind number as an
element index. Kind 8 alone reaches the `else`, leaving "the product of the last
sum in place".

**This is the single most consequential defect found in R2 so far**, because it
affects *content* — any shipped attack using kind 9 or 10 does something other than
its name suggests. Classified `DEFECT`.

Whether any shipped attack uses kinds 9 or 10 is **content-dependent and
unresolved** — `UNRESOLVED`, registered as VER-032. If none do, the defect is
latent; if some do, preserving it changes observable battle outcomes.

`REQ-BFORM-003`.

### Kind 1, worked in full (S1)

`by_strength` (`attack_strength.c`, `by_strength` helper) composes two primitives:

**Step 1 — `figure_and_weapon(fighter_strength, 12, 5, carry)`**

```
work_third     = strength × 12
sum            = weapon_power × 5 + work_third
battle_kept_number = sum
```

**Step 2 — `attack_power_times_strength(18, carry)`**

```
product        = attack_step[9] × 1                    // the attack's own power
dividend       = product
divisor        = battle_kept_number
BattleMultiply -> 32-bit product
divide(product_low, 18)
```

Because of §1's implicit upper word, this divides the **full 32-bit product** by 18.

**Step 3 — the random extra**

```
divide(strength, 3)                                // strength/3
most = (quotient low byte) + 1
BattleRandomBetween(most, 0)  ->  random in [0, most]
random_spread = its low byte
battle_product_or_quotient restored to the step-2 result
```

So the base strength is `attack_power × (strength×12 + weapon_power×5) / 18`, with a
random component drawn from `[0, strength/3 + 1]` **retained separately** in
`random_spread` and added later at damage application.

**The separation matters.** The random component is *not* folded into the strength
figure; it is carried in `random_spread` (`7EB2BE`, `battle.csv:299` — *"random part
of the damage"*) and added when damage is applied. That is why `BattleAttackStrength`
can be called and its result reused while the random part is applied once.

`REQ-BFORM-004`, `REQ-BFORM-005`.

### Kind 3 (magic), for contrast (S1)

`by_magic` uses **level and magic power**, both scaled by 12 and **summed**, then
multiplied by the attack's power and divided by 15:

```
work_third = level × 12
sum        = magic_power × 12 + work_third
product    = attack_step[9] × sum        (32-bit)
result     = product / 15
```

Its random extra comes from `random_extra_from(magic_power)`, whose range is
**`BattleThreeTenthsOf(magic_power)`** — a different bound from kind 1's
`strength/3 + 1`. The two are structurally similar but use different scaling
functions. Recorded so they are not merged.

`REQ-BFORM-006`.

## 3. State modifiers on damage

After the kind computation, `BattleAttackStrength` applies attacker states
(`attack_strength.c:336-352`):

| Condition | Effect | Mechanism | Order |
|---|---|---|---|
| `power_states & 0x80` (berserk) | **×1.5** | `damage/2 + damage` | exact |
| `power_states & 0x08` | **×1.5** | `scale_damage_coarsely(2, 3)` | ÷2 **then** ×3 |
| `power_states & 0x02` | **×1.25** | `scale_damage_coarsely(4, 5)` | ÷4 **then** ×5 |
| ailment `0x40` | **×0.8** | `scale_damage(8, 10)` | ×8 **then** ÷10 |
| ailment `0x20` | **×0.8** | `scale_damage(8, 10)` | ×8 **then** ÷10 |
| ailment `0x04` | **×0.25** | `÷4` | truncating |

The header's wording matches once read carefully: *"the two states that raise power
 give a half or a quarter more, **poison and slowness take a fifth each**, and a
 confused attacker is **down to a quarter**."* "Take a fifth" means *lose* a fifth —
 ×0.8, not ×1.25.

**The two helpers differ in operation order, and that is the point.**

Two helpers scale the working product, differing **only** in operation order:

| Helper | Order |
|---|---|
| `scale_damage` | multiply by the first argument, **then** divide by the second |
| `scale_damage_coarsely` | divide by the **first** argument, **then** multiply by the second |

**The parameter order is reversed between them**, and that reversal is the only difference.
The coarse form truncates before scaling, so small values lose proportionally more.

`scale_damage` multiplies first, so the dividend is larger and truncation is
reduced — it is the **more accurate** helper despite the vaguer name. The "coarse"
one divides first, losing the low bits before scaling up. **Names are the reverse of
what one would expect**; recorded so no reader is misled by them.

**Berserk takes the whole effect**: the `if` returns early, so "nothing else counts"
— no further modifiers apply. The header confirms: *"A berserk attacker hits half as
hard again and nothing else counts."*

**The scaling is order-dependent and truncates.** `scale_damage_coarsely` divides
before multiplying, so a ×1.5 applied to a damage value of 3 gives `3÷2 = 1`, then
`1×3 = 3` — **no increase at all.** The same applies at ×1.25: damage 3 gives
`3÷4 = 0`, then `0×5 = 0` — **damage reduced to zero by a buff.**

This is `ESSENTIAL` numerical behaviour, not a rounding nicety. It means the
original's power-raising states can *destroy* low-damage attacks, and any
implementation using floating point or multiply-first ordering will diverge.

By contrast `scale_damage(8, 10)` multiplies first, so `3×8 = 24`, `24÷10 = 2` — a
×0.8 reduction that loses less. **The two families are not interchangeable.**

`REQ-BFORM-007`, `REQ-BFORM-008`.

Also note: **the two 0.8× ailments are tested independently**, so an attacker with
both is scaled **twice** — `×0.8` then `×0.8`, i.e. ×0.64 — not once. Whether that
is intended is unresolved (`REQ-BFORM-009`).

## 4. Damage application

`CT@6d93df1:src/ct/battle/damage_lists.c:60-90` (`BattleDamageTarget`).

```
clear ailment bits 0x02 and 0x04 on the target          // barrier-ish states
word       = 0x0100 - attack_number_2                   // the target's resistance share
dividend   = word
divisor    = attack_number_1                            // the strength from §2
BattleMultiply -> 32-bit product
divide(product_low, 0x0100)
points_in_hand = quotient                               // damage before the random part

points_in_hand += random_spread                         // NOW the random component
if (points_in_hand == 0) points_in_hand = 1             // never zero damage
```

**Three findings here:**

1. **The random component is added after the resistance division**, not before. So
   the random extra is **not reduced by the target's resistance** — it is added in
   full. This is observable and easy to get wrong.
2. **Damage is clamped to a minimum of 1**, never 0. A resisted hit still damages.
3. **The resistance is `0x100 - evasion`**, so `attack_number_2` is the target's
   evasion and the multiplier is `(256 - evasion)/256`. At evasion 0, full damage.

`REQ-BFORM-010`, `REQ-BFORM-011`, `REQ-BFORM-012`.

**Barrier and gear-barrier handling** follows (`damage_lists.c:92-100`), selecting
between a barrier and a gear barrier based on `attack_flags & 0x40` / `& 0x80`. Not
recovered in this pass — §8.

## 5. RNG coupling

**Every attack-strength kind consumes exactly one battle RNG draw**
(`random_extra` → `BattleRandomBetween`, `attack_strength.c:36-45`). This connects
directly to `PKG-RNG`:

- The draw's **range depends on the attacker's stat** (`strength/3 + 1` for kind 1,
  `BattleThreeTenthsOf(magic_power)` for kind 3).
- Therefore **the stat distribution of combatants determines the RNG consumption
  pattern**, which per `PKG-RNG` REQ-RNG-011 shifts every later draw.
- A draw with `low == 0` and `most == 0xFF`... note `most` is a u8, so `most` can be
  255, hitting the **width-255 non-advancing case** from `PKG-RNG`. Whether
  `strength/3 + 1` can reach 255 depends on the stat maximum — unresolved.

**This is a genuine cross-package dependency and a compatibility hazard:** an
implementation that draws its random extra from a separate stream, or computes it
before the resistance, diverges observably.

`REQ-BFORM-014`.

## 6. Requirements

| ID | Requirement | Class | Evidence | State |
|---|---|---|---|---|
| **REQ-BFORM-001** | Multiplication yields a 32-bit product; division immediately following it operates on the full 32-bit product, not its low half. | ESSENTIAL | `battle_arithmetic.c:53-61`; `battle.csv:40` | S1 |
| **REQ-BFORM-002** | Division by zero, and division of zero, yield 0 without error. Callers depend on this for zero stats. | ESSENTIAL | `battle_arithmetic.c:71-76` | S1 |
| **REQ-BFORM-003** | Attack kinds 9 and 10 are unreachable; any such attack is computed from the attacker's own element using the kind number as an index. Kind 8 leaves the previous product in place. | DEFECT | `attack_strength.c:305-333` | S1 |
| **REQ-BFORM-004** | Base strength (kind 1) is `attack_power × (strength×12 + weapon_power×5) / 18`, computed in 32-bit. | ESSENTIAL | `attack_strength.c` `by_strength`, `figure_and_weapon`, `attack_power_times_strength` | S1 |
| **REQ-BFORM-005** | The random component of damage is drawn separately and held apart from the strength figure, then added at damage application. | ESSENTIAL | `attack_strength.c:36-45`; `battle.csv:299` | S1 |
| **REQ-BFORM-006** | Magic strength (kind 3) is `attack_power × (level×12 + magic_power×12) / 15`, with a differently-bounded random extra. | ESSENTIAL | `attack_strength.c` `by_magic`, `random_extra_from` | S1 |
| **REQ-BFORM-007** | Berserk multiplies damage by 1.5 and suppresses all other modifiers. | ESSENTIAL | `attack_strength.c:336-340` | S1 |
| **REQ-BFORM-008** | Power-raising modifiers divide before multiplying and therefore truncate; at low damage values a ×1.5 or ×1.25 buff can leave damage unchanged or reduce it to zero. Reducing modifiers multiply before dividing. The two families are not interchangeable. | ESSENTIAL | `attack_strength.c:276-287` | S1 |
| **REQ-BFORM-009** | Two ailment bits each independently apply the same ×0.8 modifier, so an attacker with both is scaled twice (×0.64). Intent unresolved. | UNRESOLVED | `attack_strength.c:344-350` | S6 |
| **REQ-BFORM-010** | Damage is `(256 - evasion) × strength / 256`. | ESSENTIAL | `damage_lists.c:71-76` | S1 |
| **REQ-BFORM-011** | The random component is added *after* the resistance division and is therefore not reduced by resistance. | ESSENTIAL | `damage_lists.c:77-80` | S1 |
| **REQ-BFORM-012** | Damage is clamped to a minimum of 1. | ESSENTIAL | `damage_lists.c:81-83` | S1 |
| **REQ-BFORM-013** | A division not preceded by a multiply inherits an arbitrary `battle_product_high`. Whether any call site is affected is unresolved. | UNRESOLVED | `battle_arithmetic.c:57-60` | S6 |
| **REQ-BFORM-014** | Each attack-strength kind consumes exactly one battle RNG draw, with a range derived from the attacker's stat. This shifts all later draws. | ESSENTIAL | `attack_strength.c:36-45`; `PKG-RNG` REQ-RNG-011 | S1 |
| **REQ-BFORM-015** | Shift-and-add multiply/divide are hardware mechanisms; only their numerical results are required. | HW-MECH | `battle_arithmetic.c` | S1 |
| **REQ-BFORM-016** | Certain ailment bits are cleared on the target before damage is computed. | ESSENTIAL | `damage_lists.c:70` | S1 |

## 7. Explicitly not required

- **Not required:** shift-and-add multiply/divide, the carry-passing protocol, the
  `struct handed_on` / `struct r_a16_c` register conventions, or the contiguous
  scratch layout at `7E0028`–`7E002E`. All `HW-MECH`.
- **Not required:** the `attack_step` 12-byte record layout as storage. Its
  *semantics* (kind, figures, effects) are required; its byte layout is not.
- **Not decided:** whether formulas are recomputed or tabled at runtime. That is an
  R4 question.

## 8. Not yet recovered — this package continues

| Area | Files | Status |
|---|---|---|
| Healing | `healing.c` | **recovered → `PKG-HEAL`** |
| Hit chance | `hit_chance.c` | **recovered → `PKG-HIT`**; magnitude re-verified after harness corrections |
| Experience and level gain | `level_gain.c` | **recovered → `PKG-LEVEL`**; connects to PKG-PROG |
| Spoils | `battle_spoils.c` | **recovered → `PKG-SPOILS`**; connects to PKG-ITEMS |
| Barrier / gear barrier | `attack_strength.c` `power_states` | **recovered → `PKG-BARRIER`** |
| Enemy-side formulas | `attack_strength.c` kinds 4–7 | **recovered → `PKG-ASTR`** — `AP × (attack×2)/18`, `AP × (strength×16 + level²/5)/20`, `lost × stamina × AP/140`, `AP × (strength×2 + W)/18` |
| Tech-specific scaling | `tech_lists.c` | **LOCATION INVESTIGATION CLOSED; SEMANTIC RECOVERY OPEN.** The file was examined and contains no damage scaling, so the attribution was wrong. **That closes the question of where it is not — not the obligation itself.** `PKG-TECHS` recovered cost and payment; **tech effect scaling remains unrecovered elsewhere. Q24 open.** |

**Note on the barrier row:** it was originally listed as `damage_lists.c:92-100`,
selected by `attack_flags`. The damage-modifier chain actually lives in
`attack_strength.c`'s `power_states` and its scaling block. Both were examined; the
`attack_strength.c` location is where the modifiers are applied.

**Note on the enemy-side row:** it was listed against `enemy_actions_strike.c`. That file
holds the enemy battle *script* — the actions an enemy can take — not the attack formulas.
Kinds 4–7 are computed in `attack_strength.c`. The script-side subject is `PKG-EAI`.

### Examined is not recovered

**Two words are kept distinct throughout this matrix:**

- **examined** — the cited location was read and a conclusion drawn about it. The
  conclusion may be negative, and may be that the location is wrong.
- **recovered** — the behaviour itself is specified.

**An area can be the first without being the second.** Tech-specific scaling is *examined*
(its noted location is wrong) but **not recovered** (effect scaling is specified nowhere
yet). It is the only such area, and **Q24 stays open**.

## 9. Evidence limitations

| Limitation | Effect |
|---|---|
| No ROM | Whether kinds 9/10 appear in shipped attacks is unknown (VER-032). Whether `strength/3+1` can reach 255 is unknown. |
| Nothing executed | All S1/S2/S6. **No S4.** Formulas are read, not observed. |
| Partial scope | §8 lists seven unrecovered areas. This package is **not** complete. |
| `attacker_figure` not traced | The figure-extraction helper is assumed to read a fighter record field; not independently verified. |

## 10. Required future verification

| ID | Activity | Blocked by |
|---|---|---|
| VER-032 | Determine whether any shipped attack uses kind 9 or 10, making the dispatch defect observable | ROM content |
| VER-033 | Determine the maximum attacker stat, and whether `strength/3 + 1` can reach 255 (the width-255 non-advancing RNG case) | ROM content |
| VER-034 | Confirm the divide-then-multiply truncation is observable — that a power buff can leave low damage unchanged or zero it | Runtime observation |
| VER-035 | Confirm the random extra is added undiminished by resistance | Runtime observation |
| VER-036 | Determine whether any bare `BattleDivide` call site is affected by a stale `battle_product_high` | Static analysis, feasible |