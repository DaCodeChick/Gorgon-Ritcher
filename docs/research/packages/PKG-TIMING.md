# PKG-TIMING — Scanline Budgets, Scheduling, and Waits

| Field | Value |
|---|---|
| Package | PKG-TIMING |
| R1 matrix rows | 20 (Timing and scheduling), with 4, 6, 7 |
| R1 depth | A → **semantics recovered** |
| Status | **Semantics recovered; one question answered, one narrowed** |
| Mandated by | OD-R1-03 (Q11) |
| Corpus | `CT@6d93df1` |
| Requirements | `REQ-TIMING-001` … `REQ-TIMING-011` |

## Answer to Q11

**Partly load-bearing, and the two parts are separable.** R1 asked whether the
scanline limit is an incidental throughput constraint or an observable gameplay
mechanic. The answer is that they are **different constraints**, and the question
conflated them:

| Constraint | Verdict | Reason |
|---|---|---|
| **Frame-locked pacing** (`frame_ready`) | **Load-bearing, and a hardware mechanism** | Correctness. It prevents drawing a partial frame. `HW-MECH`, disappears with the machine. |
| **The scanline-72 event gate** | **Load-bearing and semantically observable** — but *not* as a throughput limit | It bounds how far a script runs per turn, which is a **fairness** property. |
| **The scanline-120 pose gate** | **Incidental** | A rendering deadline for sprite poses; missing it defers to the next frame with no state change. |
| **Scanline reads inside the SPC700 driver** | **Load-bearing, hardware-coupled** | Sample-rate-critical playback. Excluded from Gorgon Ritcher by mandate §3.1. |

**Neither of the owner's two framings is quite right.** The brief permits
"load-bearing, incidental, partly load-bearing, or a mixture". The finding is a
mixture in which the *same constant* (`scanline_limit`, 72) serves a fairness role,
and the real throughput constraint lives elsewhere entirely.

**The important correction to `GR-R1-006`:** R1 treated the scanline limit as
throughput gating. R2 establishes that **field scripts do not run continuously at
all.** They run in **turns**, on a per-object frame countdown. The scanline limit
does not throttle a continuous process — it bounds a single turn's extent. That is
a materially different mechanism with different modern requirements.

---

## 1. The turn scheduler (principal finding)

`GR-R1-009` established that field scripts "stop at scanline 72". It did not
establish *why scripts stop at all*. The mechanism is
`EventQueueObjects` (`CT@6d93df1:src/ct/field/event_run.c:99-125`, `C0:59D9`).

### State

| Property | Value | Evidence |
|---|---|---|
| Delay | `object_script_delay[2×obj]`, u8 at `7E1000` | `config/ct/ram/field.csv:276` — *"frames from one turn of an object's script to the next; bit 7: the script is switched off"* |
| Countdown | `object_script_countdown[2×obj]`, u8 at `7E1001` | `field.csv:277` — *"frames still to go until the object's script has its next turn"* |
| Queue | 1-byte linked list, first/last object | `GR-R1-009` |
| Commands per turn | `script_commands_a_turn` at `7E0168` | `field.csv:94` — *"commands a script may do in one turn, set when a place starts"* |

### The cycle (S1)

`CT@6d93df1:src/ct/field/event_run.c:99-125`. Every frame, for every object:

```
if (object_script_delay & 0x80)   -> script switched off, never due
else:
    due = (object_script_countdown == 0)
    if not due: due = (--object_script_countdown == 0)     // decrement even when not due
if due: join the queue
```

Queue insertion (`event_run.c:110-125`):

- **The leading character goes to the FRONT** of the queue.
- All other objects go to the **BACK**.
- Objects **already in the queue are left alone** — no duplicate insertion.
- The header records a subtle reason: *"The leading character is only looked for at
  the front: were he further back, he would be linked in a second time."*
- Objects taken out of play are **passed over** without joining.
- An empty queue is replaced outright (`queue_alone`, `event_run.c:81-86`).

**Countdown restart** (`event_run.c:76-79`) — `restart_countdown` reloads the
countdown from the delay when the object joins the queue or is placed at the front.

### Consequences

**1. Script timing is in frames-but-not-frames.** An object's script advances once
every `object_script_delay` frames. A wait of N turns is N *script turns*, not N
frames. **This is the mechanism that makes event timing resolution-independent.**

**2. The countdown decrements even when the script is not running** — the
decrement at `event_run.c:109-111` happens unconditionally in the not-due branch.
An object's countdown is therefore always in step with the frame clock, whether or
not it has anything queued.

**3. Bit 7 is a per-object enable**, separate from the queue. A script can be
switched off without being removed from its data.

**4. The leading character's front-of-queue insertion is a fairness decision, not
an optimisation.** It guarantees the player's avatar gets the earliest available
turn. This is `ESSENTIAL` — it determines who acts first when several objects come
due together.

## 2. The scanline gate, correctly located

`CT@6d93df1:src/ct/field/main_loop.c:124-159` (`GR-R1-006`) bounds a **single
turn's** command count. Combined with the scheduler above, the field event model
is:

```
per frame:
    decide which objects are due              (turn scheduler)
    for each due object, run up to
        script_commands_a_turn commands,      (per-turn command cap)
    until the turn ends, a wait is hit,
    or scanline passes 72
```

**Three separate bounds exist**, and R1 identified only the third. Each is verified
at its own site:

| Bound | Mechanism | Scope | Verified at |
|---|---|---|---|
| Commands per turn | `script_commands_left` reloaded from `script_commands_a_turn` at each turn's start; loop runs while `--left != 0` | default **5**, set at place start | `event_run.c:189-201`; `place_setup.c:294` |
| Turn cadence | `object_script_countdown` reaching 0, reloaded from `object_script_delay` | per object, in frames | `event_run.c:99-125` |
| Scanline extent | `scanline_limit` = 72 | per turn, wall clock | `main_loop.c:124-159` |

**The per-turn command bound is explicit in code** (S1)
`CT@6d93df1:src/ct/field/event_run.c:189-201`:

The routine **renews the command budget from the per-turn allowance**, reads the object's
saved position, then executes commands in a loop. The loop continues **while the command
reports continuation and the decremented budget is nonzero**. The object's position is
written back afterwards.

Two bounds are visible: the budget renews each turn, and the loop cannot exceed it.

The budget is **renewed at every turn**, so it is a per-turn cap and not a lifetime
 allowance. Its default is **5** (`place_setup.c:294`, `wr8(script_commands_a_turn,
 5)`), matching the `GR-R1-009` note that scripts run "5 commands per turn". R1
 recorded the number; R2 establishes **where it is enforced and that it is
 renewable per place**.

**The scanline bound is the odd one out.** The first two are semantic — they define
*when* work happens. The third is a wall-clock deadline for the frame's remaining
time. **This is the answer to Q11's throughput framing: the scanline limit is a
deadline, not a budget, and the semantic pacing is carried entirely by the other
two.**

## 3. Waits — the yielding mechanism

`CT@6d93df1:src/ct/field/event_waits.c:24-36` (`wait_turns`).

A wait command returns one of two results, and the distinction is the whole
mechanism:

A command handler reports continuation through a flag alongside the next position:

- **continue** — *"the script goes on there at once"*;
- **stop** — *"the object is done for this frame, and goes on there."*

The same position is returned either way; **only the flag differs**.

The carry bit carries this. **A wait does not spin — it ends the object's turn and
yields the frame.** No CPU time is consumed while waiting.

### The resumed-wait correction

`wait_turns` has a third branch that is easy to miss and matters:

While the wait counter has not reached its target, the counter is cleared and the command
is reported as **continuing at its own position** — so the **same command is re-read at
once**, and the wait **does not consume a turn**.

The header explains it: *"If the count is past the length already, which happens
when another wait was cut off, it starts again at 0 and the same command is read
once more at once."*

**A wait can be cut off** by another wait, and the counter can then exceed the
requested length. On re-entry the code detects this and **restarts the count
immediately**, consuming no turn. This is a real edge case in the original's
behaviour. Classified `DEFECT`-adjacent but **behaved-around**: the code handles it
deliberately. Recorded as `ESSENTIAL` with the edge case noted.

### Wait durations

| Command | ID | Turns | Definition line |
|---|---|---|---|
| `EventWait` | `$AD` | operand | `event_waits.c:46` |
| `EventWait4` | `$B9` | 4 | `event_waits.c:62` |
| `EventWait8` | `$BA` | 8 | `event_waits.c:74` |
| `EventWait32` | `$BD` | 32 | `event_waits.c:84` |

All share `wait_turns`. The fixed-duration variants are `EventWaitTurns(n, y)`
wrappers — mechanical, `HW-MECH`.

## 4. Frame locking — the hardware mechanism

`CT@6d93df1:src/ct/scene/scene_main.c:192-198`:

Two empty loops: the first spins **while** the vertical-blank flag is set, the second spins
**until** it clears. Neither does any work between tests. This is a hardware spin-wait —
there is no semantic content in the waiting itself, only in its completion.

**A spin-wait on the display's vertical-blank flag**, waiting for blank to end then
for it to begin. `HW-MECH`, unambiguously. It has no behavioural content: it exists
because the SNES displays what work RAM holds and writing it mid-frame would tear.

144 `while (rd8(...))` spin sites exist across `src/ct`; the same pattern with
`frame_ready` (`7E09F1`, *"one when the interrupt has finished and work can start"*)
appears in `field/frame_interrupt.c` and `field/frame_tasks.c`.

**All of this disappears under the mandate.** A modern engine has its own frame
pacing; recovering a blank-flag spin would be recreating the machine
(mandate §3.1, `HW-MECH` exclusion).

## 5. The interrupt handshake (mechanism, not semantics)

`GR-R1-003`/`GR-R1-005` established the structure: the frame loop writes work, the
vertical-blank interrupt displays it, `frame_ready` gates the next write.

The **semantically load-bearing** part is `GR-R1-005`'s double-buffering rule:
*"Task-list changes take effect next frame."* That is a **semantic guarantee about
when changes become visible**, not about hardware. It survives.

The handshake itself does not.

## 6. The scanline-120 pose gate

`CT@6d93df1:asm/ct/render.s:3300-3306` (`pose_line_limit = 120`).

**Incidental.** Missing it leaves the pose group for the next frame with no state
change. Contrast with the event gate, which truncates a turn's work.

## 7. Requirements

| ID | Requirement | Class | Evidence | State |
|---|---|---|---|---|
| **REQ-TIMING-001** | Field scripts execute in turns on a per-object frame countdown, not continuously. | ESSENTIAL | `event_run.c:99-125` | S1 |
| **REQ-TIMING-002** | Each object has its own frame interval between turns; a script can be switched off independently of queueing. | ESSENTIAL | `field.csv:276`; `event_run.c:108` | S1 |
| **REQ-TIMING-003** | When several objects are due in the same frame, the leading character is queued first and all others at the back. Objects already queued are not duplicated. | ESSENTIAL | `event_run.c:110-125` | S1 |
| **REQ-TIMING-004** | A wait ends the object's turn and yields the frame. It never consumes CPU while waiting. | ESSENTIAL | `event_waits.c:6-15` | S1 |
| **REQ-TIMING-005** | Event wait durations are measured in the object's script turns, not in frames or real time. | ESSENTIAL | `event_waits.c:24-36` | S1 |
| **REQ-TIMING-006** | A wait interrupted by another wait leaves its counter past the requested length; on re-entry the count restarts immediately, consuming no turn. | ESSENTIAL | `event_waits.c:31-34` | S1 |
| **REQ-TIMING-007** | A turn is bounded by a per-turn command cap, renewed at each turn's start and defaulting to 5, and separately by a frame-time deadline. The two bounds are independent. | ESSENTIAL | `event_run.c:189-201`; `place_setup.c:294`; `main_loop.c:124-159` | S1 |
| **REQ-TIMING-008** | Task-list and script changes take effect on the following frame, never the current one. | ESSENTIAL | `scene_frame.c:56-85` (`GR-R1-005`) | S1 |
| **REQ-TIMING-009** | An object's countdown advances with the frame clock whether or not its script is running. | ESSENTIAL | `event_run.c:109-111` | S1 |
| **REQ-TIMING-010** | Blank-flag spin-waits and their handshake are hardware mechanisms and must not be recreated. | HW-MECH | `scene_main.c:192-198` | S1 |
| **REQ-TIMING-011** | The pose deadline is incidental: missing it defers rendering with no state change. | INCIDENTAL | `render.s:3300-3306` | S1 |

### Explicitly not required

- **Not required:** the vertical-blank spin, the `frame_ready` handshake, interrupt
  latency, or SNES per-scanline processing budgets (mandate §3.1).
- **Not required:** scanline 72 or 120 as *constants*. They are the original's wall
  clock. What is required is **REQ-TIMING-007's structure**: a per-turn command cap
  and a per-turn deadline. The numbers are not.
- **Not required:** `OPVCT`/`SLHV` reads anywhere. They are hardware counters.

**The decisive consequence for R2:** a modern engine with unlimited throughput still
needs REQ-TIMING-001…006, because those are *semantic* pacing rules. Unlimited
throughput would make REQ-TIMING-007's deadline branch unreachable, which is a
**behavioural difference the owner must decide on**, not a free speedup. Recorded
as `REQ-TIMING-012` below.

| ID | Requirement | Class | Evidence | State |
|---|---|---|---|---|
| **REQ-TIMING-012** | Whether unbounded throughput is acceptable is **undetermined**: the original truncates a turn's work when the frame's time runs out, so a faster engine could complete work the original could not. | UNRESOLVED | `main_loop.c:124-159` | S6 |

This is the concrete form of the owner's caution that "neither unrestricted modern
execution nor scanline emulation is automatically equivalent."

## 8. Open questions after this package

**Q11 — resolved in part.** The throughput framing is answered: the scanline limit
is a deadline, semantic pacing is elsewhere, and the two must be separated. What
remains unresolved is REQ-TIMING-012.

**New, Q17.** `object_script_delay` values are **per-object and set by content**
(scripts and place setup). Their *distribution* across real objects — how fast
typically, what range — is content data, not code. The corpus does not supply it.
This limits any claim about how the cadence feels in play. Registered as **VER-023**.

**New, Q18.** Whether `script_commands_a_turn` is ever set to something other than
the default of 5 is undetermined. It is written at place start
(`place_setup.c:294`) from code, but whether any place overrides it afterwards is
content-dependent. Registered as **VER-024**.

## 9. Evidence limitations

| Limitation | Effect |
|---|---|
| Delay values are content | Cadence *distribution* unknown (Q17). Structure known, numbers not. |
| Per-place command cap from content | Default unknown (Q18). |
| Nothing executed | All S1/S2/S6. No S4. |
| SPC700 timing excluded | Mandate §3.1. Its `OPVCT` reads are not analysed further. |

## 10. Required future verification

| ID | Activity | Target |
|---|---|---|
| VER-023 | Determine the range of `object_script_delay` across real objects | needs ROM content |
| VER-024 | Determine per-place values of `script_commands_a_turn` | needs ROM content |
| VER-025 | Confirm a turn can actually be truncated by the frame deadline in play | S5 → S2 |
| VER-026 | Confirm the cut-off-wait restart path is reachable in practice | S5 → S2 |