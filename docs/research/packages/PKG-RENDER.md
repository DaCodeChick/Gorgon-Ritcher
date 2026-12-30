# PKG-RENDER — Scripted Presentation (part 1)

| Field | Value |
|---|---|
| Package | PKG-RENDER |
| R1 matrix rows | **14, 15, 16** |
| Status | **Command space recovered; composition descoped by OD-R2-06** |
| Corpus | `CT@f7e8a6a` |
| Requirements | `REQ-RENDER-001` … `REQ-RENDER-016` |
| Scope authority | **OD-R2-06** |

Sources: `CT@6d93df1:src/ct/btlgfx/screen_script.c`, `screen_script_*.c`, `script_parts.c`,
`include/routines.h:207`, `include/ram.h:1741`.

**Provenance note.** Behaviour is stated in prose and arithmetic; no source is reproduced (OD-R0-04).

## Scope, per OD-R2-06

This package is split **by kind, not by layer**.

| In scope — recovered here | Out of scope — `HW-MECH` |
|---|---|
| The screen-script interpreter and its command space | PPU register behaviour |
| Step structure, timing, control flow | VRAM / CGRAM layout |
| What each opcode *requests* | OAM composition, DMA/HDMA |
| | Tile/sprite composition mechanics |

The dividing line is **content versus machine**. An opcode that requests a mosaic effect is
content — its existence, operands and sequencing are recovered. **What the console does with
the request is not.**

## Summary

The battle-screen effect is driven by **two interleaved scripts**, each stepping through a byte
stream in which **computation and presentation alternate**. The byte itself decides which.

**120 opcode handlers** are recoverable across a **~128-entry** dispatch space. The dispatch
table itself is **not reconstructed** — see §6.

---

## 1. The byte decides what it is

Every byte read from a script is classified in one of four ways, tested **in this order**:

| Test | Meaning | Effect |
|---|---|---|
| `== 0x7F` (`SHOW_NOTHING`) | — | advance one byte, **end the step** |
| `< 0x80` | **tile map data** | compute a map address, mark it ready, **end the step** |
| `== 0xFF` (`END_OF_SCRIPT`) | — | clear the running flag, **end the script** |
| otherwise (≥ `0x80`) | **opcode** | dispatch to a handler, **continue the step** |

**The consequence is the important part:** a script is not a list of commands followed by a
display. **Opcodes run until a map byte arrives, then that map is shown and the step ends.**
Computation and presentation are interleaved in one stream, and the map byte is the boundary.

`REQ-RENDER-001`, `REQ-RENDER-002`.

### Ordering matters

`SHOW_NOTHING` (`0x7F`) is **below** `0x80`, so it must be tested *before* the tile-map test or
it would be mistaken for map index `0x7F`. The code tests it first. **A port that reordered the
tests would change behaviour.**

`REQ-RENDER-003`.

## 2. Opcodes carry a second flag in their top bit

An opcode's index is its **low seven bits, doubled** — a word-indexed table. But bit 7 is
**also passed to the handler separately**, as a flag distinct from the index.

So bit 7 is doing **two jobs at once**: it separates opcodes from tile-map data, *and* it
modifies the handler's behaviour. **A port that used bit 7 only as a range test would lose the
second meaning.**

`REQ-RENDER-004`.

## 3. The command space — 120 handlers

Grouped by what they request:

| Category | Count | Examples |
|---|---:|---|
| **Drawing primitives** | **44** | cone, beams, lines, circles (grow, shrink, style, move), square windows |
| **Layer and screen effects** | **39** | mosaic size, background modes, layer mixing, bob, shake, wander, pin, roll |
| **Control flow and waiting** | **16** | jumps, counted loops, calls, returns |
| **Colour** | **14** | copy a colour, palette operations |
| **Variables and memory** | **4** | set a byte, count up, add, count the last |
| **Tiles and timing** | **3** | map placement, step speed |
| **Total** | **120** | |

`REQ-RENDER-005`.

**The layer-effect group is the largest after drawing**, and it is where OD-R2-06's line falls
sharply: the *opcodes* are content and are recovered; the *PPU features they drive* (mosaic,
background modes, layer mixing) are `HW-MECH` and are not.

`REQ-RENDER-006`.

## 4. Waiting opcodes make the script responsive

Four of the control-flow opcodes are **waits**, not jumps:

| Waits until |
|---|
| a special-effects signal arrives |
| requested graphics have finished loading |
| a circle has grown or shrunk to its end |
| one of the last four colour changes finishes |
| a shared variable is no longer zero |

**This is what makes an effect sequenced rather than scheduled.** The script does not know how
long an animation will take; it asks. A port that precomputed timings would lose the coupling.

`REQ-RENDER-007`.

## 5. Variables are also geometry

`script_variables` is a **141-byte** array at `0x7E5D80`. The opcode descriptions consistently
say "one of the **16** variables".

**The first sixteen serve double duty as the effect's points.** An opcode that "pins the layer to
one of the points of the action" is reading the same storage that "count up" writes.

**This aliasing is load-bearing.** Variable 3 is not only a counter; it is a screen position.
A port that separated counters from coordinates would break every point-based opcode.

Jumps also read these variables **by nibble**: one opcode jumps on the **upper four bits**, a
different one on the **lower four bits**. A single byte thus selects among sixteen branches twice
over.

`REQ-RENDER-008`, `REQ-RENDER-009`.

## 6. The dispatch table is not reconstructed

`BattleGfxScreenOpcode` is **declared** in `routines.h:207` but has **no definition** anywhere in
`src/ct/`. The table it would index is absent.

**This mirrors PKG-BSCRIPT**, where R1's two dispatch tables also had no C counterpart. It looks
like a systematic gap in the reconstruction rather than an accident: **the interpreters' dispatch
tables are the parts of these systems the reconstruction does not cover.**

**What is recoverable is the handlers and the dispatch rule**, not the table binding opcodes to
them. **Which opcode number means which handler is therefore unknown.**

`REQ-RENDER-010`.

## 7. Two scripts, and a step budget

A full-screen effect runs **two** scripts. Each has its own:

- pointer, bank, record, frame offset, and running flag;
- **step speed** — how many frames a step lasts, settable at run time by an opcode.

Each frame, the runner gives each script **whose time has come** its step. So the two scripts
advance **independently**, gated by their own counters.

`REQ-RENDER-011`, `REQ-RENDER-012`.

## 8. Tile map addressing is `HW-MECH`

The map byte is combined with the record's frame offset to form an address, shifted and biased
into video memory, with the high byte carried in from the caller.

**Recorded and not recovered**, per OD-R2-06. Noted here only because it is the *boundary* of the
recovered region: the map byte is content, the address it becomes is machine.

`REQ-RENDER-013`.

## 9. Requirements

| ID | Requirement | Class | Evidence | State |
|---|---|---|---|---|
| **REQ-RENDER-001** | Script bytes are classified four ways, tested in a fixed order: `0x7F`, `< 0x80`, `0xFF`, else opcode. | ESSENTIAL | `screen_script.c:97-127` | S1 |
| **REQ-RENDER-002** | **Computation and presentation are interleaved in one stream**; a map byte ends the step and displays. | ESSENTIAL | §1 | S1 |
| **REQ-RENDER-003** | `SHOW_NOTHING` (`0x7F`) must be tested before the `< 0x80` map test. | ESSENTIAL | `screen_script.c:18` | S1 |
| **REQ-RENDER-004** | Bit 7 both separates opcodes from map data **and** is passed to the handler as a flag. | ESSENTIAL | `screen_script.c:145` | S1 |
| **REQ-RENDER-005** | **120 opcode handlers**, in six categories. | ESSENTIAL | §3 | S1 |
| **REQ-RENDER-006** | Layer effects (39) are content as opcodes; the PPU features they drive are `HW-MECH`. | ESSENTIAL (OD-R2-06) | §3 | S1 |
| **REQ-RENDER-007** | **Waiting opcodes** make effects responsive rather than scheduled. | ESSENTIAL | §4 | S1 |
| **REQ-RENDER-008** | **The first sixteen variables are also the effect's points** — counters and coordinates share storage. | ESSENTIAL | `ram.h:1741`; §5 | S1 |
| **REQ-RENDER-009** | Jumps select on the **upper** and **lower nibble** of a variable, separately. | ESSENTIAL | §3 | S1 |
| **REQ-RENDER-010** | The dispatch **table** is unreconstructed; opcode numbers are unbound. | ESSENTIAL (gap) | `routines.h:207` | S1 |
| **REQ-RENDER-011** | Two scripts run per effect, each with independent state. | ESSENTIAL | `screen_script.c:29-49` | S1 |
| **REQ-RENDER-012** | Step duration is a **settable frame budget**; scripts advance only when their time comes. | ESSENTIAL | `screen_script.c:49-89` | S1 |
| **REQ-RENDER-013** | Tile-map address formation is `HW-MECH`, not recovered. | HW-MECH (OD-R2-06) | `screen_script.c:105-110` | S1 |
| **REQ-RENDER-014** | Nothing executed; composition, OAM and PPU paths not examined. | LIMITATION | §9 | — |
| **REQ-RENDER-015** | The battle graphics layer contains **two** interpreters — screen (`0x7E0040`, 120 opcodes) and animation (`0x7E00E6`, 71 commands) — with disjoint pointer use. | ESSENTIAL | §11 | S1 |
| **REQ-RENDER-016** | The screen script **orchestrates**; the animation script **executes**, started and awaited by screen-script opcodes. | ESSENTIAL | §11 | S1 |

## 10. Limitations

| Limitation | Effect |
|---|---|
| Nothing executed | All S1. |
| **Opcode numbers unbound** | Handlers and their meanings are known; which byte selects which is not. |
| Composition descoped | Per OD-R2-06, not a gap. |
| 8 of ~128 table entries | Unaccounted for; the table is absent so this cannot be checked. |
| `script_parts.c` not read | 13 routines; part structure assumed parallel to the battle script's. |
| Animation script's 71 commands | Named as a distinct interpreter (§11); **not individually enumerated**. |
| `look_script_pointer` | **Write-only in both reconstructions**; untraceable, not unexamined. |

## 11. There are two interpreters here, not one — and one more

The "three interpreters" model carried in `PKG-TIMING` and `PKG-EVENT` **is incomplete**. The
battle graphics layer alone contains **two** distinct interpreters, each with its own pointer,
record layout and command vocabulary.

| Interpreter | Pointer | Command vocabulary | Count |
|---|---|---|---:|
| **Screen script** | `0x7E0040` | *"Screen script opcode:"* | **120** |
| **Animation script** | `0x7E00E6` | *"The script's command that…"* | **71** |

**Verified separate, not one system described two ways.** Every one of the 120 screen-script
handlers reads `screen_script_pointer` and **none** reads `anim_script_pointer`; the 71
animation-script commands do the reverse, spread across 17 files. A single interpreter would not
split its handlers across two disjoint pointer sets.

**How they relate.** The screen script is the **orchestrator**: it has opcodes that *start*
animations, and waiting opcodes that block until an animation finishes. The animation script is
the **subordinate executor**, running per-part with its own saved return addresses.

So the running model is **orchestration over execution**, not a flat set of peer interpreters.

**A third pointer exists** — `look_script_pointer` (`0x7E9878`). **It is write-only in both
reconstructions**: the C writes it once, the assembly in five places, and **neither contains a
reader**. Its purpose is therefore not unexamined but **untraceable within the corpus**. See
`R2-semantic-recovery.md` §1A.

`REQ-RENDER-015`, `REQ-RENDER-016`.

**Correction to the package's own earlier wording.** The limitations table said the animation
interpreter was "indicated" and unaccounted for. It is now accounted for, and the claim has been
moved from a limitation to a finding.