# R3 — Content Formats and ROM Conversion

| Field | Value |
|---|---|
| Phase | **R3** |
| Objective | Establish how original Chrono Trigger content can be **recovered, interpreted, validated and converted** into hardware-independent content suitable for a modern, moddable JRPG engine |
| Status | **In progress — package 1 of 8** |
| Predecessor | **R2 CLOSED, CONDITIONAL PASS** |
| Corpus | `CT@f7e8a6a` |

## 1. The governing constraint

**The original ROM must not be required during ordinary engine execution after successful
conversion.** Conversion is a build-time act; the engine reads only converted content.

Two corollaries the owner stated explicitly, and which this plan does not assume away:

- **Retaining original bytecode is not presumed necessary.**
- **Direct translation into Luau is not presumed sufficient.**

Both are open questions, not defaults.

**Preserve the content, not its cartridge representation.**

## 2. Evidence posture

| Rule | Effect |
|---|---|
| ROM-dependent extraction and execution are **unauthorized** | No conversion may be run or presented as working |
| **Static format recovery is not successful extraction** | A recovered format is a *specification*, never a *result* |
| Do not independently acquire ROMs | OD-R0-02 stands |
| `game.dat` is **comparative evidence** | Not an authorized native format for Gorgon Ritcher |
| `native/ct/tools/convert` is **upstream's work** | Evidence tier 4; nothing copied (OD-R0-04) |

**Every finding below is S1/S2.** None is verified by execution.

## 3. Package division

| Pkg | Scope | Depends on | Status |
|---|---|---|---|
| **PKG-CONV** | The upstream converter: assumptions, ROM identification, extraction boundaries, validation | — | **in progress** |
| **PKG-CFMT** | Compression and packed representations | PKG-CONV | pending |
| **PKG-CFIELD** | Field maps, world maps, tiles, collision, traversal | PKG-CFMT | pending |
| **PKG-CART** | Sprites, animation, palettes, visual effects | PKG-CFMT | pending |
| **PKG-CEVT** | Field events, object scripts, dialogue, localization | PKG-CFMT | pending |
| **PKG-CBTL** | Battle scripts, enemies, encounters, targeting | PKG-CFMT | pending |
| **PKG-CSTAT** | Characters, statistics, progression, equipment, items, shops, techs | PKG-CFMT | pending |
| **PKG-CAUD** | Music, instruments, samples, effects — within OD-R2-07 scope | PKG-CFMT | pending |
| **PKG-XREQ** | Hardware-independent conversion requirements; alternative approaches | all above | pending |
| **PKG-XVAL** | Validation, determinism, provenance, distribution boundaries | all above | pending |

Carried forward from R2: **VER-011** (per-address classification of the 53,727 aliased bytes) is
assigned to **PKG-CSTAT**, where the alias structure bears directly on content record layouts.
**C-01** (`REQ-TECH` prefix migration) is assigned to **PKG-CSTAT**.

## 4. PKG-CONV — first findings

Source: `CT@6d93df1:native/ct/tools/convert/` — **90 files, ~19,150 lines**.

### 4.1 Scale and distribution

| Prefix | Modules |
|---|---:|
| field | 27 |
| scene | 13 |
| world | 6 |
| btlgfx | 5 |
| battle, menu | 3 each |
| restored/ (subpackage) | 17 |

**`field_side_patches.py` alone is 6,800 lines** — 35% of the tool. That concentration is itself
a finding: field-side content is where the original's data is least regular.

### 4.2 ROM identification and validation

- **SHA-1 against exactly two known dumps** — the USA and Japan revisions already registered in
  this project (`de5822f4…`, `a82f0fba…`). **No revision range is supported; two files are.**
- A mismatch **terminates the process** rather than reporting an error.
- A "place" is **bank and address combined** (`0xCC0000` form); the offset computation **requires
  bank `0xC0`–`0xFF`** and rejects anything else.

**Assessment for Gorgon Ritcher:** pinning to two hashes is appropriate for a converter whose
purpose is fidelity to a known original, and **wrong for a tool that must accept independently
authored or derived content**. R3 must not inherit the pinning model without separating the two
use cases.

### 4.3 Regional handling — the most consequential finding

Regional divergence is handled by a **`ver(us, jp)` selector**, mirroring the C code exactly.
It appears at **824 sites** (VER-014, resolved in R2 closure):

| Kind | Count | Meaning |
|---|---:|---|
| **Address-shaped** | 725 | the data lives elsewhere |
| **Small-constant** | **108** | **a different value, not a different location** |

**The 108 are the ones a converter can miss.** They change item-name bytes, letters per call,
visible entries, row steps and tile counts. **A converter that only relocated data would silently
produce a game that runs but presents differently.**

The output format makes this explicit. `game.dat` sections carry a **language tag**, one of four:

| Class | Meaning |
|---|---|
| `BOTH` | identical in both versions — stored once |
| `ENGLISH` / `JAPANESE` | divergent — stored twice |
| `RESTORED` | upstream's restored script, standing behind both |

**And a second, subtler class:** `SHARED_JAPANESE` — *"art that was changed for America"* —
sections taken from the **Japanese** ROM but presented under **both** languages.

**This is a real precedent for the independently-authored requirement.** The original needed two
ROMs' content to present one game in two languages, and the format already models per-section
provenance and language. A converter for Gorgon Ritcher needs that capability **without** being
tied to two specific ROMs.

### 4.4 The output container (comparative evidence only)

| Property | Value |
|---|---|
| Magic | `CTDATA` (8 bytes) |
| Format version | **2** |
| Endianness | little |
| Alignment | 16 bytes |
| Section name | 40 bytes, used once |
| Section table entry | name, language, element, count, offset, length |

Four packing primitives: **numbers** (arrays), **records** (C struct layouts with padding written
out explicitly, little-endian first), **raw** (bytes counted in elements), **blocks** (variable
length).

**The `records` choice is the notable one:** section layouts are expressed as **C struct format
strings**, padding included. That binds the container to a **fixed native layout** — the opposite
of hardware independence, and a decision R3 must evaluate rather than adopt.

### 4.5 A restored-script subsystem exists upstream

`restored/` holds 17 modules: dialogue, terms, markup, decisions, letters, lists, manifest,
pictures, recipe, review, sources, touch, layout, ds, build, check.

**Upstream maintains a parallel, hand-restored script** alongside the extracted one. That is
evidence that **automatic extraction was not considered sufficient for text** — a directly
relevant precedent for R3's localization questions.

## 5. Open questions for R3

| ID | Question |
|---|---|
| **R3-Q1** | Should Gorgon Ritcher's converter pin to specific ROM hashes at all, or validate structurally? |
| **R3-Q2** | Is the 108-site value divergence representable in a language-tagged model, or does it need per-region content? |
| **R3-Q3** | Is C-struct record layout acceptable, or must sections be self-describing? |
| **R3-Q4** | Does bytecode preservation have any behavioural-compatibility benefit, or is it inert weight? |
| **R3-Q5** | What does `field_side_patches.py`'s 35% concentration imply about field content regularity? |
| **R3-Q6** | How does upstream's `restored/` subsystem decide what to restore, and what does that say about extraction fidelity? |

## 6. Carry-forward from R2

| Item | Disposition |
|---|---|
| **C-01** — `REQ-TECH` prefix migration | assigned to PKG-CSTAT |
| **C-03** — no R2 requirement is runtime-confirmed | standing |
| **VER-011** — 53,727 aliased bytes | assigned to PKG-CSTAT |
| All **E4** activities (18) | blocked until ROM supply; several are R3-shaped |
| The **three absent dispatch tables** | R3 must resolve or confirm absent |
| **Q24**, **Q33**, **Q34** | statically answerable, not exhausted |