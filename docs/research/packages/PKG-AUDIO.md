# PKG-AUDIO — Sound Requests and Playback

| Field | Value |
|---|---|
| Package | PKG-AUDIO |
| R1 matrix rows | **12** (S-CPU side) and **13** (SPC700 driver) |
| Status | **S-CPU side recovered; driver descoped by OD-R2-07** |
| Corpus | `CT@f7e8a6a` |
| Requirements | `REQ-AUDIO-001` … `REQ-AUDIO-010` |

Sources: `CT@6d93df1:src/ct/sound/{sound_request,song_send,song_play,effects_send,sound_start}.c`.

**Scope, per OD-R2-07.** The S-CPU side is recovered. The **SPC700 driver (152 of 175 routines,
87%)** is `HW-MECH` background only — documented just far enough to explain what a command
produces, with **no emulation semantics**.

**Provenance note.** No source is reproduced (OD-R0-04).

## Summary

All sound in the game passes through **one door**: a request word at `0x7E:1E00`, dispatched by a
**command byte**. The command space is partitioned into ranges, and **the sixteen most common
commands have a compact short form** that expands to the full request.

---

## 1. One door for the whole game

`sound_request.c` is described as *"the door for all of the game's sound: carries out the request
at `0x7E:1E00`."* There is also a variant that **preserves every register for the caller**.

**Every audible event in the game is a request through this one interface.** That makes it the
natural seam for a modern engine: the sound system becomes a command consumer rather than a set of
call sites.

`REQ-AUDIO-001`.

## 2. The command space, by range

Dispatch is a **range cascade** over named bounds, not a flat table:

| Range | Size | Notes |
|---|---:|---|
| `0x00`–`0x0F` | 16 | below `SONGS` — the first group |
| `0x10`–`0x17` | 8 | **songs** — indexed as `(command & 0x0F) × 2`, a word-indexed table |
| `0x18`–`0x2F` | 24 | up to `SHORT_SONGS` |
| `0x30`–`0x3F` | 16 | **short forms** |
| `0x40`–`0x6F` | 48 | between the short-form block and `EFFECT_SET` — **not characterized** |
| `0x70` | 1 | `EFFECT_SET` |
| `0x71` | 1 | `OTHER_SAMPLE` |
| `0x80` and above | — | `SETTINGS` |

**The song range is indexed by the low nibble only.** `(command & 0x0F) × 2` over `0x10`–`0x17`
yields table offsets 0, 2, 4 … 14 — **eight reachable entries** of a sixteen-entry word table.

`REQ-AUDIO-002`, `REQ-AUDIO-003`.

## 3. Sixteen commands have a short form

Commands `0x30`–`0x3F` are described as turning **the short form into the full request for one of
the first sixteen**.

**This is a deliberate compression.** The sixteen most-used commands can be issued in one byte
rather than as a full request, and the dispatcher expands them. A port that dropped the short forms
would still work, but **any code path that issues them by number would break** — and request bytes
may be embedded in content data.

`REQ-AUDIO-004`.

## 4. Commands are rewritten before dispatch

One routine *"sees to it that songs of a list keep the song before them aside"* — **`$10` becomes
`$14`**, and the pattern continues.

**So a command byte is not always the command that runs.** Some commands are substituted on their
way through, to make a list of songs carry on from the previous one.

**A port that dispatched the request byte literally would play the wrong song.** This is the kind
of transformation that is invisible at the call site and expensive to rediscover.

`REQ-AUDIO-005`.

## 5. Songs are sent in parts, not as a block

`song_send.c` separates what a song needs:

- a door for sending **missing** samples;
- a door for sending a song **without** its samples;
- sending the samples a song still needs, **behind those already present**;
- sending all but the samples — **the samples' directory, tunings and envelopes**;
- sending **one sample to the place its slot has**.

**Sample data and song definition travel separately**, and samples are addressed **by slot**.
Appending "behind those that are there" means transmission can **resume**, not only start.

`REQ-AUDIO-006`, `REQ-AUDIO-007`.

## 6. Effects, fades and settings need no data

One routine sends *"a command that needs no data with it: an effect, a fade, a setting."*

So commands divide into **data-carrying** and **immediate** kinds. Every request ends the same way:
marked done, caller's registers restored.

`REQ-AUDIO-008`.

## 7. Echo is managed on the S-CPU side

Two routines handle echo: noting another echo delay and what it leaves for the samples, and
**forgetting the samples that the echo buffer has overwritten**.

Echo therefore **affects which samples must be sent** — an audible feature with a data-loading
consequence. That coupling is easy to miss when porting.

`REQ-AUDIO-009`.

## 8. The driver — recorded, not recovered

152 of the sound tree's 175 routines are the SPC700 driver. **Per OD-R2-07 they are not
recovered.**

**Evidence caution, restated because it is easy to lapse into:** upstream has documented the
driver's memory map and some oddities. Under **OD-R0-03A** that is **evidence tier 5** and carries
**no authority on original behaviour**. Nothing in this package draws on it.

`REQ-AUDIO-010`.

## 9. Requirements

| ID | Requirement | Class | Evidence | State |
|---|---|---|---|---|
| **REQ-AUDIO-001** | **All** game sound passes through one request door at `0x7E:1E00`, dispatched by a command byte. | ESSENTIAL | `sound_request.c` | S1 |
| **REQ-AUDIO-002** | Dispatch is a **range cascade** over named bounds, not a flat table. | ESSENTIAL | `sound_request.c:42-57` | S1 |
| **REQ-AUDIO-003** | The song range is indexed by the **low nibble only**, reaching **eight** of a sixteen-entry word table. | ESSENTIAL | `sound_request.c:56` | S1 |
| **REQ-AUDIO-004** | Commands `0x30`–`0x3F` are **short forms** that expand to the full request for one of the first sixteen. | ESSENTIAL | `sound_request.c` | S1 |
| **REQ-AUDIO-005** | **Commands are rewritten before dispatch** — `$10` becomes `$14` and the pattern continues, so a song list carries on from the previous song. | ESSENTIAL | §4 | S1 |
| **REQ-AUDIO-006** | **Sample data and song definition travel separately**; samples are addressed by slot. | ESSENTIAL | `song_send.c` | S1 |
| **REQ-AUDIO-007** | Sample transmission can **resume** behind those already present. | ESSENTIAL | `song_send.c` | S1 |
| **REQ-AUDIO-008** | Commands divide into **data-carrying** and **immediate** kinds; every request ends marked done with registers restored. | ESSENTIAL | `sound_request.c` | S1 |
| **REQ-AUDIO-009** | **Echo affects which samples must be sent** — an audible feature with a data-loading consequence. | ESSENTIAL | §7 | S1 |
| **REQ-AUDIO-010** | The SPC700 driver (152 routines) is **`HW-MECH`, not recovered**. Upstream documentation is tier 5 and carries no authority on behaviour. | HW-MECH (OD-R2-07) | §8 | S1 |

## 10. Limitations

| Limitation | Effect |
|---|---|
| **`0x40`–`0x6F` uncharacterized** | 48 command values fall between the short-form block and `EFFECT_SET`. **Not established what they do.** |
| Command remapping not fully traced | `$10`→`$14` is documented; the complete substitution rule is not. |
| Individual commands | Ranges and rules are recovered; **the meaning of each command byte is not**. |
| Driver descoped | Per OD-R2-07, not a gap. |
| Nothing executed | All S1. |