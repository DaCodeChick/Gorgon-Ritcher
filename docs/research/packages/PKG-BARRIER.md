# PKG-BARRIER — Barriers, Gear Barriers, and Damage Modifiers

| Field | Value |
|---|---|
| Package | PKG-BARRIER |
| R1 matrix row | inside row 6 (battle logic) |
| Status | **Damage-modifier structure recovered**; barrier *application* not traced |
| Corpus | `CT@f7e8a6a` (code byte-identical to `6d93df1`) |
| Requirements | `REQ-BARRIER-001` … `REQ-BARRIER-014` |
| Closes | PKG-BFORM §8 "barriers / gear barriers" obligation |

**Provenance note.** This package states behaviour in prose, arithmetic, and citation. It
reproduces no source text. Earlier revisions quoted reconstructed upstream C; those
quotations were removed under OD-R0-04. Every behavioural claim below is restated
independently and remains traceable to the cited line ranges.

Sources: `CT@6d93df1:src/ct/battle/attack_strength.c:269-273,334-358`;
`state_timers.c:203-…` and `:333-…`.

## Summary

Barriers affect damage through a **merged state byte**, and the modifier structure is
**not uniform**: the barrier bits are mutually exclusive while **three** of the ailment
bits **stack**. That asymmetry is the substantive finding.

*(Corrected: an earlier revision of this summary said "two" ailment bits stack. The third
was found during verification and §3 now covers all three. The count in this summary was
not updated at the time; see the supersession note in §9.)*

---

## 1. Two sources, one byte

`attack_strength.c:269-273` defines a helper that combines two per-fighter state bytes:
the barrier-state byte and the gear-barrier byte, ORed together.

**A spell-cast barrier and a gear-granted barrier are merged into one byte and become
indistinguishable.** Two consequences:

- A fighter with both sources set shows a single combined state.
- **A bit set by either source triggers the effect**, so the two sources are functionally
  interchangeable at the point where damage is computed.

Any implementation modelling them as separate modifier channels would diverge here.

`REQ-BARRIER-001`.

## 2. The ×1.5 barrier — and its exact arithmetic

At `attack_strength.c:334-338`, when the merged state byte has bit `0x80` set, the current
damage value is transformed as: **take the value, halve it discarding any fraction, then
add the halved result back to the original.**

Written as an expression over a `u16` damage `d`, the result is `(d div 2) + d`.

That is **not obviously** a 1.5× multiplier. Verified exhaustively over all 65,536 `u16`
values:

```
(d div 2) + d  ==  floor(3d / 2)        for every u16 d, with zero exceptions
```

**So the shift-and-add is exactly `floor(1.5 × damage)`**, including for odd values. The
identity was checked by enumeration, not assumed from the comment.

The second operand reads the damage value **again** — the halved result is added to the
*original*, not to the halved one. Both reads see the same stored value; the halving goes
into a local.

`REQ-BARRIER-002`, `REQ-BARRIER-003`.

## 3. The modifier structure is not uniform

`attack_strength.c:334-358` applies reductions in a fixed sequence with two different
grouping rules.

**Barrier group (mutually exclusive).** Bit `0x80` gates the whole reduction block: when
it is set, no other reduction is applied. Within the `else` path, bit `0x08` (×2/3) and
bit `0x02` (×4/5) are tested as an either/or chain, so only the first that matches applies.

**Ailment group (cumulative).** Three separate, independent tests follow, each of which
applies if its bit is set regardless of the others:

| Bit | Operation | Effect |
|---|---|---|
| `0x40` | scale by 8/10 | ×0.8 |
| `0x20` | scale by 8/10 | ×0.8 |
| `0x04` | divide by 4 | ×0.25 |

| Bits | Relationship | Effect when all set |
|---|---|---|
| `0x80` vs `0x08` / `0x02` | **exclusive** — `0x80` gates the whole block | only ×1.5 applies |
| `0x08` vs `0x02` | **exclusive** — either/or chain | only the first matches |
| `0x40` vs `0x20` vs `0x04` | **cumulative** — three independent tests | **×0.8 × 0.8 × 0.25 = ×0.16** |

**Three different ailments each reduce damage, and all three stack.** With all three set
the damage is **16% of what it would otherwise be**. That is observable behaviour. A
redesign that normalises these modifiers into one exclusive chain would change the result
whenever more than one is set.

**This is the same exclusivity/cumulativity split found in `PKG-HIT`** — accuracy
modifiers exclusive, evasion branch B exclusive, branch C cumulative. **Four independent
subsystems now show the pattern.** It is not a one-off; it looks like a property of how
these state bytes were written, and a Gorgon Ritcher implementation must preserve it
deliberately rather than tidying it.

`REQ-BARRIER-004`, `REQ-BARRIER-005`, `REQ-BARRIER-006`.

### A carry is discarded by one branch only

Of the three cumulative ailment branches, the first two **propagate** the arithmetic carry
into the next operation. The third — the divide-by-4 branch — **discards** it.

So the carry reaches later code from two of the three branches but not the third. Since
the damage value is stored immediately after the block and the function then returns a
different value, the dropped carry may not be observable *at this point*. But it is a
**one-branch difference in state propagation** inside a block whose other branches all
propagate, and it is the kind of thing that changes if the block is refactored.

`REQ-BARRIER-006A` (retired — see §9; the content is now `REQ-BARRIER-014`).

## 4. Two scalers, and the argument order flips

Recap from `PKG-BFORM`, now load-bearing. Two helpers scale the damage value, and they
differ only in **operation order**:

| Helper | Order | Nominal ratio for the arguments used here |
|---|---|---|
| `scale_damage` | multiply by the numerator, **then** divide by the denominator | ×0.8 when called as (8, 10) |
| `scale_damage_coarsely` | divide by the denominator, **then** multiply by the numerator | ×2/3 when called as (2, 3); ×4/5 when called as (4, 5) |

**The parameter order is reversed between the two**, and that reversal is the only
thing distinguishing them. A caller must read the signature, not assume a convention.

The consequence is **where truncation happens**. `scale_damage_coarsely` truncates before
scaling, so a ×2/3 applied to damage 3 yields 2 by division and multiplication in a
different order than ×0.6, and small values lose more. **The two families are not
interchangeable even at the same nominal ratio.**

In this function `scale_damage_coarsely` handles the barrier reductions and
`scale_damage` handles the ailment reductions.

`REQ-BARRIER-007`.

## 5. Barrier duration

`state_timers.c:203` and `:333` are two timer routines, one per barrier bit:

| Timer | State bit | Behaviour per its header |
|---|---|---|
| Timer 5 | bit 6 of the fifth state byte | *"the countdown starts over; at the tenth time the bit is taken off"* |
| Timer 10 | bit 2 of the fifth state byte | same wording |

**A barrier lasts ten timer ticks**, and the countdown **restarts** each time its timer
fires — so the duration is measured in *timer firings*, not in rounds or frames. Whether
a timer fires once per round depends on the timer's fighter-list slot, which is not traced
here.

**The restart-on-fire behaviour is the notable part**: a barrier does not have a fixed
expiry from cast time. Its remaining duration is reset by the timer machinery.

`REQ-BARRIER-008`, `REQ-BARRIER-009`.

This connects to `PKG-TIMING`'s per-object cadence findings — a third instance of
countdown-restart semantics, alongside the object-script countdown.

## 6. Requirements

| ID | Requirement | Class | Evidence | State |
|---|---|---|---|---|
| **REQ-BARRIER-001** | Spell barriers and gear barriers are ORed into one byte and become indistinguishable. | ESSENTIAL | `attack_strength.c:269-273` | S1 |
| **REQ-BARRIER-002** | Bit `0x80` multiplies damage by 1.5. | ESSENTIAL | `attack_strength.c:334-338` | S1 |
| **REQ-BARRIER-003** | Halve-then-add is exactly `floor(3d/2)` for every `u16`. | ESSENTIAL | `attack_strength.c:335-336` | S1, **verified by exhaustive enumeration over all 65,536 values** |
| **REQ-BARRIER-004** | Bit `0x80` is exclusive against `0x08` and `0x02`; when set, neither other reduction applies. | ESSENTIAL | `attack_strength.c:334,339` | S1 |
| **REQ-BARRIER-005** | Bits `0x08` (×2/3) and `0x02` (×4/5) are mutually exclusive. | ESSENTIAL | `attack_strength.c:340-343` | S1 |
| **REQ-BARRIER-006** | Ailment bits `0x40` and `0x20` each apply ×0.8, and bit `0x04` divides by 4; **all three stack**, to ×0.16 when all are set. | ESSENTIAL | `attack_strength.c:345-353` | S1 |
| **REQ-BARRIER-007** | `scale_damage` and `scale_damage_coarsely` have **reversed parameter orders** and truncate at different points. | ESSENTIAL | `attack_strength.c:275-284` | S1 |
| **REQ-BARRIER-008** | A barrier lasts ten timer ticks. | ESSENTIAL | `state_timers.c:203,333` | S1 |
| **REQ-BARRIER-009** | The countdown **restarts** on each timer firing; duration is not measured from cast time. | ESSENTIAL | `state_timers.c` headers | S1 |
| **REQ-BARRIER-010** | The exclusivity/cumulativity split recurs in `PKG-HIT`; it is a property of the engine, not an isolated case. | ESSENTIAL (pattern) | this package, PKG-HIT | S1 |
| **REQ-BARRIER-011** | Modifier order of application is fixed: barrier reduction, then `0x40`, then `0x20`, then `0x04`. | ESSENTIAL | `attack_strength.c:339-352` | S1 |
| **REQ-BARRIER-012** | Carry is threaded through the scaling steps, coupling them — except in the `0x04` branch, which drops it. | ESSENTIAL (state coupling) | `attack_strength.c:339-353` | S1 |
| **REQ-BARRIER-013** | Timer indexing and the fifth-state-byte layout are hardware/storage mechanisms. | HW-MECH | `state_timers.c:211,341` | S1 |
| **REQ-BARRIER-014** | The divide-by-4 branch **discards its carry** while the other two ailment branches propagate it — a one-branch difference in state propagation inside an otherwise uniform block. | ESSENTIAL (state coupling) | `attack_strength.c:351-353` | S1 |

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

## 9. Supersession records

Retained rather than removed, so the correction history stays visible.

| What changed | Was | Now | Why |
|---|---|---|---|
| Number of stacking ailment bits | "two" in this summary | **three** | The divide-by-4 bit was found during verification; the summary text was not updated then. Corrected now. |
| Carry-discard requirement | `REQ-BARRIER-006A` (appended out of sequence) | **`REQ-BARRIER-014`** | The alphabetic suffix made the declared range `001…013` inconsistent with the actual count of 14. Renumbered by appending, so **no existing requirement number changed meaning** and no citation was invalidated. |
| Source quotations | Verbatim reconstructed C | **Removed** | OD-R0-04: reconstructed game code is studied, never copied. Behaviour restated independently in prose and arithmetic. |
| Limitation on the block's extent | "the block continues past line 358" | block ends at **354** | Corrected at the time; recorded here for completeness. |

`REQ-BARRIER-006A` is retired. Any reference to it resolves to `REQ-BARRIER-014`.

## 10. Limitations

| Limitation | Effect |
|---|---|
| Nothing executed for the modifier structure | The exclusivity claims are from control-flow reading, which is reliable but unexecuted. The `floor(1.5d)` identity **was** verified by enumeration. |
| Barrier application not traced | How a barrier gets set — spell, item, gear — is not covered. Only its damage effect and duration. |
| Timer firing rate not established | Whether a timer fires once per round determines the real barrier duration in rounds. Not traced; `PKG-TIMING` territory. |
| No stacking measurement | The ×0.16 figure follows from three applications; it was not measured through truncation at representative damage values. Truncation order matters — `0x04` is a raw divide, the others use `scale_damage`. |
| Ailment bit *names* unresolved | The bits are established; what `0x40`, `0x20`, and `0x04` are called is `PKG-STATE` Q29, inferred but not source-derived. |