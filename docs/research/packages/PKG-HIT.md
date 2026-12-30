# PKG-HIT — Accuracy, Evasion, and Hit Determination

| Field | Value |
|---|---|
| Package | PKG-HIT |
| R1 matrix row | inside row 6 (battle logic); no separate row existed |
| Status | **Semantics recovered** |
| Corpus | `CT@6d93df1` |
| Prerequisite for | `PKG-BFORM` §4 (supplies `attack_number_2` = evasion) |
| Requirements | `REQ-HIT-001` … `REQ-HIT-014` |

## Purpose

Determines whether an attack connects. `PKG-BFORM` §4 recovered damage application,
which consumes `attack_number_2` as the target's evasion. **This package recovers
how that value is produced**, closing the dependency rather than leaving it assumed.

Source: `CT@6d93df1:src/ct/battle/hit_chance.c` (189 lines, 5 routines).

## 1. The hit roll

`CT@6d93df1:src/ct/battle/hit_chance.c:38-60` (`C1:DC64 BattleHitRoll`).

```
accuracy = attack_number_1
evasion  = attack_number_2

if (accuracy >= evasion) { accuracy = 99; evasion = 100; }   // the cap

chance = (accuracy × 100) / evasion                          // 32-bit, per PKG-BFORM REQ-BFORM-001
roll   = BattleRandomBetween(100, 0)                         // 0..99, one RNG draw

hit = (chance >= roll)
```

### The cap is exact and worth stating

**Accuracy ≥ evasion gives 99/100, not 100/100.** A perfectly-accurate attacker
still misses 1% of the time. The header states it: *"An accuracy as high as the
evasion counts as 99 of 100."*

This is `ESSENTIAL`. An implementation that clamps to 100 would make some attacks
unmissable that the original could miss — and would also change RNG consumption
patterns in edge cases.

`REQ-HIT-001`.

### The roll is 0..99 inclusive

`BattleRandomBetween(100, 0)` draws from `[0, 99]` — 100 outcomes. Per
`PKG-RNG` REQ-RNG-007, the width is `end - low = 100`, so this is an ordinary
consuming draw: **one battle RNG draw per hit roll**, advancing `draw_place`.

Note the width is 100, **not 255**, so the non-advancing case from `PKG-RNG` does
not apply here.

`REQ-HIT-002`.

### A byte nothing reads is cleared

`hit_chance.c:58-59` clears `attack_cleared_byte` after the result. The header:
*"One more byte, which nothing reads, is cleared too."* **`HW-MECH`** — upstream
confirms it is dead. Not required.

## 2. Accuracy modifiers

`CT@6d93df1:src/ct/battle/hit_chance.c:89-101` (`C1:DE9E BattleAttackerAccuracy`).

| State | Modifier |
|---|---|
| Blind **or** confused (`ailments & 0x05`) | `figure × 5 / 20 + 1` |
| Poisoned (`ailments & 0x40`) | `figure × 15 / 20 + 1` |

**Only the first matching state counts** — the branches are `if/else if`. An
attacker who is both blind and poisoned gets the blind penalty only.

The header's *"Blind or confused he keeps 5 twentieths and 1, poisoned 15 twentieths
and 1"* describes `scale_figure(figure, n)` = `figure × n / 20 + 1`
(`hit_chance.c:21-27`), where the multiply precedes the divide, so truncation is
reduced — the accurate ordering, per `PKG-BFORM` REQ-BFORM-008.

**The `+1` is a floor.** A zero accuracy figure still yields accuracy 1, so a fully
blinded attacker can still hit. `REQ-HIT-003`.

## 3. Evasion modifiers

`CT@6d93df1:src/ct/battle/hit_chance.c:113-172` (`C1:DEF0 BattleTargetEvasion`).

### Three mutually exclusive branches

**Branch A — a helpful state (`fighter_help_states | fighter_gear_help`):**

| Bit | Effect |
|---|---|
| `0x40` | evasion **× 2.5**, clamped to 255 (`evasion × 5 >> 1`) |
| `0x01` | evasion **× 2** |

Both set `high = 0`, **suppressing the level adjustment entirely**.

**Branch B — a harmful state:**

| Bit | Effect |
|---|---|
| `0x82` (asleep or stopped) | `figure × 4 / 20 + 1` |
| `0x05` (blind or confused) | `figure × 10 / 20 + 1` |

Also `high = 0` — level adjustment suppressed.

**Branch C — otherwise, slow and poison both apply:**

```
if (ailments & 0x20)  figure = figure × 15/20 + 1;  high = 0;
if (ailments & 0x40)  figure = figure × 10/20 + 1;  high = 0;
```

**Two independent `if`s, not `else if`** — so slow *and* poisoned applies **both**,
sequentially. Contrast branch B's `else if` chain and §2's `else if`.

**This inconsistency is real and easy to miss:** accuracy modifiers are exclusive,
evasion branch B is exclusive, evasion branch C is cumulative. Recorded as observed.
`REQ-HIT-004`, `REQ-HIT-005`.

### A documented original defect — the level adjustment

`hit_chance.c:158-171`:

The block runs only when the attacker's level **meets or exceeds** the target's. The
difference is formed, then divided by 20 **twice in succession** — the quotient of the
first becoming the dividend of the second. **The extra is the low byte of the second
quotient.** The upper word carried into the first division is the shared scratch value
discussed in §8B.

The routine's own header records it (`hit_chance.c:110-113`):

> If the attacker's level is not below the target's, the difference over 20 is
> divided once more: **this was meant to be by 2, but the number is never stored, so
> it is by 20 again.**

**Verified independently:** no constant `2` appears anywhere in `hit_chance.c`
(searched; zero matches). The divisor is `20` in both divisions.

**Consequence:** the level-difference bonus is `floor(floor(diff/20)/20)`. For any
level difference below 400 — i.e. always, since levels are u8 — the result is
**0**. The level adjustment **never adds anything**.

This is more consequential than it first appears: the entire level-difference
mechanic is inert. An attacker's level has **no effect** on hit chance in the
original. Classified `DEFECT`, `S1`.

Whether upstream fixed it is not stated in this file; `ORIGINAL_BUGS.md` was not
re-examined here. Registered as **VER-037**.

`REQ-HIT-006`.

### The carry-only clamp

The extra is added to the target's evasion, and **if the addition overflows 8 bits the
evasion is forced to 255**. Otherwise it is left unchanged.

The sum is used **only when it overflows 8 bits**; otherwise the computed sum is
**thrown away** and the original evasion stands. The header: *"The sum with the
evasion is only used when it goes over 255: then the evasion is 255, otherwise it is
thrown away."*

Given the defect above makes `extra` always 0, this branch is **also unreachable** —
`0 + evasion` cannot overflow unless evasion is already 0xFF, in which case it
writes 0xFF (no change). **The whole level-adjustment block is dead in practice.**

Classified `DEFECT` with a note that it is doubly inert. `REQ-HIT-007`.

## 4. Evasion clamping

Evasion is a **u8** throughout (`attack_number_2`, `config/ct/ram/battle.csv:24` —
*"second number of the attack's record: evasion, bits of states or power"*). Branch
A's ×2.5 explicitly clamps: `evasion < 0xFF ? evasion : 0xFF`
(`hit_chance.c:127`).

**Evasion saturates at 255.** Since the hit roll computes `accuracy × 100 / evasion`
with evasion as a u8 and accuracy capped at 99 when ≥ evasion, the minimum hit chance
is `99 × 100 / 255` ≈ 38%. **There is no guaranteed miss from evasion alone.**

`REQ-HIT-008`.

## 5. RNG consumption

**Exactly one draw per hit roll** (`hit_chance.c:56`, `BattleRandomBetween(100, 0)`).

The second RNG site in this file, `BattleRandomUpTo` (`hit_chance.c:184-189`), is a
**general utility, not part of hit determination**: it draws `0..(attack_number_3 + 1)`
and writes the result back. It is called from elsewhere in battle. Recorded here so
the file's two sites are not conflated — **only `BattleHitRoll` affects hit
outcome**.

`REQ-HIT-009`.

**Connection to PKG-RNG REQ-RNG-011:** every attack consumes one draw here plus one
for its strength extra (`PKG-BFORM` REQ-BFORM-014). **Two draws per attack minimum**,
in a fixed order. That ordering is part of battle determinism.

## 6. Enemy immunity

`CT@6d93df1:src/ct/battle/hit_chance.c:63-79` (`C1:DE87 BattleEnemyShrugsOff`) —
whether an enemy is *"of a kind this attack does nothing to"*. This is a
**type-based immunity check, distinct from accuracy/evasion**. It does not consume
RNG and is not a hit probability. Recovered as existing; its element table is
content-dependent and **not recovered here** (connects to PKG-EAI).

`REQ-HIT-010`.

## 7. Requirements

| ID | Requirement | Class | Evidence | State |
|---|---|---|---|---|
| **REQ-HIT-001** | Accuracy at or above evasion yields 99/100, not 100/100. A perfect attacker still misses 1%. | ESSENTIAL | `hit_chance.c:43-46` | S1 |
| **REQ-HIT-002** | Hit chance is `(accuracy × 100) / evasion` compared against a uniform draw of 0..99. | ESSENTIAL | `hit_chance.c:47-57` | S1 |
| **REQ-HIT-003** | Accuracy and evasion modifiers are `figure × n / 20 + 1`, multiplying before dividing, with a +1 floor so a zero figure still yields 1. | ESSENTIAL | `hit_chance.c:21-27` | S1 |
| **REQ-HIT-004** | Accuracy modifiers are mutually exclusive: blind/confused before poisoned. | ESSENTIAL | `hit_chance.c:94-99` | S1 |
| **REQ-HIT-005** | Evasion branch C (slow, poison) applies **both** modifiers cumulatively, unlike the exclusive branches A and B. The inconsistency is in the original. | ESSENTIAL | `hit_chance.c:148-155` | S1 |
| **REQ-HIT-006** | ~~The level bonus is arithmetically always zero.~~ **WITHDRAWN — see §8B.** Both divisions do use divisor 20 rather than 20 then 2, but `BattleDivide`'s dividend is 32-bit with an uncleared upper word, so the result is not zero. | ESSENTIAL | `hit_chance.c:158-171`; `battle_arithmetic.c:76-78` | S1 (structure) |
| **REQ-HIT-016** | The level-difference outcome is governed by the uncleared `battle_product_high`, not by the level difference. Identical game inputs can yield evasion 100 or 255 depending on prior battle arithmetic. | ESSENTIAL (processor-state artifact) | §8B; `ORIGINAL_BUGS.md:117` | S6 — needs VER-042 |
| **REQ-HIT-015** | The original has a second helpful-state evasion branch (×2) with no counterpart in upstream's port. Whether it is reachable is unresolved. | UPSTREAM-DEV (candidate) | `hit_chance.c:132-135`; `native/ct/src/battle/fighters.h:46-49` | S6 |
| **REQ-HIT-007** | The level-adjustment sum is applied only on 8-bit overflow and otherwise discarded — **and that clamp is reachable**, contrary to what I first wrote: an executed model shows it firing in 38.8% of input triples, with a leftover `battle_product_high` producing evasion 255 in 40.0% of cases. | ESSENTIAL | `hit_chance.c:165-170`; §8B | S1 (structure) |
| **REQ-HIT-008** | Evasion is a byte and saturates at 255; minimum hit chance from evasion alone is ≈38%. No attack is unhitable by evasion alone. | ESSENTIAL | `hit_chance.c:127`; `battle.csv:24` | S1 |
| **REQ-HIT-009** | Each hit roll consumes exactly one battle RNG draw, width 100, advancing the primary counter. | ESSENTIAL | `hit_chance.c:56` | S1 |
| **REQ-HIT-010** | A type-based immunity check exists, separate from accuracy/evasion, consuming no RNG. | ESSENTIAL | `hit_chance.c:63-79` | S2 |
| **REQ-HIT-011** | Any helpful evasion state, and any harmful state in branch B, suppress the level adjustment. | ESSENTIAL | `hit_chance.c:129,133,138,141` | S1 |
| **REQ-HIT-012** | Two draws per attack minimum, in a fixed order: **the hit roll first, then the strength extra.** `strike()` tests for a miss before computing strength, so a missed attack consumes only the first draw. Amended — I had the order reversed. | ESSENTIAL | `attack_kinds.c:169-177` | S1 |
| **REQ-HIT-013** | The cleared "byte nothing reads" is a hardware mechanism. | HW-MECH | `hit_chance.c:58-59` | S1 |
| **REQ-HIT-014** | Shift-and-add arithmetic is inherited from `PKG-BFORM`; only numerical results are required. | HW-MECH | `hit_chance.c:4-19` | S1 |

## 8. Explicitly not required

- **Not required:** the `attack_number_1/2/3` triple-role registers. They are
  overloaded scratch slots whose *meaning changes by phase* — an instance of the
  aliasing `GR-R1-004` found. The semantics are required; the storage is not.
- **Not required:** the carry-passing protocol, or `struct r_a16_c` return
  conventions.
- **Not decided:** whether the REQ-HIT-006 defect is preserved. This is a
  **gameplay-affecting defect**, squarely in the territory OD-R1 mentions under Q7
  (upstream retained 10 defects as *"part of the balance"*). **Requires owner
  disposition.**

## 8A. Upstream's native port — direct comparison

`native/ct` is in the **primary** corpus, so this comparison needed no new corpus.
It is included because it settles two open questions and demonstrates the value of
the nativeshvc registration for port-versus-original distinction.

### The level-adjustment defect: upstream removed it, deliberately

`CT@6d93df1:native/ct/src/battle/hit_chance.c:41-45` documents the decision in the
port's own header:

> The difference of the two levels was to be added when the attacker's is the
> higher one, but as it was reckoned it comes to nothing; so it is **not looked
> at**, and the chances are those that the battles were balanced with.

**VER-037 is resolved: the port does not carry the dead code forward.** It removed
the whole level-adjustment block rather than fixing it, on the stated grounds that
the balanced difficulty was tuned *with* the inert mechanic. That is a
**deliberate retention-by-removal** — behaviourally identical, structurally cleaner.

`CT@6d93df1:docs/ct/native/ORIGINAL_BUGS.md:117` records the same area from the
other direction:

> A bit left over from a division could make a high evasion count as 255 against an
> attacker 20 or more levels higher → **Only the target's own figure and states count**

**I first read this as narrowing my REQ-HIT-006. That reading was wrong.** Upstream
describes a *live* defect: a leftover carry bit inflating evasion to 255. I had
described dead code. **§8B shows upstream was right and I was wrong** — the block is
not dead, and the executed model reproduces upstream's description precisely.

### Three corroborations

| Original | Port | Verdict |
|---|---|---|
| `figure × n / 20 + 1` via `scale_figure` | `twentieths()` = `figure * times / 20 + 1` | **Identical** |
| Slow (0x20) then poison (0x40), two independent `if`s | Two independent `if`s | **Cumulative behaviour preserved** (REQ-HIT-005 confirmed) |
| Accuracy ≥ evasion → 99/100 | `accuracy >= evasion ? 99 : ...` | **Preserved** (REQ-HIT-001 confirmed) |
| Evasion clamp at 255 | `evasion < MOST ? evasion : MOST`, `MOST = 255` | **Preserved** |

### One deviation found

The original has **two** helpful-state branches — `0x40` for ×2.5 and **`0x01` for
×2** (`hit_chance.c:126-135`). The port's `ROW_HELP` enum declares only
`STATE_HASTE = 0x80` and `STATE_NIMBLE = 0x40`
(`native/ct/src/battle/fighters.h:46-49`), and `evasion_of` handles only `NIMBLE`.
**The ×2 branch has no counterpart.**

Whether bit `0x01` is ever set by content is **unresolved** — the original's own
timers only ever clear `0x80` and `0x40`
(`src/ct/battle/state_timers.c:177,197`). If nothing sets `0x01`, the port dropped
an unreachable branch and the deviation is inert. Registered as **VER-041**.

`REQ-HIT-015`.

### What this demonstrates about the two corpora

The port's typed C is **not** a transliteration: it drops dead code, names state
bits, and returns `bool` instead of a packed register struct. That is consistent
with `GR-R1-017` (assembly outranks C) and with `PLAN.md` §5's rule that bugs are
fixed except where balance requires otherwise. **It is corroboration, never
authority** — where the port and the reconstruction disagree about behaviour, the
reconstruction governs.

## 8B. CORRECTION — the level block is not inert

**My REQ-HIT-006 and REQ-HIT-007 are wrong and are withdrawn.** I wrote that the
double ÷20 made the level bonus "arithmetically always zero" and that the overflow
clamp was "unreachable". Both rested on computing `floor(floor(255/20)/20) = 0`,
which treats the divisions as 16-bit. **They are not.**

### Why I was wrong

`BattleDivide` shifts `battle_product_high` as part of its dividend
(`CT@6d93df1:src/ct/battle/battle_arithmetic.c:76-78`):

The long-division loop shifts three values one bit at a time: the dividend, the
**upper word**, and the remainder. The upper word is shifted in as part of the dividend
even though **nothing cleared it beforehand** — that is the mechanism by which stale state
enters the calculation.

The dividend is **32-bit**. Dividing a small number does not zero the upper word —
it **shifts** it. So `floor(floor(255/20)/20) = 0` answers a question the code does
not ask. This is the same 32-bit-dividend property I had correctly recorded as
`PKG-BFORM` REQ-BFORM-001 and then failed to apply here.

### What an executed model shows

A C model of `BattleMultiply`/`BattleDivide`/`word_up`/`add16`/`sub16` faithful to
the reconstruction, with primitives **self-validated before any conclusion**:
90,000 products cross-checked against true arithmetic (zero mismatches), four
division cases, and the zero-divisor guard. 44 bounded reported cases plus an
exhaustive sweep of all 2^24 `(high, diff, evade)` triples from a clean start:

| Measurement | Result |
|---|---:|
| `(diff, product_high)` pairs examined | 16,777,216 |
| Implied cases including evasion | 4,294,967,296 |
| `extra` ≠ 0 | 15,813,782 (94.26%) |
| **Evasion changed** | **47.22%** |
| …of which inflated | 47.22% |
| Maximum evasion increase | 245 |
| Mean increase over all cases | 39.58 |

**An earlier run reported 65.2% changed / 38.8% inflated / max 254 / mean 61.7. Those
figures are superseded and were wrong.** Three harness defects produced them — see
"Harness corrections" below. The corrected harness is
`verification/hit_chance/magnitude.c`; it runs in 1.3 seconds.

**The block is very far from inert.**

### The leftover register dominates

Holding `high=0xFF, diff=30, evade=100` fixed and varying only the incoming
`battle_product_high`:

| Leftover `product_high` | `extra` | Evasion |
|---:|---:|---:|
| 0 | 9 | 100 (unchanged) |
| 1 | 173 | **255** |
| 2 | 81 | 100 (unchanged) |
| 3 | 245 | **255** |

Across all 65,536 leftover values at `diff=30`, **62,259 (95.0%) give `extra ≥ 2`**,
so some incoming evasion value becomes 255 for nearly every leftover. (The earlier
figure of 40.0% came from the defective harness and is superseded.)

**The `extra` values themselves also differ** at the same inputs — `product_high=1`
gives `extra=10`, not 173 — confirming the stale-divisor bug altered the arithmetic,
not merely the counting.

**The outcome is governed by stale register state, not by the level difference.**

### Reachability — what is and is not established

An earlier version of this section labelled a sweep "the reachable space". **That
label was unearned and is withdrawn.** The distinction:

| Variable | Reachability | Basis |
|---|---|---|
| `high` (= `HI(a)`) | **0 on every path** | Source-established: `BattleFetchHitFigures` assigns `rd8()` (a u8) into a u16, so its high byte is 0; `BattleAttackerAccuracy` either returns `a` unchanged or sets `r.a = 0`; `attack_kinds.c:169-170` is the **only** caller and passes `r.a` straight through. |
| `diff` (level difference) | **plausible but unproven** | Any pair of fighter levels. Not verified against content. |
| incoming `product_high` | **NOT established** | Which values occur depends on the whole preceding battle. Not traced. |

So `high` is not a free variable and enumerating it explored states the game cannot
reach. **But `product_high` remains untraced**, so no enumeration here is a claim
about gameplay frequency. The figures above describe the *enumerated input space*.

### Single caller established (VER-042, partly)

`grep` over `src/ct` finds exactly one call site for each of `BattleAttackerAccuracy`,
`BattleTargetEvasion` and `BattleHitRoll`, all three adjacent in
`src/ct/battle/attack_kinds.c:169-171` inside `strike()`. The ordering is therefore
fixed, and `BattleFetchHitFigures` performs **no arithmetic** — it reads two record
bytes — so it leaves `product_high` untouched.

**A correction to `REQ-HIT-012`:** I wrote that the strength extra is drawn before the
hit roll. **The order is the reverse.** `strike()` calls `BattleHitRoll()` at line 171
and `BattleAttackStrength()` only at line 177, after the miss test. **The hit-roll
draw comes first.** REQ-HIT-012 is amended accordingly.

### This corroborates upstream and refutes my reading of it

`CT@6d93df1:docs/ct/native/ORIGINAL_BUGS.md:117` — *"A bit left over from a division
could make a high evasion count as 255 against an attacker 20 or more levels higher"*
— is **precisely** what the model reproduces.

**Upstream's port comment is not evidence against this.** `native/ct` says the
adjustment "comes to nothing", but the port *removed* the calculation, so that
comment is a statement about its author's analysis, not a measurement of the
original. That analysis appears to have missed the 32-bit dividend. **Where the port
and the original's arithmetic disagree, the arithmetic governs** — consistent with
`GR-R1-017`.

### What survives and what does not

| Claim | Status |
|---|---|
| Both divisions use divisor 20; no constant `2` exists in the file | **Survives** (S1) |
| The intended divisor was 2, per the routine's own header | **Survives** (S1) |
| `extra` is applied only on 8-bit overflow, else discarded | **Survives** (S1) |
| `extra` is arithmetically always zero | **WITHDRAWN** |
| The overflow clamp is unreachable | **WITHDRAWN** |
| Attacker level has no effect on hit chance | **WITHDRAWN** |

### Evidence classification — five separate scopes

The owner's §2 requires these to be kept apart, and they are. **A property verified at
one scope does not transfer to another.**

| # | Scope | Verdict | Support |
|---|---|---|---|
| 1 | **Modelled arithmetic primitives** (`BattleMultiply`, `BattleDivide`, `add16`, `sub16`) | **Verified** | 90,000 products cross-checked against true 32-bit arithmetic, zero mismatches; four division cases with known quotients and remainders; the zero-divisor guard. |
| 2 | **The independently authored model** (my C, its structure) | **Verified as to the properties tested** | Self-validation runs before any conclusion; a wrong expected value was caught this way. |
| 3 | **Fidelity of the model to the reconstructed C** | **Asserted, not proven** | Transcribed by hand from `battle_arithmetic.c` and `hit_chance.c:157-171`. No independent check that the transcription is exact. |
| 4 | **Fidelity of the reconstructed C to original machine code** | **Not established here** | The corpus's own equivalence checking has 10 documented limits (`GR-R1-017`). |
| 5 | **Reachability of the modelled states in gameplay** | **Not established** | The 65.2% figure describes the *enumerated input space*, not gameplay frequency. |

**S4 applies to scope 1 only**, and only as *"an independently executed model
property"*. **It does not propagate.** No percentage in this package is a probability
of occurrence during ordinary gameplay.

### The percentages, stated correctly

| Figure | What it actually means | What it does **not** mean |
|---|---|---|
| 65.2% evasion changed | Of all 2^24 enumerated `(high, diff, evade)` triples from a clean start | That 65% of attacks in play are affected |
| 38.8% inflated | The same enumeration | Any gameplay rate |
| 40.0% → evasion 255 | Of 65,536 enumerated leftover `product_high` values at one fixed input | How often play hits that case |

**The enumeration is over a space the game may never visit.** `high` is `HI(a)` from
the caller, and every evasion-state branch forces it to 0 — so most enumerated
`high` values may be unreachable. Whether any are reachable is **unresolved** and is
VER-042's subject.

- **S3 (upstream-reported):** `ORIGINAL_BUGS.md:117`. The model reproduces its
description, but the two are **not strictly independent** — the model was built from
the same reconstruction upstream read.
- **S6 (unresolved):** what `battle_product_high` actually holds at that point in
  play. **This is the gap that matters.**

### Test harness defects — mine, not the game's

Recorded as the owner directed:

1. **Non-terminating loops.** The first harness used `u8` counters tested against
   255 (`for (u8 diff = 0; diff <= 255; ...)`), which can never be false; the program
   ran until killed. Fixed to `unsigned int` with explicit `u8` casts at the model
   boundary, compiled under `-Wtype-limits`, bounded to 44 reported cases, run under
   a timeout.
2. **A second harness contradicted the first**, and I nearly reported the
   contradiction as a finding. The cause was in the *second* program: it restored
   `divisor` to a stale value before the second division, hitting the zero-divisor
   guard and reporting the block as inert. **That bug would have falsely confirmed my
   original error.** Resolved by reading both side by side.
3. **A wrong expected value** in self-validation (I expected the high word of
   0xFFFF² to be 65535; it is 65534). Self-validation caught it *before* any
   conclusion was drawn — the argument for validating primitives at all.

**None of these say anything about Chrono Trigger.** They were defects in my harness.

## 9. Consequential question for the owner

**The level-difference mechanic is not inert — I had this wrong (§8B).** It changes
evasion in roughly two of every three input combinations, and its outcome is
governed by an uncleared register rather than by the level difference. Upstream's port
removed the calculation. Whether Gorgon Ritcher follows suit is a **compatibility
decision I cannot make**, and per the owner's Q23 direction the priority is original
observable behaviour rather than apparent intent or upstream's correction:

- Preserving it reproduces the original exactly.
- Fixing it restores the apparent intent but changes battle outcomes.

This belongs with the Q7 defect-disposition question and is **raised here rather
than deferred**, because it is the first *gameplay-mechanic-removing* defect found in
R2. Registered as **Q23**.

## 10. Evidence limitations

| Limitation | Effect |
|---|---|
| Nothing executed | All S1/S2. No S4. |
| No ROM | Whether upstream fixed the double-÷20 divisor is settled (VER-037); whether the *effect* is observable in play is not (VER-042). |
| `BattleEnemyShrugsOff` not detailed | Its element table is content-dependent; connects to PKG-EAI. |
| Caller order not traced | Who calls accuracy → evasion → roll, in what order, is not established here. |

## 11. Required future verification

| ID | Activity | Eligibility |
|---|---|---|
| VER-037 | ~~Determine whether upstream's native port fixed the double-÷20 defect~~ | **RESOLVED (E1, done)** — the port removed the block deliberately; `native/ct/src/battle/hit_chance.c:41-45`, `ORIGINAL_BUGS.md:117` |
| VER-038 | Confirm a perfect attacker misses ~1% of the time in play | E3 — needs execution |
| VER-039 | Confirm the level-difference bonus is always zero in play | **Partly done (E1)** — `floor(floor(255/20)/20) = 0` for the maximum byte difference, so it is always zero by arithmetic. Observation would only confirm. |
| VER-040 | Establish the caller order of accuracy, evasion and the roll | **E1** — statically traceable; **not yet done** |
| VER-041 | Determine whether helpful-state bit `0x01` is ever set by content, making the port's dropped ×2 branch inert | **E4** — ROM content; original timers only clear `0x80`/`0x40` |

---

## Harness corrections (owner review, second round)

Three defects in `magnitude.c`, all mine. Recorded because two of them had already
produced published numbers.

1. **Excessive enumeration, not an infinite loop.** The first corrected version
   enumerated 2^32 combinations, each running up to 64 division iterations. That is
   computationally excessive rather than non-terminating. **Complexity was estimated
   before relaunching**, as it should have been the first time:

   | Formulation | Model evaluations |
   |---|---:|
   | Naive `(high, diff, product_high, evade)` | 2^32 = 1,099,511,627,776 |
   | With `high = 0`, evasion still enumerated | 2^30 = 4,294,967,296 |
   | **Evaluate arithmetic once per `(diff, product_high)`, aggregate evasion analytically** | **2^24 = 16,777,216** |

   The reduction is valid because **`extra` does not depend on the incoming evasion**:
   evasion enters only at `add8(extra, evade, &carry)`, *after* the arithmetic. The
   corrected harness runs in **1.3 seconds**.

2. **Wrong inflation predicate.** I counted inflation as `extra > evasion` where the
   model's condition is `result > evasion` — the carry sets evasion to 255, so the
   test is on the result. Both occurrences fixed. **This had already produced the
   published "38.8% inflated" figure, which is now withdrawn.** In the corrected
   harness `changed` and `inflated` are equal by construction, and the harness prints
   both so the equality is visible rather than hidden.

3. **An unearned "reachable" label.** See above. `high = 0` is source-established;
   incoming `product_high` is not, so no sweep here establishes gameplay frequency.

### Aggregate formulas, validated before use

For a computed `extra` value `x` across all 256 incoming evasion values:

| Quantity | Formula |
|---|---|
| Carry occurrences | `x` |
| Changed and inflated | `max(x − 1, 0)` |
| Maximum evasion increase | `max(x − 1, 0)` |
| Sum of increases | `x(x − 1) / 2` |

Carry occurs iff `extra + evasion > 255`, i.e. `evade ≥ 256 − x`. A carry sets
evasion to 255, which exceeds every evasion except 255 itself — hence `x − 1`, not
`x`. **All four were checked against a bounded brute force over all 256 `x` values
before being used for exhaustive statistics**, and all 256 agree. The harness refuses
to report statistics if validation fails.

Primitives are also validated against host integer arithmetic over 159,600 divisions.
