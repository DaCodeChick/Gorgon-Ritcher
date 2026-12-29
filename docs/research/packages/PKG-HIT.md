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

```c
if (level >= rd8(fighter_level + target)) {
    level = (u8)(level - rd8(fighter_level + target));
    (void)divide(W(high, level), 20, true);          // first /20
    wr16(battle_factor_or_dividend, rd16(battle_product_or_quotient));
    (void)BattleDivide(true);                         // second /20
    extra = rd8(battle_product_or_quotient);
    ...
}
```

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

```c
add8(extra, rd8(attack_number_2), &carry);
if (carry) { wr8(attack_number_2, 0xFF); }
```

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
| **REQ-HIT-006** | The level-difference bonus divides by 20 twice instead of by 20 then by 2, so it is arithmetically always zero for a byte level difference. Upstream's account is that a leftover carry bit could instead inflate evasion to 255; both describe the same dead code. **Narrowed by `ORIGINAL_BUGS.md:117`** — see §8A. | DEFECT | `hit_chance.c:110-113,158-171`; `ORIGINAL_BUGS.md:117` | S1/S3 |
| **REQ-HIT-015** | The original has a second helpful-state evasion branch (×2) with no counterpart in upstream's port. Whether it is reachable is unresolved. | UPSTREAM-DEV (candidate) | `hit_chance.c:132-135`; `native/ct/src/battle/fighters.h:46-49` | S6 |
| **REQ-HIT-007** | The level-adjustment sum is used only on 8-bit overflow; otherwise discarded. Given REQ-HIT-006 this block is inert. | DEFECT | `hit_chance.c:165-170` | S1 |
| **REQ-HIT-008** | Evasion is a byte and saturates at 255; minimum hit chance from evasion alone is ≈38%. No attack is unhitable by evasion alone. | ESSENTIAL | `hit_chance.c:127`; `battle.csv:24` | S1 |
| **REQ-HIT-009** | Each hit roll consumes exactly one battle RNG draw, width 100, advancing the primary counter. | ESSENTIAL | `hit_chance.c:56` | S1 |
| **REQ-HIT-010** | A type-based immunity check exists, separate from accuracy/evasion, consuming no RNG. | ESSENTIAL | `hit_chance.c:63-79` | S2 |
| **REQ-HIT-011** | Any helpful evasion state, and any harmful state in branch B, suppress the level adjustment. | ESSENTIAL | `hit_chance.c:129,133,138,141` | S1 |
| **REQ-HIT-012** | Two draws per attack minimum in fixed order: strength extra, then hit roll. This ordering is part of battle determinism. | ESSENTIAL | `PKG-BFORM` REQ-BFORM-014 | S1 |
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

**This corrects and sharpens my REQ-HIT-006.** I described the defect as "the level
bonus is always zero". Upstream's account is that the danger was the opposite: a
**leftover carry bit** could inflate evasion to 255. Both are true of the same dead
code, but upstream identifies the *observable* fault as inflation, not nullity.
REQ-HIT-006 is narrowed accordingly — see the correction below.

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

## 9. Consequential question for the owner

**REQ-HIT-006 makes the level-difference mechanic inert.** That is not a cosmetic
bug — it removes a documented mechanic. **Upstream already decided this:** their port
removed the dead code while preserving the balanced outcome, on the stated grounds
that the difficulty was tuned with it (§8A). Whether Gorgon Ritcher follows suit is a
**compatibility decision I cannot make**:

- Preserving it reproduces the original exactly.
- Fixing it restores the apparent intent but changes battle outcomes.

This belongs with the Q7 defect-disposition question and is **raised here rather
than deferred**, because it is the first *gameplay-mechanic-removing* defect found in
R2. Registered as **Q23**.

## 10. Evidence limitations

| Limitation | Effect |
|---|---|
| Nothing executed | All S1/S2. No S4. |
| No ROM | Whether upstream fixed REQ-HIT-006 is unknown here (VER-037). |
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