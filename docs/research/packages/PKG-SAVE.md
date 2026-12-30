# PKG-SAVE — Saves and Persistence

| Field | Value |
|---|---|
| Package | PKG-SAVE |
| R1 matrix row | 23 |
| Status | **Mechanics recovered; block layout is ROM content** |
| Corpus | `CT@f7e8a6a` |
| Requirements | `REQ-SAVE-001` … `REQ-SAVE-014` |

Sources: `CT@6d93df1:src/ct/menu/save_files.c`, `include/ram.h:6-10,339,1619`,
`include/machine.h:30-32`.

**Provenance note.** Behaviour is stated in prose and arithmetic; no source is reproduced (OD-R0-04).

## Summary

Three save slots. Each is validated by a **magic word plus a 16-bit sum**. The save is written as
**eight blocks** described by a 40-byte list. The New Game+ handshake lives **in the save routine**.

---

## 1. Slot layout and the latent fourth

| Array | Address | Declared size |
|---|---|---|
| `saved_sums` | `0x307FF0` | `u16[3]` |
| `saved_marks` | `0x307FF8` | `u16[3]` |

Both live in **cartridge** memory (bank `0x30`).

A slot's index is computed as **`(a masked 2-bit value) × 2`**, yielding byte offsets **0, 2, 4, 6**.

**The arrays are sized for three.** Offsets 0, 2 and 4 land inside `u16[3]`. **Offset 6 lies past
the end of both arrays.**

**What is and is not established.** `save_slot` is documented as running **0 to 2**, so the value
that produces offset 6 is not the normal input. This is recorded as a **latent out-of-bounds
hazard in the index expression, not an observed fault**. The guard is `& 3` — which *permits* the
fourth value rather than preventing it. A tighter mask, or a slot count of four, would each make
the expression self-consistent; the code does neither.

`REQ-SAVE-001`, `REQ-SAVE-002`.

## 2. Slot validation — three answers

| Result | Value | Meaning |
|---|---|---|
| `NEVER_SAVED` | `0x8080` | the magic word is absent |
| `SPOILED` | `0x4040` | the magic word is right but the sum does not match |
| `GOOD` | `0` | both agree |

Two independent tests, in that order. The magic word is **`0xE41B`**, written beside a slot when
it is saved.

`REQ-SAVE-003`.

## 3. The checksum is weak — and deliberately so

`MenuSaveSum` walks a save block **from offset `0x09FE` down to `0`, stepping by 2** — 1,280
iterations of 16-bit words, covering 2,560 bytes.

**The carry from each addition is discarded.** The accumulator is a plain 16-bit wrapping sum.

**Consequence, stated plainly:** a byte increased and another decreased by the same amount leave
the sum unchanged, and any two-byte perturbation that preserves the total goes undetected. This is
a corruption detector, **not an integrity check**. It cannot distinguish damage from editing.

Recorded because a port that "improved" it to a folding checksum would change which saves are
accepted — a behavioural change, not a refactor.

`REQ-SAVE-004`.

## 4. Eight blocks described by a 40-byte list

The save is not one region. It is **eight blocks**, described by a list of **40 bytes** holding
**5-byte entries** (`0x28 / 5 = 8`).

Each entry carries:

| Bytes | Content |
|---|---|
| 0–1 | source address |
| 2 | source bank |
| 3–4 | **length minus one** |

The subtraction matters: block moves count **down from `length − 1`**, so a stored length of zero
means a one-byte block, and the encoding has no representation for an empty block.

**Only 39 of the 40 bytes are copied** into the work block. The loop's last entry starts at
offset 35 and reads through offset 38, so byte 39 is never used. **Consistent, but the copied
length and the scanned length differ**, which is worth noting for anyone reimplementing the loop.

`REQ-SAVE-005`, `REQ-SAVE-006`.

### The list itself is version-conditional

The list's source address is written **`VER(0xFA7B, 0xF2AF)`** — a compile-time choice between a
US address and a Japanese one, with both definitions present and one selected by the build.

**The two regional versions do not share a save-list address.** Any port that hardcodes one must
say which.

`REQ-SAVE-007`.

## 5. The save count saturates rather than wraps

`saves = times_saved + 1`, and the result is stored **only if it is not zero**. On the transition
from 65535 the store is skipped.

**The counter therefore saturates at 65535 and never rolls over to 0.** This is the opposite of
the `u8` counters in PKG-PROG (Q26), which do wrap. **Two different overflow policies in the
same project**, which a port would easily unify by accident.

`REQ-SAVE-008`.

## 6. The New Game+ handshake lives here, not in the progression code

At the end of a save, the routine compares `saved_rounds` against `rounds_finished` and, **if they
are equal**, increments `saved_rounds`.

**This is the same two-variable handshake recovered in PKG-PROG** (REQ-PROG-001). Locating it
here answers part of **Q28**: the handshake is not a progression-system routine that the New Game+
path happens to call — **it is written directly into the save routine.**

**Consequence:** `saved_rounds` advances **at save time**, and only once per session. New Game+
reading it is reading a value the *previous* session's last save recorded.

`REQ-SAVE-009`, **Q28 partially answered**.

## 7. Block movement is hardware, layout is content

Blocks are moved by patching a **block-move and return** sequence into work RAM and calling it.
The mechanism is `HW-MECH`; **which eight blocks a save consists of** is content, and the list is
ROM-resident.

`REQ-SAVE-010`.

## 8. Loading is the same list, reversed

`MenuSaveRead` walks the same eight-entry list in the other direction, writing back into the work
bank.

`REQ-SAVE-011`.

## 9. Requirements

| ID | Requirement | Class | Evidence | State |
|---|---|---|---|---|
| **REQ-SAVE-001** | **Three save slots**, in cartridge memory, each with a sum and a magic word. | ESSENTIAL | `ram.h:9-10` | S1 |
| **REQ-SAVE-002** | The index expression `(v & 3) × 2` **permits a fourth offset that lies past both arrays**; `save_slot` is documented 0–2, so it is not normally reached. **Latent hazard, not an observed fault.** | ESSENTIAL | §1 | S1 |
| **REQ-SAVE-003** | Validation is two tests: magic `0xE41B`, then sum equality. Three results: `0x8080`, `0x4040`, `0`. | ESSENTIAL | `save_files.c:42-60` | S1 |
| **REQ-SAVE-004** | The checksum is a **16-bit wrapping sum with the carry discarded** — a corruption detector, not an integrity check. | ESSENTIAL | `MenuSaveSum` | S1 |
| **REQ-SAVE-005** | A save is **eight blocks** described by 40 bytes of 5-byte entries; the length is stored **minus one**. | ESSENTIAL | `save_files.c:93,110-124` | S1 |
| **REQ-SAVE-006** | **39 of 40** list bytes are copied; the last byte is unused. Consistent but asymmetric. | ESSENTIAL | §4 | S1 |
| **REQ-SAVE-007** | The list's source address is **version-conditional**; the US and Japan builds differ. | ESSENTIAL | `machine.h:30-32` | S1 |
| **REQ-SAVE-008** | `times_saved` **saturates at 65535** and never wraps — unlike the `u8` counters of PKG-PROG (Q26). | ESSENTIAL | `save_files.c:100-103` | S1 |
| **REQ-SAVE-009** | The **New Game+ handshake is written into the save routine**; `saved_rounds` advances at save time, once per session. | ESSENTIAL (Q28) | `save_files.c:125-128` | S1 |
| **REQ-SAVE-010** | Block movement mechanism is `HW-MECH`; the eight-block layout is ROM content. | HW-MECH / E4 | §7 | S1 |
| **REQ-SAVE-011** | Loading walks the same list in reverse. | ESSENTIAL | `MenuSaveRead` | S1 |
| **REQ-SAVE-012** | New Game+ loads bag, characters and names from a finished game. | ESSENTIAL | `save_files.c:198` | S1 |
| **REQ-SAVE-013** | Nothing executed; the ROM block layout is not recovered. | LIMITATION | §9 | — |
| **REQ-SAVE-014** | The eight block sizes and destinations are **E4-blocked**. | BLOCKED (E4) | §7 | S1 |

## 10. Limitations

| Limitation | Effect |
|---|---|
| Nothing executed | All S1. |
| **Block layout is ROM data** | Which eight blocks, and how large, is E4-blocked. |
| REQ-SAVE-002 is latent | The fourth offset is reachable only if the source field can hold 3; **not established**. |
| `MenuSaveSlotFind` not traced | How a slot address is computed from the list is not recovered. |
| Save-menu behaviour | `save_screen.c`, `choose_file.c` not read. |