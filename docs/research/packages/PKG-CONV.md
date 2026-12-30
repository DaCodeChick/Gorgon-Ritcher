# PKG-CONV — The Upstream Conversion Tool

| Field | Value |
|---|---|
| Package | **PKG-CONV** |
| Phase | R3 |
| Source | `CT@f7e8a6adf6aeebb2cccfbcb19fa9998e46cf7997` (v1.4) — `native/ct/tools/convert` |
| Evidence | **S1 / S2 — static only.** Nothing here is verified by execution. |
| Status | **complete** — 8 of 12 investigation dimensions recovered |
| Kind | **survey** — an investigation summary; it states findings, not requirements |

## 1. Purpose

Establish what the upstream conversion tooling assumes, what it validates, how it extracts, and
which parts of its approach Gorgon Ritcher should treat as evidence, precedent, or something to
reject.

**`game.dat` and everything the tool emits are comparative evidence.** They are not an authorized
native format for this project.

## 2. Scale

| Measure | Value |
|---|---:|
| Files | 90 |
| Lines | ~19,150 |
| Largest single module | `field_side_patches.py`, 6,800 lines |

## 3. Findings

### 3.1 ROM identification is a pin, not a range

The tool validates by **SHA-1 against exactly two known dumps** — the USA and Japan revisions. A
mismatch **terminates the process**. No revision range is supported; two files are.

A "place" is **bank and address combined**; the offset computation requires a cartridge bank and
rejects anything outside it.

**Assessment.** Pinning is defensible for a fidelity tool and fatal for a tool that must ingest
independently authored content. These are **two use cases** and R3-Q1 should not be answered for
both at once.

### 3.2 Regional divergence is two kinds of difference

A version-conditional selector appears at **824 lines / 873 occurrences** (see VER-014):

| Kind | Count | Meaning |
|---|---:|---|
| address-shaped | 725 | the data lives elsewhere |
| small-constant | **108** | **a different value, not a different location** |
| unclassified | 40 | non-numeric operands; 29 need name resolution |

**The 108 are the ones a converter can miss.** A tool that only relocated data would produce a game
that runs but presents differently, with nothing to flag it.

The output format models this: sections carry a **language tag**, and a second class draws art from
the **Japanese** ROM while presenting it under **both** languages. The original needed two ROMs'
content to present one game.

### 3.3 Scripts carry absolute work-RAM addresses

Script operands are resolved by classifying which **memory range** they fall in, returning an
*(index, offset)* pair. Before classifying, **memory mirrors are resolved** — direct-page references
are rewritten into work RAM.

**This is the aliasing hazard R2 recorded as "an address outranks a name", now executable.** An
address outside every known range is a **hard failure**, not a default.

### 3.4 Reachability is computed, not assumed

The script walker follows control flow from entry points and collects **only reachable offsets**.
The source explains why: scripts of places nobody reaches may be too short for their declared
object count, so trusting the jump table blindly reads out of bounds.

**Static reachability is not gameplay reachability.** The walker establishes what the *interpreter*
could reach. It says nothing about whether a player can arrive.

### 3.5 Error handling is strict throughout

**38 `raise ValueError`**, 15 assertions, 2 hard exits. No fallbacks, no defaulting.

**Strict validation is appropriate for both** ROM conversion and independently authored content — a
silently defaulted value is a bug either way, and worse in the authored case, where an author can
fix what is refused but cannot find what was quietly substituted. What differs is **diagnosis**, not
strictness: an authoring tool must name the record, field and reason.

### 3.6 The tool is more decoupled than its size suggests

| Relation | Count |
|---|---:|
| modules importing the container | 10 |
| modules importing the cartridge | **4** |
| modules declaring version-shared sections | **20** |

Only four modules reach for the ROM directly; it is **injected**, not imported.

**Qualified:** this is **import structure**, not content. References between sections are data, not
code, and no import table would reveal them. **No content-level dependency has been traced.** The
dependency register remains outstanding.

### 3.7 A second script subsystem exists

`restored/` holds 17 modules with a language class of its own, standing behind both English and
Japanese.

**Qualified.** I have not read its contents. That upstream considered extraction alone insufficient
for text is an **inference from the subsystem's existence**, not an observed fact.

### 3.8 `field_side_patches.py` at 35% of the tool

**Qualified.** Unread. Two readings fit and the evidence does not separate them: field content
genuinely is irregular, or the reconstruction compensates for something the format does not express.

## 4. Investigation dimensions — 8 of 12 recovered

| Dimension | Disposition |
|---|---|
| Input assumptions, ROM revisions | **recovered** |
| ROM identification and validation | **recovered** |
| Extraction boundaries | **recovered** |
| Pointer and reference resolution | **recovered** |
| Compression and decompression | **recovered** — see PKG-CFMT |
| Regional differences | **recovered** |
| Generated content organization | **recovered** — see the format inventory |
| Validation and error handling | **recovered** |
| Relocation and transformation | **partial** — mirror resolution seen; full transform not traced |
| Information retained or discarded | **open** — needs ROM supply to bound |
| Runtime dependencies introduced | **partial** — consumer identified; not traced |
| Dependencies between content categories | **partial** — import structure only; content references untraced |

## 5. Limits

Static reading only. Nothing was executed, no ROM was read, and no conversion was performed.
**A recovered format is a specification, not a result.**