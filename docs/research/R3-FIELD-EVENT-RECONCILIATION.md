# R3 Field-Event Reconciliation — Dispatch Populations, Unreached Commands, World Records, Traversal, Memory and Dialogue

Evidence classes: **E4** (US ROM content, pinned SHA-1
`de5822f4f2f7a55acb8926d4c0eaa63d5d989312`) and **source-derived**
(corpus @ `f4e5f42`). No runtime evidence (S4) is claimed anywhere
below. Harness: `verification/rom/` (23 synthetic tests).

## 1. Dispatch populations — exact definitions and cardinalities

Six numbers that were previously conflated describe six different
populations. All cardinalities below are mechanically derived, not
eyeballed.

| # | Population | Definition | Cardinality | Basis |
|---|---|---|---|---|
| P1 | Representable | Byte values a field-event command byte can hold | 256 | construction |
| P2 | Dispatch entries | `dw lo16(...)` entries in `EventCommand` at `0xC05D6E` | 256 | E4: all entries verified against ROM |
| P3 | Distinct dispatch targets | Distinct handler *addresses* among P2 | **225** | E4 + `%at` map |
| P4 | Implemented | Entries whose handler is not `EventUnusedCommand`, i.e. commands with a defined operand length | **224** | E4 + length model |
| P5 | Documented (top-level) | Distinct `$XX` headers in `WHAT IT DOES: Event command` comments in `src/ct/field/` | **224** | source-derived, grep-able |
| P6 | Statically reachable (US candidate population) | Distinct implemented ids at instruction boundaries reached from entry points by bounded traversal | **220** | E4 |
| P7 | Gameplay-observed | Commands observed executing in play | **unverified** | requires original-game execution — not authorised |

### The "extra" distinct target

225 = **224 implemented handlers + 1 unused handler**. Mechanically:
every non-unused entry names a *different* handler (224 distinct
names, 224 distinct addresses, each used exactly once); the only
repeated target is `EventUnusedCommand` at `0xC05F6E`, used by all
32 unused entries. The additional distinct target is therefore an
**invalid-command handler, not a shared fallback or a second
semantic**: `EventUnusedCommand` is the dispatch destination for
bytes with no defined behaviour, and it has no operand length.

Distinct handler address ≠ distinct command semantics in general:
handler bodies may call shared helpers, and one handler may serve
several command ids (as in the special, text, and battle tables).
For `EventCommand` specifically, however, the mapping happens to be
1:1 between implemented ids and handler addresses — verified, not
assumed.

### The 226 figure — superseded

"226 documented IDs" was an error in earlier records. The mechanical
count is 224 top-level ids. The extra 16 are the `$FF` *special*
subcommands `$90`–`$9F`, documented separately in
`event_special_scenes.c`; counting them as top-level ids (or
miscounting scene subcommands) produced 226. The field-event
command space is 256 byte values: 224 implemented, 32 unused.
Scene-script commands (`$F0`–`$FF` in the object-script family,
`SceneScriptCommands`) are a separate family and are not field-event
ids.

## 2. The four unreached implemented commands

All four have real, fully implemented handlers at identical US/JP
addresses (`%at($X, $X)`), defined lengths, and are absent from the
488 US candidate scripts under both strict and converter-style
traversal — and also absent from decompressable non-candidate index
24. Absence from this population does **not** show the commands are
unnecessary: they are expressive capabilities (input polling, byte
arithmetic, parametric jumps) that independently authored games may
use. No decision to omit, expose, or redesign any of them is taken
in R3.

| Cmd | Handler / address | Length | Operands | Semantics |
|---|---|---|---|---|
| `$3B` | `EventIfDashPressed` / `0xC06719` | 2 | signed distance byte at +1, counted from the distance byte | If the dash bit is set in `script_action_pressed`, clear it and fall through; else jump by the distance. Reads/writes only that pressed-bits byte. |
| `$3C` | `EventIfConfirmPressed` / `0xC06724` | 2 | signed distance byte at +1 | As `$3B`, for the confirm bit (`ACT_CONFIRM = 0x80`). |
| `$5D` | `EventAddByte` / `0xC06A45` | 3 | byte at +1 (variable index), u16 at +2 (only low byte used as index) | Adds the low byte of one script variable to another's low byte, wrapping in 8 bits. Uses `field_scratch_word` as temporary. No control flow. |
| `$7B` | `EventJumpBySpeed` / `0xC04E25` | 5 | step-x, step-y, fall-acceleration, frame count | Starts a parametric object jump, sets `object_command_under_way` / `object_jumps`, saves position, and returns the same position with carry clear so the scheduler re-runs it each frame until `object_steps_left` expires, then clears the flags and advances past the command. |

### Scheduling, dependencies, and distinctions

- `$3B`/`$3C` poll **latched press state**, not held state: the main
  loop copies `action_pressed` into `script_action_pressed` each
  frame and place setup clears it. They are distinct from the held
  variants (`$33`/`$34`, reading `action_held` without clearing) and
  from the raw pad variants (`$3F`–`$44`, reading
  `script_pad_pressed`). Their jump distances are unsigned
  forward-only (byte zero-extended), via `jump_from`.
- `$5D` is the byte-width analogue of the reached `$5E`
  (`EventAddWord`); the variable index space is `event_script_variables`
  (index × 2). Absence is command-specific, not family-wide.
- `$7B` depends on the object-motion state (`object_step_x/y`,
  `object_fall`, `object_steps_left`, `object_command_under_way`,
  `object_jumps`) and the scheduler's wait/resume contract; it is
  the parametric analogue of the reached `$7A` (`EventJumpToTile`).
- **Reasons for absence** (all that is establishable statically):
  no entry point or jump in any candidate script reaches them; they
  are not used by the game's own scripts either in any way the
  traversal can see (own scripts are a separate 55-byte raw block,
  not a container with an entry table). Whether they occur in the
  8 skipped or 16 non-decompressable script blocks, in JP content,
  or only in unshipped/development scripts is **unresolved** — the
  skipped blocks fail decompression as packed blocks, so their
  contents are not established by this harness. Traversal
  limitations do not explain the absence: `$3B`/`$3C` jump handling
  (offset 1) and all five variable lengths are modelled, and the
  strict/converter models agree on 220.

## 3. World-record cardinality

The earlier repeated, backward-pointing pointer was a transcription
error in the research record, not data. The ROM table at `0xC6FD00`
holds **8 `u16` entries, strictly increasing, spacing 23**:

`0xFD10, 0xFD27, 0xFD3E, 0xFD55, 0xFD6C, 0xFD83, 0xFD9A, 0xFDB1`

| Question | Answer | Basis |
|---|---|---|
| Complete logical pointer table? | **Yes, as a table.** The 16-byte table is immediately followed by the first record at `0xC6FD10`; there is no room for a longer table without overwriting records. | E4 |
| Subset of a larger table? | No evidence. The converter reads exactly `WORLDS = 8` entries. | source-derived + E4 |
| Unique physical records? | **8 distinct addresses**, each 23 bytes, physically contiguous (stride = size, no padding). | E4 |
| Sorted / deduplicated population? | No repeats, no backward step. Ascending order is a consequence of physical layout, not a sorting or deduplication operation. | E4 |
| Logical world count vs entry count | Logical world count is the declared constant `WORLDS = 8`; entry count (8) and unique record count (8) coincide here but are distinct measures. | source-derived + E4 |
| Repeated references | None in this table. (Contrast: the field-script pointer table repeats 20 values.) | E4 |
| Record size | 23 bytes, corroborated independently: stride 23, and `RECORD_BYTES = 23` in the converter. | E4 + source-derived |
| Internal corroboration | Bytes 21 and 22 of the 8 records hold `places`/`scripts` indices **0–7 in sequence** — a ninth record would need index 8, and the `PLACES`/`SCRIPTS` arrays' slots 8–9 are zero. | E4 |

What is **not** claimed: that no world data exists elsewhere in the
ROM, or that the record layout generalizes. The 23-byte size is
retained; pointer-table ordering is not asserted as a general
property.

## 4. Traversal context and coverage — review

### What the visited set is (and is not)

`traverse()` is invoked **once per script container** and the
visited set is local to that invocation. Identity is therefore
(container, position): the same offset in two different scripts is
never collapsed. Within a script, decoding is purely positional —
instruction lengths depend only on the command byte and its operand
bytes (kind nibble / length field for `$4E`, `$2E`, `$88`, `$F1`,
`$FF`), never on which entry point reached the position, which
object runs it, or which world the script belongs to. Jump targets
are relative to the instruction's own position (distance counted
from the distance byte, unsigned for `$10` and all conditional
jumps; backward only for `$11`). A position-only visited set is
therefore sound for **boundary discovery**, matching the converter's
`commands_of` model. It is *not* a model of execution: object
identity, wait/resume state, and inter-object calls are not
tracked, and calls (`$02`–`$07`) are followed only by fall-through,
not into the callee object's entry slot.

### Confirmed properties

- **Unknown instructions are not silently skipped.** The 32 unused
  ids raise `UnknownCommand` and are recorded as `unknown_command`
  problems; shipped data produced zero.
- **Boundaries derive from established decoding rules**: the
  219 fixed lengths plus the 5 variable-length rules, checked
  against truncated operands.
- **Branch targets are validated** against the script's own address
  space (position < length, non-negative); bad targets are recorded
  as `jump_target_past_end` / `jump_target_negative`.
- **Shared fragments and duplicate entry points** collapse
  correctly: duplicate entries visit a position once. Entry tables
  contain 122,352 entries but only 23,674 distinct positions.
- **Termination does not conceal paths**: the visited set plus a
  100,000-step cap (never binding; largest script visits 1,965
  positions) guarantee termination. Strict mode stops at `$FF`
  scene handovers (< `$90`) and `$B2` (stay-here-forever) because
  fall-through past them is not established; converter mode
  continues past scene handovers only. The 31-instruction
  difference between models is entirely downstream of scene
  handovers.
- **Candidate enumeration is independently justified**: script
  numbers used by the first 496 place records (`FIRST_WORLD =
  0x1F0`), minus the US skip set 231–235 and 320–322 — the
  converter's own rule. Records 496–511 all name script 24, which
  is why index 24 is non-candidate despite decompressing.

### Exact population

**488 candidate scripts** = 496 distinct script numbers named by
place records 0–495, minus 8 skipped. **155,200 structural
instructions** = the sum, over those 488 scripts, of per-script
unique visited positions. It is **not** a count of globally unique
instruction locations (offsets in different scripts are different
content), and it excludes the 8 skipped blocks, the 17
non-candidate pointers, own scripts, and scene programs reached
through `$FF` handovers. No claim of exhaustive shipped-script
coverage is made beyond this population and model.

The conservative control-flow population (stop at `$00`, which
resumes a saved caller position in execution) visits **119,830**;
35,370 positions are structural-only. Header targets are rejected
explicitly (none in shipped data); one shipped overlapping
boundary is established (script 374, jump onto a `$77` operand
byte decoded as `$17`).

### Regression tests added

Conditional-jump-past-end recording, `$3B`-style offset-1 jump
handling, duplicate-entry collapse, and `$B2` non-fall-through.
23 synthetic tests pass.

## 5. Memory-operand qualification

All 1,585 observed `$48`–`$4E` operands classify into the 34
converter memory places. That establishes **address resolution and
category only**. It does not establish access width (byte vs word,
per command), read/write direction, logical state identity,
ownership, lifetime, aliasing, or observable consequences — those
require handler-level recovery (R2 state work, e.g. `PKG-STATE` /
`PKG-EVENT` variable and flag models) and are not claimed here.
The handlers take raw addresses; the 34-place whitelist is a
conversion aid, not an original-runtime restriction. No SNES
memory-map abstraction is introduced.

## 6. Dialogue qualification

- **Valid reference resolution**: all 443 `$B8` operands name one
  of the 26 listed addresses. This is an address-to-list resolution
  result, not a text-number validity result.
- **Structural termination**: all 4,475 entries reach a terminator
  under the text-code model. This says nothing about character
  decoding, control-code interpretation, variable or name
  substitution, choice/input behaviour, presentation timing, or
  font/glyph dependencies — all still open (see PKG-CEVT §8).
- **Zero show/ask violations — precise invariant**: in every one of
  the 334 scripts containing show/ask commands, exactly one `$B8`
  list is set, and every show/ask text number is `<` that list's
  declared count. That is the entire invariant checked; it does not
  show the text is rendered correctly, nor that every list entry is
  ever shown (59 entries are duplicate pointers to shared text).
- **Regional scope**: all of the above is US-only. JP lists,
  addresses, and counts are unverified (no JP ROM supplied).
- Text-control dispatch tables (`tbl_C2EFD4`, `TextCode`) are now
  ROM-verified; their handler *semantics* remain the open work in
  PKG-CEVT §8, not a consequence of entry verification.

## Corpus baseline update

The reference corpus advanced one commit past the research
baseline: `f4e5f42` ("Draw the far world map with far less work",
2026-12-30). The delta touches only native video rendering
(`picture_ground.c`, `picture.h`, `main.c`, `turned.shade`,
`BUILD.md`) — no converter, assembly, or field/event source.
Consequences, all verified: the format inventory rebuilds
byte-identically apart from its `_source` provenance; the ROM
analyzer produces byte-identical output against the new head;
the research-integrity validator and its 40 tests pass at the
new pin. The pin was therefore advanced to `f4e5f42` (the `v1.4`
tag remains on its ancestor `f7e8a6a`). Historical records that
cite `f7e8a6a` as their research baseline are left as written.
