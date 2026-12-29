# PKG-EVENT — The Field Event Interpreter

| Field | Value |
|---|---|
| Package | PKG-EVENT |
| R1 matrix row | 4 (Event scripts) |
| R1 depth | A → **semantics recovered** |
| Status | **Execution model recovered; encoding deliberately not treated as binding** |
| Mandated by | OD-R1-04 |
| Corpus | `CT@6d93df1` |
| Requirements | `REQ-EVENT-001` … `REQ-EVENT-021` |

## Purpose

This package recovers the **behavioural contract** of the field event interpreter,
as distinct from its instruction encoding. Per the owner's continuation brief:

> Recover the behavioral contract of the interpreter independently of its original
> instruction encoding and storage representation.

The contract is recovered below in terms of a **preemptive, level-prioritised,
non-blocking coroutine system over per-object script positions**. Nothing in it
depends on bytes, opcodes, or the way scripts are stored. The encoding is documented
where it is evidence, but is never presented as a requirement.

## Summary

`GR-R1-009` characterised the field interpreter as "byte-oriented, queued with
per-object delay, 5 commands per turn, 8 priority levels with saved positions".
R2 recovers what those eight levels **actually are**, and finds they are not a
priority queue at all.

**The principal finding: the eight levels are a call stack, not a scheduler
priority.** Each object has an 8-deep stack of saved script positions. "Priority"
describes *nesting depth*, not urgency of dispatch. The object scheduler
(`PKG-TIMING`) is entirely separate and knows nothing about levels.

This distinction is load-bearing for any reimplementation. Treating the levels as
scheduler priorities would produce a system that dispatches incorrectly.

---

## 1. The two-layer structure

Two mechanisms compose, and separating them is the whole recovery:

| Layer | Question it answers | Recovered in |
|---|---|---|
| **Object scheduler** | Which object's script runs *this frame*? | `PKG-TIMING` §1 |
| **Level stack** | Which of *that object's* functions runs, and what resumes after? | this package |

They are independent **in their choice of work**: the scheduler picks an object, the
stack picks a function within it.

They are **not** independent in *state*. Engine preemption resets the scheduler's
countdown; content preemption does not. See §4 — that is the one point of contact,
and it is easy to miss because the two entry paths sit in different files.

**`REQ-EVENT-001`.**

## 2. The level stack (principal finding)

### Structure

| Property | Value | Evidence |
|---|---|---|
| Per-object current level | `object_script_level`, u8 at `7E1C00` | `config/ct/ram/field.csv:318` — *"level of the function the object's script is at, 0 the most urgent; 7: nothing running"* |
| Saved positions | `saved_script_positions`, **512 u16** at `7F0580` | `field.csv:523` — *"for each of the eight levels, where each object's script goes on after an interruption; 0: nothing saved"* |
| Stride | `LEVEL_BYTES = 0x80` (128 words = 64 objects) | `CT@6d93df1:src/ct/field/event_functions.c:10` |
| Depth | 8 levels, 0…7 | `event_functions.c:9` (`IDLE_LEVEL = 7`) |
| Functions per object | **16** | `event_functions.c:1-3` header |

512 = 8 levels × 64 objects. **The stack depth is 8 and the object count is 64.**
Both are hard bounds in the structure, not in any algorithm.

### Layout: level-major, not object-major

The slot for (level, object) is `level * 128 + object`
(`event_functions.c:13-20`, `saved_slot()`). **All objects' slots for level 0 are
adjacent**, then all for level 1, and so on.

This is a *hardware mechanism* — a stride that makes `level * 0x80` computable by
shift rather than multiply, and matches the 65816's zero-page/`WRMPY` idioms. It
has **no behavioural content**. `REQ-EVENT-002` records it as `HW-MECH`.

### Semantics

**Calling a function** (`begin_function`, `event_functions.c:36-49`):

```
save the caller's current script position into the slot for the level being left
set the object's script position to the new function's start
set the object's current level to the requested level
clear object_command_under_way and object_steps_left
```

**Returning** (`EventReturn`, `event_functions.c:84-101`, command `$00`):

```
if level == 7:  stay here forever, do not go on        (nothing to return from)
clear the slot for the level being left
scan slot += 128  (i.e. level 1, 2, 3 ... 7), incrementing the object's level,
    until a slot holds a nonzero position
resume there
```

**The scan direction is the key to what the levels are.** `EventReturn` walks from
the current level toward *higher numbers* — toward *less urgent*. It therefore
unwinds in **reverse order of urgency**, which is exactly **stack unwinding**. A
function entered at level 3 is resumed only after everything entered at levels 0, 1
and 2 has finished.

**This is a call stack with a fixed depth of 8.** Level 0 is the innermost.

`REQ-EVENT-003`, `REQ-EVENT-004`.

### Level 7 means "nothing running"

At level 7, `EventReturn` returns `{ y, false }` — it stays at the command and
**never continues**. The header states it: *"At level 7 there is nothing to go
back to, and the command stays where it is as the object's rest."*

Level 7 is thus both the initial state and the exhausted state. `GR-R1-009`'s
note that `EventRestartObject` sets level to 7 — *"nothing running"* — is confirmed
(`event_run.c:71`).

`REQ-EVENT-005`.

### Zero is "nothing saved"

A saved position of 0 means the slot is empty (`field.csv:523`). The return scan
tests for exactly this. **A script position of 0 is therefore indistinguishable
from an empty slot** — the interpreter cannot resume an object at script position 0.

Whether any real script uses position 0 is content-dependent and **unresolved**
(see §7). Classified `DEFECT`-candidate; the original apparently relies on it never
happening.

`REQ-EVENT-006`, and `UNRESOLVED` in §7.

## 3. Call semantics — the three-way branch

`EventCallObject` (`CT@6d93df1:src/ct/field/event_functions.c:129-152`,
`C0:5FBE`) is the heart of the model. Given the called object and the requested
level:

| Condition | Action |
|---|---|
| Requested level **< current** (more urgent) | **Preempt immediately.** `begin_function()` interrupts what is running. |
| Requested level **== current** | **The call is lost.** Nothing happens. |
| Requested level **> current** (less urgent) | **Defer.** Save the new function's *start address* into that level's slot, as if it had been interrupted — so it runs when the current level returns. |

**The equal-level case is the notable one.** A call to an object at the same level
is silently discarded. Not queued, not retried, not an error. This is a real
behavioural property with no modern analogue and must be preserved deliberately or
consciously dropped.

`REQ-EVENT-007`.

### The defer case overwrites nothing

The defer branch checks `if (rd16(saved_script_positions + slot) == 0)` before
writing (`event_functions.c:143-147`). **A less-urgent call does not displace one
already pending at that level.** First to ask wins; later ones are dropped.

`REQ-EVENT-008`.

### Preconditions

The call does nothing at all if any of these hold (`event_functions.c:135-137`):

- the object's functions are switched off (`object_functions_off`);
- the object is out of play (`object_type & 0x80`);
- the object's script is switched off (`object_script_delay & 0x80`).

These are the *same three conditions* the scheduler uses to skip an object
(`event_run.c:243-245`). **Consistent, and worth preserving as one predicate.**

`REQ-EVENT-009`.

### Waiting for the call to begin

`EventCallWaitStart` (command `$03`, `event_functions.c:155-163`) differs from
`EventCall` only in that **the caller retries on its next turn** until the function
has begun. `$02` fires and forgets; `$03` blocks the caller's script until the
callee accepts.

`REQ-EVENT-010`.

## 4. Built-in preemptive levels

Two levels are reserved by the engine rather than by content:

| Level | Name | Raised by |
|---|---|---|
| **0** | Gathering | `EventStartGathering` (`event_run.c:241-256`, `C0:5F6E` region) |
| **1** | Talk | `event_run.c:243-254` |

**Level 1 (Talk)** — raised when the player talks to an object. Guarded by
`if (level < LEVEL_TALK + 1) return;` (`event_run.c:248`), i.e. **it only fires if
the object is already at level 2 or deeper.** It then calls `enter_level(object,
LEVEL_TALK)`.

**Level 0 (Gathering)** — raised by `EventStartGathering`. Guarded by `if (level ==
0) return;` (`event_run.c:249`) — it never preempts itself. It saves the current
position, redirects to `OWN_SCRIPT_GATHER`, and enters level 0.

**So levels 0 and 1 are engine-owned and content scripts cannot occupy them.** A
content script's functions live at levels 2…7. This is a hard structural fact.

`REQ-EVENT-011`, `REQ-EVENT-012`.

**Note the asymmetry:** Talk requires depth ≥ 2 to fire; Gathering requires depth
≠ 0. They use different guards, which is meaningful — Gathering is the outermost
interrupt and must not recurse, while Talk must not preempt itself either but is
expressed as a depth floor. Recorded as observed, **not** as a defect.

## 5. Command dispatch — encoding, stated but not required

Documented because it is *evidence*, and explicitly not proposed as a requirement.

- **248 handler routines** across 28 `src/ct/field/event_*.c` files (S1, counted).
- **226 distinct command IDs** appear in handler headers (S1, counted).
- Dispatch is a **single table**: `tbl_C05D6E`, named `EventCommand`, listed at
  `CT@6d93df1:config/ct/dispatch.csv:21`. Called from
  `src/ct/field/event_run.c:15-20` as `EventCommand(index, index, index, at,
  false)` where `index = command * 2`.
- The table is at cartridge address `C0:5D6E` — **ROM data, absent from the corpus.**
  The *set* of handlers is fully readable; the *mapping* from command byte to handler
  is not.
- Unused command numbers route to `EventUnusedCommand`
  (`event_run.c:285-292`), which raises **error screen $1639** and never returns.

**What this means for the mandate.** OD-R0-05 leaves bytecode preservation open.
The finding is that the *execution model* (§2–4) is independent of the encoding,
and the encoding's dispatch table is not even present in the corpus. Recovering the
model does not require recovering the table.

`REQ-EVENT-013` records the model's independence; §7 registers the table as
cartridge-resident.

## 6. The two entry paths

Scripts are entered two ways, with different rules:

| Path | Function | Wait commands honoured? |
|---|---|---|
| Place script | `EventRunPlaceScript` (`event_run.c:32-45`) | **No** — *"those that ask to wait are not heeded"*; runs to the `$00` in one go |
| Object script | `EventRunObject` (`event_run.c:189-201`) | **Yes** — bounded per turn |

`EventRunPlaceScript` makes object 0 the current object and loops until command
`$00`. **A place script cannot block.** `REQ-EVENT-014`.

`EventRestartObject` (`event_run.c:47-73`) reruns an object's *start-up* script and
resets its whole stack: positions cleared, level 7. The field does this when the
party changes. **This is the only full stack reset.** `REQ-EVENT-015`.

## 7. Requirements

| ID | Requirement | Class | Evidence | State |
|---|---|---|---|---|
| **REQ-EVENT-001** | Object scheduling and function selection are independent layers. The scheduler chooses an object; the level stack chooses a function within it. | ESSENTIAL | `event_run.c:99-125` vs `event_functions.c:84-101` | S1 |
| **REQ-EVENT-002** | The level-major slot layout is a storage mechanism and must not be reproduced. | HW-MECH | `event_functions.c:13-20` | S1 |
| **REQ-EVENT-003** | Each object's script is a set of functions selected by a call, each entering at one of eight nesting levels. | ESSENTIAL | `event_functions.c:1-3` | S1 |
| **REQ-EVENT-004** | Levels form a call stack: returning unwinds toward less-urgent levels and resumes the most recently suspended function that is still pending. | ESSENTIAL | `event_functions.c:95-100` | S1 |
| **REQ-EVENT-005** | At the exhausted level a return does nothing and the object stays put forever. It is both the initial and the terminal state. | ESSENTIAL | `event_functions.c:89-91` | S1 |
| **REQ-EVENT-006** | An empty stack slot and script position 0 are the same value; an object cannot be suspended at position 0. | DEFECT (candidate) | `field.csv:523`; `event_functions.c:99` | S2 |
| **REQ-EVENT-007** | A call to an object at the same level is silently discarded — not queued, not retried, not an error. | ESSENTIAL | `event_functions.c:138-152` | S1 |
| **REQ-EVENT-008** | A less-urgent call saves the function's start only if that level's slot is empty; later requests are dropped. | ESSENTIAL | `event_functions.c:143-147` | S1 |
| **REQ-EVENT-009** | A call to an object whose functions are off, out of play, or script-disabled does nothing. The same three conditions exclude an object from scheduling. | ESSENTIAL | `event_functions.c:135-137`; `event_run.c:243-245` | S1 |
| **REQ-EVENT-010** | One call form fires without waiting; the other retries on the caller's next turn until the callee accepts. | ESSENTIAL | `event_functions.c:155-163` | S1 |
| **REQ-EVENT-011** | Two levels are engine-owned: gathering (innermost) and talk. Content functions occupy only the remaining six. | ESSENTIAL | `event_run.c:6,241-256,243-254` | S1 |
| **REQ-EVENT-012** | Talk fires only when the object is at depth ≥ 2; gathering never preempts itself. The guards differ. | ESSENTIAL | `event_run.c:248,249` | S1 |
| **REQ-EVENT-013** | The execution model is independent of the instruction encoding. Recovering it does not require the dispatch table. | ESSENTIAL | §5 | S2 |
| **REQ-EVENT-014** | A place script runs to completion in one pass and does not honour waits. | ESSENTIAL | `event_run.c:32-45` | S1 |
| **REQ-EVENT-015** | Restarting an object clears its entire stack and resets it to the exhausted level. It is the only full reset. | ESSENTIAL | `event_run.c:47-73` | S1 |
| **REQ-EVENT-016** | An unrecognised command is a fatal error, not a no-op. | ESSENTIAL | `event_run.c:285-292` | S1 |
| **REQ-EVENT-017** | An object may run at most 16 functions' worth of script; the limit is structural. | ESSENTIAL | `event_functions.c:1-3` | S1 |
| **REQ-EVENT-018** | A function entered by preemption clears the command-under-way and step counters, so a preempted function does not resume mid-step. | ESSENTIAL | `event_functions.c:46-47` | S1 |
| **REQ-EVENT-019** | Waits yield the frame and are counted in turns, not frames or seconds. | ESSENTIAL | `PKG-TIMING` §3 | S1 |
| **REQ-EVENT-020** | Preemption is synchronous and happens inside the caller's frame. There is no deferred delivery of an interrupt. | ESSENTIAL | `event_functions.c:138-141` | S1 |
| **REQ-EVENT-021** | Object count (64) and stack depth (8) are structural bounds implied by the saved-position array's size. | ESSENTIAL | `field.csv:523` (512 = 8×64) | S1 |

### Explicitly not required

- **Not required:** the byte-oriented encoding, the `command * 2` doubling, the
  dispatch table, or the 16-function row addressing (`event_functions.c:23-32`).
  All are `HW-MECH` / encoding.
- **Not required:** the level-major stride, `WRMPY`-based slot arithmetic, or
  `field_scratch_*` registers as state.
- **Not decided:** whether original bytecode must survive conversion, or whether
  Luau can express this model. Both are deferred per OD-R0-05 and the owner's
  brief. **§8 records why Luau is not a free translation.**

## 8. Why Luau translation is not automatic

The owner's brief cautions against presuming Luau translation reproduces the model.
It does not, for three structural reasons found here:

1. **Preemption is synchronous and re-entrant.** A more-urgent call interrupts the
   running function *inside the caller's turn* (`event_functions.c:138-141`).
   Straight-line Luau has no such interruption; it needs explicit suspension
   points or coroutines.
2. **The stack is data, not call frames.** Eight saved positions per object persist
   across frames and survive the object yielding the frame. A Luau call stack does
   not persist across a yield in this way and cannot be inspected or reset
   externally — yet `EventRestartObject` resets it wholesale (`event_run.c:47-73`).
3. **Deferred calls are stored as return addresses.** A less-urgent call writes a
   *future* function start into a stack slot (`event_functions.c:143-147`) — the
   interpreter's stack is mutated by third parties, not only by the running script.

**These are properties of the execution model, not of the encoding.** Any faithful
implementation needs an equivalent mechanism whatever language it is written in.
Recorded for R4; **not** a decision here.

## 9. Evidence limitations and cartridge-resident data

| Missing data | Location | Effect |
|---|---|---|
| Command→handler dispatch table | `tbl_C05D6E`, cartridge `C0:5D6E` | Which command byte means which operation. Handler set is known; mapping is not. |
| Script contents | cartridge | Which functions exist, their order, which levels content uses. |
| `object_script_delay` values | cartridge | See `PKG-TIMING` Q17 / VER-023. |

**The dispatch table does not prevent semantic recovery.** The execution model is
fully recovered without it. It would prevent *content* recovery and command-level
documentation. Documented per the owner's five-point cartridge-data format:

1. **Exact missing data:** the 128-entry (or similar) word table mapping command
   index to handler address.
2. **Location:** cartridge `C0:5D6E`, name `EventCommand`, per
   `config/ct/dispatch.csv:21`.
3. **Affected requirements:** none of REQ-EVENT-001…021 depend on it.
4. **Procedure once available:** read the table, cross-reference each handler
   address against the 248 `@routine` headers, and pair each command ID with its
   documented behaviour.
5. **Prevents semantic recovery?** **No.** Prevents content recovery only.

## 10. Open questions

**Q19.** Whether any script's function legitimately begins at script position 0,
which would collide with the empty-slot sentinel (REQ-EVENT-006). Content-dependent.
Registered as **VER-027**.

**Q20.** How many of the 226 documented command IDs are actually used by shipped
scripts. Content-dependent; determines whether unused handlers are dead code or
merely unreferenced. Registered as **VER-028**.

**Q21.** Whether the 16-functions-per-object limit and the 64-object bound are ever
approached in real content, or are merely artifacts of the address arithmetic.
Registered as **VER-029**.

## 11. Required future verification

| ID | Activity | Blocked by |
|---|---|---|
| VER-027 | Determine whether script position 0 is ever a valid function start | ROM content |
| VER-028 | Determine which command IDs shipped scripts actually use | ROM content |
| VER-029 | Determine whether the 16-function and 64-object bounds are approached in content | ROM content |
| VER-030 | Confirm the equal-level discarded-call behaviour is observable in play | Runtime observation |