# PKG-PROG — Campaign Progression and New Game+

| Field | Value |
|---|---|
| Package | PKG-PROG |
| R1 matrix row | **31** (campaign progression, registered during R2 planning) |
| Status | **Progression handshake and New Game+ carried state recovered**; save-file layout not attempted |
| Corpus | `CT@f7e8a6a` |
| Requirements | `REQ-PROG-001` … `REQ-PROG-015` |
| Connects to | `PKG-LEVEL`, `PKG-ITEMS`, `PKG-SAVE`, `PKG-MENU` |

Sources: `CT@6d93df1:src/ct/include/ram.h:7,1620`;
`src/ct/menu/save_files.c:124-127,207-…`; `src/ct/menu/choose_file.c:91,165`;
`src/ct/menu/menu_open.c:104`.

## Summary

Progression is tracked by a **two-variable handshake**, not a single counter. New Game+
carries the bag, characters, names, and learned magic forward — but **removes story items
and resets all gear to first-beginning loadouts**.

---

## 1. Two variables, one handshake

| Variable | Address | Width | Meaning (`ram.h`) |
|---|---|---|---|
| `saved_rounds` | `0x307FE1` | `u8` | *"the count that finished games are compared with; goes up when such a game is saved, cleared with the first new game"* |
| `rounds_finished` | `0x7E299E` | `u8` | *"how often the game was played to its end"* |

The first is **persistent** (in the saved-RAM region); the second is **work RAM**.

### The handshake

**On choosing a file** (`choose_file.c:91`):

```c
wr8(rounds_finished, rd8(saved_rounds));
```

**On completing a save** (`save_files.c:124-127`):

```c
rounds = rd8(saved_rounds);
if (rounds == rd8(rounds_finished)) {
    wr8(saved_rounds, (u8)(rounds + 1));
}
```

**`saved_rounds` increments only when it still equals the value copied at file-selection
time.** So the increment happens at most once per session: if the player selects a file,
finishes the game, and saves, `saved_rounds` goes up by one. If they select, save, and
save again, the second save does **not** increment — because `saved_rounds` has moved away
from `rounds_finished`.

**This is a guard against double-counting a single completion**, implemented as an
equality test rather than a flag.

`REQ-PROG-001`, `REQ-PROG-002`, `REQ-PROG-003`.

### Clearing

`menu_open.c:104` sets `saved_rounds` to 0 — *"cleared with the first new game."*

`REQ-PROG-004`.

### The `u8` boundary

**Both variables are `u8`.** After 256 completions `saved_rounds` wraps to 0. Whether the
handshake still behaves correctly across the wrap is **not established** — the equality
test would compare a wrapped value against a stale `rounds_finished`. Recorded as an open
edge case rather than assumed benign.

`REQ-PROG-005`, **Q26**.

## 2. New Game+ — what carries over

`MenuSaveReadNewGame` (`save_files.c:207-…`, `FF:FAED`). The header lists it directly:
*"the bag, the characters and their names, and who has been taught magic."*

| Carried forward | Mechanism |
|---|---|
| Bag contents | block move from the save slot |
| Characters and names | block move |
| Learned magic | one byte from cartridge `MAGIC_TAUGHT` + slot address → `story_progress + 480` |

`REQ-PROG-006`, `REQ-PROG-007`.

## 3. New Game+ — what is reset

### Story items are removed

```c
for (place = 0; place < BAG_END; place++) {          /* 0xF2 = 242 slots */
    u8 item = rd8(bag_items + place);
    if (item != 0 && (rd8(item_or_tech_flags + item) & OF_THE_STORY)) {   /* 0x10 */
        wr8(bag_items + place, 0);
        wr8(bag_counts + place, 0);
    }
}
```

**Every item flagged `OF_THE_STORY` (bit 0x10) is stripped from the bag**, with both its
count and its slot cleared. So New Game+ does **not** carry story items — they would
break the new playthrough's progression.

**The bag is carried but filtered**, which is a subtler behaviour than "carry the bag."

`REQ-PROG-008`.

### Gear is reset to first-beginning loadouts

`put_on_first_gear` (`save_files.c:~180`):

- Iterates **6 characters**, `RECORD_BYTES = 0x50` apart, in bank `0xCC`.
- Each gets `PIECES = 4` gear placements.
- **One character is an exception**: `WEAPONLESS_RECORD = 5 × 0x50`, and for that record
  `dec16(menu_work + 4)` reduces the piece count — *"all but the weapon of the one who
  fights with bare hands."*

So the gear reset is **not uniform**: five characters get four pieces, one gets three.

The header confirms: *"every character puts on the gear of the game's first beginning, all
but the weapon of the one who fights with bare hands."*

`REQ-PROG-009`, `REQ-PROG-010`.

### Hit points and magic points are filled

`next_job(done, FILL_HIT_POINTS)` then `next_job(done, FILL_MAGIC_POINTS)` — jobs 6 and 7.
**HP and MP are restored to full**, consistent with a fresh start.

`REQ-PROG-011`.

## 4. Relationship to `PKG-LEVEL`

`PKG-LEVEL` recovered how experience becomes levels within a battle. **Progression is a
different axis**: `saved_rounds` counts *completions*, not levels. The two do not interact
in the code examined — `MenuSaveReadNewGame` does not touch `levels_reached` or
`saved_experience`.

**Whether a New Game+ character keeps their levels is therefore not established here.**
The header's list of carried state ("the bag, the characters and their names, and who has
been taught magic") does not mention levels, but the block moves could carry them
implicitly. **Q27.**

`REQ-PROG-012`.

## 5. Requirements

| ID | Requirement | Class | Evidence | State |
|---|---|---|---|---|
| **REQ-PROG-001** | Progression uses two `u8` variables — persistent `saved_rounds` and work-RAM `rounds_finished`. | ESSENTIAL | `ram.h:7,1620` | S1 |
| **REQ-PROG-002** | `rounds_finished` is copied from `saved_rounds` at file selection. | ESSENTIAL | `choose_file.c:91` | S1 |
| **REQ-PROG-003** | **`saved_rounds` increments only when it still equals `rounds_finished`** — at most once per session. | ESSENTIAL | `save_files.c:124-127` | S1 |
| **REQ-PROG-004** | `saved_rounds` is cleared at the first new game. | ESSENTIAL | `menu_open.c:104` | S1 |
| **REQ-PROG-005** | Both counters are `u8` and wrap at 256; behaviour across the wrap is unestablished. | ESSENTIAL (edge case) | `ram.h:7,1620` | S1, **Q26** |
| **REQ-PROG-006** | New Game+ carries the bag, characters, names, and learned magic. | ESSENTIAL | `save_files.c:199-205` | S1 |
| **REQ-PROG-007** | Learned magic is one byte read from cartridge at `MAGIC_TAUGHT` + slot address. | ESSENTIAL | `save_files.c:235` | S1 |
| **REQ-PROG-008** | **Items flagged `OF_THE_STORY` (0x10) are stripped from the bag** — the bag is carried but filtered. | ESSENTIAL | `save_files.c:241-249` | S1 |
| **REQ-PROG-009** | Gear is reset to first-beginning loadouts for 6 characters. | ESSENTIAL | `put_on_first_gear` | S1 |
| **REQ-PROG-010** | **The gear reset is not uniform** — the weaponless character gets three pieces, not four. | ESSENTIAL | `put_on_first_gear`, `WEAPONLESS_RECORD` | S1 |
| **REQ-PROG-011** | Hit points and magic points are filled on New Game+. | ESSENTIAL | `save_files.c:234-236` | S1 |
| **REQ-PROG-012** | Progression counting and level advancement are separate axes; the code examined does not link them. | ESSENTIAL | §4 | S1, **Q27** |
| **REQ-PROG-013** | `MenuSaveReadNewGame` is reached from `choose_file.c:165`. | ESSENTIAL | `choose_file.c:165` | S1 |
| **REQ-PROG-014** | Block-move job sequencing, `VER()` version-dependent addresses, and cartridge banking are hardware mechanisms. | HW-MECH | throughout | S1 |
| **REQ-PROG-015** | Save-file piece layout and the eight-piece list are `PKG-SAVE`'s subject. | BOUNDARY | `save_files.c` | S1 |

## 6. Open questions

| ID | Question |
|---|---|
| **Q26** | Do `saved_rounds` and `rounds_finished` behave correctly across the `u8` wrap at 256 completions? |
| **Q27** | **Does a New Game+ character keep their levels and experience?** The header's carried-state list omits them, but block moves could carry them implicitly. |
| **Q28** | Is `saved_rounds` used anywhere besides the handshake — e.g. to unlock content? **Four sites across three files** were found (`menu_open.c:104`, `save_files.c:124,126`, `choose_file.c:91`), all part of the handshake. Whether that is exhaustive depends on the search covering every bank. |

## 7. Limitations

| Limitation | Effect |
|---|---|
| Nothing executed | All S1. |
| Save-file layout not examined | The eight-piece list and slot addressing are `PKG-SAVE`. |
| Level retention unresolved | **Q27** — the most consequential gap in this package. |
| Four `saved_rounds` sites, all in the handshake | A wider search across all banks may reveal further uses (Q28). |
| `put_on_first_gear` internals | The gear-place indirection is read at the level of "what is reset", not "how each piece is chosen". |
| Character identity | Record 5 is inferred to be the bare-handed fighter from the constant name; not independently confirmed against content. |