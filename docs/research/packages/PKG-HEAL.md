# PKG-HEAL — Healing, Recovery, and Draining

| Field | Value |
|---|---|
| Package | PKG-HEAL |
| R1 matrix row | inside row 6 (battle logic); split out from PKG-BFORM §8 |
| Status | **Semantics recovered** |
| Corpus | `CT@f7e8a6a` (code byte-identical to `6d93df1`) |
| Requirements | `REQ-HEAL-001` … `REQ-HEAL-017` |
| Closes | PKG-BFORM §8 "healing" obligation |

Source: `CT@6d93df1:src/ct/battle/healing.c` (201 lines, 2 public routines).

## Summary

Healing gives points back; draining takes them from a target and gives them to the
attacker. Both share the battle arithmetic scratch words, and **both consume the
battle RNG stream conditionally** — which makes this package a direct test of
`PKG-RNG`'s conditional-consumption question.

**Principal finding: healing's random extra is consumed only when the division leaves
a remainder; draining's is consumed unconditionally.** Two routines in the same file
with different consumption rules, in the same RNG stream. This is the concrete form of
the compatibility hazard `PKG-RNG` REQ-RNG-008 describes.

---

## 1. Points given back

`CT@6d93df1:src/ct/battle/healing.c:83-111` (`C1:DA37 BattleGiveBackPoints`).

### Selection

Two independent flags in `attack_number_3`:

| Bit | Effect |
|---|---|
| `0x80` | give hit points |
| `0x40` | give magic points |

**Both can be set**, and both are then applied — HP first, then MP. `attack_step_number`
is incremented between them so the second reads its own step record.

### The amount

`amount_given_back(strength, divisor, most)` (`healing.c:27-47`):

| Case | Amount |
|---|---|
| `rate == 0x0F` (`WHOLE`) | **the target's maximum**, read from `most + target` |
| otherwise, HP | `strength × rate / 50` |
| otherwise, MP | `10 × rate / 10` — strength is fixed at 10 for magic |

**The `WHOLE` case bypasses all arithmetic.** It writes `most + target` directly. Note
that is a **32-bit sum written into a 16-bit slot** (`battle_work_first`), so the
result is the low 16 bits of the maximum-plus-offset. For any realistic maximum this is
just the maximum, but the expression is not a 16-bit computation.

### The random extra — conditional consumption

The amount is divided, and **a random extra is drawn only when that division leaves a
nonzero remainder**. The draw is taken from the battle stream over the range below the
attacker's own figure. When the division is exact, no draw is made and no extra is added.

**A draw occurs only when the division leaves a nonzero remainder.** When the division
is exact, no draw is made and no extra is added.

This is significant for `PKG-RNG`: the consumption pattern of healing **depends on the
arithmetic**, not only on the script. Two heals with the same rate and different
current HP can consume different numbers of draws.

`REQ-HEAL-001`, `REQ-HEAL-002`.

### The 999 cap

The cap is applied **only when the struck fighter's index is below 3** — that is, party
members. The healed amount is compared against 999; if it meets or exceeds it, the amount
is set to 999 and the comparison's result is retained as the carry, which is passed on to
the display recorder so the display can show the heal was truncated.

**Party members (indices 0–2) are capped at 999 healed points. Enemies are not.**
The cap records whether it was exceeded in the carry, which is passed to
`note_given_back` — so the *display* can show the heal was truncated.

The header confirms: *"A party member is given at most 999 hit points."* Note the cap
applies to **hit points only** — the MP branch does not apply it.

`REQ-HEAL-003`.

## 2. Draining

`CT@6d93df1:src/ct/battle/healing.c:133-201` (`C1:E77B BattleDrain`).

```
amount = target's current points × strength / 20
extra_range = (amount / 10) + 3
amount += BattleRandomBetween(extra_range, 0)      // UNCONDITIONAL draw
if (amount == 0) amount = 1
amount = min(amount, target's current points)      // limit_drain
```

**Three findings:**

1. **The drain draw is unconditional.** Contrast healing's conditional draw. Same file,
   same RNG stream, different rules.
2. **The random extra is bounded by a tenth of the drained amount**, plus 3 — so it
   scales with the target's remaining points, unlike healing's which is bounded by the
   attacker's figure.
3. **The drain is clamped to what the target actually has** (`limit_drain`,
   `healing.c:114-121`). Draining cannot overdraw. The header: *"No more can be
   drained than there is."*

Kind selection: `attack_number_3 == 3` → hit points; `== 7` → magic points.

Note that `attack_number_3` does double duty here: it **selects the kind** and also
supplies the **field offset**, since `at = target_record + attack_number_3`. Healing
does the same (`healing.c:89,103`). So one byte determines both which pool is touched
and where it lives — a coupling worth not breaking in a redesign.

`REQ-HEAL-004`, `REQ-HEAL-005`, `REQ-HEAL-006`.

### Drain also wakes the target

`BattleDrain` ends with `BattleWakeTarget(...)`. **Draining HP or MP wakes and revives
the target's senses** — *"The target also wakes and comes to his senses."* A healing
effect with a side effect on the target's status, which is easy to miss if healing is
modelled as points only.

`REQ-HEAL-007`.

### Drain is recorded twice

The header states it is *"entered as a gain for the attacker and as a loss for the
target, **once for the battle and once for the numbers shown**."* The code does exactly
that: `BattleEnterResult` for the attacker's gain, then again for the target's loss,
each writing both a battle record and a `shown_points` entry.

**This means a drain produces two result entries from one arithmetic computation.**
Any implementation that computes and records once would show different numbers.

`REQ-HEAL-008`.

## 3. Shared arithmetic state

Both routines use the same scratch words as `PKG-BFORM` and `PKG-HIT`:
`battle_product_or_quotient`, `battle_product_high`, `battle_division_rest`,
`battle_factor_or_dividend/divisor`.

`amount_given_back` returns *"the carry as it stands afterwards"* and callers
propagate it. `BattleDrain` threads `carry` through `multiply` → `divide` → `add16`.

**This is the cross-subsystem coupling the owner asked me to investigate.** It is
not incidental storage reuse: the carry is *passed between routines as a value*, so
one routine's arithmetic affects another's result. That is semantic coupling through
processor state.

`REQ-HEAL-009`. See §5.

## 4. Callers

`BattleGiveBackPoints` has **5 call sites** (`attack_kinds.c:59,84,397,422`;
`attack_effects.c:142`); `BattleDrain` has **2** (`attack_kinds.c:261,267`). Both are
reached from the attack-step dispatcher, so healing is **driven by battle scripts**
in the same way damage is — connecting to `PKG-BSCRIPT`.

`REQ-HEAL-010`.

## 5. On expressing this without the hardware

Per the owner's standing consideration: the carry-passing in §3 is a **hardware
mechanism carrying semantic weight**. The requirement is not "reproduce the carry
flag" but "the amount given back must be computed as a single expression whose
intermediate rounding matches the original."

A modern implementation can compute `amount` in one expression with explicit
rounding at the same points. **What must not change is where truncation occurs**,
because `amount_given_back` branches on `battle_division_rest != 0` — the remainder
is load-bearing, not incidental.

`REQ-HEAL-011`.

## 6. Requirements

| ID | Requirement | Class | Evidence | State |
|---|---|---|---|---|
| **REQ-HEAL-001** | Healing and magic recovery are selected by independent bits and can both apply in one step. | ESSENTIAL | `healing.c:89,103` | S1 |
| **REQ-HEAL-002** | A rate of 0x0F gives the target's full maximum, bypassing the formula entirely. | ESSENTIAL | `healing.c:32-36` | S1 |
| **REQ-HEAL-003** | Party members are capped at 999 healed hit points; enemies are not, and the MP branch is not capped. | ESSENTIAL | `healing.c:93-98` | S1 |
| **REQ-HEAL-004** | Healing's random extra is drawn **only when the division leaves a remainder**. | ESSENTIAL | `healing.c:40-45` | S1 |
| **REQ-HEAL-005** | Draining's random extra is drawn **unconditionally**, bounded by a tenth of the amount plus 3. | ESSENTIAL | `healing.c:150-153` | S1 |
| **REQ-HEAL-006** | A drain is clamped to the target's current points and cannot overdraw. | ESSENTIAL | `healing.c:114-121` | S1 |
| **REQ-HEAL-007** | Draining wakes the target. | ESSENTIAL | `healing.c:199` | S1 |
| **REQ-HEAL-008** | A drain is recorded twice — once as the attacker's gain, once as the target's loss — for both the battle and the display. | ESSENTIAL | `healing.c:168-190` | S1 |
| **REQ-HEAL-009** | Arithmetic carry is passed between routines as a value, so one routine's arithmetic affects another's result. | ESSENTIAL (state coupling) | `healing.c:27-47,143-146` | S1 |
| **REQ-HEAL-010** | Healing and draining are driven by battle steps, not by direct calls. 5 heal call sites, 2 drain call sites. | ESSENTIAL | `grep` | S1 |
| **REQ-HEAL-011** | Truncation points must be preserved, because the remainder decides whether a draw occurs. The carry mechanism itself need not be reproduced. | ESSENTIAL | `healing.c:38` | S2 |
| **REQ-HEAL-012** | Hit points use divisor 50 against the attacker's figure; magic points use a fixed strength of 10 against divisor 10. | ESSENTIAL | `healing.c:91,105` | S1 |
| **REQ-HEAL-013** | The healed amount is recorded for display separately from the battle total. | ESSENTIAL | `healing.c:57-64` | S1 |
| **REQ-HEAL-014** | Draining targets the target's **current** points, selected by an offset derived from `attack_number_3`, not maximums. | ESSENTIAL | `healing.c:143-145` | S1 |
| **REQ-HEAL-015** | A zero drained amount becomes 1. | ESSENTIAL | `healing.c:152-154` | S1 |
| **REQ-HEAL-016** | Shift-and-add arithmetic and carry threading are hardware mechanisms. | HW-MECH | `healing.c:9-25` | S1 |
| **REQ-HEAL-017** | The 32-bit expression `most + target` written into a 16-bit slot is an addressing artifact; only the resulting maximum matters. | HW-MECH | `healing.c:33-34` | S1 |

## 7. Explicitly not required

- **Not required:** the carry-passing protocol, `struct r_a16_c` conventions, the
  scratch-word layout, or `attack_step_number` manipulation as storage.
- **Not required:** the `shown_points` slot arithmetic. Its *purpose* (a separate
  display record) is required; its addressing is not.

## 8. Cross-subsystem notes

- **RNG:** REQ-HEAL-004 and REQ-HEAL-005 give two different conditional-consumption
  rules in one stream. Carried into the address-scoped state audit.
- **Arithmetic state:** REQ-HEAL-009 joins `PKG-BFORM` REQ-BFORM-001/013 and
  `PKG-HIT` REQ-HIT-016 as three independent instances of shared scratch arithmetic.
- **Battle scripts:** healing is step-driven, so `PKG-BSCRIPT` determines when it fires.

## 9. Limitations

| Limitation | Effect |
|---|---|
| Nothing executed | All S1/S2. No S4. |
| Caller order not traced | Which of the 5 heal call sites fires when is `PKG-BSCRIPT`'s subject. |
| `fighter_max_hp` provenance | Whether it is content or computed is not established here. |
| No harness built | Unlike PKG-HIT, no arithmetic claim here was tested by execution. The formulas are simple enough that the risk is lower, but **this is an asymmetry worth noting**. |