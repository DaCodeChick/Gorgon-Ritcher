# R1 — Comprehensive Reference Architecture Audit

| Field | Value |
|---|---|
| Phase | R1 — Reference architecture audit |
| Status | **Complete, pending owner review** |
| Disposition | **CONDITIONAL PASS** |
| Reference corpus | `CT@6d93df1` (tag `v1.3`) — unchanged, read-only |
| Governing owner decisions | OD-R0-01 … OD-R0-05 (R0 §8) |
| Method | Static source inspection of the corpus. No execution (OD-R0-02). |

## Disposition summary

**CONDITIONAL PASS.** R1 establishes the original game's execution architecture,
its state model, its interpreters, its timing dependencies, and the verification
harness's real reach. The audit answers every item in the owner's R1 brief from
corpus evidence alone, with no nativeshvc inspection required (OD-R0-03).

**The condition** is coverage depth, not correctness. R1 audits *architecture*.
It does not recover per-subsystem behavioural semantics — that is R2. Several
subsystems are inventoried and their boundaries established but their internals
are only sampled. The coverage matrix (§9) states depth honestly for every
subsystem rather than implying uniform treatment.

**Two findings materially change how R2 must be planned**, and are flagged in §1:
the original has no memory-based subsystem isolation (`GR-R1-004`), and gameplay
throughput is gated on the display's scanline position (`GR-R1-006`). Both
contradict the intuitive assumption that the decompilation's area taxonomy maps
onto modules, and both have direct consequences for any hardware-independent
design.

---

## 1. Headline findings

Two findings are stated first because they bear on R2 planning and on mandate
§3.1 (hardware independence).

### GR-R1-001 — R1 answers the nativeshvc coupling question without nativeshvc

**Classification:** `ESTABLISHED` · **Confidence:** high

OD-R0-03 asks R1 to distinguish research needing nativeshvc inspection from
research that can proceed on the corpus. For the brief's item on "the extent to
which upstream native execution remains coupled to SNES abstractions", the corpus
is **sufficient**: `native/ct` contains 138,446 lines of C that call into the
engine through 77 distinct `nshvc_*` entry points, and `docs/ct/native/PLAN.md`
§5 states the port's own closed rules. The coupling is therefore directly
observable from call sites and from the port's declared standard, without the
engine's source. `GR-R1-013` records the result.

Residual need: the *implementation* of those 77 entry points is unknown. Anything
requiring engine internals is deferred and would need nativeshvc; nothing in R1's
scope does.

### GR-R1-002 — The two findings that change R2 planning

See `GR-R1-004` (no memory isolation) and `GR-R1-006` (scanline-gated
throughput). Both are recorded at full length in their own sections.

---

## 2. Execution architecture

### GR-R1-003 — Three nested execution levels, not one loop

**Classification:** `SOURCE-DERIVED` · **Confidence:** high

The original is not a single main loop. It is three levels with distinct
scheduling rules, entered and exited by different mechanisms.

**Level 1 — the place loop (field).** `CT@6d93df1:src/ct/field/main_loop.c:124-159`,
`FieldRunPlace` (`C0:005D`). An infinite `for(;;)` that never returns:

```
FieldDarkenScreen(); FieldHookBlank(); FieldHookLine();
  ... dispatch: WorldEntry() for world-map numbers, error screen otherwise ...
FieldResetState(); FieldLoadPlace(); ObjectSpritesClear();
EventStartPlace(); FieldForgetDoors(); FieldShowPlace();
for (;;) {
    FieldCheckMenuButtons(); FieldDoRequests(); MapWalkAndScroll();
    FieldCheckTalkButton(); FieldRunTextWindow(); FieldStepEffect();
    FieldRunLetterLines(); FieldRunObjects(); FieldWaitForBlank();
}
```

`FieldWaitForBlank` (`C0:EC60`) increments `still_frame_count` (masked `& 0x83FF`),
raises `frame_ready`, and spins `while (rd8(frame_ready) != 0)`. The vertical
blank clears it. **The field loop is frame-locked by blocking on a flag that an
interrupt clears** — one frame per iteration, enforced by an interrupt handshake
rather than by a timer.

**Level 2 — the scene program.** `CT@6d93df1:src/ct/scene/scene_main.c:42-64`,
`SceneRun` (`7E:3000`). Runs from work RAM. It sets up, does one frame's work,
enables interrupts (`NMITIMEN = 0xA1`), then loops on a **RAM-resident function
pointer**:

The loop calls whatever routine address is currently held in `main_loop_routine`, passing
the carry through, and **repeats until `scene_over_or_bank_start` is nonzero**.

*(Amended for provenance under the owner's closed-document authorization: the loop was
previously quoted verbatim. The description above states the same behaviour independently.
Finding `GR-R1-004`, its classification, confidence, and evidence references are unchanged.)*

`main_loop_routine` is `0x7E3024`, declared in
`CT@6d93df1:src/ct/include/ram.h:1665` as *"written over: the routine the scene's
main loop runs"*. Scenes rewrite it at runtime — `at_SceneCraftScale`
(`scene/craft_start.c:80`), `at_SceneRaceScaleBikes` (`scene/race_load.c:133`),
`at_SceneFlyerScale` (`scene/flight_start.c:182,208`), `at_SceneWhirlTurnMap`
(`scene/whirl_scene.c:56`), `at_SceneDoNothing` (`scene/flight_parts.c:411`).
`SceneDoNothing` (`7E:3176`) is the idle default. **This is dynamic control-flow
dispatch through writable memory**, not a table of states.

**Level 3 — interrupt work.** Vertical blank and line interrupt, per program.
The field's is `FieldVerticalBlank` (`C0:EA63`); the scene program's is
`SceneFrameNmi` (`C3:08B3`). These are not idle handlers — they do substantial
game work and gate the main loop (§`GR-R1-005`, `GR-R1-006`).

**Implication.** A hardware-independent design must reproduce three scheduling
regimes with different characteristics: a frame-locked blocking loop, a
self-rewriting dispatch loop resident in writable memory, and interrupt-context
work that gates the first two. Collapsing these into one update function loses
the ordering that gameplay depends on. R2 must characterise each separately.

---

### GR-R1-004 — The areas are filing conventions, not memory partitions

**Classification:** `ESTABLISHED` · **Confidence:** high · **Changes R2 planning**

The decompilation files routines into nine areas (`field`, `btlgfx`, `battle`,
`menu`, `world`, `scene`, `system`, `sound`, and `include`). `STANDARD.md` §5 is
explicit that this is by responsibility: *"A routine is filed by its
responsibility... It is never filed by address, bank or the order it was written
in."*

R0's inventory noted that `src/ct` and `asm/ct` have identical per-area file
counts. R1 tested whether the areas also partition **state**. They do not.

Mapping every declared field in `config/ct/ram/*.csv` (expanding each row's
`count`), **53,727 of 88,718 declared bytes are claimed by more than one area**:

| Areas sharing a byte | Bytes |
|---|---:|
| `btlgfx`+`field` | 9,598 |
| `btlgfx`+`field`+`menu` | 8,382 |
| `btlgfx`+`field`+`world` | 6,970 |
| `field`+`world` | 5,463 |
| `field`+`menu` | 5,383 |
| `btlgfx`+`scene` | 3,275 |
| `field`+`scene`+`world` | 2,551 |
| `btlgfx`+`field`+`menu`+`world` | 2,182 |

Each area spans essentially the whole of low work RAM (`field` `7E0000-7F76B3`,
`btlgfx` `7E0000-7F6000`, `world` `7E0000-7F9140`, `scene` `7E0000-800000`),
with `sound` the only area owning a dedicated region (`7E1E04-7E1FC0`, the
sound door at `7E:1E00`).

**These overlaps are aliases, not contention.** Inspecting `7E0000` directly:

| Area | Type | Name | Meaning |
|---|---|---|---|
| `common` | u8 | `by_address` | *"the beginning of a bank, for an index that holds a whole address"* |
| `field` | u8 | `low_memory` | *"the beginning of work RAM, with a whole address for the index"* |
| `battle` | u8×36 | `battle_work_first` | *"for the moment: count of bytes or fighters done, or where a record lies"* |
| `btlgfx` | u8×44 | `gfx_scratch_00` | *"scratch bytes that the interrupt routines put aside"* |
| `menu` | u8×12 | `menu_work` | *"twelve work bytes of the menus, for whatever a routine needs for a moment"* |
| `scene`/`system` | u16 | `scene_over_or_bank_start` / `scene_over` | *"set when the scene is to end"* |
| `world` | u16 | `world_argument_1` | *"for the moment: what a routine is given first"* |

The same physical byte is reinterpreted by whichever subsystem is live. The
corpus marks this explicitly: **63 fields across the RAM tables carry the phrase
"for the moment"** (`world` 23, `field` 20, `battle` 11, `menu` 6, `btlgfx` 1,
`sound` 2), signalling temporary reinterpretation of a shared location.

**Implication — this is the single most consequential R1 finding.** Three
consequences follow:

1. **The area taxonomy cannot become the engine's module boundary by analogy.**
   An engine that made `field` own some memory and `battle` other memory would
   be inventing an isolation the original never had. Cross-area aliases are how
   the original passes data cheaply between subsystems.
2. **R2's global-state audit cannot proceed area by area.** It must be organised
   by *address*, establishing for each contested location which subsystems read
   and write it and when each is live. The 63 "for the moment" fields are a
   starting list, not the whole set — aliasing is pervasive, not exceptional.
3. **For a hardware-independent design this is an opportunity, not a
   constraint.** Aliasing exists because flat 64 KB work RAM made reuse
   attractive, not because gameplay requires it. Recovering *what each location
   means when each subsystem is live* is the durable requirement; the sharing is
   an implementation artifact of the memory model. This is exactly the
   mandate's "preserve the game, not the machine" distinction, and R2 must apply
   it here rather than faithfully reproducing 53,727 aliased bytes.

This resolves part of carried-forward question **Q9** ("how much of
`config/ct/ram/*.csv` is genuine game state versus hardware scratch?"): a large
fraction is neither — it is *shared scratch*, meaning genuine game state that
happens to be time-multiplexed across subsystems.

---

### GR-R1-005 — Frame tasks are double-buffered against interrupt reentrancy

**Classification:** `SOURCE-DERIVED` · **Confidence:** high

`CT@6d93df1:src/ct/system/scene_frame.c:56-85`, `SceneFrameWork` (`C3:08D0`),
runs in interrupt context and shows a deliberate design against reentrancy:

In order, the handler:

1. reads the NMI-acknowledge register to establish the carry;
2. **disables DMA**; 
3. **repoints the NMI vector** to the do-nothing handler;
4. disables the display and, **unless the scene is paused**, runs the tasks queued for the
   blanking interval;
5. restores DMA to the number of channels the line table calls for;
6. restores the display brightness, falling back to fully off when it is zero;
7. increments the frame counter;
8. **snapshots the frame-task list** into a second buffer and reads the controller pads
   into the space just past that snapshot;
9. runs the frame tasks from the snapshot;
10. **restores the NMI vector**.

Steps 2–3 and 10 bracket the whole body: DMA is off and the vector is neutralised while
the work happens. Steps 8–9 are the double buffer — tasks run from the **snapshot**, not
the live list.

*(Amended for provenance under the owner's closed-document authorization: the sequence was
previously quoted verbatim. Finding `GR-R1-005`, its classification, confidence, and
evidence references are unchanged; the ten steps below restate the same eleven statements.)*

Four mechanisms matter:

- **Interrupt handler swap.** The NMI vector is repointed to `SceneBusyNmi`
  (`C3:08C9`, *"lets this frame pass"*, reading `RDNMI` to acknowledge) for the
  duration of frame work, then restored. A nested frame interrupt during a long
  frame does nothing.
- **Task-list snapshot.** `frame_tasks` (16 words, `7E0920`) is copied to
  `frame_tasks_running` (16 words, `7E0950`) before execution. The header states
  why: *"copies the list of frame tasks to the one that is run, so that a task
  may change the list."* A task added or removed during a frame takes effect the
  **next** frame. Script commands `$FA`/`$F9`
  (`SceneScriptAddFrameTask`/`RemoveFrameTask`, `C3:0BAB`/`C3:0BBC`) manipulate
  `frame_tasks`.
- **Separate vblank task list.** `vblank_tasks` (8 words, `7E0940`) runs before
  the snapshot, under the pause check.
- **Pause handling.** While `scene_paused`, blank tasks are skipped and
  `screen_brightness` is halved (`light >>= 1`) instead of running frame tasks —
  pause is a visual dim, not a halt.

`TaskList` sizes are declared in `CT@6d93df1:config/ct/ram/common.csv:60-62`.

**Implication.** The one-frame deferral of task-list mutation is an observable
behaviour: a script command that registers a per-frame callback does not see it
run until the following frame. R2 must record this as intended observable
behaviour, distinct from the hardware mechanism (double buffering) that produces
it. The `scene_random` state and pause dimming are likewise observable.

---

### GR-R1-006 — Gameplay throughput is gated on the display scanline

**Classification:** `SOURCE-DERIVED` · **Confidence:** high · **Changes R2 planning**

The original spends a **budget of scanlines per frame** on gameplay work, read
from hardware at runtime. Two limits are set at place entry
(`CT@6d93df1:src/ct/field/event_start.c:28-29`):

Two 16-bit limits are written: the script limit takes **72** and the pose limit takes
**120**.

*(Amended for provenance: the two assignments were previously quoted verbatim. The values
and their meaning are unchanged.)*

`EventRunQueue` (`C0:5A46`, `src/ct/field/event_run.c:152-179`) reads the
current scanline before each object's turn and stops when past the limit:

The queue loops indefinitely. Each iteration reads the mode-0 vertical counter and
**assembles a scanline number from it, taking the counter's low bit as the ninth bit of
the result**. If the assembled line is below the last line **and** at or past the script
limit, the function **returns without running the object**; otherwise the object's script
is run and the loop continues.

The `(OPVCT & 1) << 8` term is what makes the comparison meaningful: the counter alone
rolls over at 256, and without that bit a late scanline would compare as an early one.

*(Amended for provenance: the loop was previously quoted verbatim. Finding `GR-R1-006`,
its classification, confidence, evidence references, and its R2-planning consequence are
unchanged.)*

`OPVCT` is `$213D` (mode 0 vertical counter), `SLHV` is `$2137`, both in
`CT@6d93df1:src/ct/include/hw.h:60,66`. The same pattern appears in four places:

| Site | Gate | Effect |
|---|---|---|
| `field/event_run.c:159-162` | `script_line_limit` (72) | event scripts stop running |
| `field/object_poses_run.c:155-159` | `pose_line_limit` (120) | sprite pose/animation work stops |
| `btlgfx/effect_waits.c:67-71` | `screen_scratch` | battle effect waits for a scanline |
| `system/window_wipe.c:160-173` | `SLHV`/`OPVCT` | window-wipe edge **noise** (see `GR-R1-011`) |

Note `LAST_LINE = 0xF0` (240): *"below the picture: scripts may still run
there."* Past line 240 the gate is lifted, so overflow work still happens.

**Implication.** This is the clearest case in the corpus where a hardware
mechanism produces an observable gameplay effect, and it cuts both ways:

- **Hardware-induced:** the *mechanism* is reading `$213D`. A modern engine has
  no scanline counter and must not acquire one.
- **Possibly observable:** the *consequence* is that the number of event commands
  executed per frame varies with how far the frame has progressed. Whether any
  player-visible behaviour depends on this is **not yet established** — it is
  `PENDING VERIFICATION` and an R2 question.

R2 must therefore determine, per site, whether the gate is load-bearing or an
artifact. Two hypotheses, neither assumed: (a) the limit exists only to keep work
inside the frame's slack, in which case a fixed per-frame command budget
reproduces the observable behaviour; (b) the limit interacts with something
visible (e.g. effects appearing on a specific line), in which case the semantic
must be recovered precisely. The `LAST_LINE` escape hatch and the fact that only
two limits exist (72 and 120) suggest (a), but that is `INFERRED`, not
established.

**This is the strongest example found so far of the mandate's central
distinction**, and R2 should treat it as the template: recover the semantic,
identify the mechanism, decide independently how the semantic is expressed.

---

### GR-R1-007 — Self-modifying and dynamically generated code

**Classification:** `ESTABLISHED` · **Confidence:** high

Three distinct forms, all documented in
`CT@6d93df1:config/ct/overlays.csv` and `patched.csv`:

| Name | ROM/offset | Runs at | Nature |
|---|---|---|---|
| `scene` | `C31313` (packed) | `7E3000` | Unpacked to work RAM by `C3:006F`, entered by `JML $7E3000`. **Self-overwriting**: `STANDARD.md` §5 — *"It writes over some of its own instructions"*, listed in `patched.csv`; the check runs what work RAM holds there. |
| `mover` | `7E9690` | `7E9690` | A block move (`MVN`) whose **bank operands the menu writes into it** before each `JSL`. `patched.csv` row `7E9691`, 2 bytes, *"the banks the menu's block move writes to and reads from"*. |
| `copier_us` / `copier_jp` | not in ROM | `7EB574` / `7EB48C` | An **unrolled copy of 1024 words** generated at runtime by `C3:09E9`, written over the end of the staff roll. 5,153 bytes; `rom.py:copier()` synthesises it. |

`README.md` confirms the two runtime-written pieces: *"a block move at
`$7E:9690` and an unrolled copy loop at `$7E:B574`."*

The scene program is the significant one. `config/ct/patched.csv` exists
precisely because the check must execute work-RAM contents rather than ROM
bytes, and `STANDARD.md` §3 adds a rule about it: *"an instruction the game
writes over holding something it never writes there"* is excluded as a state the
game cannot reach.

**Implication.** For Gorgon Ritcher, none of this needs reproducing — these are
consequences of a 4 MB cartridge and 128 KB work RAM. But the scene program's
**observable** behaviour does need recovering, and R2 must read its semantics
from `src/ct/scene/` while remembering that the packed ROM image at `C31313` is
*not* the executing program. Any R3 work on scene content must account for the
packing (`convert/scene_program.py`) and the three documented US/JP offset shifts
(`MOVED`).

---

## 3. Interpreters and dispatch

### GR-R1-008 — 130 dispatch points; 117 are jump tables

**Classification:** `ESTABLISHED` · **Confidence:** high

`CT@6d93df1:config/ct/dispatch.csv` enumerates **130** dispatch points: **117
jump tables** (`tbl_`) and **13 function pointers** (`jmp_`). This is the
practical map of the original's interpreter surface and the natural index for
R2.

The `jmp_` entries are all RAM-resident or inter-program doors, including
`jmp_7E3023 SceneSteadyWork`, `jmp_7E37F6 SceneScriptRoutine`,
`jmp_7E3998 SceneFrameTask`, `jmp_7E39CF SceneBlankTask`,
`jmp_C20553 WorldObjectRoutine`, `jmp_C28203 MenuTaskGoOn`.

The `tbl_` entries name the interpreters. Grouped by subsystem:

| Subsystem | Interpreter tables |
|---|---|
| Field / events | `tbl_C0400E EventSpecialCommand`, `tbl_C05D6E EventCommand`, `tbl_C06467 EventCompareBytes`, `tbl_C06477 EventCompareWords`, `tbl_C01D56 FieldTalkTest`, `tbl_C01E92 FieldSearchTile`, `tbl_C021EE FieldScreenEffect`, `tbl_C05BF2 ObjectAheadTest`, `tbl_C06FA7 SpriteSlotForType`, `tbl_C07181 ObjectPaletteForType`, `tbl_C08902 MapWalkByWay`, `tbl_C09FF7 PartyMoveBySpeeds` |
| Scene | `tbl_7E3043 SceneSetUp`, `tbl_C30B74 SceneScriptCommands` |
| Battle logic | `tbl_C1B80D BattleScriptCondition`, `tbl_C1B85F BattleScriptActionCheck`, `tbl_C1B88D BattleScriptAction`, `tbl_C1B8BB BattleTargetChoice`, `tbl_C1B92D BattleTimerDue`, `tbl_C1C95C BattleAreaFigures`, `tbl_C1D126 BattleItemMoneyTask`, `tbl_C1D9D7 BattleStepKind`, `tbl_C1DA31 BattleTechCostOf`, `tbl_C1FA61 BattleAddedEffect` |
| Battle display | `tbl_C10051 BattleGfxServiceTable`, `tbl_C1006B BattleGfxEmptyService`, `tbl_C11FEA`, `tbl_C11FF8`, `tbl_C12D81`, `tbl_C13216`, `tbl_C13760`, `tbl_C179A1`, `tbl_C179D3`, `tbl_C17A63`, `tbl_C17A6B`, plus 12 more in `CD`/`CFF`/`D1` |
| World map | ~40 tables (`tbl_C20E4A` … `tbl_C26F8E`), the largest group |
| Menu | 12 tables (`tbl_C28C5B` … `tbl_C2F6D8`) |
| Text | `tbl_C25842 TextReadFrom`, `tbl_C25851 TextResumeAfter`, `tbl_C25903 TextCode`, +5 |
| Sound | `tbl_C70AD9 SoundSongRequestTable` |

The world map's ~40 state tables are the single densest cluster — a strong
signal that world-map traversal is a large state-machine subsystem. R2 should
expect it to be substantial.

**Implication.** R2 can enumerate the complete command space of each interpreter
from these tables rather than by reading every routine. `STANDARD.md` §5's rule 8
(*"Jump tables are arrays of functions or a `switch` on a named number"*) is the
native port's own restatement, confirming these are the intended abstraction
boundaries.

---

### GR-R1-009 — Two script interpreters with different execution models

**Classification:** `SOURCE-DERIVED` · **Confidence:** high

The field event interpreter and the scene program's interpreter are structurally
different. Conflating them would be an error.

**Field event scripts** (`C0` bank). Byte-oriented commands dispatched through
`tbl_C05D6E EventCommand`. Scheduling is a **queue with priority and a per-turn
command budget** (`CT@6d93df1:src/ct/field/event_run.c`):

- `EventQueueObjects` (`C0:59D9`) — each object has a per-object delay
  (`object_script_delay`), a countdown (`object_script_countdown`), and a
  script-off bit (`delay & 0x80`). When the countdown reaches 0 the object joins
  a **linked-list queue held one byte per object** (`object_script_next`, sentinel
  `0x80` = not queued). **The leading character is inserted at the front**; all
  others append at the back. The header explains the asymmetry: *"The leading
  character is only looked for at the front: were he further back, he would be
  linked in a second time."* Objects out of play (`type & 0x80`) are skipped.
- `EventRunObject` (`C0:5A93`) — runs **at most `script_commands_a_turn` commands
  (5 as set up)**, saving the position for the next turn.
- **Eight priority levels.** `LEVEL_TALK = 1` (talk/look), level 0 (gathering,
  *"the most urgent"*), level 7 = nothing running. `LEVELS_SAVED = 8`,
  `LEVEL_BYTES = 0x80`: `saved_script_positions` holds 8 × 128 bytes, one saved
  position per object per level. `EventTalkToObject` (`C0:5AC5`) refuses to
  interrupt levels 0 and 1 (*"more urgent than talk or talk itself"*).
- `EventRunPlaceScript` (`C0:595C`) runs the place's own script (object 0) **in
  one go, ignoring wait requests**: *"Commands run one after the other in one go;
  those that ask to wait are not heeded."*
- Unused command numbers fall to `EventUnusedCommand` (`C0:5F6E`) →
  `FieldErrorScreen(0x1639)`.

**Scene program scripts** (`7E` bank). `SceneScriptNext` (`C3:0B03`) is a
word-oriented interpreter over **sixteen 16-bit work words per object**
(`COUNTERS = 0x22`, plus `PLACE = 0x20` and `RETURN_PLACE = 0x30`), two objects
taking turns. Commands below `$80` set or add to one of the sixteen words;
`$8n`/`$9n` are loops (`SceneScriptLoop` `$80-$8F`: *"all of whose turns come in
the same frame"*; `SceneScriptLoopCount` `$90-$9F`: *"one turn a frame"*);
`$F0-$FF` dispatch through `tbl_C30B74`. `$FC`/`$FD` end the frame; `$FE` jumps;
`$FF` ends the scene.

**Implication.** The two systems differ in word width, in how they yield, in
their scheduler, and in their state layout. The field system's level-based
preemption and saved-position stack is a genuinely interesting design — it is how
the original composes an NPC's idle behaviour with a conversation that interrupts
it and then resumes. R2 must recover this precisely; it is gameplay, not
hardware. Per OD-R0-05, neither interpreter's *representation* (bytecode vs.
otherwise) is binding on Gorgon Ritcher.

---

## 4. State, RNG, and timing

### GR-R1-010 — Four independent random-number streams

**Classification:** `SOURCE-DERIVED` · **Confidence:** high · **Q6 evidence**

The game has four distinct RNG paths. All are table-based; none uses a
conventional PRNG algorithm.

| # | Table | Seeded / advanced by | Used by |
|---|---|---|---|
| 1 | `random_numbers`, `C0FE00`, 256 bytes — *"every number from 0 to 255 in a mixed order"*; `random_numbers_next`, `C0FE01`, 255 bytes | `field_random_index` (`7E01F8`), **seeded from `play_time_frames`** at place setup (`field/place_setup.c:325`: `wr8(field_random_index, rd8(play_time_frames))`) | field: event command `$7F` (`event_variables.c:595-606`), object heading (`object_heading.c:224`), party picture idle animation (`party_pictures.c:355`) |
| 2 | `battle_random_numbers`, `FDBA61`, 256 bytes | `draw_place` (`7E0026`), carried between battles via `draw_place_between_battles` (`7E29AD`) | all battle draws |
| 3 | same table, second counter | `second_draw_place` (`7EB3E6`) | `BattleRandomBetweenAside` — *"with a counter of its own, so that the common one is not moved on"* |
| 4 | `scene_random`, `7E0386` (u16) | window-wipe noise accumulation | scene program |

**The draw algorithm** (`CT@6d93df1:src/ct/battle/battle_random.c`, `draw()`):
the table byte at `counter` is **divided by the range width**; the remainder is
added to the low bound; the counter advances. Four documented special cases, each
a potential fidelity trap:

- `low == 0xFF` returns `end` immediately. This is the bug `ORIGINAL_BUGS.md`
  records as *"A draw whose numbers were 255 apart came out as the end itself
  each time"* — the native port fixed it (*"It draws from all 255"*).
- width 255 takes the byte as-is, adds nothing, and **leaves the counter where it
  is** (no advance).
- `width == 0` draws nothing (no value written).
- `battle_setup_flags & 0x20` (the demonstration battle) makes the answer
  **always the low bound** — determinism for the demo.

**Implication — direct evidence for Q6.** The C reconstruction's documented
weakness (`STANDARD.md` §3: *"in places the C still keeps in a variable what the
original reads again"*; §6: reads not compared one by one) is most dangerous
here. RNG fidelity depends on **the exact order and count of table reads**,
because that order determines which bytes are consumed. A C routine that
caches a table byte the original re-reads would diverge in *subsequent* draws
while remaining locally equivalent. Combined with:

- the carry-over of `draw_place` between battles,
- two independent battle counters,
- field RNG seeded from **play time in frames** (so field randomness is
  reproducible from a save but depends on elapsed frames),
- `inc8`/`inc16` wrappers that read-then-write (documented in `STANDARD.md` §3),

**R2 must treat read ordering in RNG code as a first-class requirement, not an
implementation detail.** Any future ROM-backed verification (`PENDING
VERIFICATION` per OD-R0-02) should prioritise RNG sequences over isolated
routine equivalence.

Note also `SystemWindowWipeEntry` (`C3:000E`): *"noise any number; it stirs the
random numbers"* — the wipe consumes RNG as a side effect of a visual effect.

---

### GR-R1-011 — Hardware state as a noise source

**Classification:** `SOURCE-DERIVED` · **Confidence:** high

`CT@6d93df1:src/ct/system/window_wipe.c:143-175` accumulates a hash that mixes
`scene_random`, `frame_count`, `SLHV`, `OPHCT`, `OPVCT`, and
`system_scene_scratch`, then XORs and adds into the window-wipe edge noise. The
ragged window edge is therefore **seeded partly by the display's horizontal and
vertical counters**.

**Implication.** This is hardware-induced *appearance* with no gameplay
consequence: the edge pattern is noise either way. A modern engine reproduces the
*characteristic* (a ragged, varying edge) from its own entropy. This is a clean
case for mandate §3.1 — recover the semantic ("visually noisy ragged wipe"),
discard the mechanism (`$213D`-based seeding). Recorded here as a contrast case
to `GR-R1-006`, where the hardware gate may or may not be observable.

---

### GR-R1-012 — Battle: turn scheduling by 13 timers over 11 fighters

**Classification:** `SOURCE-DERIVED` · **Confidence:** high

`CT@6d93df1:src/ct/battle/` separates **battle logic** (`C1:8000-FFFF`,
`FDA000-FDBFFF`) from **battle display** (`C1:0000-7FFF`, `CC-CE`, `CF`, `D1`),
per `config/ct/parts.csv`. `BattleMain` (`C1:8006`,
`src/ct/battle/battle_main.c:492`) runs a whole battle.

Scheduling (`src/ct/battle/battle_clocks.c`, `config/ct/ram/battle.csv`):

- `ALL_CLOCKS = 0x8F` — **13 clocks for each of the 11 fighters**
  (`FIGHTERS = 11`), i.e. `state_timer_marks` is 132 bytes: *"which of the state
  countdowns run, twelve lists of 11"*.
- `timer_next_fighter` (`7EB179`, 13 bytes): for each timer, the next place in
  the drawn order.
- `fighter_order_drawn` (`7EB163`, 11 bytes): *"the drawn order in which timers
  and scripts go through the fighters"* — **randomly drawn at battle start**.
- `timers_run_out` (`7EB186`): bits of timers that expired for a fighter.
- `MOST_SPEED = 16`, `LONGEST_WAIT = 0x69` (105).
- Per `BattleMain`'s header: *"every other frame each of the 13 timers looks for
  a marked fighter and does what is due; **the last timer is the one for the
  turns**."* And: *"While the first timer of a fighter runs, each of his other
  countdowns takes its step off that first one instead of its own."*

`BattleMain` also records: the demonstration battle (`DEMONSTRATION` flag) loops
once; `C1FFFF test_button_switch` — *"not 0: a button of the second controller
wins the battle, **0 in the game as sold**"*; and rewards are skipped for the
demo.

**Logic↔display coupling** is through a numbered service door:
`BattleGfxService` (`C1:0045`, `src/ct/btlgfx/battle_services.c:171`) with **ten
services** — 0 sets up the display, 1/2 add/remove a chooser, 3 runs one frame of
battle, 5 answers fighter-position questions, 6 clears the fallen, 7 finds group
targets, the rest play actions. Called 20× via `BattleGfxServiceEntry`, plus
`BattleGfxMessageEntry` (5×), `BattleGfxEnemySpeechEntry` (5×),
`BattleGfxLeaveEntry` (1×).

**Implication.** The battle's turn order is **randomly drawn per battle** and
the 13-timer structure means action timing emerges from timer interaction, not
from a simple round queue. R2 must recover the timer semantics exactly — this is
core gameplay. The logic/display split is a genuine architectural boundary the
original maintains, and is a reasonable thing for an engine to preserve; but the
*service-number* interface is a calling convention, not a semantic, and need not
be.

---

## 5. Audio

### GR-R1-013 — Audio: a four-byte door to a separate processor

**Classification:** `SOURCE-DERIVED` · **Confidence:** high

Two processors. The S-CPU side (`src/ct/sound/`, 6 files + 23 routines) is a
**request dispatcher**; the SPC700 driver (`src/ct/sound/driver/`, 19 files,
152 routines, 7,151 bytes) is a complete music/synthesis engine.

**The door** is four bytes in work RAM at `7E:1E00`
(`config/ct/ram/sound.csv`, 29 fields, `7E1E04-7E1FC0` — the only area with a
dedicated region). `SoundDoorRequest` (`C7:0004`) → `SoundRequest` (`C7:0140`) →
`SoundTakeRequest` (`C7:0155`), which saves registers, switches to its own direct
page `$1E00` and data bank 0, and dispatches on `sound_command`:

| Command range | Action |
|---|---|
| `$10-$17` | through `tbl_C70AD9 SoundSongRequestTable`; `$10,$11,$14,$15` play a song, others do nothing |
| `$18-$2F` | effects, sent as-is |
| `$30-$3F` | short for a song at full volume (`SoundSongByNumber`) |
| `$70` | load another effect set (`SoundChangeEffects`) |
| `$71` | load another sample into the playing song |
| `$80+` | settings (`SoundSendCommand`) |
| other | nothing |

Nothing happens while a song is loading (`sound_song_loading & 0x80`). Callers
include `field/field_sound.c`, `world/main_loop.c`, `world/music.c`,
`world/epoch_dial.c`, `world/frame_interrupt.c`, and `SceneChangeMusic`.

**SPC700 memory map** (`docs/ct/SOUND_DRIVER.md` §Memory) is fully documented:
song state `$0000-007F`, driver state `$0080-00D9`, hardware `$00F0-00FF`,
filter/LFO state `$0100-018F`, code `$0200-1543`, tables `$1544-1721`, sequence
commands `$1722-1D6C`, tables `$1D6D-1DEE`, `SampleDirectory` `$1E00`,
`InstrumentTuning` `$1F00`, `InstrumentAdsr` `$1F80`, song `$2000`,
`EffectTracks` `$2F00`, samples `$4700+`, echo buffer to `$F0FF`, drum kit
`$F120`, volumes `$F160`, per-track words `$F200`, saved song `$F800`.

Eight song tracks (offsets 0–28 step 2) plus effects (16–30, only last four
used). **"Tracks t and t + 16 share a voice"** — a resource constraint. At reset
the S-CPU uploads six blocks through the console boot program. Instrument 16 is
the driver's own pulse wave, altered one sample per tick by `StepPulseWave`.

**Documented oddities kept as-is** (§Oddities), several are real defects:

- `WaitEchoTime` *"runs the waiting commands from the first on, also when it was
  called by one of them, so those before it run twice. Two different echo delays
  waiting together would start each other over and over until the stack ran
 out."* — **a genuine stack-exhaustion bug**, retained.
- `StopTrack` clears the slur bit for the wrong track class.
- `FindNextNote` reads an instrument command's parameter as the next event.
- `SetMusicVolume` marks every voice but 7.
- Four one-byte instructions hide in a predecessor's operand, reached by fall
  through; the assembly writes them as `db`.

**Implication.** For Gorgon Ritcher the SPC700 is squarely in mandate §3.1's
excluded list. But the **observable** requirements survive: 8 melodic tracks +
up to 4 effect tracks, per-track pitch/volume/LFO, echo, ADSR envelopes, a shared
drum kit, sample instruments, and voice sharing between a track and an effect.
Whether voice *count* limits are observable behaviour or a hardware artifact is
an R2 question — `ORIGINAL_BUGS.md` records
`world/music.c`: *"There was room for one sound at a time: of two in a frame one
was lost, a song among them"* → fixed to *"Every one is heard"*, which suggests
the original's voice contention **was** observable and the port chose to remove
it. That disposition needs owner review under mandate §3.3 (upstream change).

---

## 6. The native remaster as comparative material

### GR-R1-014 — The native port's hardware-independence rules

**Classification:** `SOURCE-DERIVED` · **Confidence:** high

`docs/ct/native/PLAN.md` §5 is a **closed list of 14 rules** the port holds
itself to. It is the most directly relevant document in the corpus for Gorgon
Ritcher, because it is one engineer's answered version of this project's
question. Its rules, summarised:

1. No `rd8`/`wr8`/`AT`/`DP`/`W(`/`HI(`/`LO(` or equivalents under another name;
   no byte array standing for work RAM; no address, bank or register anywhere but
   `@routine` tags and comments.
2. No register habits: no values passed because an accumulator held them, no
   `struct r_...` results, no carry or zero flag as parameter/result.
3. One value, one variable of its true type. No `_low`/`_high` splits.
4. Records are structs in arrays; an index is a number of a thing, never a byte
   offset.
5. A flag the game really tests bit-wise may stay a bit set, with named bits.
6. Scratch places are locals; file-private variables are `static`.
7. Wrapping written only where the original reaches it and it shows.
8. Jump tables are arrays of functions or a `switch` on a named number.
9. **A bug of the original is fixed, not kept** — with an explicit exception:
   *"An odd rule that was meant (balance, an item's drawback, a difference
   between the versions) stays... **The sound is the exception.**"*
10. Every routine keeps a header; both versions' readings kept via `VER(...)`/`if (JP)`;
    such tables exist twice, `x_english` and `x_japanese`.
11. `-Wall -Wextra` clean, C11, four spaces.
12. **No console format at run time**: no bit planes, packed map words, packed
    samples, unpackers, port or register values.
13. No stub, no TODO, no silent default; a missing routine is a link error.
14. No mention of tools or authorship.

Rule 12 is notable: it forbids the *storage formats* the original was forced
into, while rule 9 deliberately keeps *gameplay-affecting* quirks. That is a
precise articulation of the mandate's distinction, arrived at independently.

### GR-R1-015 — How the port replaced hardware waits

**Classification:** `SOURCE-DERIVED` · **Confidence:** high

`docs/ct/native/PLAN.md` §2 and `native/ct/src/system/flow.h` describe an
explicit **coroutine-style wait mechanism** replacing hardware waits:

> *"A routine that waits is a `Flow` routine... read them whole. A wait is an
> explicit, named step. No coroutines, threads, `goto`, or macros that hide a
> step."*

Each multi-frame routine keeps a step index in a flow record; whatever must live
across a wait lives in the record, **never in a local**, and the record *"holds
no pointers, which would lead nowhere from a quick save."* Rules include: set
`step->at` *before* the call that may wait (otherwise the prior step reruns);
arguments of a waiting call must be stable across frames; every exit is
`flow_wait()`, `flow_done()`, or passing on `FLOW_WAITS`. `FLOW_DEPTH = 48`,
`FLOW_KEEP = 192`.

**What was removed** (PLAN.md §2, "Not waits, and gone"): waiting for a part of
a line, for the multiplier, for the sound program's answer, for a transfer.
Retained: waiting for vertical blank or a number of frames. And a principled
rule: *"Work the record spreads over frames only because the console could not
send or unpack it in one is done at once, **unless something is seen or timed by
it**... Where the original stood still for frames while it loaded, with nothing
to see, the native game does not."*

**Interrupt work was relocated**, not removed: *"Interrupt work that belongs to
the game (counters, fades, scrolls, timers, moving tiles) is in the area's frame
work routine. Handlers as such, register shadows and transfer queues are gone."*

**Run-ahead** (`native/ct/src/system/system.h`, `state.h`): the picture is shown
`frames_late` updates ahead (`FRAMES_LATE_MOST = 3`), with all changes put back
before the next real input. *"every variable is in the state by itself... a
pointer in the state has a `STATE_LINK` line... `draw` changes nothing of the
game... an update goes by nothing but the state and the pads. **Random numbers
too: what the original took from a counter of the hardware is taken from the
frame count and the state.**"*

Three state groups: `STATE_OF_GAME`, `STATE_OF_RUN`, `STATE_OF_SOUND` (the last
on the audio thread, unaffected by run-ahead). Quick save is the same memory in a
file. `tools/check_state.py` mechanically finds unregistered state and pointers.

**Implication.** This is the corpus's most valuable comparative material, and it
is fully inspectable without nativeshvc (`GR-R1-001`). Two observations for R4:

- The port's approach to *waits* (explicit named steps, state in records) and to
  *state* (single contiguous block, mechanically audited, no pointers) are both
  directly transferable ideas — as proposals, not decisions.
- Its RNG decision (frame count + state, replacing a hardware counter) is a
  **fidelity-relevant change** that the corpus documents but does not justify in
  detail. Given `GR-R1-010`, R2/R6 must decide this deliberately.

### GR-R1-016 — The port's divergence from the original is enumerated, not hidden

**Classification:** `ESTABLISHED` · **Confidence:** high

`docs/ct/native/ORIGINAL_BUGS.md` is a 195-row table
(`Where (record) | What the original did | What happens now | File`), of which
**10 are explicitly retained** as *"part of the balance"*. Per-area
`docs/ct/native/areas/*.md` (38 files) list every `@routine` with no native
form or merged into another, each with a reason: *hardware only, merged into X,
nothing reaches it, the converter does it*. `field.md` alone lists ~40 such
routines.

`PLAN.md` §6 confirms the mechanism: the lists are per-area and complete.

**Implication.** This is a ready-made divergence inventory for mandate §3.3 and
for R6's owner disposition review. R2 should use it as a seed list rather than
rediscovering divergences. The 10 retained items are the sharpest ones —
upstream decided they were *balance*, and that judgement deserves scrutiny
because it is upstream's, not the original's.

---

## 7. Verification infrastructure

### GR-R1-017 — What the equivalence check does and does not establish

**Classification:** `SOURCE-DERIVED` · **Confidence:** high (of the documented
method) · **PENDING VERIFICATION** (of the claims)

`tools/ct/equiv.py` (30 KB) + `tools/ct/equiv/host.c` (62 KB, 1,468 lines) +
`host.h`. Per `STANDARD.md` §6 and R0's `GR-R0-004`, for each routine and
version it runs the original's bytes in a 65816 interpreter and the C from the
same state, comparing every memory/hardware write in order, all of memory at the
end, and the registers/flags a caller reads.

**Run termination reasons** (`host.c:49`):
`enum { DONE, WILD, BUDGET, ODD, TRAP, STOPPED, AWAY }`. Per-routine reporting
(`host.c:1462`) prints `good / wrong / wild / long / odd / covered N of M`.
Meanings, from the code:

- `WILD` — the state is one the game cannot reach, or an access leaves valid
  bounds. Excluded by hand-written rules (`host.c:560,572,592,632` and others).
- `BUDGET` — the run exceeded its instruction budget (`host.c:127,167,594`).
- `ODD` — unusual but tolerated (e.g. reading its own caller's stack,
  `host.c:301,512,587`).

Default is **1,500 states per routine** (`equiv.py:13`, `--cases N`), reduced to
200 for the US `--linked` pass. States are bred from the furthest-reaching ones
by perturbing what was read just before an untaken branch; **stand-ins** replace
called routines to open paths real callees rarely reach, then re-run with the
real callee when the sides differ.

**Sound driver checking is stronger.** `spcequiv.py` *"runs every instruction"*
and compares *every* access with values read and written. But: *"Of the branches
one goes the same way every time: the test for a negative octave"* (so that
branch is untested), and *"The two timers' counts are random, so **no claim is
made about how long anything takes**."*

**Limits, consolidated** (from `STANDARD.md` §6, the README, and `host.c`):

| Limit | Consequence |
|---|---|
| States are synthetic, not from recorded gameplay | Path coverage is not gameplay coverage |
| Reads not compared individually | A missing/out-of-order read shows only if it changes something |
| C keeps values in variables where the original re-reads memory | **Read-order fidelity is not established** (`GR-R1-010`) |
| 70 US routines (66 JP) have instructions that never ran | Certified only for what ran |
| `--plant` misses some planted faults | The check has known false negatives |
| Non-returning/long routines: first 3,000 writes only | Tail behaviour unverified |
| Excluded-state rules hand-written in `host.c` | Reach bounded by manual judgement |
| Certification is per-revision, per-version | No cross-version or cross-revision transfer |
| SPC timers random: no timing claims | **Audio timing is not verified at all** |
| Assembly and ROM outrank the C | C is subordinate by construction |

**Implication.** The verification is unusually rigorous for a decompilation and
its authors are candid about its limits — more so than most projects in this
space. But per mandate §4, this is finite testing, not proof. R1's operative
conclusion: **the assembly reconstruction and the ROM are the authoritative
evidence for original behaviour; the C is one tier weaker specifically on read
ordering and read side effects.** R2 should prefer `asm/ct` where the two could
disagree, and treat C-only conclusions as `INFERRED`.

All behavioural claims resting on these certifications remain
**`PENDING VERIFICATION`** per OD-R0-02; R1 did not and could not execute them.

---

## 8. Content loading and resource management

### GR-R1-018 — Loading is unpack-on-demand into work RAM

**Classification:** `SOURCE-DERIVED` · **Confidence:** high

`SystemUnpackDataEntry` (`C3:0002`) is the shared unpack door, called from **14
source files**: `world/{script_loads,map_load,native_loads,epoch_dial_graphics}.c`,
`field/{map_layers_load,event_characters,place_setup,tile_graphics_load,event_start}.c`,
`system/scene_loader.c`, `menu/{figure_slots,pictures_made}.c`,
`btlgfx/{last_battle_scene,action_start}.c`.

`SystemUnpackData` (`C3:0557`) decodes a custom format: *"The data begins with
the offset of its closing byte, whose top bits choose between two shapes of run.
Then come groups of eight pieces, each led by a byte of flags, lowest bit first:
a clear bit is a plain byte, a set one a run copied from what is already
unpacked, two bytes with its distance and its length less three."* An independent
implementation of the same format exists in the converters at
`native/ct/tools/convert/cartridge.py` (`unpack_size`).

Callers set `unpack_source`/`unpack_source_bank` and
`unpack_target`/`unpack_target_bank` (typically `0x2000`/`0x7F` for scripts, per
`EventLoadScript`). Event scripts unpack to `0x2000` with a length check
(`ERROR_SCRIPT_TOO_LONG = 0x000F`) and an upper bound `SCRIPT_LIMIT = 0x1700`,
after which the game's own small scripts are appended.

Place entry (`EventStartPlace`, `C0:56A6`) is the resource-reset point: sets the
two line limits, frees sprite slots, palettes and tile rooms, forgets enemy
graphics, clears object and state lists, starts objects and their scripts.

**Implication.** Content loading is *unpack-on-demand*, with explicit per-resource
free lists — a direct consequence of tight work RAM. For a hardware-independent
engine this whole layer is unnecessary (§3.1: no artificial cartridge memory
limits), but the **resource identity and dependency structure** it reveals is
valuable for R3: which resources exist, what references what, and what must be
consistent together.

---

## 9. Subsystem coverage matrix

Depth legend: **A** = audited (architecture + boundaries + key mechanisms, with
source cited) · **B** = inventoried (files, entry points, scope established;
internals sampled) · **C** = identified only (located, not examined).

| # | Subsystem | Depth | Corpus locus | R2 note |
|---|---|---|---|---|
| 1 | Place/field main loop | **A** | `src/ct/field/main_loop.c` | Frame-lock handshake understood |
| 2 | Scene program execution | **A** | `src/ct/scene/scene_main.c`, `system/scene_frame.c` | `main_loop_routine` indirection found |
| 3 | Interrupt handlers (NMI/line) | **A** | `field/field_interrupts.c`, `system/scene_frame.c` | Reentrancy guard understood |
| 4 | Field event interpreter | **A** | `field/event_run.c` + 28 `event_*.c` | Queue, levels, budget recovered |
| 5 | Scene script interpreter | **A** | `system/object_script.c` | 16-word model recovered |
| 6 | Battle logic | **B** | `src/ct/battle/` (57 files, 447 routines) | Timer structure found; damage/tech formulas not examined |
| 7 | Battle display (btlgfx) | **B** | `src/ct/btlgfx/` (87 files, 877 routines) | Service door found; animation scripts not examined |
| 8 | Battle scripts (actions/effects) | **C** | `tbl_C1B88D`, `tbl_C17A6B` | Script format unrecovered |
| 9 | World map | **B** | `src/ct/world/` (59 files, 650 routines) | ~40 state tables found; not individually examined |
| 10 | Menus, shops, saves | **B** | `src/ct/menu/` (55 files, 633 routines) | 12 dispatch tables found |
| 11 | Text and dialogue | **B** | `world/text*.c`, `field/event_dialogue.c`, `tbl_C25903` | Not examined |
| 12 | Audio, S-CPU side | **A** | `src/ct/sound/` | Door and command set recovered |
| 13 | Audio, SPC700 driver | **B** | `src/ct/sound/driver/` (19 files, 152 routines) | Memory map + oddities documented upstream |
| 14 | Rendering: field picture | **B** | `field/{map_*,object_poses,sprite_*,screen_*}.c` (24 files) | Scanline gates found; composition not traced |
| 15 | Rendering: battle picture | **C** | `src/ct/btlgfx/` | Not examined |
| 16 | Sprite/pose animation | **B** | `field/object_poses*.c`, `tile_animation.c` | Line gate found |
| 17 | Palettes and colour effects | **C** | `field/{event_palettes,palette_animation,colour_*}.c` | Not examined |
| 18 | Map scrolling | **C** | `field/map_scroll_*.c` (4 files) | Not examined |
| 19 | RNG | **A** | `battle/battle_random.c`, `field/event_variables.c` | 4 streams + algorithm recovered |
| 20 | Timing and scanline gates | **A** | 4 sites across field/scene/btlgfx | `GR-R1-006` |
| 21 | Self-modifying code | **A** | `config/ct/{overlays,patched}.csv` | 3 forms identified |
| 22 | Content loading / unpacking | **A** | `system/unpack.c`, `scene_loader.c` | Format + 14 call sites |
| 23 | Save games | **C** | `src/ct/menu/` (save routines) | Not examined |
| 24 | Party / progression / stats | **C** | `battle/`, `menu/` | Not examined |
| 25 | Items, equipment, techs | **C** | `tbl_C1DA31`, `menu/`, `battle/` | Not examined |
| 26 | Enemy AI and scripts | **C** | `battle/enemy_*.c` (many) | Not examined |
| 27 | Cinematics / scenes (title, race, endings) | **C** | `src/ct/scene/` (37 files) | Only `scene_main` examined |
| 28 | Error handling | **B** | `field/error_screen.c`, `EventUnusedCommand` | Error numbers found |
| 29 | Version differences (US/JP) | **B** | `VER()`, `config/ct/ram/jp.csv`, `tools/ct/versions.py` | Mechanism understood; specifics not enumerated |
| 30 | Verification infrastructure | **A** | `tools/ct/equiv*`, `spcequiv.py` | Reach and limits established |

**Coverage: 10 A, 11 B, 9 C.** This is honest, not uniform. R1's remit was
architecture and subsystem boundaries, which the A and B tiers deliver; the C
tier marks what R2 must open. Subsystems 6, 7, 9, 10 are large (447–877 routines
each) and are the natural R2 work units.

---

## 10. Discovered subsystems beyond the owner's list

The owner's brief asked that additional subsystems be identified rather than
treating the list as exhaustive. Found during inspection:

| Discovery | Why it matters |
|---|---|
| **Eight-level script priority with saved positions** (`GR-R1-009`) | Not in the brief. This is how conversations interrupt and resume NPC idle behaviour — genuine gameplay composition. |
| **Scanline-gated throughput** (`GR-R1-006`) | Not in the brief. Cross-cuts events, animation, battle effects, and window wipes. |
| **Shared aliased work RAM** (`GR-R1-004`) | Not in the brief. Refutes the area-taxonomy-as-modules assumption. |
| **Hardware counters as visual noise** (`GR-R1-011`) | Not in the brief. A clean case for discarding mechanism. |
| **Two independent battle RNG counters** (`GR-R1-010`) | The "aside" counter exists specifically so one draw does not advance the other — an observable design. |
| **Demonstration-battle determinism** (`battle_setup_flags & 0x20`) | RNG returns the low bound always; a debug affordance that is nonetheless observable. |
| **`C1FFFF` test button switch** | *"0 in the game as sold"* — dormant debug code inside shipped ROM. |
| **`WaitEchoTime` stack-exhaustion defect** (`GR-R1-013`) | A real crash bug retained in the reconstruction and, per PLAN.md §5 rule 9, in the port (*"The sound is the exception"*). |
| **Voice sharing between song track and effect** (`t` and `t+16` share a voice) | A resource constraint that may be observable behaviour or hardware artifact. |
| **`EventRunPlaceScript` ignores waits** | The place script runs to completion in one go — a different execution model from object scripts. |
| **Run-ahead with mechanical state auditing** (`GR-R1-015`) | The port's solution to input latency; `check_state.py` enforces it. |

---

## 11. Open questions

### Carried forward from R0, updated

| ID | Question | R1 status |
|---|---|---|
| Q5 | Why did upstream preserve event bytecode? | Still open. Per OD-R0-05 not binding. R1 adds: two interpreters with different models (`GR-R1-009`), so any translation target must accommodate both. |
| Q6 | Does the C's read-ordering weakness affect RNG/timing/interrupts? | **Substantially answered: yes for RNG.** `GR-R1-010` establishes four streams, carry-over state, and a division-based algorithm where read order determines consumed bytes. Timing: `GR-R1-017` confirms no timing claims for audio. Interrupt-sensitive paths still open. |
| Q9 | How much of `config/ct/ram/*.csv` is game state vs hardware scratch? | **Partly answered:** a large fraction is *shared, time-multiplexed scratch* (`GR-R1-004`). Full per-address audit remains R2. |

### New from R1

| ID | Question | Phase |
|---|---|---|
| **Q11** | Is the scanline gate (`GR-R1-006`) load-bearing for observable behaviour, or a frame-slack artifact? Determines whether a fixed command budget suffices. | R2 |
| **Q12** | Which of the 53,727 aliased bytes are genuine game state that must survive a save, versus transient scratch? | R2, R4 |
| **Q13** | Are the original's voice/sound contention limits observable behaviour or hardware artifact? `ORIGINAL_BUGS.md` shows upstream removed one. | R2, R6 |
| **Q14** | What is the battle action/effect script format (`tbl_C17A6B`, `tbl_C1B88D`)? Needed before battle fidelity can be assessed. | R2 |
| **Q15** | How do US and JP versions differ in the subsystems R2 will recover? `config/ct/ram/jp.csv` is only 9 lines; `tools/ct/versions.py` holds the real match. | R2 |
| **Q16** | Do the 10 bugs upstream retained as "balance" reflect the original's intent, or upstream's judgement? Each needs owner disposition. | R6 |

---

## 12. Completion criteria and disposition

| Criterion | Status | Evidence |
|---|---|---|
| Original execution architecture established | **Met** | `GR-R1-003` — three nested levels, each characterised |
| Subsystem boundaries identified | **Met** | §9 coverage matrix, 30 subsystems |
| Global state ownership and interdependencies | **Partly met** | `GR-R1-004` establishes the *model* (aliased, not partitioned); the per-address audit is R2 |
| Field event interpreter and scheduling | **Met** | `GR-R1-009` — queue, priority levels, budget, two interpreters |
| Battle execution and presentation | **Partly met** | `GR-R1-012` — logic/display split, 13-timer scheduling; formulas and scripts not examined |
| Rendering, animation, scene composition | **Partly met** | Scanline gates (`GR-R1-006`, `GR-R1-011`) found; composition not traced |
| Audio sequencing, synthesis, playback | **Met (architecture)** | `GR-R1-013` — door, command set, SPC memory map, retained defects |
| RNG and read-order dependencies | **Met** | `GR-R1-010` — four streams, algorithm, special cases |
| Interrupt-driven behaviour and timing | **Met** | `GR-R1-003`, `GR-R1-005`, `GR-R1-006` |
| Self-modifying code, dynamic paths | **Met** | `GR-R1-007` — three forms identified |
| Content loading and resource management | **Met** | `GR-R1-018` — format, 14 call sites, reset point |
| Original vs reconstructed C vs native remaster | **Met** | `GR-R1-014`, `GR-R1-015`, `GR-R1-016`, `GR-R1-017` |
| Extent of native coupling to SNES abstractions | **Met** | `GR-R1-001`, `GR-R1-014`, `GR-R1-015` — answered without nativeshvc |
| Verification coverage, assumptions, limitations | **Met** | `GR-R1-017` — 10 documented limits consolidated |
| Additional subsystems discovered | **Met** | §10 — 11 items |
| Subsystem coverage matrix maintained | **Met** | §9, with honest A/B/C depth |
| Corpus unmodified | **Met** | Read-only throughout; `GIT_OPTIONAL_LOCKS=0` |

### Disposition: **CONDITIONAL PASS**

**Pass.** R1 establishes the original's execution architecture, its state model,
both script interpreters, its RNG, its timing dependencies, its self-modifying
code, its audio architecture, its content-loading layer, and the real reach of
upstream's verification. Every item in the owner's brief is answered from corpus
evidence, with nativeshvc inspection unnecessary. 30 subsystems are indexed with
explicit depth.

**Conditional on:**

1. **Coverage depth, not correctness.** 9 of 30 subsystems are `C` (identified
   only). Battle formulas, battle scripts, enemy AI, items/techs, saves,
   cinematics, palettes, and map scrolling are unexamined. This is R2's work and
   is stated openly rather than glossed.
2. **All behavioural claims are `PENDING VERIFICATION`** per OD-R0-02. R1
   performed no execution; upstream's equivalence claims are reported with their
   own limits preserved (`GR-R1-017`).
3. **R2 planning must absorb two structural corrections**: no memory-based
   subsystem isolation (`GR-R1-004`), and scanline-gated throughput
   (`GR-R1-006`). Neither was anticipated, and both affect how semantic recovery
   is organised.

**Recommendation.** Proceed to R2 (hardware-independent semantic recovery),
organised by the §9 matrix with `C`-tier subsystems first, and structured
around **address-scoped** state analysis rather than the area taxonomy. The four
`A`-tier findings on RNG, timing, interrupts, and self-modifying code give R2 a
firm basis.
---

# Part II — Owner disposition (added after the R1 audit)

Recorded 2026-12-29, after the R1 disposition above was presented. **The audit
in Part I and its CONDITIONAL PASS disposition are preserved exactly as filed.**
This part is an addition, not a revision; nothing above has been rewritten.

## OD-R1-01 — GLM formatting category

**Closes Q10.** Removal of the inherited `<GLM/>` include category is **accepted**.
GLM is **neither authorised nor prohibited**. Its potential use may be investigated
during modern engine architecture research (R4) if justified by actual
requirements.

**Q10 is resolved and closed.** R0's raised question is retired; no action
follows from it. GLM may re-enter consideration in R4 on merit, as an ordinary
dependency candidate subject to mandate §2.

## OD-R1-02 — Original memory organization

**`GR-R1-004` accepted** as a significant architectural research finding.

Rulings:

- The original's area taxonomy, RAM layout, address aliases, and temporary
  reinterpretation of storage **shall not dictate** Gorgon Ritcher's subsystem
  boundaries or native state representation.
- Original state analysis **shall be conducted by address, execution context,
  ownership, lifetime, and semantic purpose**.
- **Native state representation remains an R4 architectural decision.**

Required investigation, recorded as R2 obligations:

| # | Investigation | R2 home |
|---|---|---|
| a | Persistent and transient state | PKG-STATE |
| b | Context-dependent address interpretation | PKG-STATE |
| c | Overlapping state lifetimes | PKG-STATE |
| d | State initialization and invalidation | PKG-STATE |
| e | Cross-subsystem reads and writes | PKG-STATE, cross-subsystem model |
| f | Scene-dependent state ownership | PKG-STATE, PKG-SCENE |
| g | Intentional communication through shared storage | PKG-STATE |
| h | Observable behaviour arising from storage reuse | PKG-STATE |
| i | Save-state and persistence implications | PKG-STATE, PKG-SAVE |

Two cautions are recorded as standing constraints, not suggestions:

- **Distinguish incidental storage aliasing from intentional semantic coupling.**
  R1 established that aliasing is pervasive (`GR-R1-004`) but did **not**
  establish that any particular alias is semantically intentional. Both are
  possible and must be decided per location, not assumed.
- **Do not assume all aliasing can be eliminated without behavioural
  consequences until its usage has been investigated.** R1's own framing noted
  aliasing may be an artifact of flat work RAM; that remains a hypothesis. The
  owner's instruction is stricter than R1's inference and governs: no
  de-aliasing is assumed anywhere in R2.

## OD-R1-03 — Hardware-dependent execution budgets

**`GR-R1-006` and Q11 receive dedicated R2 investigation** (PKG-TIMING).

Required recoveries:

- Event interpreter throughput.
- Sprite pose processing.
- Deferred execution.
- Frame-to-frame continuation.
- Scheduling fairness and priority.
- Event synchronization.
- Animation timing.
- Scene transitions.
- Behaviour under unusually heavy workloads.

And the central determination: **whether these limits are incidental hardware
workload management, observable gameplay constraints, or a combination of both.**

Two symmetric prohibitions, recorded because either error would be costly:

- **Do not assume unrestricted modern execution is behaviourally equivalent.**
- **Do not assume Gorgon Ritcher must reproduce scanline counters or emulate
  SNES processing budgets.**

The objective is stated as: *establish hardware-independent behavioural
requirements sufficient to preserve any load-bearing scheduling semantics.*
This is a better formulation than R1's, which framed the question as
"load-bearing or artifact" — a binary that the owner's "combination of both"
corrects. R2 must be able to conclude *partly*.

## OD-R1-04 — Field and battle interpreters

**Ruling:** the field and battle interpreters **shall be investigated as distinct
execution models**. Do not assume a single shared execution architecture merely
because both interpret scripted instructions.

- **Field interpreter** (`PKG-EVENT`): recover complete semantics of the eight
  priority levels, saved execution positions, interruption, suspension,
  resumption, and interaction with NPC behaviour.
- **Battle interpreter** (`PKG-BSCRIPT`): investigate equivalent execution
  properties independently.
- **Luau remains the authorised embedded scripting language. Direct translation
  of original bytecode into Luau remains an unapproved implementation
  strategy.**

This sharpens `GR-R1-009`. R1 observed that the two interpreters differ in word
width, yielding, scheduler, and state layout; the owner now makes it a standing
requirement that R2 not merge them analytically. Note that R1's `GR-R1-009`
compared the **field** interpreter against the **scene program's** interpreter.
The **battle** script interpreter (`tbl_C17A6B BattleGfxScriptCommand`,
`tbl_C1B88D BattleScriptAction`) was only `C`-tier in R1 and is a third model,
not yet characterised. R2 must not infer its properties from the other two.

## OD-R1-05 — Random number generation

**`GR-R1-010` accepted** as an important finding. Each of the four streams is to
be investigated **independently** (`PKG-RNG`):

- Initialization and seeding.
- Internal state representation.
- State advancement.
- Consumers and call sites.
- Read ordering.
- Conditional consumption.
- Cross-subsystem interactions.
- Persistence and restoration.
- Observable gameplay consequences.

Requirements:

- Distinguish requirements for **original behavioural fidelity** from incidental
  implementation details.
- **Do not consolidate the streams** or substitute modern RNG without establishing
  the compatibility implications.

The owner's list adds two dimensions R1 did not examine: **persistence and
restoration** (does RNG state survive a save?) and **conditional consumption**
(when is a draw skipped, and does that shift later draws?). Both are directly
relevant to `GR-R1-010`'s finding that read order determines consumed bytes, and
both are registered as R2 work.

## OD-R1-06 — Coverage limitations

The R1 coverage matrix is accepted as an **accurate statement of current research
depth, not as a declaration of complete subsystem understanding**.

- **All 30 identified subsystems remain within project scope.**
- The nine identified-only subsystems receive **priority** during R2: battle
  formulas, battle scripts, enemy AI, items, techs, saves, cinematics, palettes,
  scrolling.
- **The 11 inventoried subsystems must also receive substantive semantic
  recovery. Previously audited subsystems are not exempt from R2 requirements.**

That last point corrects a drift in R1's recommendation. R1 proposed organising
R2 "with `C`-tier subsystems first", which implied `A`-tier subsystems were
finished. They are not: `A` means *architecture audited*, not *semantics
recovered*. R1's `A` tier established boundaries and mechanisms, not the
subsystem's behavioural specification. **R2 treats all 30 as requiring semantic
recovery**, with the nine `C`-tier ones additionally needing basic characterisation
before semantics can be recovered at all.

The owner also requires reconciling the nine named categories against the actual
matrix, and investigating additional subdivisions or dependencies discovered
during research. That reconciliation is recorded in R2's package plan.

## OD-R1-07 — Verification status

ROM-dependent verification blockers remain acknowledged.

**A strict six-way distinction must be maintained** between:

1. Statically established implementation facts.
2. Statically derived behavioural semantics.
3. Upstream-reported verification.
4. Independently executed verification.
5. Inferences requiring runtime confirmation.
6. Unresolved behavioural questions.

The governing principle: *static research may establish strong evidence without
execution, but must not be represented as independently verified runtime
behaviour.*

**A persistent register of required future verification activities must be
maintained.** This supersedes R0's informal "pending verification" markers with a
single tracked register. See `VERIFICATION-REGISTER.md`.

This is a real tightening of R0's practice. R0 used `PENDING VERIFICATION` as a
binary flag; the owner requires six distinct epistemic states. R1's findings
mix them — for example `GR-R1-017` reports upstream's checking method (state 3)
alongside R1's own source inspection (state 1). R2 must label at that
granularity.

## Updated outstanding question register

Supersedes the register in Part I §11. Retained IDs; dispositions updated.

| ID | Question | Disposition after OD-R1 |
|---|---|---|
| Q5 | Why did upstream preserve event bytecode? | Open. Not binding (OD-R0-05). R2 must not merge interpreters (OD-R1-04). |
| Q6 | Does the C's read-ordering weakness affect RNG/timing/interrupts? | Answered for RNG (`GR-R1-010`). Timing and interrupt paths remain; folded into PKG-RNG and PKG-TIMING. |
| Q7 | Disposition of ~185 fixed and 10 retained original bugs? | R6. Seed list identified (`GR-R1-016`). |
| Q8 | Which of the 36 `parts.h` categories map to hardware-independent content? | R3. Examination authorised (OD-R0-05). |
| Q9 | How much of `config/ct/ram/*.csv` is game state vs hardware scratch? | **Partly answered.** Full per-address audit is now PKG-STATE with nine required dimensions (OD-R1-02). |
| Q10 | Is GLM authorised? | **CLOSED** by OD-R1-01. |
| Q11 | Is the scanline gate load-bearing? | **Promoted.** Dedicated R2 package (PKG-TIMING) with nine required recoveries (OD-R1-03). Must be able to conclude "partly". |
| Q12 | Which aliased bytes are genuine save-visible state? | PKG-STATE (dimensions a, c, i). |
| Q13 | Are voice/sound contention limits observable or hardware artifact? | R2 audio package; feeds R6 disposition. |
| Q14 | What is the battle action/effect script format? | PKG-BSCRIPT (OD-R1-04 treats it as a third distinct model). |
| Q15 | How do US and JP versions differ per subsystem? | R2, all packages. Version-difference category is mandatory per §4 item 15. |
| Q16 | Do the 10 retained bugs reflect original intent or upstream judgement? | R6. |

## R1 closure status

**R1 is closed.** Disposition CONDITIONAL PASS, accepted by the owner on
2026-12-29. Acceptance is of the audit and its honest statement of depth; per
the owner's covering note it is **not** acceptance of incomplete subsystem
research, and **not** verification of original gameplay behaviour.

Seven owner decisions recorded above. Q10 closed. Q11 promoted to a dedicated
package. Nine investigation obligations added for state, timing, interpreters,
and RNG. A persistent verification register is required from R2 onward.

R2 is authorised.
