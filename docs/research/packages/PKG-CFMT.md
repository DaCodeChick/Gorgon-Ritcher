# PKG-CFMT — Compression and Packed Representations

| Field | Value |
|---|---|
| Package | **PKG-CFMT** |
| Phase | R3 |
| Source | `CT@f7e8a6a` — `native/ct/tools/convert/cartridge.py`, and every `unpack` call site |
| Evidence | **S1 / S2 — static only.** Nothing here is verified by execution. |
| Status | **Recovered in outline; not exhaustively bounded** |

## 1. Purpose

Establish how the original cartridge stores packed content, what a converter must know to unpack it,
and which parts of that knowledge are **format** versus **convention**.

## 2. Scope boundary

This package covers the **storage encoding** of content blocks. It does not cover:

- what the decompressed bytes *mean* — that is each content package's job;
- the SPC700 sample format, which OD-R2-07 scopes as `HW-MECH`.

## 3. Requirements

### REQ-CFMT-001 — One codec, one implementation

**Essential.** A single pack/unpack implementation exists in the cartridge reader. **60 call sites**
consume it. No second codec, no fallback, no variant selection.

### REQ-CFMT-002 — Block framing

**Essential.** A block begins with a **16-bit word** giving the end of its first part, measured from
two bytes past the block's own start. Everything after that word is a sequence of parts.

### REQ-CFMT-003 — Part structure: flag bytes over item groups

**Essential.** Each part is a run of **groups**, and each group is **one flags byte followed by up
to eight items**, tested **lowest bit first**:

| Flag | Item |
|---|---|
| `0` | a **literal byte**, one byte wide |
| `1` | a **back-reference**, two bytes wide: *how far back*, and *how long* |

**A group's item count is not stated in its own flags byte.** The flags byte never says how many of
its eight bits are in use. The count is carried in from the **boundary byte that closes the part
containing the group** — specifically its low six bits — and is held across parts until the next
boundary replaces it.

The direction matters and is easy to state backwards: the count for a group is specified **after**
it, by the boundary that ends its part. Reading the count as belonging to the boundary *before* the
group inverts the encoding.

### REQ-CFMT-004 — Two back-reference widths, selected at the part boundary

**Essential.** The byte at a part boundary encodes two things: **how that part's back-references are
split**, and **how many items the preceding group carried**.

| Top two bits of the first boundary byte | Back-reference split |
|---|---|
| **clear** | **12 bits distance, 4 bits length** |
| **set** | **11 bits distance, 5 bits length** |

A boundary group of **zero items terminates the block**.

**The width is a property of the whole block, not of each part.** It is selected once, from the
first boundary byte, and holds for every back-reference in the block. A block does **not** mix the
two modes.

**A documentation/code discrepancy, recorded rather than reconciled.** The implementation's own
description says the boundary byte "says how that word is split", which reads as per-part
selection. The code assigns the split once, before the loop, and never revisits it. **The code
governs.** **A claim withdrawn.** An earlier draft asserted that *a decoder honouring per-part selection would
still decode every block this encoder produces.* That is a statement about the **encoder**, and no
encoder analysis was performed — the evidence gathered is decoder-side only. **The claim is
withdrawn as unsupported**, not merely unverified. Whether the encoder ever emits per-part selection
is R3-Q11 and requires shipped data.

*An earlier draft of this requirement stated that a block may mix both widths. That was wrong, and
the correction came from checking the assignment sites rather than from re-reading the description.*

### REQ-CFMT-005 — Length is stored as a count minus three

**Essential.** A back-reference's length field is **the run length less three**. The shortest
copyable run is therefore **3 bytes**, and lengths of 1 and 2 cannot be expressed as copies — they
must be emitted as literals.

**This is the single most important detail for a re-encoder**, and the easiest to get silently
wrong: an implementation that stores the raw length will round-trip its own output and pass a
self-test while producing a stream the original decoder misreads.

### REQ-CFMT-006 — Distance is backwards from the output, not the input

**Essential.** A copy reads from **the already-produced output**, at *current output position minus
distance*. Overlapping runs are therefore possible and meaningful — a distance shorter than the
length repeats the same bytes.

**Any decoder that reads from the compressed input instead will produce different output and may not
obviously fail.** This must be preserved exactly if byte-identical round-tripping is ever required.

### REQ-CFMT-007 — Compression is conventional, not self-describing

**Essential — and the finding with the widest consequence.**

**There is no compression flag in the data.** A block does not announce whether it is packed.
Evidence: at the one site that branches, the decision comes from a **`packed` argument supplied by
the caller** — not from anything read at the block's address. Where the content is not packed, the
reader takes the remainder of the bank as raw bytes instead.

Every other call site passes an address it already knows to be packed.

**Bounded to what was examined.** No compression discriminator was found **at the call sites
examined**. That is a negative finding over that evidence, and it does not establish that compression
is **universally undetectable** — an unexamined region, or a discriminator reached by a route this
reading did not follow, could carry one.

**What the evidence supports:** at every site examined, the packed-or-not decision came from the
caller's knowledge of what it was reading, not from the bytes at that address. **What it does not
support:** a general claim about the format.

**Consequence for Gorgon Ritcher, on that narrower basis:** a conversion built the same way would
need a **map of which regions are packed**, derived from knowledge of the original layout. That map
is *convention*, and convention does not survive into content that was never in the cartridge.

This is a direct argument for R3's position that converted content should be **self-describing**.
The original's encoding works only because the decoder was written alongside the encoder and both
knew the layout.

### REQ-CFMT-008 — Empty content is short-circuited, not compressed-empty

**Advisory.** Absent content is handled by **not decompressing at all** — the caller yields an empty
list or empty bytes based on whether an entry is used. There is no representation of an empty
compressed block.

**Consequence:** "unused" and "empty" are the same state in the source, and cannot be distinguished
after conversion without additional information.

### REQ-CFMT-009 — Decompression precedes every other transform

**Essential.** The extraction pipeline is observed in a consistent order:

```
decompress  →  optionally slice to the needed length  →  reinterpret / tile / widen  →  emit section
```

Slicing occurs **after** decompression, so a caller needing only part of a block still pays for the
whole of it. The reinterpretation step is where encoded bytes become a content domain's own types.

### REQ-CFMT-010 — The codec carries no hardware meaning

**Boundary.** This encoding is a property of how the cartridge stores data, not of how the console
reads or displays it. **It is content-adjacent, not machine-adjacent.**

Decompressing at conversion time and re-encoding in a chosen form is therefore the natural split,
and doing so removes the codec from the runtime entirely. Whether the *replacement* form should be a
portable schema or something self-describing is **R3-Q3**.

**Note on the boundary.** Recovering an encoding's *source format* is not the same as excluding its
*meaning*. Where a hardware-derived encoding carries content a player experiences — sample data, and
with it pitch, tuning, loop points, and a song's relation to the samples it addresses — the decoded
result is **R3 content scope** even though the container was machine-shaped. PKG-CAUD is the place
that distinction is applied, and it is not yet started.

## 4. Open questions — and which kind each one is

**Four questions, and they are not all the same kind.** Two ask about the codec's logic, which static
reading can settle. Two ask about **shipped data**, which no amount of source reading can answer.

| ID | Question | Kind | Resolvable without ROM? |
|---|---|---|---|
| **R3-Q8** | Is the boundary-byte encoding fully determined, or does the item-count field admit unused values? | **codec logic** | **yes** |
| **R3-Q9** | Can a block end exactly at a part boundary, or must it always carry a terminating zero-item group? | **codec logic** | **yes** |
| **R3-Q10** | Does any shipped block exercise the 12-bit distance mode? | **shipped data** | **no** |
| **R3-Q11** | Does any shipped block use more than one width mode across its parts? | **shipped data** | **no** |

**The distinction is load-bearing.** R3-Q10 and R3-Q11 ask whether the original's *content* makes use
of capacity the codec *permits*. A decoder that fixes the width once may faithfully reflect the data,
or be a simplification the data never exercises — and no static reading separates those.

> **SUPERSEDED** — an earlier version said "all three are answerable statically from the codec's own
> logic." Wrong twice over: there are four questions, not three, and the two shipped-data questions
> are not statically answerable at all.

**All four remain open. None is dropped.**

## 5. What would falsify this package

A byte-level extraction showing any of:

- a block whose structure does not match REQ-CFMT-002 framing;
- a copy length of 1 or 2 (REQ-CFMT-005);
- a distance exceeding the 11- or 12-bit field;
- a region decompressing under the assumption it is packed.

**None of these can be checked without ROM supply.** Every requirement above is static.