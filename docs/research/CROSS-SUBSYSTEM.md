# Cross-Subsystem Semantic Register

| Field | Value |
|---|---|
| Document | Cross-subsystem register |
| Purpose | Collect behaviours that **span more than one package**, with every instance located |
| Status | Living document; updated as packages close |
| Corpus | `CT@f7e8a6a` |

## Scope and a constraint on this document

The owner's direction: *incorporate recovered findings into the relevant cross-subsystem
semantic models, but **do not prematurely consolidate these behaviours into generic
algorithms or architectural abstractions**.*

So this register **records instances and their locations**. It does **not** propose a
unified model, a shared helper, or an architectural pattern. Where a group of instances
looks like one mechanism, that is stated as an observation — not converted into a design.

Where mathematical equivalence has been established, the **operand domain, intermediate
precision, output width, and overflow assumptions are recorded with it**.

---

## 1. RNG consumption

**One stream, four consumption rules.** All draws come from the battle stream
(`PKG-RNG`); `BattleFarRandom` is a wrapper, not a separate source.

| Pattern | Instance | Gate |
|---|---|---|
| **Unconditional** | Every attack kind (`PKG-ASTR` REQ-ASTR-010) | none — exactly one draw per attack |
| **Unconditional, scaled bound** | Draining (`PKG-HEAL` REQ-HEAL-005) | bound depends on the amount drained |
| **Remainder-gated** | Healing (`PKG-HEAL` REQ-HEAL-004) | draws only when the division leaves a remainder |
| **Short-circuited** | Spoils (`PKG-SPOILS` REQ-SPOILS-008) | no draw when the mark bit is clear |
| **Rejection-sampled, no explicit bound** | Enemy auto-targeting (`PKG-EAI` REQ-EAI-006/007) | **re-draws** until a standing member is found; the routine sets no iteration limit |

**Consequence:** consumption cannot be precomputed from script structure alone. Two heals
with the same rate and different current HP consume different numbers of draws.

**The rejection-sampled case is stronger still**: its draw count has **no explicit bound in
the routine examined** and depends on *party state*, not merely on data. Replaying a battle
from a seed requires reproducing who is standing at each targeting moment. **No claim is made
that every draw sequence is reachable** — that would require establishing the generator's
behaviour, which has not been done.

**Not established:** whether any of these can be batched or replayed without the original
arithmetic. See `PKG-RNG` REQ-RNG-008.

## 2. Short-circuit evaluation

Only one instance found, but it is load-bearing.

`PKG-SPOILS` REQ-SPOILS-008 — `battle_spoils.c:99`:

The mark-bit test and the draw are joined by **short-circuit conjunction**: when the mark
bit is clear the draw expression is **never evaluated**, so the RNG stream does not advance.
The same expression with the draw hoisted into an intermediate variable would consume a
draw unconditionally.

When the mark bit is clear, **`BattleFarRandom` is never called**. The observable
consequence is that the RNG stream does not advance.

**This is the clearest case where C evaluation order carries semantic weight** — the same
expression written with an explicit intermediate would consume a draw unconditionally.

## 3. Hit determination preceding strength calculation

`PKG-HIT` (amended REQ-HIT-012) and `PKG-ASTR`.

`attack_kinds.c:169-177`:

```
BattleFetchHitFigures()  →  BattleAttackerAccuracy()  →  BattleTargetEvasion()
    →  BattleHitRoll()          [line 171]
    →  if miss: stop
    →  BattleFetchStrengthFigures()  →  BattleAttackStrength()   [line 177]
```

**A missed attack consumes the hit-roll draw and stops.** It does **not** reach the
strength formula, so it consumes **no** strength-related arithmetic.

**Consequence for RNG:** a miss consumes one fewer draw than a hit. The stream position
after a battle depends on which attacks hit.

**Also established:** `HI(a)` entering `BattleTargetEvasion` is **0 on every path**
(`PKG-HIT` §8B) — single caller, `rd8` into a `u16`, or explicitly zeroed.

## 4. Active versus reserve party progression

`PKG-LEVEL` REQ-LEVEL-014/015/016 and `PKG-PROG`.

| Group | Experience | Level cap per battle | Source |
|---|---|---|---|
| **Standing battle members** | the **whole** amount, each | **uncapped** — `do/while` until exhausted | `level_gain.c:247-252,264-278` |
| **Reserve members** | **three quarters** (`×15/20`) | **one** — single `BattleGainLevel()` call | `level_gain.c:301-336` |

Three separate eligibility guards on two state bytes:

| Guard | Byte | Location |
|---|---|---|
| 1 | `who_stands[member] & 0x80` | `level_gain.c:243` |
| 2 | `member_place_of[member] & 0x80` | `level_gain.c:317` |
| 3 | `saved_states[record] & 0x80` | `level_gain.c:113` |

**The asymmetry is observable behaviour**, not an oversight to normalise.

## 5. Exclusive versus cumulative modifiers

Found in **four** packages. The pattern is not consistent within a single block.

### Exclusive

| Instance | Bits | Location |
|---|---|---|
| Barrier damage | `0x80` gates `0x08`/`0x02` | `PKG-BARRIER` REQ-BARRIER-004 |
| Barrier damage | `0x08` vs `0x02` via `else if` | `PKG-BARRIER` REQ-BARRIER-005 |
| Evasion branch B | exclusive | `PKG-HIT` |
| Accuracy modifiers | exclusive | `PKG-HIT` |

### Cumulative

| Instance | Bits | Effect when all set |
|---|---|---|
| Ailment damage reduction | `0x40`, `0x20`, `0x04` | **×0.8 × 0.8 × 0.25 = ×0.16** |
| Evasion branch C | slow, poison | cumulative |

`PKG-BARRIER` REQ-BARRIER-010 records that this split recurs across subsystems. **It is
recorded as an observation about the engine, not converted into a rule.**

## 6. Arithmetic precision, truncation, and overflow

### Rounding direction differs by purpose

| Instance | Direction | Location |
|---|---|---|
| Figure growth | **hundredths, divided once at the end** — "nothing is lost by rounding" | `PKG-LEVEL` REQ-LEVEL-011 |
| `scale_damage_coarsely` | **divides first**, truncating | `PKG-BFORM`, `PKG-BARRIER` REQ-BARRIER-007 |
| `scale_damage` | multiplies first | same |
| MP-saving gear | **rounds UP** — cost 3 → 2 | `PKG-TECHS` REQ-TECH-003 |
| Damage | clamps to a **minimum of 1** | `PKG-BFORM` |

**The same engine uses all of these deliberately.** `PKG-LEVEL`'s header states the
hundredths design as intent; `PKG-TECHS`' header states the round-up as intent.

### Established equivalences, with their domains

| Equivalence | Domain | Verified |
|---|---|---|
| `(x >> 1) + x == floor(3x/2)` | all `u16` `x` | exhaustive, 65,536 values — `PKG-BARRIER` REQ-BARRIER-003 |
| `ceil(ceil(x/2)/2) == ceil(x/4)` | `0 ≤ x ≤ 255` | exhaustive — `PKG-TECHS` REQ-TECH-004 |
| `(0x98 × 65536) + 0x967F == 9,999,999` | single value | by hand — `PKG-LEVEL` REQ-LEVEL-003 |

**These equivalences hold only inside the stated domains.** None was checked outside it,
and none should be reused as a general identity.

### Overflow boundaries

| Instance | Boundary | Status |
|---|---|---|
| `level × level` at level 99 | 9801, fits `u16` | **tight but not exceeded** — `PKG-ASTR` REQ-ASTR-015 |
| `strength << 1` in kind 7 | strength max 99 | safe — `PKG-ASTR` REQ-ASTR-009 |
| `saved_rounds` increment | `u8`, wraps at 256 | **unestablished** — `PKG-PROG` Q26 |
| Most + target → 16-bit slot | 32-bit expression into 16 bits | HW-MECH, only the maximum matters — `PKG-HEAL` REQ-HEAL-017 |
| Spoils draw test | uses the **low byte**; ranges above 255 would wrap | `PKG-SPOILS` REQ-SPOILS-009 |

## 7. Shared arithmetic state

The recurring question the owner raised: which operations establish, preserve, consume,
or overwrite shared scratch.

### `battle_product_high`

| Aspect | Finding |
|---|---|
| Established by | `BattleMultiply`, `BattleDivide` |
| Read implicitly by | `BattleDivide` as the dividend's upper word |
| **Reachable value entering `BattleTargetEvasion`** | **not traced** — `PKG-HIT` VER-042 remains open |
| Demonstrated effect | evasion changes in **47.22%** of the enumerated `(diff, product_high)` space |

**The enumeration describes the input space, not gameplay frequency.** `high` is
source-established as 0; incoming `product_high` is not.

### `battle_kept_number`

**Two distinct roles** (`PKG-ASTR` §2), and a withdrawn false claim is recorded there:

| Role | Kinds | Behaviour |
|---|---|---|
| Save slot | 1, 5 | product stored to survive the RNG draw, then restored |
| Bound source | 2, 3, 4, 6 | a share helper writes it; it supplies the random bound |

### Carry threading

Carry is **passed between routines as a value**, so one routine's arithmetic affects
another's result:

| Package | Instance |
|---|---|
| `PKG-BFORM` | REQ-BFORM-001, 013 |
| `PKG-HIT` | REQ-HIT-016 |
| `PKG-HEAL` | REQ-HEAL-009, REQ-HEAL-011 |
| `PKG-BARRIER` | REQ-BARRIER-012 — **except** the `0x04` branch, which drops it (REQ-BARRIER-014; formerly numbered `006A`) |
| `PKG-LEVEL` | REQ-LEVEL-020 |

**Five packages, one mechanism.** Recorded as instances. Whether they admit a common
treatment is an implementation question, not a research conclusion.

## 8. Countdown restart

Three instances of a countdown that resets rather than expiring from a start time:

| Instance | Location |
|---|---|
| `object_script_countdown` | `PKG-TIMING` |
| Barrier duration — *"the countdown starts over; at the tenth time the bit is taken off"* | `PKG-BARRIER` REQ-BARRIER-009 |
| `script_commands_left` reloaded each turn | `PKG-TIMING` |

## 9. Method lessons recorded

Not findings about the game, but about this research.

| Lesson | Origin |
|---|---|
| A missing write in a function body is **not** evidence of stale state until every helper call is checked. | `PKG-ASTR` §1 — a false stale-state claim withdrawn before publication |
| Estimate computational complexity **before** launching an exhaustive test. | `magnitude.c` first correction |
| Validate aggregate formulas against a bounded brute force **before** using them. | `magnitude.c` second correction |
| Do not label enumerated states *reachable* unless reachability is established. | `PKG-HIT` §8B |
| Where a comment and the arithmetic disagree, **the arithmetic governs** (`GR-R1-017`). | `PKG-BFORM` |

## 10. What this register deliberately does not do

- **No unified RNG model.** Four consumption rules are recorded; whether they admit one
  abstraction is not decided here.
- **No shared arithmetic abstraction.** Carry threading appears in five packages and is
  listed, not generalised.
- **No claim that similar instances are equivalent.** The exclusivity/cumulativity split
  recurs, but each instance was verified separately.
- **No frequency claims.** Enumerated input spaces are not gameplay distributions.