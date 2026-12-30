# PKG-WORLD — Map Traversal

| Field | Value |
|---|---|
| Package | PKG-WORLD |
| R1 matrix row | 9 |
| Status | **Traversal semantics recovered; map data is ROM content** |
| Corpus | `CT@f7e8a6a` |
| Requirements | `REQ-WORLD-001` … `REQ-WORLD-013` |

Sources: `CT@6d93df1:src/ct/world/leader_walk.c`, `walker_steps.c`, `include/ram.h:126`.

**Provenance note.** Behaviour is stated in prose and arithmetic; no source is reproduced (OD-R0-04).

## Scope

Row 9 is **59 files / 650 routines**. Most of that is map loading, text, graphics and the Epoch
vehicle. This package recovers **traversal semantics** — how the party moves, what stops it, and
where authority over the party's position lies. The rest is listed as not examined.

## Summary

A step is **one 8-pixel tile**, the map **wraps at its edges**, and passability is a **two-byte
property word** tested by a two-bit mask per byte. **The test is direction-independent.**

---

## 1. Authority over the party's position

There is one *leader* object, and the party's place follows it. But **who holds that authority
changes**:

| Situation | The party's place is |
|---|---|
| on foot | the leader's place |
| **in the Epoch** | the **Epoch's** place |
| **riding a Dactyl** | the **Dactyl's** place |

So the party does not always follow the walking object. **A port that modelled the party as
following the leader unconditionally would be wrong in both vehicle cases.**

`REQ-WORLD-001`.

## 2. The step

- A target is computed **one tile of 8 pixels** in the chosen direction.
- The target is **wrapped at the map's edges** — there are no map borders that stop movement.
- If free, the leader walks toward it and **the map scrolls along**.
- If **blocked**, the leader **only turns** that way, and its direction byte has **bit 7 cleared**
  (`& 0x7F`).

**Bit 7 of the direction byte is therefore not part of the direction** — clearing it on a blocked
turn implies it marks something else, most plausibly script-driven versus pad-driven movement.
**Its meaning is not established here.**

`REQ-WORLD-002`, `REQ-WORLD-003`.

### Being blocked is still an input

A blocked step is **not discarded**. The leader turns, stops, and re-runs the standing and
picture scripts. **A port that simply ignored blocked input would lose the turn and the script
trigger.**

`REQ-WORLD-004`.

## 3. Passability — a two-bit mask per tile byte

The test reads a **16-bit word** at `0x7E0022`, declared as **`u8[2]`**: *the properties of the
two tiles above the object's place, left and right*.

**Blocked** when either byte has **bits 0–1** nonzero:

```
blocked  =  (word & 0x0303) != 0
```

A **separate** test in the same file requires **bit 2 of both** bytes:

```
both_set =  (word & 0x0404) == 0x0404
```

So the property byte carries at least two independent flags — a two-bit walking field and a
bit-2 field — and **different callers read different bits of the same word**.

### The test does not consult the direction

**This is the most consequential finding in the package.** `WorldTileBlocksWalking` takes no
direction argument and reads no direction state. **Whether a step is allowed does not depend on
which way the leader is facing or moving.**

`REQ-WORLD-005`.

### A comment/code discrepancy

`leader_walk.c`'s header says *"the four tiles there must be free"*. The code tests **two bytes**
with a two-bit mask each. Under **`GR-R1-017`** — where a comment and the arithmetic disagree, the
arithmetic governs — the **code is authoritative**: two tile-property bytes are consulted.

Whether "four tiles" describes four *bit fields* rather than four tiles is **not established**.
Recorded rather than reconciled.

`REQ-WORLD-006`.

## 4. Idle behaviour

When no key is held, a counter runs and **after 240 frames** a waiting picture is shown.

**A fixed, content-independent idle timeout.** Noted because it is an observable behaviour a port
must reproduce, and because it is the kind of figure that is easy to lose as a magic number.

`REQ-WORLD-007`.

## 5. Movement is gated by a world state

The pad handler returns immediately unless the world's main state is **walking**. Scripts, vehicles
and cutscenes each hold the state elsewhere.

`REQ-WORLD-008`.

## 6. A script can lead the leader

Two routines cover script-driven movement: one starts the leader's own script once it has been
named, and one continues it while **the party's place follows the leader**.

So scripted movement is a **third** authority over position, alongside foot and vehicle.

`REQ-WORLD-009`.

## 7. Requirements

| ID | Requirement | Class | Evidence | State |
|---|---|---|---|---|
| **REQ-WORLD-001** | The party's place follows the leader **only on foot**; in the Epoch or on a Dactyl it is the **vehicle's** place. | ESSENTIAL | `leader_walk.c:82,108` | S1 |
| **REQ-WORLD-002** | A step targets **one tile of 8 pixels**, **wrapped** at the map's edges. | ESSENTIAL | `leader_walk.c:240-246` | S1 |
| **REQ-WORLD-003** | A blocked step still **turns** the leader, and clears **bit 7** of its direction byte. Bit 7's meaning is **not established**. | ESSENTIAL | `leader_walk.c:276-278` | S1 |
| **REQ-WORLD-004** | Being blocked is a **handled input** — turn, stop, re-run standing and picture scripts. | ESSENTIAL | `leader_walk.c:275-286` | S1 |
| **REQ-WORLD-005** | Passability is `(word & 0x0303) != 0` over a two-byte property word. **The test is direction-independent.** | ESSENTIAL | `walker_steps.c:109-113` | S1 |
| **REQ-WORLD-006** | The header says "four tiles"; the code tests **two bytes**. Under `GR-R1-017` the code governs. Reconciliation **not established**. | ESSENTIAL | §3 | S1 |
| **REQ-WORLD-007** | **240 idle frames** before a waiting picture is shown. | ESSENTIAL | `leader_walk.c:240-246` | S1 |
| **REQ-WORLD-008** | Pad handling is gated by the world's main state being walking. | ESSENTIAL | `leader_walk.c:256` | S1 |
| **REQ-WORLD-009** | A **script** is a third authority over the party's position; the party follows the leader while it runs. | ESSENTIAL | `leader_walk.c:345,374` | S1 |
| **REQ-WORLD-010** | A separate test reads **bit 2 of both** property bytes — the word carries multiple independent flags. | ESSENTIAL | `walker_steps.c:98` | S1 |
| **REQ-WORLD-011** | The property word lives in work RAM and is written from tile data; the tile-data rule is **E4-blocked**. | BLOCKED (E4) | `ram.h:126` | S1 |
| **REQ-WORLD-012** | Map loading, text, glyph rendering and the Epoch's time travel are **not examined**. | LIMITATION | §8 | — |
| **REQ-WORLD-013** | Nothing executed. | LIMITATION | — | — |

## 8. Limitations

| Limitation | Effect |
|---|---|
| **Scope is traversal only** | Of 650 routines in row 9, this package addresses the walking core. `map_load.c` (27 routines), text, graphics and vehicle internals were **not examined**. |
| Nothing executed | All S1. |
| **Tile property rule unknown** | What sets bits 0–1 and bit 2 is ROM tile data. **E4-blocked.** |
| Direction byte bit 7 | Observed to be cleared on a blocked turn; **meaning not established**. |
| "Four tiles" | Comment/code discrepancy recorded, not reconciled. |
| Followers | `follower_walk.c` (20 routines) not read; follower collision may differ from the leader's. |