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

Ten packages: **eight content** (PKG-CONV … PKG-CAUD) and **two cross-cutting** (PKG-XREQ,
PKG-XVAL), which are not content domains and are listed separately in §3.2.

| Pkg | Scope | Depends on | Status |
|---|---|---|---|
| **PKG-CONV** | The upstream converter: assumptions, ROM identification, extraction boundaries, validation | — | **complete — 8 of 12 dimensions recovered**; see [PKG-CONV.md](packages/PKG-CONV.md) |
| **PKG-CFMT** | Compression and packed representations | PKG-CONV | **complete — 10 REQs**; compression is conventional, not self-describing |
| **PKG-CFIELD** | Field maps, world maps, tiles, collision, traversal | PKG-CFMT | pending |
| **PKG-CART** | Sprites, animation, palettes, visual effects | PKG-CFMT | pending |
| **PKG-CEVT** | Field events, object scripts, dialogue, localization | PKG-CFMT | **active — 6 REQs**; scripts are address-bearing; see [PKG-CEVT.md](packages/PKG-CEVT.md) |
| **PKG-CBTL** | Battle scripts, enemies, encounters, targeting | PKG-CFMT | pending |
| **PKG-CSTAT** | Characters, statistics, progression, equipment, items, shops, techs | PKG-CFMT | pending |
| **PKG-CAUD** | Music, instruments, samples, effects — **musical semantics**, not the SPC700 driver OD-R2-07 excludes | PKG-CFMT | pending |
| **PKG-XREQ** | Hardware-independent conversion requirements; alternative approaches | all above | pending |
| **PKG-XVAL** | Validation, determinism, provenance, distribution boundaries | all above | pending |

Carried forward from R2: **VER-011** (per-address classification of the 53,727 aliased bytes) is
assigned to **PKG-CSTAT**, where the alias structure bears directly on content record layouts.
**C-01** (`REQ-TECH` prefix migration) is assigned to **PKG-CSTAT**.

## 4. PKG-CONV — first findings

Source: **`CT@f7e8a6a`** (v1.4, the active baseline) — **90 files, ~19,150 lines**.

**Provenance correction:** an earlier draft of this section cited `CT@6d93df1`. That was wrong —
the working tree I read is at `f7e8a6a`. The evidence is unaffected: `git diff 6d93df1 f7e8a6a --
native/ct/tools/convert` reports **0 changed files** while 29 files changed repo-wide, so the
converter is byte-identical across both revisions. A wrong citation, not a wrong fact.

### 4.1 Scale and distribution

| Prefix | Modules |
|---|---:|
| field | 27 |
| scene | 13 |
| world | 6 |
| btlgfx | 5 |
| battle, menu | 3 each |
| restored/ (subpackage) | 17 |

**`field_side_patches.py` alone is 6,800 lines** — 35% of the tool.

**Qualified:** I have not read it. The concentration is an observation, not an explanation. Two
readings fit the evidence and I have no basis to prefer either: that field-side content genuinely
is irregular; or that the reconstruction is compensating for something the source format does not
express. Recorded as **R3-Q5**, unresolved.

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

**A count reconciliation is owed here.** An earlier version of this section reported 824 sites and
then classified 725 + 108 = 833, which cannot both be right. The cause: **824 counts lines and
833 counts occurrences.** Recomputed precisely:

| Quantity | Value |
|---|---:|
| Lines containing `VER(` | **824** |
| … of which carry more than one occurrence | 48 |
| **Total occurrences** | **873** |
| — address-shaped (data relocation) | **725** |
| — small-constant (**a different value**) | **108** |
| — **unclassified: non-numeric operands** | **40** |
| | **873** ✓ |

**The 40 are a real gap, not zero.** Bounded by inspection:

| Form | Count | Assessment |
|---|---:|---|
| `VER(SYM, SYM)` — both operands symbolic | 29 | needs name resolution; unexamined |
| `VER(SYM + n, SYM + m)` | ~8 | almost certainly address-shaped |
| `VER(SYM << 8, 0)` | 1 | computed address |
| `VER(SYM == SYM - SYM, SYM >= SYM - SYM)` | 1 | **a boolean, not a place selector** |

The last is anomalous enough to warrant its own question (**R3-Q7**): either `VER()` is being used
outside its intended role, or a symbol is colliding with another.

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

**The `records` choice deserves careful reading.** Section layouts are expressed as **C struct
format strings**, with padding written out explicitly.

**Explicit binary serialization is not inherently hardware-dependent.** A portable schema with
declared endianness and fixed integer widths is hardware-independent in the sense this project
means. The coupling here is narrower and more specific: these format strings are **C struct
layouts as a C compiler would lay them out at runtime**, padding included, consumed by
`src/data/data.c`.

So the objection is not "binary" but **"this schema is defined by reference to one
implementation's struct ABI"**. That is a real constraint, and a different one from the hardware
coupling this project exists to remove. Whether it is acceptable for Gorgon Ritcher is **R3-Q3** —
open, and not a rejection.

### 4.5 A restored-script subsystem exists upstream

`restored/` holds 17 modules: dialogue, terms, markup, decisions, letters, lists, manifest,
pictures, recipe, review, sources, touch, layout, ds, build, check.

**Upstream maintains a second, parallel script subsystem** (`restored/`, 17 modules) alongside the
extracted one, and `pack.py` gives it a language class of its own (`RESTORED`) that stands
*behind* both English and Japanese.

**Qualified:** I have not read `restored/`'s contents or its build logic. The claim that upstream
considered extraction alone insufficient for text is an **inference from the subsystem's existence
and its position in the format**. It is untested. Whether the subsystem restores text, corrects it,
or supplies content the ROM cannot yield at all is **R3-Q6**, and remains open.

## 5. Open questions for R3

| ID | Question |
|---|---|
| **R3-Q1** | Should Gorgon Ritcher's converter pin to specific ROM hashes, or validate structurally? **Two use cases, kept separate:** (a) *original-ROM conversion* — a fidelity tool, where pinning is defensible; (b) *independently authored content ingestion* — where pinning would be fatal. These may warrant **different validation paths**, and R3-Q1 should not be answered for both at once. |
| **R3-Q2** | Is the 108-site value divergence representable in a language-tagged model, or does it need per-region content? |
| **R3-Q3** | Is C-struct record layout acceptable, or must sections be self-describing? |
| **R3-Q4** | Does bytecode preservation have any behavioural-compatibility benefit, or is it inert weight? |
| **R3-Q5** | What does `field_side_patches.py`'s 35% concentration imply about field content regularity? |
| **R3-Q6** | How does upstream's `restored/` subsystem decide what to restore, and what does that say about extraction fidelity? |
| **R3-Q7** | What is `VER(SYM == SYM - SYM, SYM >= SYM - SYM)` doing in a place selector? |

## 6. Carry-forward from R2

| Item | Disposition |
|---|---|
| **C-01** — `REQ-TECH` prefix migration | assigned to PKG-CSTAT |
| **C-03** — no R2 requirement is runtime-confirmed | standing |
| **VER-011** — 53,727 aliased bytes | assigned to PKG-CSTAT |
| All **E4** activities (18) | blocked until ROM supply; several are R3-shaped |
| The **three absent dispatch tables** | R3 must resolve or confirm absent |
| **Q24**, **Q33**, **Q34** | statically answerable, not exhausted |
## 7. Extraction model — how a script actually becomes content

Four findings from `field_scripts.py`, the module that converts the field event interpreter.

### 7.1 Scripts carry absolute work-RAM addresses

`memory(address)` resolves a script operand by classifying which **memory range** it falls in, and
returns an *(index, offset)* pair rather than the address itself.

**Before classifying, it resolves the memory mirror.** An address whose low sixteen bits fall below
`0x2000` and whose bank sits in the lower half of the address space is rewritten as an offset into
work RAM at `0x7E:0000` before any range lookup happens.

**That is a mirror-resolution rule**, and it is exactly the aliasing hazard R2 recorded as *"an
address outranks a name"*, now expressed as executable conversion logic. A script operand that
*looks* like a direct-page reference may in fact be addressed as work RAM, so classifying it by its
literal form would place it in the wrong region.

> **Note on provenance (OD-R0-04).** An earlier draft of this section quoted the implementation
> directly. That was a compliance slip: the rule was against reproducing reconstructed source, and
> the constraint had been treated as applying to C alone. **It applies to every language in the
> corpus.** The Python tool is reconstructed source in the same sense the C is. The behaviour is
> described above in this project's own terms; the reading that produced it was of the original.

**An address outside every known range is a hard failure:** `raise ValueError('a script reaches for
%06X')`. There is no lenient default and no placeholder.

**Direct bearing on R2's VER-011.** The memory-range table the converter must carry out is the same
classification VER-011 asks for. R2's 53,727 aliased bytes are not an abstraction; they are the
input this function consumes.

### 7.2 Command length is mostly tabulated, occasionally computed

Most commands take a fixed length from a table. Five do not:

| Command | Length rule |
|---|---|
| `COPY` | `4 + u16` |
| `0x2E` | by kind nibble — `6`, `3 + u16`, or `2` |
| `0x88` | by kind nibble — `2 + u16`, a fixed small set, else `2` |
| `0xF1` | `3` or `2` by its operand |
| `0xFF` | `5` or `2` by its operand |

**A converter cannot precompute section sizes from the command space alone.** Length is a function
of the command *and* its kind nibble.

### 7.3 Reachability is computed, not assumed

`commands_of()` walks the script from its entry points — a jump table of 16-bit offsets — following
forward, backward and jump targets, collecting **only the offsets actually reached**.

The comment explains why this matters:

> *"Scripts of places that nobody comes to can be too short for their objects."*

**The jump table may point past the end of the script for places no player reaches.** Any tool that
trusted the table blindly would read out of bounds.

**Static reachability is not gameplay reachability.** What `commands_of()` computes is the set of
script positions the **interpreter could reach by following control flow** from the entry points.
It says nothing about whether a player can arrive at those places, and it must not be read as
establishing that.

| Question | Answered by this function? |
|---|---|
| Which offsets can execution reach? | **yes** |
| Which places can a player visit? | **no** — needs game-state analysis |
| Which commands appear in shipped data? | **partly** — bounds the search, does not enumerate usage |

That distinction is the one this project's standing rules already insist on — *do not label
enumerated states reachable unless reachability is established* — and the function enforces the
narrower of the two. It is still the right mechanism for **VER-028** (which command IDs shipped
scripts actually use) and **VER-027** (whether position 0 is a valid function start), given ROM
supply, because both are questions about what the data *permits execution to touch*.

### 7.4 Error handling is strict

Across the whole tool: **38 `raise ValueError`**, **15 `assert`**, **2 `SystemExit`**. No fallback
paths, no defaulting, no "best effort" extraction.

**Assessment, corrected.** I first wrote that strictness was right for a fidelity converter and
**wrong** for ingesting authored content. That was the wrong distinction.

**Strict validation is correct for both.** A silently defaulted value is a bug whether the input came
from a cartridge or from a modder, and in the authored case it is worse, because the author can fix
what is refused and cannot find what was quietly substituted.

What differs is **not strictness but diagnosis**. A fidelity tool can refuse a whole ROM and name a
hash. An authoring tool must say *which record, which field, and why*, or the author cannot act.
That is an error-reporting requirement, not a relaxation of the check — and it belongs to
**R3-XVAL**, not to R3-Q1.

## 8. Compression — scope and shape

**60 call sites**, one implementation, in `cartridge.py`. Not used everywhere:

| Heaviest users | Sites |
|---|---:|
| `world_map.py` | 15 |
| `shell.py` | 8 |
| `field_scripts.py` | 7 |
| `scene_program.py` | 6 |
| `field_sides.py` | 6 |
| `field_places.py` | 6 |

**Format** (recovered statically from the implementation and its docstring): an LZ77-family packer
with a **variable-width back-reference**:

- a block begins with a 16-bit word giving the end of its first part;
- a part is groups of **one flags byte plus up to eight items**, lowest bit first;
- flag `0` → a literal byte; flag `1` → a 16-bit copy — *how far back*, and *length less 3*;
- the byte at the part boundary selects the split: **12 bits back / 4 of length** when its top two
  bits are set, otherwise **11 / 5**;
- a terminating group of `0` items ends the block.

**Assessment for R3:** this is content-adjacent, not hardware-adjacent. It is the cartridge's own
storage encoding and carries no meaning the engine needs — decompressing at conversion time and
re-encoding in a chosen form is the natural split. Whether *that* form should be a portable schema
or something self-describing is **R3-Q3**.

## 9. Dependency structure of the conversion

**The design is more decoupled than its size suggests.**

| Relation | Count | Reading |
|---|---:|---|
| Modules importing `convert.pack` | 10 | the container is the shared dependency |
| Modules importing `cartridge` | **4** | **the ROM is injected, not imported** |
| Modules calling `share()` | **20** | regional duplication is declared per-module |
| Utility modules reused across scene art | `pictures`, `scene_quilt`, `scene_planes`, `text` | the only real internal coupling |

Almost every module takes `(rom, pack)` as parameters and emits sections. Only four reach for the
cartridge directly.

**Qualified:** this is a statement about **import structure**, not about **content**. Independence of
modules does not establish independence of the content they produce. A section named `enemy_*` may
well carry a reference into a place table emitted by a `field_places` module; nothing in the import
table would reveal it, because references between sections are data, not code.

**No content-level dependency has been traced yet.** The claim that categories can be converted or
replaced independently is therefore **untested**, and tracing those references is part of the
**dependency register** still to be built. Until then the defensible statement is the narrow one:
*the tool's modules are decoupled from one another.*

**`share()` is the one genuinely cross-cutting mechanism.** Twenty modules register their section
names as version-shared, and that registration is what lets the output store some sections once
and others twice. It is a **build-time declaration, not a runtime lookup** — a useful precedent for
how Gorgon Ritcher could declare content provenance without coupling the engine to it.

## 10. Dimensions recovered versus still open

**Twelve dimensions**, matching the owner's list. Dispositions use exactly three values —
`recovered`, `partial`, `open` — so the table is machine-checkable. An earlier draft used a fourth
wording ("partially inferred") that the validator could not classify, and carried a thirteenth row
stating the dependency dimension twice with contradictory verdicts. Both corrected.

| §5 dimension | State |
|---|---|
| Input assumptions, ROM revisions | **recovered** — two pinned hashes |
| ROM identification and validation | **recovered** — SHA-1, hard exit |
| Extraction boundaries | **recovered** — memory ranges, command walk |
| Pointer and reference resolution | **recovered** — `memory()`, jump tables, reachability |
| Compression and decompression | **recovered** — LZ77-family, 12/4 or 11/5 |
| Regional differences | **recovered** — `ver()`, language classes |
| Generated content organization | **recovered** — 394 sections, see inventory |
| Validation and error handling | **recovered** — strict, no fallbacks |
| Relocation and transformation | **partial** — memory normalisation seen; full transform not traced |
| Information retained or discarded | **open** — needs ROM supply to bound |
| Runtime dependencies introduced | **partial** — `data.c` consumer identified; not traced |
| Dependencies between content categories | **partial** — import structure recovered; **content-level references not traced**. This row appears once; an earlier draft carried it twice under two different verdicts. |
