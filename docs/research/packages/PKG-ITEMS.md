# PKG-ITEMS — Inventory Mechanics

| Field | Value |
|---|---|
| Package | PKG-ITEMS |
| Status | **Mechanics recovered; item data still E4-blocked** |
| Corpus | `CT@f7e8a6a` |
| Requirements | `REQ-ITEMS-001` … `REQ-ITEMS-014` |

Sources: `CT@6d93df1:src/ct/menu/bag_items.c`, `shop_steps.c:495-505`, `field_jobs.c:431-435`,
`memory_setup.c:171`, `item_screen.c:195`.

**Provenance note.** Behaviour is stated in prose and arithmetic; no source is reproduced (OD-R0-04).

## Scope correction

This package was marked **blocked (VER-004)** in the R2 coverage matrix. That was **too broad**.
Two things were conflated:

| Aspect | Status |
|---|---|
| **Inventory mechanics** — how the bag stores, adds, takes, finds | **Recovered here, statically** |
| **Item data** — names, prices, effects, who may use what | **Still E4-blocked** (ROM tables) |

The mechanics are code, not data. Only the second is blocked.

## Summary

The bag is **256 slots** indexed by a byte. Stack size caps at **99**, by **clamping**. Taking is
**all-or-nothing**. Four sentinel values are filtered on add — and one of them is **`0x00`**,
the same value as "no item".

---

## 1. Structure

- **256 slots**, each holding an item byte and a count byte.
- The index is a **byte** and **wraps**: every scan tests for zero to detect wrap-around rather
  than counting to a limit.
- Slots are **parallel arrays**, not a struct array: items and counts are separate.

`REQ-ITEMS-001`.

## 2. Adding

`MenuBagAdd` reads the item and quantity from the menu's selection:

| Step | Behaviour |
|---|---|
| 1 | **Four sentinels are rejected**: `0x00`, `0x5A`, `0x7B`, `0x94`. |
| 2 | Search the bag for the item. |
| 3 | **Found** → skip to the count update. |
| 4 | **Not found** → scan from slot 0 for the first slot whose item byte is **zero**; if the scan wraps, the bag is full and nothing is written. |
| 5 | Write the item, **set its count to 0**. |
| 6 | `count = existing + adding`, **clamped to 99**. |

`REQ-ITEMS-002`, `REQ-ITEMS-003`.

### The cap clamps rather than wraps

`count >= 99 → count = 99`. **This matters:** a wrap would turn adding 50 to an item held at 60
into 9, *losing* items. The clamp loses them too, but silently and in the expected direction.

`REQ-ITEMS-004`.

### The sentinel collision

The four rejected values are the "nothing equipped" markers for weapon, armour, helmet and
accessory. **`NO_WEAPON` is `0x00` — the same value as "empty slot".** The filter in `MenuBagAdd`
is what keeps this from corrupting the bag. Any port that drops the filter, or reorders it after
the find, would let item 0 into the inventory.

`REQ-ITEMS-005`.

## 3. Finding

`MenuBagFind` scans all 256 slots and returns a place with **carry clear**, or 0 with **carry set**.

**A slot whose item matches but whose count is zero does not count as a match — and the search
continues.** But it does not simply continue with the same item: **it replaces the search item
with the menu's currently-selected item** before carrying on.

In the two callers examined, the argument *is* the selected item, so the substitution is a no-op.
It is nonetheless a **latent behavioural difference**: a future caller passing a different item
would get a search that changes its target midway.

`REQ-ITEMS-006`.

### Free-for-writing, not findable

The two routines disagree about zero-count slots:

| Routine | A slot with a nonzero item byte but count 0 is… |
|---|---|
| `MenuBagFind` | **not a match** |
| `MenuBagAdd`'s free scan | **not free** (it tests the item byte only) |

So such a slot is **unreachable by either path** — a genuine dead entry. `MenuBagTake` normally
prevents them by clearing the item byte when the count reaches zero, but the two routines'
different tests mean the invariant is maintained by the *caller*, not enforced structurally.

`REQ-ITEMS-007`.

## 4. Taking

`MenuBagTake` is **all-or-nothing**:

| Condition | Result |
|---|---|
| item is `0` | returns immediately |
| not found | returns; **nothing changes** |
| `count < taking` | returns; **nothing changes** — **no partial take** |
| `count − taking == 0` | **the slot's item byte is cleared**, freeing it |
| otherwise | count is reduced |

`REQ-ITEMS-008`, `REQ-ITEMS-009`.

## 5. The return value is two things at once

Both mutators return a value that carries **two different payloads**:

1. a **failure indicator** — `0xFF` for a full bag, `0xFE` for too few;
2. **the caller's preserved registers**, from which callers recover state.

**The failure indicator is never examined.** `field_jobs.c` discards the result outright;
`shop_steps.c:497` assigns it and then reads only the **high byte**, using it to recover which
gear slot was being changed. **The status is ignored; the register content is relied upon.**

**This is a porting hazard.** A clean implementation would separate status from state. Here a
port that returned a plain status code would break equipment handling, and one that preserved
registers but dropped the status codes would change nothing observable — because nothing reads
them.

`REQ-ITEMS-010`.

## 6. Items have classes

`MenuItemClass` classifies an item into **one of five classes** plus a number within the class.
`item_screen.c` declares the same class count. The classification drives menu grouping and
display.

The class *boundaries* depend on item data and are **E4-blocked**.

`REQ-ITEMS-011`.

## 7. `MenuBagDone` is an empty stub

The "common end" of all bag mutators **does nothing** — it is documented as restoring registers
and performs no work in the reconstruction. It is a seam, not a behaviour. Worth recording so a
port does not invent obligations for it.

`REQ-ITEMS-012`.

## 8. Requirements

| ID | Requirement | Class | Evidence | State |
|---|---|---|---|---|
| **REQ-ITEMS-001** | **256 slots**, byte-indexed; scans detect wrap by testing for zero. Items and counts are parallel arrays. | ESSENTIAL | `bag_items.c` | S1 |
| **REQ-ITEMS-002** | Four sentinels — `0x00`, `0x5A`, `0x7B`, `0x94` — are rejected before the bag is touched. | ESSENTIAL | `bag_items.c:8,26-29` | S1 |
| **REQ-ITEMS-003** | A new item takes the **first slot with a zero item byte**; a full bag leaves the bag unchanged. | ESSENTIAL | `bag_items.c:31-45` | S1 |
| **REQ-ITEMS-004** | Stacks **clamp at 99** rather than wrap. | ESSENTIAL | `bag_items.c:6,47-50` | S1 |
| **REQ-ITEMS-005** | **`NO_WEAPON` is `0x00`**, colliding with "empty slot". The add-path filter is what prevents corruption. | ESSENTIAL | `bag_items.c:8` | S1 |
| **REQ-ITEMS-006** | A zero-count match is skipped **and the search item is replaced** by the menu selection. A no-op in the callers examined; **latent** otherwise. | ESSENTIAL | `bag_items.c:117-140` | S1 |
| **REQ-ITEMS-007** | A nonzero-item/zero-count slot is **unreachable** by find and not free by add. The invariant is caller-maintained. | ESSENTIAL | §3 | S1 |
| **REQ-ITEMS-008** | Taking is **all-or-nothing**; a short quantity changes nothing. | ESSENTIAL | `bag_items.c:83-114` | S1 |
| **REQ-ITEMS-009** | Reducing a count to zero **clears the slot's item byte**. | ESSENTIAL | `bag_items.c:106-108` | S1 |
| **REQ-ITEMS-010** | The mutators' return carries a failure indicator **and** preserved registers. **The indicator is never read**; the registers are. | ESSENTIAL | §5; `shop_steps.c:497-498` | S1 |
| **REQ-ITEMS-011** | Items belong to **five classes**; boundaries are data-dependent. | ESSENTIAL | `item_screen.c:195` | S1 |
| **REQ-ITEMS-012** | `MenuBagDone` is an **empty stub**. | ADVISORY | `bag_items.c:70-80` | S1 |
| **REQ-ITEMS-013** | Item data — names, prices, effects, usability — is **E4-blocked**. | BLOCKED (E4) | VER-004 | S1 |
| **REQ-ITEMS-014** | Nothing was executed; consumption and display paths were not traced. | LIMITATION | §9 | — |

## 9. Limitations

| Limitation | Effect |
|---|---|
| Nothing executed | All S1. |
| **Item data unrecovered** | Only mechanics. VER-004 still blocks the tables. |
| Consumption not traced | `item_use.c` effects were not read; what an item *does* is out of scope here. |
| Equipment not traced | `NO_*` sentinels concern gear; the equip/unequip path was not read. |
| Theft, won items | `item_theft.c`, `item_won.c` not read — both are RNG consumers. |
| Class boundaries | Five classes are known; their membership is data-dependent. |