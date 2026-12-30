# PKG-RNG — Random Number Generation

| Field | Value |
|---|---|
| Package | PKG-RNG |
| R1 matrix row | 19 (RNG) |
| R1 depth | A (architecture) → **semantics recovered** |
| Status | **Semantics recovered; verification pending** |
| Mandated by | OD-R1-05 |
| Corpus | `CT@6d93df1` |
| Requirements | `REQ-RNG-001` … `REQ-RNG-018` |

## Summary

The game has **four independent random streams**, all table-indexed, none using a
conventional PRNG. Each is recovered below against the 18 categories of the R2
checklist. Three were partly known from `GR-R1-010`; R2 recovers their complete
lifecycles, consumers, and persistence behaviour, and corrects one assumption in
that finding.

**Principal correction to `GR-R1-010`:** R1 described two "independent battle
counters". R2 establishes their relationship precisely — they are seeded from the
same value at battle entry, but **only one is written back at battle end**. The
"aside" counter therefore resets every battle. This asymmetry is observable and
was not previously stated.

---

## 1. Stream 1 — Field RNG

### Table and index

| Property | Value | Evidence |
|---|---|---|
| Table | `random_numbers`, 256 bytes at `C0FE00` | `CT@6d93df1:config/ct/rom/common.csv:14` — *"every number from 0 to 255 in a mixed order"* |
| Alternate view | `random_numbers_next`, 255 bytes at `C0FE01` | `rom/common.csv:15` — *"the same table from its second byte on"* |
| Index | `field_random_index`, u8 at `7E01F8` | `CT@6d93df1:config/ct/ram/field.csv:176` |
| Seed | `play_time_frames`, u8 at `7E0400` | `config/ct/ram/field.csv:184` — *"the frames of the playing time"* |

`random_numbers_next` is not a second table. It is the same 256-byte table viewed
one byte later, provided so that a draw of "the next byte" needs no addition. Its
existence is a **hardware mechanism** (`HW-MECH`): a ROM-space optimisation with no
behavioural content.

### Seeding

**S1** — `CT@6d93df1:src/ct/field/place_setup.c:325`, the last write in the
field's reset sequence:

The field stream's index is seeded from the low byte of the play-time frame counter.

The index is seeded from the low byte of the **play-time frame counter** every
time a place is entered. It is not seeded randomly and not seeded from a fixed
constant.

**Consequence (S2):** field randomness is *deterministic given elapsed play time*.
Two players who reach the same place after the same number of frames see the same
"random" outcomes. This is observable behaviour and must be preserved as
`ESSENTIAL` only if it is player-visible — see `REQ-RNG-005`.

### Advancement

The index advances by **one per draw**, with no reseed and no wrap handling beyond
u8 arithmetic (it wraps naturally at 256). Two distinct advance patterns exist:

**Pattern A — advance-then-read** (event command `$7F`), `S1`
`CT@6d93df1:src/ct/field/event_variables.c:601-608`:

The index is **advanced first**, then the table entry at the new index is read. So the
first draw uses index 1, not 0 — the seeding value is the index of the *previous* draw.

The new index is written **before** the table read, and the read uses `step`, not
the index. Since the table is 256 bytes and the index is u8, `random_numbers +
255` is the last valid byte; a wrapped index of 0 reads `random_numbers[1]`. This
is consistent, not an overflow bug.

**Pattern B — increment-in-place**, `S1` `field/party_pictures.c:355-356` and
`field/object_heading.c:224-225`:

The party-idle sampler advances the index, reads the entry, and acts **only when that
entry is below 8** — a rate-limited sampler rather than a per-frame draw.

Behaviourally identical to Pattern A; the difference is mechanical only.

**The two patterns are equivalent**, which matters: a modern implementation needs
one rule, not two. Classified `HW-MECH` for the duplication.

### Consumers — complete list

Exactly **four** consumers exist. All four were found by exhaustive search of
`field_random_index` across `src/ct`; the list is closed.

| # | Consumer | Site | Consumption rule | Conditionality |
|---|---|---|---|---|
| 1 | Event command `$7F` — random into a variable's low byte | `event_variables.c:601` (`C0:6D09 EventRandom`) | Always consumes one when the command runs | **Conditional on the command executing.** A script that skips it does not consume. |
| 2 | Party idle animation | `party_pictures.c:355` (`C0:A1E9 PartyPictureStand`) | Consumes only under a strict gate | **Heavily conditional** — see below |
| 3 | Object heading when blocked | `object_heading.c:224` (`C0:ACFD ObjectStepOnGround`) | Consumes only when an object is blocked **and** flagged `KEEPS_OFF` | Conditional on movement collision |
| 4 | — | *(none)* | — | — |

**Consumer 2's gate is precise and load-bearing (S1)** —
`CT@6d93df1:src/ct/field/party_pictures.c:340-361`. A draw occurs only when all
hold:

- the player has control (`player_control != 0`);
- `still_frame_count >= IDLE_TIME` (**767 frames**);
- and either `still_frame_count == IDLE_TIME` exactly, **or**
  `(still_frame_count & 0x7F) == 0x7F` — i.e. **once at 767, then every 128th frame**.

On a draw, `set16(still_frame_count, 0x8000)` **resets the counter's top bit**,
suppressing further draws until the counter climbs back past 767. A value below
8 of 256 (probability 8/256 ≈ 3.1%) selects the idle picture; otherwise the
standing picture. The header states the intent: *"Between two draws nothing
changes, so the idle picture plays on."*

**This is a rate-limited sampler, not a per-frame random choice.** Any
implementation that draws every frame would consume the table 128× faster and
diverge from the original's sequences. Classified `ESSENTIAL`.

**Consumer 3's condition (S1)** —
`CT@6d93df1:src/ct/field/object_heading.c:215-229`. A draw occurs only when the
tile ahead is `CLOSED_TO_OBJECTS` **and** the object has the `KEEPS_OFF` move
switch. The drawn byte becomes `direction_or_pose_wanted` and the step is retried
**once** (`ObjectStepSecondTry`); there is no loop. A blocked object without
`KEEPS_OFF` consumes nothing.

### Cross-subsystem interaction

Consumer 1 is driven by **event scripts**, so script structure determines when
field randomness is consumed. Consumers 2 and 3 are driven by **animation and
movement**, so player movement determines consumption. **These are coupled**: a
player who walks more changes consumer 3's consumption rate, which shifts every
subsequent consumer-1 draw. This is a real, observable coupling between
gameplay activity and script-visible randomness.

`REQ-RNG-008` records it.

### Persistence

**Unresolved — VER-012.** Whether `field_random_index` survives a save cannot be
determined from the corpus. The save writes eight work-RAM blocks whose ranges are
listed in cartridge data at `VER(0xFA7B, 0xF2AF)`, which `STANDARD.md` §7 forbids
committing. `7E01F8` and `7E0400` are in work RAM and *could* be inside those
ranges; this cannot be established statically. See `REQ-RNG-012`.

---

## 2. Streams 2 and 3 — Battle RNG

### Tables and indices

| Property | Value | Evidence |
|---|---|---|
| Table | `battle_random_numbers`, 256 bytes at `FDBA61` | `CT@6d93df1:config/ct/rom/common.csv:456` |
| Primary index | `draw_place`, u8 at `7E0026` | `config/ct/ram/battle.csv:33` |
| Secondary index | `second_draw_place`, u8 at `7EB3E6` | `battle.csv:356` |
| Carry-over | `draw_place_between_battles`, u8 at `7E29AD` | `battle.csv:77` — *"where the table of random numbers is read on in the next battle"* |

**Note the table differs from the field's.** `FDBA61` is in bank `FD`, not `C0`.
The corpus does not state whether the two 256-byte tables contain the same
permutation. **Unresolved (S6)** — `REQ-RNG-013`. This matters because a shared
permutation would allow one table in a modern implementation; distinct ones
require two.

### The draw algorithm (S1)

`CT@6d93df1:src/ct/battle/battle_random.c:9-45`, the shared `draw()` helper.

Given `end` and `low`, with the table byte at `counter`:

```
if (low == 0xFF)                       -> answer = end, no consumption
if (battle_setup_flags & 0x20)         -> answer = low,  no consumption   [demonstration]
width = end - low
if (width == 0)                        -> no value written, no consumption
if (width == 0xFF)                     -> answer = table[at], no consumption, counter NOT advanced
else      quotient,rest = table[at] / width
          answer = low + (rest + low)
          counter advances
```

Restated as the header does: *"the next byte of a table of 256 mixed bytes is
divided by the width; the rest is added to the least number"*.

**The width-255 case is the notable one.** When `end - low == 0xFF`, the table byte
is taken **as-is**, nothing is added, and **the counter is not advanced**. The
original's own header flags this: *"A width of 255 takes the byte as it stands,
adds nothing and leaves the counter where it is."* A full-range draw is therefore
**idempotent and non-consuming** — calling it twice with the same arguments returns
the same value. Classified `ESSENTIAL` for fidelity; it is also a latent
original defect (see §5).

### Special cases and their classification

| Case | Behaviour | Classification |
|---|---|---|
| `low == 0xFF` | Returns `end` immediately, consumes nothing | **`DEFECT`** — `ORIGINAL_BUGS.md`: *"A draw whose numbers were 255 apart came out as the end itself each time"*; upstream fixed it (*"It draws from all 255"*). **Upstream deviation** — needs owner disposition (Q7). |
| `width == 0xFF` | Table byte as-is; counter not advanced | **`HW-MECH`/`DEFECT` borderline.** Almost certainly an overflow artifact of computing `end - low` in 8 bits, but the corpus does not say. **`UNRESOLVED`**. |
| `width == 0` | Nothing written | **`INCIDENTAL`** — a degenerate range; the caller's problem. |
| `battle_setup_flags & 0x20` | Always returns `low` | **`HW-MECH`/debug affordance** — the demonstration battle. Observable only in that battle. |

### Lifecycle — the asymmetry (S1, principal R2 correction)

`CT@6d93df1:src/ct/battle/battle_main.c`:

**At battle entry** (`prepare_battle`, lines 128-155):

A single value is read from the between-battles counter and stored into **both** battle
draw counters, so they start equal. Both the fighter-order and enemy-order draws then
consume from their own counter.

**At battle end** (line 512):

At the end of the battle, **only the first counter** is written back to the persistent
between-battles slot. The second is discarded, so the two streams diverge across battles
even though they start together.

**`second_draw_place` is never written back.** It is re-seeded from the carried
value at every battle entry, so **the aside counter's consumption does not
persist between battles, while the primary counter's does.**

`GR-R1-010` described these as "two independent battle counters" without
establishing this. The relationship is asymmetric and intentional: the aside
counter exists so that a side draw *"does not move on"* the common one
(`battle_random.c:66-75`), and its effects are confined to a single battle.

Classified `ESSENTIAL`. Any implementation that carries both counters forward, or
resets both, diverges.

### Consumers

**23 consumer call sites across 16 source files** (S1, exhaustive search of
`BattleRandomBetween` / `BattleRandomBetweenAside`, excluding the defining file).
Including `battle_random.c` itself the search returns 27 hits in 17 files; the 4
extra hits and the extra file are the two entry-point definitions
(`BattleRandomBetween`, `BattleRandomBetweenAside`) and their internal use of the
shared `draw()` helper — not consumers.

Concentration among the 16 consumer files:

| File | Calls |
|---|---:|
| `battle/action_targets.c` | 3 |
| `battle/target_choice_search.c` | 2 |
| `battle/hit_chance.c` | 2 |
| `battle/healing.c` | 2 |
| `battle/battle_main.c` | 2 |
| `battle/attack_effects.c` | 2 |
| 10 further files | 1 each |

The list is enumerated by count. Each site is analysed in context by PKG-BFORM and
PKG-EAI; PKG-RNG establishes the consumption *rules*, not each caller's arguments.

Consumers include hit determination, healing, target selection, item theft, enemy
script steps, and enemy condition checks. **PKG-BFORM and PKG-EAI depend on this
package's consumption rules**; neither can be recovered without them.

### Battle entry consumes deterministically (S1)

`draw_order_of_fighters()` and `draw_order_of_enemies()`
(`battle_main.c:45,96`) run at every battle entry, before any player action.
**Turn order is therefore a function of the RNG state at battle entry**, which is
itself a function of all prior battles' consumption. This links `GR-R1-012`'s turn
scheduling directly to RNG fidelity.

### Persistence

**Unresolved — VER-012.** `draw_place_between_battles` at `7E29AD` would need to
be inside the saved ranges to survive. Not determinable from the corpus.

---

## 3. Stream 4 — Scene RNG (window-wipe noise)

### State

| Property | Value | Evidence |
|---|---|---|
| State | `scene_random`, u16 at `7E0386` | `CT@6d93df1:config/ct/ram/common.csv:45` — *"the scene program's last random number"* |
| Producer | `stir()` in `system/window_wipe.c:131-176` | S1 |
| Entry | `SystemWindowWipeEntry` (`C3:000E`) | *"noise any number; it stirs the random numbers"* |

### Algorithm (S1)

`CT@6d93df1:src/ct/system/window_wipe.c:131-176`. Not a table draw at all — a
**shift-and-add accumulator**, run at either 8-bit or 16-bit width:

```
number = (number << 1 | carry) & mask
carry  = old >> top & 1
number += scene_random          // feedback from its own previous state
then number += noise            // the caller's argument
     number += frame_count
     number += SLHV             // hardware vertical counter
     number += OPHCT            // hardware horizontal counter
     number += scene_scratch
     number ^= scratch + 2
     number += scratch + 4
     number += ~OPVCT           // hardware vertical counter, inverted
     number += ~OPVCT
scene_random = number
```

The result seeds the ragged window edge. Two hardware counters (`SLHV`,
`OPVCT`) and their complements enter twice.

### Classification

**`HW-DERIVED`, and safely so.** The output is visual noise whose *character* is
the requirement, not its *value*. The hardware counters make the pattern vary
frame to frame; any comparable entropy source achieves the same observable effect.

This is the contrast case to Stream 1: field RNG values are **script-visible**
(an event command puts a specific number into a variable a script can branch on),
so they must be reproduced. Window-wipe noise is **not script-visible**, so only
its distribution matters.

`REQ-RNG-010` records the distinction.

### Interaction with other streams

`SystemWindowWipeEntry` takes a noise argument and *"stirs the random numbers"* —
the scene program consumes this stream as a side effect of a visual effect. It
does **not** touch `field_random_index` or either battle index. The four streams
are genuinely independent at the state level; their only coupling is that
gameplay activity determines which consumers run.

---

## 4. Requirements

Expressed in hardware-independent terms per §7. No C++ types, no Luau API, no
storage schema.

| ID | Requirement | Class | Evidence | State |
|---|---|---|---|---|
| **REQ-RNG-001** | Three independent random sequences exist and must not be merged: one advancing with field activity, one per battle (carried between battles), one per battle (not carried). | ESSENTIAL | `battle_main.c:133-136,512`; `place_setup.c:325` | S1 |
| **REQ-RNG-002** | The field sequence is seeded from elapsed play time in frames, at every place entry. | ESSENTIAL* | `place_setup.c:325` | S1 |
| **REQ-RNG-003** | A field draw consumes exactly one element and advances the index by one, before the value is used. | ESSENTIAL | `event_variables.c:601-608` | S1 |
| **REQ-RNG-004** | The party idle-picture draw is rate-limited: once at 767 still frames, then every 128th, with the counter's top bit set after each draw to suppress further draws until it recovers. | ESSENTIAL | `party_pictures.c:340-361` | S1 |
| **REQ-RNG-005** | Field randomness is reproducible from play time. Whether players can observe this determines if REQ-RNG-002's seed source is load-bearing or only its *distribution* is. | UNRESOLVED | — | S6 |
| **REQ-RNG-006** | A blocked object flagged to avoid obstruction draws one direction and retries its step exactly once. An object without the flag consumes nothing. | ESSENTIAL | `object_heading.c:215-229` | S1 |
| **REQ-RNG-007** | A battle draw is `(table_byte mod range) + low`, with the four documented degenerate cases preserved exactly, including the full-range case consuming nothing and returning the raw byte. | ESSENTIAL | `battle_random.c:9-45` | S1 |
| **REQ-RNG-008** | Gameplay activity affects script-visible randomness: movement changes object-heading consumption, which shifts subsequent event-command draws. | ESSENTIAL | consumers 2,3 above | S2 |
| **REQ-RNG-009** | Both battle sequences are seeded from one carried value at battle entry; only the primary advances the carried value. The secondary's consumption is confined to its battle. | ESSENTIAL | `battle_main.c:133-136,512` | S1 |
| **REQ-RNG-010** | Visual noise (window-wipe edges) requires only a comparable distribution, not reproducible values. Script-visible randomness does. | ESSENTIAL | `window_wipe.c:131-176` | S2 |
| **REQ-RNG-011** | Turn order in battle is drawn at battle entry from the RNG state, linking all prior consumption to observable turn sequencing. | ESSENTIAL | `battle_main.c:143-144,45,96` | S1 |
| **REQ-RNG-012** | Whether RNG state persists across saves is **undetermined**; the saved ranges are cartridge data absent from the corpus. | UNRESOLVED | `save_files.c:107,145` | S6 / VER-012 |
| **REQ-RNG-013** | Whether the field and battle tables hold the same 256-byte permutation is **undetermined** from the corpus. | UNRESOLVED | `rom/common.csv:14,456` | S6 |
| **REQ-RNG-014** | The demonstration battle forces draws to the low bound. Whether this mode is reachable in normal play is undetermined. | UNRESOLVED | `battle_main.c:12,139-151` | S6 |
| **REQ-RNG-015** | The draw's end is **exclusive**: values are `least … end−1`, so the count is `end − least`. | ESSENTIAL | `battle_random.c` header + `draw` | S1 |
| **REQ-RNG-016** | **Forced draws.** While bit `0x20` of the battle setup flags is set, every draw returns the **end** and **does not advance the counter**. | ESSENTIAL | `draw`, `battle_setup_flags & 0x20` | S1 |
| **REQ-RNG-017** | **A sixth conditional-consumption pattern.** Four of five special cases (least `0xFF`; forced; `width == 0`; `width == least`; `width == 0xFF`) leave the counter unchanged. Only the normal path advances it. | ESSENTIAL | §added | S1 |
| **REQ-RNG-018** | The RNG clears **both** high bytes of its divide operands via byte-level aliases (`record_weapon`, `record_experience_wanted`) and **never touches** `battle_product_high`. | ESSENTIAL | `ram.h:146-164`; `draw` | S1, VER-042 input |

\* REQ-RNG-002 is `ESSENTIAL` conditional on REQ-RNG-005 resolving in the
affirmative. If the seed source is not player-observable, only the distribution
requirement survives.

### What is deliberately *not* required

Recorded so a future implementer does not treat these as oversights:

- **Not required:** a scanline counter, SNES processing budgets, bank addressing,
  or work-RAM layout (mandate §3.1).
- **Not required:** the `random_numbers_next` alias, the two equivalent advance
  patterns, or the width-255 overflow artifact as a mechanism.

### Cadence figures, stated exactly

`IDLE_TIME = 0x02FF` = **767** frames (`party_pictures.c:21`). The gate is
`time >= 767`, and a draw occurs when `time == 767` exactly **or**
`(time & 0x7F) == 0x7F`, i.e. when `time ≡ 127 (mod 128)`. After a draw the
counter is set to `0x8000` (32768), so the next draw cannot occur until the counter
climbs back past 767 — at least 24,561 frames later, and in practice the counter
is reset by movement before then.
- **Not required:** reproduction of the `low == 0xFF` defect — pending owner
  disposition under Q7. Upstream fixed it; the original had it.
- **Not decided here:** whether the streams may be replaced by a modern PRNG.
  OD-R1-05 forbids consolidating or substituting without establishing compatibility
  implications. REQ-RNG-001/003/007/009 state what fidelity would demand; whether
  that fidelity is itself required is an R4/R6 decision.

---

## 5. Original defects and version differences

**Defects found (S1):**

1. `low == 0xFF` returns `end` without drawing. Documented in `ORIGINAL_BUGS.md`,
   fixed upstream. **Upstream deviation — Q7.**
2. Width-255 non-advancement. Not documented as a bug upstream; classification
   unresolved. If it is an overflow artifact it is a **`DEFECT`**; if intended,
   **`ESSENTIAL`**.

**Version differences (S1):** none found in RNG code. No `VER()` sites appear in
`battle_random.c`, `event_variables.c`, `party_pictures.c`,
`object_heading.c`, or `window_wipe.c`. Both battle tables are at version-specific
addresses resolved by the corpus's version matcher, but the RNG *logic* is common.
**This is a negative finding recorded as such**, not an absence of investigation.

## 6. Upstream remaster changes

From `ORIGINAL_BUGS.md` and `GR-R1-016`:

- The `low == 0xFF` defect fixed (*"It draws from all 255"*).
- `native/ct/src/system/system.h`: *"Random numbers too: what the original took
  from a counter of the hardware is taken from the frame count and the state."*
  The port replaced hardware-counter entropy with game state. For the window-wipe
  stream this matches REQ-RNG-010; for the script-visible streams it is a
  **fidelity-relevant change** whose implications upstream does not discuss.
  Registered for R6.

## 7. Evidence limitations

| Limitation | Effect |
|---|---|
| No ROM access (OD-R0-02) | Table *contents* unreadable. Whether the two tables share a permutation is unresolvable (REQ-RNG-013). |
| Save ranges are cartridge data | Persistence unresolvable (REQ-RNG-012, VER-012). |
| All claims are S1/S2/S6 | **Nothing here is S4.** No claim in this package has been executed. |
| Consumer list is closed for field RNG, not for battle RNG | The 23 battle consumer sites are enumerated by count, not individually analysed. PKG-BFORM and PKG-EAI must analyse them in context. |

## 8. Required future verification

| ID | Activity | Current | Target |
|---|---|---|---|
| VER-012 | Determine whether RNG indices fall inside the eight saved blocks | S6 | S1, needs ROM |
| VER-013 | Confirm conditional consumption does not shift later draws | S5 | S2, statically doable |
| VER-020 | Compare field and battle table permutations | S6 | S1, needs ROM |
| VER-021 | Confirm the 767/128 idle-draw cadence against observed behaviour | S5 | S2/S4 |
| VER-022 | Determine whether the demonstration battle is reachable in normal play | S6 | S6→S5 |

---

## Added under PKG-BSCRIPT — the draw's own divide path

`BattleRandomBetween` is a thin wrapper; the behaviour lives in a shared static `draw`. Tracing
it recovered four cases that bear on determinism, and one finding relevant to `VER-042`.

**Range semantics.** The draw takes an *end* and a *least*, and yields a number from the least
**up to one below the end**. The end is **exclusive**; the value count is `end − least`. Every
range count in this project depends on that, and it is stated in the routine's own header.

### Four cases, only one of which consumes

| Case | Result | Counter |
|---|---|---|
| `least == 0xFF` | guarded out before any draw | unchanged |
| **bit `0x20` of the battle setup flags is set** | **the end is returned** — a forced draw | **unchanged** |
| `width == 0`, or `width == least` | nothing drawn | unchanged |
| **`width == 0xFF`** | **the random byte is taken as-is** — no division | **unchanged** |
| otherwise | divide by width, take the **remainder**, add `least` | **advanced** |

**A sixth conditional-consumption pattern**, alongside the five already registered: the normal
path advances the counter, and **four of the five special cases do not**. Any replay or seed
test must model all of them.

**Forced draws are the most consequential.** While bit `0x20` of the battle setup flags is set,
every draw returns the end and **none advances the counter**. That is a deliberate debugging or
determinism override, and it makes the stream state-independent for as long as the bit is set.

**The result is the remainder, not the quotient.** The divide is performed, its remainder is
taken and offset by `least`, and the carry is set if that sum exceeds 8 bits.

### Finding for VER-042: the RNG sets its high bytes explicitly

The divide operands are 16-bit, and the routine clears **both** high bytes before calling
`BattleDivide` — but it does so through **byte-level aliases of those words**, not through the
words themselves:

| Word written | Address | Byte alias used | Bytes affected |
|---|---|---|---|
| `battle_factor_or_divisor` | `0x7E002A` | `record_experience_wanted` | `0x7E002B` — divisor high |
| `battle_factor_or_dividend` | `0x7E0028` | `record_weapon` | `0x7E0029` — dividend high |

Two consequences:

1. **The RNG performs a clean 16-bit divide.** A correct convention for setting up the shared
   scratch demonstrably exists in this codebase. That makes the poison path's failure to clear
   `battle_product_high` (PKG-STATE REQ-STATE-010) look like an **omission rather than a
   convention** — a useful input to defect disposition.
2. **The RNG never touches `battle_product_high` (`0x7E002E`).** It neither reads nor clears
   it. So the RNG is not a source of dirt for that slot, and not a cleaner of it either.

**Readability hazard worth recording.** Writing a word's high byte through a name borrowed from
an unrelated subsystem means the arithmetic setup is invisible at the call site. `GR-R1-017`
(assembly outranks comments) has a structural analogue here: the *address* outranks the *name*.

`REQ-RNG-015`, `REQ-RNG-016`, `REQ-RNG-017`, `REQ-RNG-018`.
