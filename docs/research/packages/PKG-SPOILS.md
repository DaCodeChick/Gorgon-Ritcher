# PKG-SPOILS — What a Fallen Enemy Leaves

| Field | Value |
|---|---|
| Package | PKG-SPOILS |
| R1 matrix row | inside row 6 (battle logic) |
| Status | **Collection semantics recovered**; display pass not attempted |
| Corpus | `CT@f7e8a6a` (code byte-identical to `6d93df1`) |
| Requirements | `REQ-SPOILS-001` … `REQ-SPOILS-014` |
| Closes | PKG-BFORM §8 "spoils" obligation |
| Boundary | Item *effects* and inventory are `PKG-ITEMS`; this covers collection only |

Source: `CT@6d93df1:src/ct/battle/battle_spoils.c` (274 lines, 3 public routines).

## Summary

A defeated enemy carries a **7-byte loot record**. Collection accumulates experience,
money, and technique points unconditionally, and decides an item drop under a rule that
**consumes the battle RNG stream conditionally**.

**Principal finding: the drop rule depends on whether the item can also be robbed.** If
the dropped item is the same as the robbable item, it **always** drops and **no RNG is
consumed**. Otherwise a mark bit must be set *and* a 1-in-10 draw fails — so the same
enemy either always drops, sometimes drops, or never drops depending on data and state.

---

## 1. The loot record

`CT@6d93df1:src/ct/battle/battle_spoils.c:55-101` (`FD:ABA2 BattleCollectSpoils`).

The record is indexed by `kind × LOOT_RECORD`, where `kind` comes from
`who_takes_part[who]`. Seven bytes:

| Offset | Field | Width |
|---|---|---|
| `+0` | experience | 2 |
| `+2` | money | 2 |
| `+4` | dropped item | 1 |
| `+5` | robbable item | 1 |
| `+6` | technique points | 1 |

This matches the header: *"His record of 7 bytes has them."*

`REQ-SPOILS-001`.

## 2. Two guards

Collection returns early in two cases: the enemy's place-flag byte has bit `0x40` set
(**already harvested**), or the enemy's participation byte names no loot record at all
(**leaves nothing**).

An enemy already harvested leaves nothing, and an enemy with no loot record leaves
nothing.

`REQ-SPOILS-002`.

## 3. Accumulation

Experience and money are **added** to running totals, not assigned:

Each pool is **added to**, not assigned:

- experience — the record's 16-bit field at offset 0, added to the running experience total;
- money — the record's 16-bit field at offset 2, added to the running money total;
- technique points — the record's single byte at offset 6, added to a **three-byte**
  running total, with any carry incrementing that total's third byte.

**Technique points are a three-byte value** — the carry increments `spoils_technique_points + 2`.
Experience and money are two bytes. **The three pools have different widths**, which is
easy to miss when they are handled side by side.

Multiple enemies are collected in sequence, so the totals accumulate across the battle.

`REQ-SPOILS-003`, `REQ-SPOILS-004`.

## 4. The item drop rule

This is the part with real structure:

The dropped-item field is read first; if it is zero there is nothing to drop and
collection ends.

Otherwise the record's **dropped item** (offset 4) is compared against its **robbable
item** (offset 5):

- **If the two are equal**, the item is placed into the **second** of the two keep-lists
  (`spoils_items + 3`) and collection returns. **No draw occurs.**
- **If they differ**, the enemy's loot-mark byte is tested for bit `0x40`. Only when that
  bit is set is a draw made from the battle stream over the range 0–99, and the item is
  placed into the **first** keep-list only if the draw is **below 90**.

The two tests are joined by short-circuit conjunction, so **a clear mark bit prevents the
draw from happening at all** (§4).

Three cases:

| Case | Outcome | RNG consumed |
|---|---|---|
| Drop item **equals** robbable item | **always** drops, into the *second* list | **none** |
| Mark bit `0x40` clear | never drops | **none** |
| Mark bit set | drops with probability 9/10 | **one draw** |

**The two outcomes go into different lists** — `spoils_items` for the random drop,
`spoils_items + 3` for the guaranteed one. They are not merged.

`REQ-SPOILS-005`, `REQ-SPOILS-006`, `REQ-SPOILS-007`.

### The draw is short-circuited

`&&` in C short-circuits, so **when the mark bit is clear no draw is made at all**. This
is a third conditional-consumption site, joining `PKG-HEAL` REQ-HEAL-004 (remainder
gated) and REQ-HEAL-005 (unconditional). **The battle RNG stream's consumption pattern
depends on data, state, and control flow — not on script structure alone.**

That is a significant constraint on any implementation that precomputes or batches RNG
consumption.

`REQ-SPOILS-008`.

### The test uses the low byte

`LO(BattleFarRandom(100, 0).a) < 90`. The range 0–99 fits in a byte, so the low byte is
the whole value. Not a defect, but it means **the high byte is discarded by design**, and
a range above 255 would silently wrap.

`REQ-SPOILS-009`.

## 5. The two item lists and silent loss

`keep_item` (`battle_spoils.c:~130`) scans three slots:

The helper walks **three slots** in order. The first **empty** slot receives the item and
sets the "items won" message flag. If a slot already holds **the same item**, the helper
returns having done nothing — the duplicate is discarded. If **no slot is empty and no
slot matches**, the walk ends without action and **the item is lost without a trace**;
there is no fourth case and no error path.

- First empty slot takes the item.
- **A duplicate is silently discarded** — *"no item twice"*.
- **If all three slots are full and none matches, the loop falls through and the item is
  lost without a trace.** There is no fourth case and no error path.

So a battle that would drop four distinct items yields three, silently. This is
**observable behaviour** and must be preserved even though it looks like an oversight.

`REQ-SPOILS-010`, `REQ-SPOILS-011`.

## 6. Experience turned into money

`BattleExperienceToMoney` (`battle_spoils.c:104-…`, `FD:B201`):

When the count of experience-for-money accessories is nonzero, the **whole** experience
reward is added to the money reward, experience is zeroed, and the message-flag byte is
rewritten: its low seven bits are cleared and the "money won" flag set. The flag rewrite
matters because the display routine keys off that byte — **the conversion changes what the
player is told, not just the numbers.**

**An accessory converts the entire experience reward into money**, zeroing experience and
rewriting the message flags: bit 0x7F is cleared and `TELL_MONEY` set. The flag rewrite
matters because the display routine keys off `spoils_to_tell` — **the conversion changes
what the player is told, not just the numbers.**

`REQ-SPOILS-012`.

## 7. RNG stream identity

`BattleFarRandom` (`battle_services.c:48-57`, `C1:FDCB`) is a **thin far-call wrapper**:
it calls `BattleRandomBetween` and discards the middle return value. **It draws from the
battle RNG stream**, the same one as everything else in battle.

So the name suggests a separate source; it is not one. This matters for
`PKG-RNG`'s consumer accounting.

`REQ-SPOILS-013`.

## 8. Requirements

| ID | Requirement | Class | Evidence | State |
|---|---|---|---|---|
| **REQ-SPOILS-001** | An enemy's loot record is 7 bytes: experience (2), money (2), dropped item, robbable item, technique points. | ESSENTIAL | `battle_spoils.c:79-96` | S1 |
| **REQ-SPOILS-002** | An already-collected enemy, or one with no loot record, leaves nothing. | ESSENTIAL | `battle_spoils.c:63,66-68` | S1 |
| **REQ-SPOILS-003** | Experience and money **accumulate** across enemies in a battle. | ESSENTIAL | `battle_spoils.c:79-83` | S1 |
| **REQ-SPOILS-004** | Technique points are a **three-byte** value; experience and money are two bytes. | ESSENTIAL | `battle_spoils.c:84-89` | S1 |
| **REQ-SPOILS-005** | If the dropped item equals the robbable item, it **always** drops. | ESSENTIAL | `battle_spoils.c:94-97` | S1 |
| **REQ-SPOILS-006** | Otherwise a mark bit must be set and a 1-in-10 draw must fail. | ESSENTIAL | `battle_spoils.c:99-101` | S1 |
| **REQ-SPOILS-007** | Guaranteed and random drops go into **two separate lists** of three. | ESSENTIAL | `battle_spoils.c:95,100` | S1 |
| **REQ-SPOILS-008** | **No draw occurs when the mark bit is clear** — `&&` short-circuits. RNG consumption depends on data and state. | ESSENTIAL | `battle_spoils.c:99` | S1 |
| **REQ-SPOILS-009** | The draw test uses the **low byte**, so ranges above 255 would wrap. | ESSENTIAL | `battle_spoils.c:100` | S1 |
| **REQ-SPOILS-010** | An item already in the list is silently discarded. | ESSENTIAL | `keep_item` | S1 |
| **REQ-SPOILS-011** | If all three slots are full, a further drop is **lost without a trace**. | ESSENTIAL | `keep_item` | S1 |
| **REQ-SPOILS-012** | An accessory converts all experience into money and rewrites the message flags. | ESSENTIAL | `battle_spoils.c:109-119` | S1 |
| **REQ-SPOILS-013** | `BattleFarRandom` draws from the **battle** stream, not a separate one. | ESSENTIAL | `battle_services.c:48-57` | S1 |
| **REQ-SPOILS-014** | Shift-and-add multiply, far-call indirection, and the scratch-word layout are hardware mechanisms. | HW-MECH | `battle_spoils.c:71-74` | S1 |

## 9. Explicitly not required

- **Not required:** the loot table *contents* (ROM data, E4-blocked), `LOOT_RECORD`
  sizing as an addressing concern, or the far-call mechanism.
- **Not attempted:** `BattleTellSpoils` (`FD:AD17`), the display pass. It reads
  `spoils_to_tell` and formats messages; it is presentation-adjacent and belongs with
  `PKG-MENU` or the UI pass, not here.

## 10. Cross-subsystem notes

- **RNG:** a **third** conditional-consumption pattern, and the clearest one yet —
  consumption depends on a data bit *and* on which of two item fields matched. Carried
  into the address-scoped state audit and `PKG-RNG` REQ-RNG-008.
- **`PKG-ITEMS`:** the boundary is collection versus use. `keep_item` decides *whether an
  item is acquired*; `PKG-ITEMS` must decide what acquiring it means.
- **`PKG-LEVEL`:** `spoils_experience` is the hand-off point — `BattleShareRewards`
  reads it immediately after collection.
- **`PKG-BFORM`:** closes the "spoils" row of §8.

## 11. Limitations

| Limitation | Effect |
|---|---|
| Nothing executed | All S1. No S4. |
| No harness built | The 9/10 probability is stated by the code, not measured. Low risk — it is a literal comparison against 90. |
| Loot table contents blocked | Which enemy drops what is ROM data (E4). |
| `BattleTellSpoils` not examined | The presentation of rewards is unrecovered. |
| `loot_marks_or_member_checked` provenance | The aliased name suggests two uses; which applies here is not resolved. |
| Multiple-enemy ordering | Enemies are collected in some order; the order affects list occupancy and therefore which items are lost. Not traced. |