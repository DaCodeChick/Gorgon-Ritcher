# R2 — Hardware-Independent Semantic Recovery

| Field | Value |
|---|---|
| Phase | R2 — Hardware-independent semantic recovery |
| Status | **In progress** |
| Reference corpus | `CT@6d93df1` (tag `v1.3`) — unchanged, read-only |
| Governing decisions | OD-R0-01…05, OD-R1-01…07 |
| Objective | A comprehensive behavioural specification of the original game, without adopting its hardware architecture |

## 1. Purpose and method

R2 recovers *what the game does*, not *how the machine did it*. Every subsystem is
investigated for its observable responsibilities, and every mechanism is classified
against the seven behavioural categories in mandate §5 before any requirement is
written.

Method constraints, from the owner's R2 brief and prior dispositions:

- **No ROM acquisition, and neither corpus may be built or run** (OD-R0-02, OD-R0-03).
  Verification uses independently authored harnesses under `verification/`, bounded in
  execution and validated against reference calculations. Per `OD-R0-03A` these can reach
  **S4 for the primitives they exercise** — class E2 — but an S4 result does not propagate
  beyond what was executed.
- **Six evidence states** (OD-R1-07), applied per claim in
  [VERIFICATION-REGISTER.md](VERIFICATION-REGISTER.md). S2 is never reported as S4.
- **No de-aliasing assumed** anywhere until usage is investigated (OD-R1-02).
- **Interpreters are not merged** analytically (OD-R1-04).
- **RNG streams are not consolidated** (OD-R1-05).
- **No native architecture, content format, or Luau strategy is selected here**
  (§10 restrictions). Requirements are expressed in hardware-independent terms.

### Classification categories (mandate §5)

`ESSENTIAL` essential semantics · `HW-MECH` hardware mechanism · `HW-DERIVED`
hardware-derived semantics · `INCIDENTAL` incidental limitation · `DEFECT`
original defect · `UPSTREAM-DEV` upstream deviation · `UNRESOLVED` unresolved.

These are research findings, not authorisation to change behaviour.

## 1A. The interpreter model, reconciled

Earlier packages described **three** interpreters. That count is **wrong**. Measured across the
corpus there are **five**, each with its own state, its own command space and its own file group.

| # | Interpreter | State | Command space | Package |
|---|---|---|---|---|
| 1 | **Field event** | queue + levels + budget | not a byte command space | `PKG-EVENT` |
| 2 | **Object / scene script** | 16 work words per object | **16** commands, `$F0`–`$FF` | `PKG-TIMING`, R1 row 5 |
| 3 | **Battle script** | prepared-action slot per enemy | **23** actions, `0x00`–`0x16` | `PKG-BSCRIPT` |
| 4 | **Screen script** | pointer `0x7E0040`, 2 records | **120** opcodes | `PKG-RENDER` |
| 5 | **Animation script** | pointer `0x7E00E6` | **71** commands | `PKG-RENDER` |

**Verified distinct, not one system described five ways.** Interpreters 4 and 5 were checked
specifically: all 120 screen-script handlers read `screen_script_pointer` and none reads
`anim_script_pointer`; the animation commands do the reverse across 17 files. Interpreters 2 and 3
each have a dedicated routine group with no shared pointer.

**Notable structural differences.**

- Interpreter **2** occupies exactly the **top sixteenth** of the byte range — `$F0`–`$FF`,
  sixteen commands, no gaps. The most compact space of the five.
- Interpreter **4** interleaves computation and presentation in one byte stream; the byte itself
  decides whether it is an opcode or tile-map data.
- Interpreter **3** separates **preparation from execution**, which is why one of its actions can
  defer a decision to a preparation phase.

### Relationship to R1

`GR-R1-009` describes **two** script interpreters with different execution models. **That finding
stands and is not amended** — R1 is closed, and only provenance amendment was authorized. It is
recorded here as **narrower in scope, not incorrect**: it compared the field and scene interpreters
without claiming to enumerate all of them.

The correction is to the **working model carried forward in R2**, not to R1's finding.

### `look_script_pointer` — resolved as far as the corpus permits

Raised in `PKG-RENDER` §11 as an unexamined third pointer. It is now characterized:

**It is write-only in both reconstructions.** `src/ct/btlgfx/action_start.c` writes it once; the
assembly writes it in five places. **Neither contains a reader.**

So the question is not *unexamined* but **untraceable within the corpus** — there is no consumer
to follow. What it is *for* cannot be established without code the reconstruction does not have.

**A secondary discrepancy is recorded:** one write in the C, five in the assembly. Under `GR-R1-017`
the assembly is the wider evidence, and the C reconstruction is incomplete relative to it. This is
another instance of the pattern noted in `PKG-BSCRIPT` and `PKG-RENDER`: **the reconstruction's
gaps are systematic, not random.**

`REQ-RENDER-015`, `REQ-RENDER-016`, and the reconciliation above.

## 2. Reconciliation of the owner's priority list (OD-R1-06)

The owner named nine priority categories and required them reconciled against the
R1 coverage matrix. **The two do not line up one-to-one**, and the discrepancies
are material.

### R1 matrix, `C` tier (identified only) — 9 rows

| R1 # | Subsystem |
|---|---|
| 8 | Battle scripts (actions/effects) |
| 15 | Rendering: battle picture |
| 17 | Palettes and colour effects |
| 18 | Map scrolling |
| 23 | Save games |
| 24 | Party / progression / stats |
| 25 | Items, equipment, techs |
| 26 | Enemy AI and scripts |
| 27 | Cinematics / scenes (title, race, endings) |

### The owner's nine, mapped to the matrix

| Owner's category | R1 matrix row | R1 depth | Reconciliation note |
|---|---|---|---|
| Battle formulas | **6** (Battle logic) | **B**, not C | **Discrepancy.** R1 filed battle logic as `B` — inventoried, 447 routines. R1 never isolated "formulas" as a subsystem. The owner is naming a *subdivision* inside row 6, not a row that was `C`. |
| Battle scripts | 8 | C | Agrees. |
| Enemy AI | 26 | C | Agrees. |
| Items | **25** | C | R1 merged items, equipment and techs into one row. The owner splits them. |
| Techs | **25** | C | As above — one row, two owner categories. |
| Saves | **23** (Save games) | C | Agrees, but R1 row 10 (menus/shops/saves) also touches saving; ownership must be settled. |
| Cinematics | 27 | C | Agrees. |
| Palettes | 17 | C | Agrees. |
| Scrolling | 18 | C | Agrees. |

### Findings from the reconciliation

**R2-REC-1 — "Battle formulas" is a subdivision R1 did not identify.** R1's row 6
(Battle logic) is `B`-tier and spans 447 routines including turn order, timers,
damage, healing, states, items and experience. The owner's term isolates the
*numerical calculation* content. R1's `GR-R1-012` examined only turn scheduling.
The damage/tech/healing formulas were explicitly not examined. **This is a real
gap in R1's matrix, not a naming difference**: a formula subsystem was never
broken out, so its depth was never separately stated. It is created here as a
distinct package and the matrix is corrected.

**R2-REC-2 — Items and techs are one R1 row, two owner categories.** R1 row 25
merged them. They have different data shapes (items are inventory records; techs
are learned abilities with costs and levels) and different call sites
(`tbl_C1DA31 BattleTechCostOf` is tech-specific). Split into two packages.

**R2-REC-3 — Two R1 `C` rows are not in the owner's list.** Row **15** (rendering:
battle picture) and row **24** (party / progression / stats) were `C` in R1 but
are absent from the owner's nine. Both remain in scope per OD-R1-06 ("all 30
identified subsystems remain within project scope") and are scheduled here. Row 24
in particular is closely coupled to battle formulas (experience, level, stat
growth) and cannot be deferred behind it.

**R2-REC-4 — "Saves" spans two R1 rows.** Row 23 (save games, `C`) and row 10
(menus/shops/saves, `B`). Save routines live in `src/ct/menu/save_files.c`, i.e.
physically in the menu area — an instance of `GR-R1-004`'s finding that areas are
filing conventions. R2 treats saving as one package regardless of filing.

**R2-REC-5 — Additional subdivisions found during R2 planning.** Recorded as
discovered, per the owner's instruction to investigate additional subdivisions:

- **Version differences** (R1 row 29, `B`) are cross-cutting, not a package. Every
  package carries a version-difference section per §4 item 15, since differences
  are per-subsystem rather than global.
- **Campaign progression and endings** is not an R1 row at all. Evidence found
  during R2 planning: `saved_rounds` and `rounds_finished`
  (`config/ct/ram/menu.csv:3,307`) track completed games; `MenuSaveReadNewGame`
  (`FF:FAED`) carries bag, characters and taught magic into a new game;
  `native/ct/tools/convert/last_battle_eras.py` and `last_battle_sides.py` exist as
  converters. **This is a new subsystem, registered as R1 matrix row 31.**

## 3. Research packages

Ordered by priority (owner's nine first) with prerequisite dependencies accounted
for. Where ordering departs from coverage priority, the reason is stated.

| PKG | Package | R1 row(s) | Depth now | Priority basis | Prerequisites |
|---|---|---|---|---|---|
| **PKG-RNG** | Random number generation | 19 | A→semantic | OD-R1-05 mandate; cross-cutting | — |
| **PKG-TIMING** | Scanline budgets, scheduling, waits | 20 | A→semantic | OD-R1-03 mandate (Q11) | PKG-RNG (draw order affects waits) |
| **PKG-EVENT** | Field event interpreter | 4 | A→semantic | OD-R1-04 mandate | PKG-TIMING (throughput gate) |
| **PKG-BSCRIPT** | Battle scripts (3rd interpreter) | 8 | **C** | Owner priority; OD-R1-04 | PKG-EVENT (contrast model) |
| **PKG-BFORM** | Battle formulas | 6 (subdivision) | **B→new** | Owner priority; R2-REC-1 | PKG-RNG, PKG-BSCRIPT |
| **PKG-ITEMS** | Items and inventory | 25 (split) | **C** | Owner priority; R2-REC-2 | PKG-BFORM |
| **PKG-TECHS** | Techs, dual/triple techs | 25 (split) | **C** | Owner priority; R2-REC-2 | PKG-BFORM |
| **PKG-EAI** | Enemy AI and scripts | 26 | **C** | Owner priority | PKG-BSCRIPT, PKG-RNG |
| **PKG-SAVE** | Saves and persistence | 23 (+10) | **C** | Owner priority | PKG-RNG (state), PKG-PROG |
| **PKG-CINEMA** | Cinematics and scenes | 27 | **C** | Owner priority | PKG-TIMING, PKG-RENDER |
| **PKG-PALETTE** | Palettes and colour effects | 17 | **C** | Owner priority | PKG-RENDER |
| **PKG-SCROLL** | Map scrolling | 18 | **C** | Owner priority | PKG-RENDER |
| **PKG-RENDER** | Field and battle picture composition | 14, 15, 16 | B/C→semantic | Prerequisite for 4 packages above | — |

### Remaining surface, measured (`CT@f7e8a6a`)

Recorded so that scope can be set against evidence rather than impression.

| Package | Files | Routines | §3.1 exposure |
|---|---:|---:|---|
| **PKG-RENDER** (rows 14–16) | **176** | **1,680** | **high** — PPU, VRAM, OAM |
| PKG-WORLD (row 9) | 59 | 650 | low |
| PKG-MENU (rows 10–11) | 55 | 633 | low |
| **PKG-AUDIO** (rows 12–13) | 23 | **175** | **high** — **152 of 175 are the SPC700 driver (87%)** |
| PKG-SAVE (row 23) | — | subset of menu | low |
| PKG-CINEMA, PKG-PALETTE, PKG-SCROLL | — | — | **depend on PKG-RENDER** |

**Two consequences.**

1. **PKG-RENDER gates four packages** and is the largest single body of code in R2 — larger than
   everything recovered so far combined. Its depth must be set deliberately, not by default.
2. **PKG-AUDIO is 87% SPC700 driver**, which §3.1 places outside the engine. Its S-CPU side
   (row 12, the command set) is roughly 23 routines and is unambiguously in scope.

**Both are now resolved by owner decision.**

### OD-R2-06 — PKG-RENDER: split by kind, not by layer

The presentation cluster is divided by **whether the code is content-driven or machine-driven**,
not by which screen it belongs to.

| In scope — recovered at formula depth | Out of scope — recorded as `HW-MECH` |
|---|---|
| `btlgfx` **screen scripts** (the scripted presentation layer) | PPU register behaviour |
| **Palette animation** and colour-effect scripting | VRAM / CGRAM layout and addressing |
| **Scroll scripting** | OAM composition, DMA/HDMA |
| Timing and sequencing those produce | Sprite/tile composition mechanics |

**Rationale.** The scripted layer is *content* — it decides **what happens and when**. The
composition layer is *machine* — it decides how the console draws it. The guiding principle
("preserve the game, not the machine") and §3.1 both point the same way, and the kind of code,
not the layer it renders, is what separates them.

**Consequence:** PKG-CINEMA, PKG-PALETTE and PKG-SCROLL inherit this split. Each recovers its
scripted semantics; none recovers hardware composition.

### OD-R2-07 — PKG-AUDIO: S-CPU side recovered, driver as documentation only

| In scope | Treatment |
|---|---|
| **S-CPU side** (R1 row 12) — the door and command set, ~23 routines | **Recovered properly** |
| **SPC700 driver** (R1 row 13) — 152 routines | **`HW-MECH` background only** |

The driver may be documented — memory map, observable quirks — to the extent that it **explains
what a command produces**, but its emulation semantics are **not recovered**.

**Evidence caution.** Upstream has documented the driver's memory map and some oddities. Under
OD-R0-03A that is **evidence tier 5** and carries **no authority on original behaviour**. Any
driver detail used must be attributed as upstream-reported, not project-verified.
| **PKG-STATE** | Address-scoped state analysis | 1–3, all | A→semantic | OD-R1-02 mandate (9 dimensions) | Cross-cutting; runs alongside |
| **PKG-PROG** | Party, progression, stats, campaign | 24, **31** | **C** | R2-REC-3, R2-REC-5 | PKG-ITEMS, PKG-TECHS |
| **PKG-AUDIO** | Audio sequencing and playback | 12, 13 | A/B→semantic | Q13 | PKG-TIMING |
| **PKG-WORLD** | World map traversal | 9 | B→semantic | OD-R1-06 (all in scope) | PKG-EVENT |
| **PKG-MENU** | Menus, shops, text | 10, 11 | B→semantic | OD-R1-06 | PKG-ITEMS |
| **PKG-XSUB** | Cross-subsystem behavioural model | all | — | §6 mandate | Most packages |

### Reason for the ordering

PKG-RNG, PKG-TIMING and PKG-EVENT lead despite not being in the owner's nine,
because three things make them prerequisites rather than peers:

1. **OD-R1-03, OD-R1-04 and OD-R1-05 are explicit mandates** on exactly these
   three, and each states recoveries that other packages depend on.
2. **RNG read order is load-bearing for everything stochastic** — battle formulas,
   enemy AI, and event randomness all consume it. Recovering it first prevents
   rework.
3. **PKG-TIMING gates PKG-EVENT**: the scanline limit determines how many event
   commands run per turn, so event semantics cannot be recovered without it.

The owner's nine priority categories are all scheduled; none is deferred. PKG-RENDER
is pulled ahead of PKG-PALETTE and PKG-SCROLL because those cannot be recovered
without knowing how the picture is composed — a dependency, not a preference.

## 4. Per-subsystem recovery checklist (§4 of the brief)

Every package documents all 18 categories, or records that a category is
inapplicable with the reason. Categories are not skipped silently.

1. Purpose and observable responsibilities.
2. Entry points and execution lifecycle.
3. Inputs, outputs, and state.
4. State ownership and lifetime.
5. Algorithms and calculations.
6. Control flow and state transitions.
7. Timing and execution ordering.
8. Dependencies and cross-subsystem interactions.
9. Numerical representation, rounding, overflow, boundary behaviour.
10. Random number consumption.
11. Content and data dependencies.
12. Persistence and restoration.
13. Hardware-specific implementation mechanisms.
14. Hardware-independent behavioural requirements.
15. Original defects and version differences.
16. Upstream remaster changes.
17. Evidence limitations and unresolved questions.
18. Required future verification.

The brief notes this is not exhaustive. Categories added where evidence demands.

## 5. Requirements identifiers

Recovered behavioural requirements are assigned stable identifiers:

```
REQ-<SUBSYSTEM>-<NNN>
```

Examples: `REQ-RNG-001`, `REQ-TIMING-003`. Each requirement carries:

- A hardware-independent statement of the behaviour.
- Supporting evidence, as `CT@6d93df1:<path>:<lines>`.
- The subsystem and associated findings (`GR-R1-xxx`, `GR-R2-xxx`).
- Its evidence state (S1–S6) from the verification register.
- Classification per §5 categories.
- Unresolved dependencies.

**Requirements are not expressed as C++ classes, Luau APIs, ECS components,
rendering interfaces, or content schemas** (§7). They state observable behaviour
and remain valid whatever architecture R4 authorises.

## 6. Progress record

Tracked per §8. Identification, inventory, semantic recovery, and verification are
tracked as **four independent states** and are never conflated.

| PKG | Identified | Inventoried | Semantics recovered | Verification |
|---|---|---|---|---|
| PKG | Depth | Disposition | Named remainder |
|---|---|---|---|
| PKG-RNG | ✓ | **Recovered** — semantics; verification activities still open | VER-012/013/020/021/022 |
| PKG-TIMING | ✓ | **Recovered** | Q11 narrowed |
| PKG-EVENT | ✓ | **Recovered** — encoding not binding per OD-R0-05 | — |
| PKG-HIT | ✓ | **Recovered** | VER-042, VER-043 open |
| PKG-BARRIER | ✓ | **Recovered** | — |
| PKG-ASTR | ✓ | **Recovered** — all ten attack kinds | — |
| PKG-HEAL | ✓ | **Recovered** | — |
| PKG-LEVEL | ✓ | **Recovered** | Q27 (New Game+ levels) |
| PKG-SPOILS | ✓ | **Recovered** | loot tables E4-blocked |
| PKG-TECHS | ✓ | **Recovered** — cost and payment | **Q24** — where effects are scaled |
| PKG-PROG | ✓ | **Recovered** | Q26 (`u8` wrap), Q28 (partly answered) |
| PKG-SAVE | ✓ | **Recovered** — mechanics | block layout E4-blocked |
| PKG-BFORM | **partial** | attack strength and damage | seven areas remain (§8) |
| PKG-STATE | **partial** | four bits established | **Q29** three ailment bits, Q30, Q31 |
| PKG-EAI | **partial** | selection, targeting, readiness | **scoped negatives**; condition files unread |
| PKG-BSCRIPT | **partial** | 23-action command space | encoding E4; **Q32** open; Q14 |
| PKG-ITEMS | **partial** | inventory mechanics | item data E4 (VER-004) |
| PKG-MENU | **partial** | text pipeline recovered | **row 10 partial**; code table absent |
| PKG-WORLD | **partial** | traversal semantics | map data E4; 48 of 650 routines' worth of scope |
| PKG-RENDER | **partial** | 120 screen-script opcodes | composition descoped; **dispatch table absent** |
| PKG-SCROLL | ✓ | **Recovered within OD-R2-06** | limits not enumerated |
| PKG-PALETTE | ✓ | **Recovered within OD-R2-06** | kinds not enumerated |
| PKG-CINEMA | **partial** | scene structure | **individual scenes not examined** |
| PKG-AUDIO | **partial** | S-CPU side recovered | driver descoped; **`0x40`–`0x6F` uncharacterized** |
| PKG-XSUB | ✓ | Served by `CROSS-SUBSYSTEM.md` | seven behaviours, all instances located |

**Totals: 24 package files, 343 requirements**, plus `PKG-XSUB` served by `CROSS-SUBSYSTEM.md`.
**Fourteen are fully recovered** within their declared scope; **ten are partial** with the remainder
**named in each package**, not implied.

**"Partial" is not "blocked".** Every partial package above has a named, bounded remainder —
either an evidence class (E3/E4), an open question, or an area explicitly not examined. None is
open-ended.

### A blocker found during planning

**The save-slot contents cannot be determined statically.** `MenuSaveWrite`
(`CT@6d93df1:src/ct/menu/save_files.c:81-129`) copies eight work-RAM blocks to
cartridge SRAM, but *which* eight is a list stored in the cartridge at
`VER(0xFA7B, 0xF2AF)` (US/JP), read at runtime:

The list of saved ranges is itself copied from the cartridge into work RAM before use —
the eight ranges are described by a table at `VER(0xFA7B, 0xF2AF)` in the USA bank
(`VER(0xF2AF)` in Japan), not held as literals in the routine.

That address is cartridge **data**, and `STANDARD.md` §7 forbids committing ROM
data — so the list is not in the corpus and cannot be read. What *is* statically
known: each slot is **1,280 words (2,560 bytes)**, `MenuSaveSum` adds them with
carry propagation (`save_files.c:267-290`), marks are `E41B` per slot
(`config/ct/ram/menu.csv:6`), and three slots exist (`saved_sums`, u16×3).

**Consequence for OD-R1-05's persistence question:** whether RNG state survives a
save cannot be answered from the corpus, because the saved ranges are unknown.
Registered as **VER-012, blocked on ROM supply**. This is a genuine blocker, not a
research gap, and is reported rather than worked around.

## 7. Package documents

| PKG | Document | Status |
|---|---|---|
| PKG-RNG | [packages/PKG-RNG.md](packages/PKG-RNG.md) | **Semantics recovered**, `REQ-RNG-001`…`014` |
| PKG-TIMING | [packages/PKG-TIMING.md](packages/PKG-TIMING.md) | **Semantics recovered**, `REQ-TIMING-001`…`012`; Q11 answered in part |
| PKG-EVENT | [packages/PKG-EVENT.md](packages/PKG-EVENT.md) | **Semantics recovered**, `REQ-EVENT-001`…`022`; OD-R1-04 satisfied |
| PKG-BFORM | [packages/PKG-BFORM.md](packages/PKG-BFORM.md) | **Partial** — attack strength and damage pipeline, `REQ-BFORM-001`…`016`; seven areas remain (§8) |
| PKG-HIT | [packages/PKG-HIT.md](packages/PKG-HIT.md) | **Semantics recovered**, `REQ-HIT-001`…`016`. **Contains a withdrawal** — §8B retracts the "inert level block" claim after an executed model contradicted it. Q23 recorded. |
| *others* | to be created as research proceeds | — |

## 8. Disposition

To be presented at R2 closure. See the completion criteria in the owner's R2 brief §9.