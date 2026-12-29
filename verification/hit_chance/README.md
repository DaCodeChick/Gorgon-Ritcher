# Verification harness — `hit_chance` level adjustment

| Field | Value |
|---|---|
| Author | Independently authored for Gorgon Ritcher research |
| Subject | `CT@6d93df1:src/ct/battle/hit_chance.c:157-171` and `CT@6d93df1:src/ct/battle/battle_arithmetic.c` |
| Purpose | Test one arithmetic claim, not to run the game |
| Contains | **No game code, no ROM data, no extracted content.** Only my own C, transcribed by hand from the reconstruction. |
| Evidence scope | **S4 for modelled primitive properties only.** Does not propagate — see `docs/research/packages/PKG-HIT.md` §8B. |
| Status | Reproduces the result that retracted the "inert level block" claim |

## What this is

A **model** of the corpus C, written to test a claim about arithmetic. It is not the
game and cannot be. Five verification scopes apply, and only the first two are
verified:

1. Modelled primitives — **verified** against true arithmetic.
2. The model itself — **verified** as to tested properties.
3. Model ↔ reconstructed C fidelity — **asserted**, transcribed by hand.
4. Reconstructed C ↔ machine code fidelity — **not established here**.
5. Gameplay reachability — **not established**.

**No percentage this harness prints is a probability of occurrence during gameplay.**
It enumerates an input space the game may never visit.

## Files

| File | Purpose |
|---|---|
| `model.c` | Primitive self-validation, 44 bounded cases, exhaustive 2^24 summary |
| `magnitude.c` | Magnitude and sensitivity measurements; found the divisor bug described below |

## Build and run

```sh
cc -O2 -Wall -Wextra -Wtype-limits -o model model.c
timeout 5 ./model          # exit 0 = primitives validated and run complete

cc -O2 -w -o magnitude magnitude.c
timeout 180 ./magnitude
```

`model.c` **refuses to proceed** if primitive self-validation fails, printing
`PRIMITIVES UNTRUSTWORTHY`. That guard is deliberate: a model that mis-multiplies
would silently mis-report.

`-Wtype-limits` is required. It is what catches the defect class described below.

## Observed results

Primitives: 90,000 products against true 32-bit arithmetic, zero mismatches. Four
division cases with known quotients and remainders. Zero-divisor guard.

Exhaustive sweep, all 2^24 `(high, diff, evade)` triples from a clean start:

| Measurement | Result |
|---|---:|
| Triples examined | 16,777,216 |
| `extra` ≠ 0 | 16,669,696 (99.4%) |
| Evasion changed | 10,931,084 (65.2%) |
| …inflated | 6,502,400 (38.8%) |
| Maximum evasion increase | 254 |

Fixed input, varying only the incoming `battle_product_high`:

| Leftover | `extra` | Evasion |
|---:|---:|---:|
| 0 | 9 | 100 |
| 1 | 173 | **255** |
| 2 | 81 | 100 |
| 3 | 245 | **255** |

Across all 65,536 leftover values, 26,215 (40.0%) yield evasion 255.

**These describe the enumerated space, not gameplay.** See scope 5 above.

## Defects found in this harness — mine, not the game's

Recorded because two of the three nearly produced a wrong conclusion.

1. **Non-terminating loops.** First version used `u8` counters tested against 255
   (`for (u8 diff = 0; diff <= 255; ...)`), which can never be false. The program ran
   until killed. Fixed to `unsigned int` with explicit `u8` casts at the model
   boundary; bounded to 44 reported cases; `-Wtype-limits` enabled; timeout applied.

2. **A contradictory second program.** `magnitude.c` initially restored `divisor` to
   a stale value before the second division, hitting the zero-divisor guard and
   reporting the block as **inert** — which would have **falsely confirmed the wrong
   conclusion I had already written down.** Caught only by reading both programs side
   by side when their results disagreed. The fix is noted in `magnitude.c` at the
   affected lines. **The divisor stays 20 for both divisions**, matching the source.

3. **A wrong expected value.** I expected the high word of 0xFFFF² to be 65535; it is
   65534 (0xFFFF² = 0xFFFE0001). The self-validation caught it *before* any conclusion
   was drawn.

**None of these say anything about Chrono Trigger.** They were defects in my harness.

## Why this harness exists at all

It retracted a claim I had already committed to a research document. I had computed
`floor(floor(255/20)/20) = 0` and concluded the level-difference bonus was arithmetically
inert. That treats the divisions as 16-bit; `BattleDivide`'s dividend is **32-bit** and
its upper word is uncleared.

The lesson recorded for future harnesses: **validate primitives against independent
reference calculations, validate expected values before interpreting failures, and
treat a disagreement between two of your own programs as a bug in one of them until
proven otherwise.**

## Limitations

- Transcribed by hand; no mechanical check that the model matches the corpus C.
- `mag.c`/`magnitude.c` prints aggregate results rather than per-case output, by
  design — the first version's unbounded output was part of the problem.
- Does not model the caller chain, so it cannot say what `battle_product_high` holds
  in play. That is VER-042 and is **not** answerable from this harness.