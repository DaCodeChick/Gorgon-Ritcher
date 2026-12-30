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

### Region and revision

| Marker | Value |
|---|---|
| Header title string | `CHRONO TRIGGER       1` — **revision 1** |
| Product code | `C3ACTE` |
| Checksum complement at 0xFFDC / 0xFFDE | `0x8773` / `0x788C` — **valid** |

The header string sits at **file offset 0xFFC0**. The offset a naive `address − 0xC00000` reading
would predict (0x3FFC0) is **all zeros**, so the header's position is a property of this dump's
layout and is **not explained here**. It does not affect content addressing, which was verified
separately below.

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

The world-record table's entries increase by **0x17 = 23 bytes** between successive entries:

```
0xfd10, 0xfd27, 0xfd3e, 0xfd55, 0xfd6c, 0xfd83, 0xfd9a, 0xfd83 …
```

**The stride is 23 in the shipped data.** This independently corroborates the corrected
representation established in the dependency register — the world record is 23 bytes and the
offsets 21 and 22 belong to it. What was previously source-derived is now **ROM-confirmed for its
size and layout**.

What is *not* confirmed: the meaning of any individual field within the record, or whether offsets
21 and 22 are populated in every record. Field semantics remain source-derived.

## 4. What this authorization does and does not settle

| Question | State |
|---|---|
| Is this the ROM the corpus pins? | **yes — verified by SHA-1** |
| Is the address convention sound? | **yes — three addresses checked** |
| Is the world record 23 bytes? | **yes — stride observed** |
| Do dual-ROM or Japanese comparisons become possible? | **no** — only the US ROM is supplied |
| Does it authorize running the converter or the game? | **no** — separate authorization |
| Does it make static findings runtime-verified? | **no** — no code was executed |

## 5. Data handling

- The ROM was **read only**. It was not modified, moved, or copied into either repository.
- Nothing extracted from it is committed. Findings are recorded as hashes, offsets, aggregate
  statistics and structural description.
- OD-R0-04 stands: no reconstructed game source is reproduced.
- No additional ROM was acquired.