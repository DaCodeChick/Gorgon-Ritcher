# PKG-BARRIER — Barriers, Gear Barriers, and Damage Modifiers

| Field | Value |
|---|---|
| Package | PKG-BARRIER |
| R1 matrix row | inside row 6 (battle logic) |
| Status | **Damage-modifier structure recovered**; barrier *application* not traced |
| Corpus | `CT@f7e8a6a` (code byte-identical to `6d93df1`) |
| Requirements | `REQ-BARRIER-001` … `REQ-BARRIER-013` |
| Closes | PKG-BFORM §8 "barriers / gear barriers" obligation |

Sources: `CT@6d93df1:src/ct/battle/attack_strength.c:269-273,334-358`;
`state_timers.c:203-…` and `:333-…`.

## Summary

Barriers affect damage through a **merged state byte**, and the modifier structure is
**not uniform**: the barrier bits are mutually exclusive while two of the ailment bits
**stack**. That asymmetry is the substantive finding.

---

## 1. Two sources, one byte

`attack_strength.c:269-273`:

```c
static u8 power_states(u16 attacker)
{
    u8 states = rd8(fighter_barrier_states + attacker);
    return states | rd8(fighter_gear_barriers + attacker);
}
```

**A spell-cast barrier and a gear-granted barrier are ORed into one byte and become
indistinguishable.** Two consequences:

- A fighter with both sources set shows a single combined state.
- **A bit set by either source triggers the effect**, so the two sources are functionally
  interchangeable at the point where damage is computed.

Any implementation modelling them as separate modifier channels would diverge here.

`REQ-BARRIER-001`.

## 2. The ×1.5 barrier — and its exact arithmetic

`attack_strength.c:334-338`:

```c
if (power_states(attacker) & 0x80) {
    u16 damage = rd16(battle_product_or_quotient) >> 1;
    damage = (u16)(damage + rd16(battle_product_or_quotient));
    wr16(battle_product_or_quotient, damage);
}
```

Written as `(x >> 1) + x`, which **is not obviously** a 1.5× multiplier. Verified
exhaustively over all 65,536 `u16` values:

```
(x >> 1) + x  ==  floor(3x / 2)      for every u16 x, with zero exceptions
```

**So the shift-and-add is exactly `floor(1.5 × damage)`**, including for odd values.
The identity was checked by enumeration, not assumed from the comment.

Note the second operand reads `battle_product_or_quotient` **again** — the shift result
is added to the *original* product, not to the shifted one. Both reads see the same
stored value; the shift is into a local.

`REQ-BARRIER-002`, `REQ-BARRIER-003`.

## 3. The modifier structure is not uniform

`attack_strength.c:334-358`:

```c
if (power_states(attacker) & 0x80) {
    ...                                        /* ×1.5 */
} else {
    if (power_states(attacker) & 0x08) {
        carry = scale_damage_coarsely(2, 3, carry);      /* ×2/3 */
    } else if (power_states(attacker) & 0x02) {
        carry = scale_damage_coarsely(4, 5, carry);      /* ×4/5 */
    }
    if (attacker_figure(fighter_ailments) & 0x40) {
        carry = scale_damage(8, 10, carry);              /* ×0.8 */
    }
    if (attacker_figure(fighter_ailments) & 0x20) {
        carry = scale_damage(8, 10, carry);              /* ×0.8 again */
    }
    ...
}
```

| Bits | Relationship | Effect when both set |
|---|---|---|
| `0x80` vs `0x08` / `0x02` | **exclusive** — `0x80` gates the whole `else` | only ×1.5 applies |
| `0x08` vs `0x02` | **exclusive** — `else if` | only the first matches |
| `0x40` vs `0x20` vs `0x04` | **cumulative** — three separate `if`s | **×0.8 × 0.8 × 0.25 = ×0.16** |

**Three different ailments each reduce damage, and all three stack.** `0x40` and `0x20`
each apply ×0.8; `0x04` divides by 4. With all three set the damage is **16% of what it
would otherwise be**. That is observable behaviour. A redesign that normalises these
modifiers into one exclusive chain would change the result whenever more than one is set.

### A carry is discarded by one branch only

```c
if (attacker_figure(fighter_ailments) & 0x40) {
    carry = scale_damage(8, 10, carry);        /* carry kept */
}
if (attacker_figure(fighter_ailments) & 0x20) {
    carry = scale_damage(8, 10, carry);        /* carry kept */
}
if (attacker_figure(fighter_ailments) & 0x04) {
    (void)divide(rd16(battle_product_or_quotient), 4, carry);   /* carry DROPPED */
}
```

**The `0x04` branch casts its result away**, so whatever carry it produces does not
reach later code — whereas the two `scale_damage` branches thread it onward. Since
`attack_number_1` is written from the product immediately after, and the function then
returns `h.y`, the dropped carry may not be observable *here*. But it is a
**one-line difference in state propagation** inside a block whose other lines all
propagate, and it is the kind of thing that changes if the block is refactored.

**This is the same exclusivity/cumulativity split found in `PKG-HIT`** — accuracy
modifiers exclusive, evasion branch B exclusive, branch C cumulative. **Four independent
subsystems now show the pattern.** It is not a one-off; it looks like a property of how
these state bytes were written, and a Gorgon Ritcher implementation must preserve it
deliberately rather than tidying it.

`REQ-BARRIER-004`, `REQ-BARRIER-005`, `REQ-BARRIER-006`.

## 4. Two scalers, and the argument order flips

Recap from `PKG-BFORM`, now load-bearing:

```c
static bool scale_damage(u16 times, u16 over, bool carry)          /* multiply, then divide */
{
    carry = multiply(product, times, carry);
    return divide(product, over, carry);
}
static bool scale_damage_coarsely(u16 over, u16 times, bool carry) /* divide, then multiply */
{
    carry = divide(product, over, carry);
    return multiply(product, times, carry);
}
```

**The parameter order is reversed between the two**, and that is the only thing
distinguishing them. `scale_damage(8, 10)` is ×0.8; `scale_damage_coarsely(2, 3)` is
×2/3 but **truncates first**, so a ×2/3 on damage 3 yields 2, not 2 exactly-by-luck.

In this function `scale_damage_coarsely` is used for the barrier reductions and
`scale_damage` for the ailment reductions. **The two families truncate at different
points**, so their results are not interchangeable even at the same nominal ratio.

`REQ-BARRIER-007`.

## 5. Barrier duration

`state_timers.c:203` and `:333` — two timer routines:

| Timer | State bit | Header |
|---|---|---|
| Timer 5 | bit 6 of the fifth state byte | *"the countdown starts over; at the tenth time the bit is taken off"* |
| Timer 10 | bit 2 of the fifth state byte | same wording |

**A barrier lasts ten timer ticks**, and the countdown **restarts** each time its timer
fires — so the duration is measured in *timer firings*, not in rounds or frames. Whether
a timer fires once per round depends on `timer_next_fighter`, which is not traced here.

**The restart-on-fire behaviour is the notable part**: a barrier does not have a fixed
expiry from cast time. Its remaining duration is reset by the timer machinery.

`REQ-BARRIER-008`, `REQ-BARRIER-009`.

This connects to `PKG-TIMING`'s per-object cadence findings — a third instance of
countdown-restart semantics, alongside `object_script_countdown`.

## 6. Requirements

| ID | Requirement | Class | Evidence | State |
|---|---|---|---|---|
| **REQ-BARRIER-001** | Spell barriers and gear barriers are ORed into one byte and become indistinguishable. | ESSENTIAL | `attack_strength.c:269-273` | S1 |
| **REQ-BARRIER-002** | Bit `0x80` multiplies damage by 1.5. | ESSENTIAL | `attack_strength.c:334-338` | S1 |
| **REQ-BARRIER-003** | The shift-and-add `(x>>1)+x` is exactly `floor(3x/2)` for every `u16`. | ESSENTIAL | `attack_strength.c:335-336` | S1, **verified by exhaustive enumeration over all 65,536 values** |
| **REQ-BARRIER-004** | Bit `0x80` is exclusive against `0x08` and `0x02`; when set, neither other reduction applies. | ESSENTIAL | `attack_strength.c:334,339` | S1 |
| **REQ-BARRIER-005** | Bits `0x08` (×2/3) and `0x02` (×4/5) are mutually exclusive. | ESSENTIAL | `attack_strength.c:340-343` | S1 |
| **REQ-BARRIER-006** | Ailment bits `0x40` and `0x20` **both** apply ×0.8, and bit `0x04` divides by 4; **all three stack**, to ×0.16 when all are set. | ESSENTIAL | `attack_strength.c:345-353` | S1 |
| **REQ-BARRIER-006A** | The `0x04` branch **discards its carry** while the other two propagate it — a one-line difference in state propagation inside an otherwise uniform block. | ESSENTIAL (state coupling) | `attack_strength.c:351-353` | S1 |
| **REQ-BARRIER-007** | `scale_damage` and `scale_damage_coarsely` have **reversed parameter orders** and truncate at different points. | ESSENTIAL | `attack_strength.c:275-284` | S1 |
| **REQ-BARRIER-008** | A barrier lasts ten timer ticks. | ESSENTIAL | `state_timers.c:203,333` | S1 |
| **REQ-BARRIER-009** | The countdown **restarts** on each timer firing; duration is not measured from cast time. | ESSENTIAL | `state_timers.c` headers | S1 |
| **REQ-BARRIER-010** | The exclusivity/cumulativity split recurs in `PKG-HIT`; it is a property of the engine, not an isolated case. | ESSENTIAL (pattern) | this package, PKG-HIT | S1 |
| **REQ-BARRIER-011** | Modifier order of application is fixed: barrier reduction, then `0x40`, then `0x20`, then `0x04`. | ESSENTIAL | `attack_strength.c:339-352` | S1 |
| **REQ-BARRIER-012** | Carry is threaded through the scaling steps, coupling them — except in the `0x04` branch, which drops it. | ESSENTIAL (state coupling) | `attack_strength.c:339-352` | S1 |
| **REQ-BARRIER-013** | Timer indexing (`timer_next_fighter + 5`, `+ 10`) and the fifth-state-byte layout are hardware/storage mechanisms. | HW-MECH | `state_timers.c:211,341` | S1 |

## 7. Explicitly not required

- **Not required:** the state-byte bit layout as storage, the timer indexing scheme, or
  the fifth-state-byte addressing.
- **Required:** *which* modifiers stack and *where* truncation occurs.

## 8. Cross-subsystem notes

- **`PKG-BFORM`:** closes the barriers/gear-barriers obligation of §8.
- **`PKG-HIT`:** REQ-BARRIER-010 records the shared exclusivity/cumulativity pattern —
  now four subsystems (BFORM, HIT, HEAL, BARRIER).
- **`PKG-TIMING`:** REQ-BARRIER-009 is a third countdown-restart instance.
- **Arithmetic state:** carry threading again; joins the shared-scratch list.

## 9. Limitations

| Limitation | Effect |
|---|---|
| Nothing executed for the modifier structure | The exclusivity claims are from control-flow reading, which is reliable but unexecuted. The `floor(1.5x)` identity **was** verified by enumeration. |
| Barrier application not traced | How a barrier gets set — spell, item, gear — is not covered. Only its damage effect and duration. |
| Timer firing rate not established | Whether a timer fires once per round determines the real barrier duration in rounds. Not traced; `PKG-TIMING` territory. |
| **Corrected:** an earlier version of this package said the block continued past line 358 and that only `0x40`/`0x20` were documented. **The block ends at line 354**, and a third stacking bit `0x04` (÷4, carry discarded) was initially missed. Both are now recorded. |
| No stacking measurement | The ×0.16 figure follows from three applications; it was not measured through truncation at representative damage values. Truncation order matters — `0x04` is a raw divide, the others use `scale_damage`. |
| No stacking measurement | The ×0.64 figure follows from two ×0.8 applications; it was not measured through truncation at representative damage values. |