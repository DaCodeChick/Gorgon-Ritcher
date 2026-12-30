# PKG-MENU — Menus, Shops and Text

| Field | Value |
|---|---|
| Package | PKG-MENU |
| R1 matrix rows | **10** (menus, shops) and **11** (text and dialogue) |
| Status | **Text pipeline recovered; menu structure characterized; row 10 partial** |
| Corpus | `CT@f7e8a6a` |
| Requirements | `REQ-MENU-001` … `REQ-MENU-013` |

Sources: `CT@6d93df1:src/ct/world/text_{start,reader,glyphs,inserts,digits,codes}.c`,
`field/event_dialogue.c`, `menu/menu_open.c`, `menu/shop_steps.c`.

**Provenance note.** Behaviour is stated in prose and arithmetic; no source is reproduced (OD-R0-04).

## Summary

Text is a **byte stream with escape codes**, advanced **by letter quota or by pause**, whichever
comes first. The font is stored as **two interleaved streams** of different widths. Menus are
**step machines reached through doors**, not screens.

---

## 1. Advancing text

A text is stepped, and each step draws **as many letters as it was asked for, or up to the next
pause — whichever comes first**.

Between steps the engine deals with whatever stopped it: **a new line, a new page, or a pause**.

**This is the observable behaviour that makes dialogue readable.** A port that advanced text by a
fixed character count, ignoring pause markers, would change the pacing of every conversation.

`REQ-MENU-001`.

## 2. The font is two interleaved streams

A letter is **12 rows of up to 12 dots, in four colours**. It is stored in **two parts**:

| Part | Content | Storage |
|---|---|---|
| **Wide** | the **left 8 dots** of every letter | 12 rows × 2 bytes = **24 bytes** per letter |
| **Narrow** | the **right 4 dots** | **two letters per 24 bytes** |

So the left 8 columns cost 24 bytes each, while the right 4 columns are **packed two letters to a
group**. A letter that needs no right-hand columns still costs nothing extra in the narrow stream —
the space is shared whether or not it is used.

**Four colours per dot** means two bits per pixel, which is what makes 8 dots fit in 2 bytes and
4 dots fit in half of one.

`REQ-MENU-002`, `REQ-MENU-003`.

### The narrow part's address is version-conditional

`NARROW_PART` is written **`VER(0x3860, 0x6860)`** — a compile-time choice between a US and a
Japanese address, both defined, one selected by the build.

**This is the second version-conditional address found**, after the save-list address in
`PKG-SAVE` (REQ-SAVE-007). Two independent subsystems differ between regions in the same way, so
**this is a pattern, not an accident** — and a port must decide which region it reproduces.

`REQ-MENU-004`.

## 3. Text codes

Text bytes are either **letters** or **codes**; a byte that is not a letter begins a common word
or executes a code.

**Seven codes are documented** in the reconstruction: 16, 17, 18, 26, 30, 31, 32.

| Code | Purpose |
|---|---|
| **17** | writes the name of the character whose number is the next parameter |
| **18** | the following byte is either another code or a word |
| others | not individually characterized |

**The complete code space is not recovered.** Seven documented codes against a byte-valued code
space means most are unaccounted for. R1 row 11 names `tbl_C25903` as the code table; it has the
same absence as the dispatch tables in `PKG-BSCRIPT` and `PKG-RENDER`.

`REQ-MENU-005`, `REQ-MENU-006`.

## 4. Numbers in text

Numbers are written **in base 16**, two digits per byte, and **leading zeros are dropped** — for
eight-digit numbers and, separately, for five-digit numbers.

**Two different zero-suppression widths.** The existence of both suggests numbers of two different
kinds are displayed (addresses versus values, most plausibly), though that is **inferred, not
established**.

`REQ-MENU-007`.

## 5. Words and names

`text_reader.c` handles names and words: it writes the next letter and **ends a word and a step on
the same letter** in one case, and **ends a step in the middle of a word** in another.

**A step boundary can therefore fall inside a word.** A port that flushed at word boundaries would
re-wrap text differently.

`REQ-MENU-008`.

## 6. Menus are doors and steps, not screens

Row 10's structure, as far as examined:

- **Doors** are entry points: the field, the world map, and other subsystems each have their own
  way of opening a menu, and some are explicitly for **callers in another bank**.
- A menu then runs as a **sequence of steps**. The shop is explicit: step one draws and lights the
  screen, step two chooses buy / sell / members, step three picks a ware, and stepping back returns
  to the buy-or-sell choice.

**The step model matters.** A shop is not one screen with callbacks; it is an ordered machine with
defined back-transitions.

`REQ-MENU-009`, `REQ-MENU-010`.

### Bank-crossing entry points

Several doors exist specifically so that **a caller in another bank** can drive the joypad or run a
party/bag job. That is a calling-convention boundary, and it is **structural** — it will not fall
out of a modern port's call graph naturally.

`REQ-MENU-011`.

## 7. Requirements

| ID | Requirement | Class | Evidence | State |
|---|---|---|---|---|
| **REQ-MENU-001** | A text step draws **as many letters as asked for, or to the next pause, whichever first**; line, page and pause are handled between steps. | ESSENTIAL | `text_start.c` | S1 |
| **REQ-MENU-002** | A letter is **12 rows of up to 12 dots in four colours** (two bits per pixel). | ESSENTIAL | `text_glyphs.c:2,27-30` | S1 |
| **REQ-MENU-003** | The font is **two interleaved streams**: wide (left 8 dots, 24 bytes/letter) and narrow (right 4 dots, **two letters per 24 bytes**). | ESSENTIAL | `text_glyphs.c:7-9` | S1 |
| **REQ-MENU-004** | The narrow part's address is **version-conditional** — the **second** such case after `PKG-SAVE`. A pattern, not an accident. | ESSENTIAL | `text_glyphs.c:8`; `machine.h:30-32` | S1 |
| **REQ-MENU-005** | **Seven** text codes are documented: 16, 17, 18, 26, 30, 31, 32. The full space is **not recovered**. | ESSENTIAL (gap) | §3 | S1 |
| **REQ-MENU-006** | Code **17** writes a character's name from the next parameter; code **18** selects between a code and a word. | ESSENTIAL | `text_inserts.c` | S1 |
| **REQ-MENU-007** | Numbers render **base 16**, two digits per byte, with leading zeros dropped — at **two different widths** (8-digit and 5-digit). | ESSENTIAL | `text_digits.c` | S1 |
| **REQ-MENU-008** | A step boundary can fall **inside a word**. | ESSENTIAL | `text_reader.c` | S1 |
| **REQ-MENU-009** | Menus are reached through **doors** and run as **ordered steps** with defined back-transitions. | ESSENTIAL | `menu_open.c`, `shop_steps.c` | S1 |
| **REQ-MENU-010** | A shop is a step machine: draw → buy/sell/members → choose ware. | ESSENTIAL | `shop_steps.c` | S1 |
| **REQ-MENU-011** | Some doors exist for **callers in another bank** — a structural calling-convention boundary. | ESSENTIAL | `menu_open.c` | S1 |
| **REQ-MENU-012** | Item use, name entry, settings and second-hand shops are **not examined**. | LIMITATION | §8 | — |
| **REQ-MENU-013** | Nothing executed. | LIMITATION | — | — |

## 8. Limitations

| Limitation | Effect |
|---|---|
| **Row 10 is partial** | `item_use.c` (27 routines), `name_entry.c`, `settings_choices.c`, `figure_slots.c`, `second_hand.c` were **not examined**. Text (row 11) is the better-recovered half. |
| **Code table absent** | `tbl_C25903` has no C counterpart, matching the pattern in `PKG-BSCRIPT` and `PKG-RENDER`. |
| Zero-suppression widths | Two widths observed; **why** two is inferred, not established. |
| Nothing executed | All S1. |
| Font data is ROM | Glyph bitmaps are content; the encoding is recovered but the bitmaps are **E4-blocked**. |