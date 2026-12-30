# Supplemental Verification — US ROM

| Field | Value |
|---|---|
| Input | US Chrono Trigger SNES ROM, supplied by the owner |
| Location | outside both repositories; **never moved, copied into, or committed** |
| Authorization | R3 research and verification, read-only |
| Evidence class | **E4 — ROM content** (previously unreachable under OD-R0-02) |
| Registers as | supplemental input; **does not reopen any closed phase** |

## 1. Identification

| Property | Value | Pinned expectation | Match |
|---|---|---|---:|
| Size | **4,194,304 bytes** (0x400000) | 4,194,304 | **yes** |
| SHA-1 | `de5822f4f2f7a55acb8926d4c0eaa63d5d989312` | identical | **yes** |
| SHA-256 | `06d1c2b06b716052c5596aaa0c2e5632a027fee1a9a28439e509f813c30829a9` | not pinned upstream | recorded |
| CRC32 | `2D206BF7` | not pinned upstream | recorded |

**The SHA-1 match is decisive.** This is byte-identical to the USA dump the pinned corpus names.
Identification did not rest on the filename.

### Copier header

**None present.** The size is exactly 0x400000 with no 512-byte prefix, and the SHA-1 matches the
headerless expectation. A copier header would have shifted every offset and changed the hash.

### Region and revision — header fields, not the title string

The internal header at file offset `0xFFC0` (canonical address `0xC0FFC0`) parses as:

| Field | File offset | Value | Meaning |
|---|---:|---|---|
| Title | `0xFFC0`–`0xFFD4` | `CHRONO TRIGGER` + spaces (21 bytes) | cosmetic; space-padded |
| Map mode | `0xFFD5` | `0x31` | HiROM, fast |
| Chip type | `0xFFD6` | `0x02` | ROM + RAM + battery |
| ROM size code | `0xFFD7` | `0x0C` | 1<<12 KB = 4 MiB |
| RAM size code | `0xFFD8` | `0x03` | 1<<3 KB |
| Country | `0xFFD9` | `0x01` | North America |
| Developer ID | `0xFFDA` | `0x33` | indicates the expanded header at `0xFFB0` |
| **Version** | **`0xFFDB`** | **`0x00`** | **revision 0 (first)** |
| Checksum complement | `0xFFDC` | `0x8773` (LE) | checksum ^ `0xFFFF` |
| Checksum | `0xFFDE` | `0x788C` (LE) | see below |

The expanded header at `0xFFB0` holds the product code `C3ACTE`.

> **Correction.** An earlier draft of this record read the title as 22 bytes ending in `1` and
> called that revision 1. The title is 21 bytes; the `0x31` at `0xFFD5` is the map-mode byte
> (ASCII `1` by coincidence), and the revision field `0xFFDB` is `0x00`. Revision 1 is **not**
> supported by this header. Identity is in any case settled by the pinned SHA-1 match, which is
> decisive on its own.

### Checksum — independently computed, not merely complementary

Two distinct checks were made with `verification/rom/romlib.py`:

1. **Complement relationship:** `0x8773 ^ 0xFFFF = 0x788C`. This alone only shows the two
   stored words are inverses of each other.
2. **Independent computation:** normalising the checksum fields to `0x0000` / `0xFFFF`
   (any value plus its complement contributes the same amount modulo 2^16, so the result is
   independent of the stored pair) and summing every byte of the image modulo 2^16 gives
   **`0x788C`, matching the stored checksum.**

The ROM checksum is therefore validated, not merely the complement pair.

### Address mapping — corrected

The header string sits at **file offset 0xFFC0**, which under canonical HiROM mapping is SNES
address **`0xC0FFC0`**. There is no anomaly to explain.

> **Superseded.** An earlier revision of this record said the expected offset was 0x3FFC0 and that
> the header's position was "not explained here". That was **my own arithmetic error**, not a
> spec-derived expectation. I computed `0xFFC0 − 0xC00000`, which is **negative** (−12,517,440) and
> is not an offset at all, then separately guessed 0x3FFC0 — which is address `0xC3FFC0`, not the
> header. The correct identity is `offset = address − 0xC00000`, so address `0xC0FFC0` → offset
> `0xFFC0`, exactly where the string was found.

Four distinct notions, kept separate from here on:

| Notion | Meaning |
|---|---|
| **Canonical ROM address** | a full address in banks C0–FF |
| **Mirrored address** | an alias produced by address-line repetition |
| **Bank-relative pointer** | a low-half value whose bank comes from context |
| **File offset** | `canonical address − 0xC00000` |

## 2. Address convention — verified, not assumed

The converter computes a file offset as `place − 0xC00000`. Three independent known addresses were
checked against the ROM:

| Known address | Expected content | Observed | Verdict |
|---|---|---|---|
| `0xC6FD00` | table of `u16` world-record pointers | values incrementing by a constant stride | **confirmed** |
| `0xD0E000` | `u24` pointers into bank 0xD0 | `0xD0E012`, `0xD0E278`, … | **confirmed** |
| `0xFCF9F0` | `u24` pointers into bank 0xF6 | `0xF68000`, `0xF68D59`, … | **confirmed** |

**The convention holds.** Two further facts fall out:

- **Record pointers are bank-relative.** The stored `u16` is the low half only; the caller ORs in
  `0xC60000`. A reader that took the stored value as a full address would be wrong.
- **This is the "an address outranks a name" discipline again** — the pointer's bank is context the
  field does not carry.

## 3. The 23-byte world record, empirically confirmed

The table at `0xC6FD00` holds **8 `u16` entries**, strictly increasing:

```
0xfd10  0xfd27  0xfd3e  0xfd55  0xfd6c  0xfd83  0xfd9a  0xfdb1
```

Each differs from its predecessor by **0x17 = 23**.

> **Superseded.** An earlier revision printed the sequence with `0xfd83` repeated in place of
> `0xfdb1`, which made it look as though the table stepped backwards. That was a **transcription
> error in my own record**, not a property of the data. The table has no backward step.

The corpus declares `RECORDS, WORLDS, RECORD_BYTES = 0xC6FD00, 8, 23`.
**Both the entry count and the record size are now ROM-confirmed.**

Distinguished, because they are easy to conflate:

| Property | Value | Established |
|---|---|---|
| Pointer-table entries | 8 — **no repeats** | observed |
| Ordering | strictly increasing | observed |
| Spacing between entries | 23 bytes | observed |
| Record size | 23 bytes | observed spacing; declared constant |
| Logical world count | 8 | declared constant |

Spacing equal to record size means the records are **tightly packed with no alignment padding**.
That the table is monotonic and repeat-free is a property of *this* table and is **not** a general
claim about pointer tables elsewhere in the ROM: the field-script pointer table at `0xFCF9F0`
repeats 20 pointer values (466 distinct of 513), and dialogue pointer lists repeat addresses
(e.g. list 16: 256 entries, 200 distinct). Record size, table cardinality, spacing, and the
number of *unique* records are distinct measures; only the first three coincide here, and the
logical world count (8) is the declared constant, not a count derived from the pointer values.

Also not generalized: the three addresses verified in §2 confirm the offset convention for those
addresses. They are **not** proof that every address in the ROM follows the same rule, and mirrored
regions were not investigated.

What remains unconfirmed: the meaning of any individual field within a record, and whether offsets
21 and 22 are populated in every record. Field semantics remain source-derived.

## 4. What this authorization does and does not settle

| Question | State |
|---|---|
| Is this the ROM the corpus pins? | **yes — verified by SHA-1** |
| Is the offset convention sound? | **yes for three addresses checked** — not generalized |
| Are there 8 worlds of 23 bytes? | **yes — both ROM-confirmed** |
| Do dual-ROM or Japanese comparisons become possible? | **no** — only the US ROM is supplied |
| Does it authorize running the converter or the game? | **no** — separate authorization |
| Does it make static findings runtime-verified? | **no** — no code was executed |

## 5. Data handling

- The ROM was **read only**. It was not modified, moved, or copied into either repository.
- Nothing extracted from it is committed. Findings are recorded as hashes, offsets, aggregate
  statistics and structural description.
- OD-R0-04 stands: no reconstructed game source is reproduced.
- No additional ROM was acquired.