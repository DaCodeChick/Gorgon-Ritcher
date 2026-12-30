# PKG-CEVT — Field Events, Scripts, Dialogue and Localization

| Field | Value |
|---|---|
| Package | **PKG-CEVT** |
| Phase | R3 |
| Source | `CT@f7e8a6adf6aeebb2cccfbcb19fa9998e46cf7997` (v1.4) |
| Evidence | **S1 / S2 — static.** Nothing executed; no ROM read. |
| Status | **partially recovered** — see §9 |

## 1. Scope and method

Recover the content semantics of field events, object and scene scripts, dialogue and localization,
and reconcile them with the **five interpreter families** established during R2.

**A shared encoding convention does not establish shared execution semantics.** The five families are
kept separate throughout, and are not collapsed into a common model because their instruction bytes
look alike.

## 2. The five interpreter families — reconciliation

R2 established five interpreters. This package states what is now known about each, and what is not.

| # | Family | Command space | Content container | State |
|---|---|---|---|---|
| 1 | **Field event** | 226 documented IDs | per-world script blocks, unpacked to a fixed offset | **container and addressing recovered**; dispatch table absent in the corpus |
| 2 | **Object / scene** | `$F0`–`$FF` | scene script sections with a start table | **dispatch partially traced**; nibble structure observed |
| 3 | **Battle script** | 23 actions | enemy script sections | recovered in R2; **container not re-examined here** |
| 4 | **Screen presentation** | 120 opcodes | screen script sections | recovered in R2; **dispatch table absent** |
| 5 | **Animation** | 71 commands | animation script sections | recovered in R2; **container not re-examined here** |

**The nibble-dispatch pattern is observed in family 2 only**, and R2 found nibble semantics in family
4. Families 1, 3 and 5 have not been examined for it. **It is not established as a convention across
the five**, and even where the encoding matches, execution semantics may not.

## 3. Script containers and the three address spaces

This is the most consequential finding in the package.

A script's internal references are **not** addresses into the bytes the converter holds. Three
spaces are in play:

| Space | Meaning |
|---|---|
| **Stored** | where a world's decompressed scripts sit in the extracted data |
| **Unpacked** | the base address a script's references are *written against* |
| **Work RAM** | the full address a script actually names, work-RAM base plus the unpacked base |

**A script says "work RAM at such-and-such"; the bytes live at a stored offset.** The converter must
maintain the mapping in both directions — translating an outbound reference back to storage, and a
stored position forward to what the script expects.

**Consequence for conversion:** script content is **not position-independent**. Any conversion that
relocates script bytes must also rewrite their internal references, or resolve them into a form that
carries no address at all. This is the concrete form of the relocation question R3 must answer, and
it is not a formatting detail.

### Instruction boundaries are computed, not tabulated

Most instructions have a fixed length. Several compute it from their own kind nibble or operand, so
**the container cannot be walked by a fixed stride** and cannot be pre-sized from the command space
alone.

### Branch targets are discovered by traversal

Entry points are read from a start table; control flow is then followed to find every reachable
instruction boundary. **This is static reachability.** It establishes what execution could reach, not
what a player can reach.

### Shared fragments and unused content

Scripts share fragments, and the traversal is per-world. **Whether any shipped fragment is shared
across worlds, and whether unused content exists, are ROM-dependent** and remain blocked.

## 4. Extraction and relocation transformations

| Transformation | Observed |
|---|---|
| Decompression | at extraction, per block |
| Address rebasing | script references translated between the three spaces |
| Operand substitution | an operand naming a **named constant** is replaced by that constant's value |
| Slicing | a caller needing part of a block still decompresses the whole |
| Validation | **an instruction no script uses is a hard error**, not a silent skip |

**The last is worth isolating.** The tool refuses to proceed if a command it knows about appears in no
script. That is a *coverage* assertion about the shipped data in one direction: it proves the tool's
command table is not merely speculative, without establishing that the table is complete.

### `field_side_patches.py` — no inference drawn

The module is large. **I have not read it, and I draw no conclusion from its size.** Two readings fit
and the evidence does not separate them: field content genuinely requires per-case handling, or the
extraction is compensating for a property of the source format. **Neither is asserted.** Its existence
establishes nothing about the original content or about the converter's adequacy.

## 5. Dialogue and localization

### Text is organized into numbered lists

**20… corrected: 26 dialogue text lists**, each described by a US address, a Japanese address, and a
count.

| Measure | Value |
|---|---:|
| Text lists | **26** |
| Total text entries | **4,475** |
| Entries per list | **39 – 256** |
| Lists at the **same address** in both regions | **3** |

**Three lists are byte-identical across regions** — the same content, not two copies. That is the
tool's own regional deduplication, and it is a precedent for per-section provenance rather than
per-ROM storage.

### A script reaches text by list number, not by address

Command `$B8` supplies **the list's number**, and the converter resolves it. **Scripts therefore
reference dialogue through an index into a table**, not through a text address. Renumbering a list
would break every reference to it — the same hazard as DEP-001, one level up.

### Section naming is dynamic

Each list emits its own section, named by interpolating the list number. These are among the
**fourteen dynamically-named call sites** the AST pass identified, and they are why the section count
cannot be bounded statically.

### Language selection is a build-time decision

Region selection resolves an address pair at extraction. **Language is not a runtime property of the
converted content in this model** — it is chosen before emission.

**Distinguished:** *language* differences (English versus Japanese text) are carried by the address
pair; *regional gameplay* differences are the separate concern of the version-conditional selector
studied in PKG-CONV. **They are not the same mechanism and must not be merged.**

### Upstream restoration

`restored/` supplies a parallel script subsystem with a language class standing behind both. **Its
contents remain unexamined**; the inference that upstream found extraction insufficient for text is
untested and is not treated as a finding.

## 6. Content preservation requirements

### REQ-CEVT-001 — Scripts carry references that must survive relocation

**Essential.** Script content contains work-RAM-referenced targets resolved against a fixed base. A
conversion that moves script bytes must rewrite those references or eliminate the address entirely.
**Evidence:** source-derived. **Preservation significance:** load-bearing — get it wrong and content
resolves to the wrong place.

### REQ-CEVT-002 — Instruction length is content-dependent

**Essential.** Several instructions compute their length from a kind nibble or operand. Containers
cannot be walked by fixed stride, and section sizes cannot be precomputed from the command space.
**Evidence:** source-derived.

### REQ-CEVT-003 — Dialogue is addressed through an index table

**Essential.** Scripts reference dialogue by list number; the number resolves to content. The index
is part of the content contract. **Evidence:** source-derived.

### REQ-CEVT-004 — Regional text is a pair, and may coincide

**Essential.** Text is described by a region-address pair and a count. Three lists share one address
across both regions. **Language divergence is representable as content identity where it exists.**
**Evidence:** source-derived.

### REQ-CEVT-005 — A known instruction absent from content is an error

**Advisory.** The tool refuses to emit if a command it knows appears in no script — a coverage
assertion in one direction only. **Evidence:** source-derived. **Not** evidence that the command table
is complete.

### REQ-CEVT-006 — Static reachability is not gameplay reachability

**Boundary.** Traversal establishes what execution could reach. It does not establish what a player
reaches, nor that any shipped reference is valid. **Evidence:** source-derived.

## 7. What this package does not decide

No decision is taken here on native script formats, intermediate representations, direct bytecode
translation, Luau integration, compatibility interpreters, serialization schemas, runtime APIs or
editor architecture.

**What the evidence says is:** script content is address-bearing and therefore position-dependent;
dialogue is index-addressed; regional text is a pair that may coincide. **What follows architecturally
from that is for the authorized decision phases.**

## 8. ROM-dependent blockers

| Question | Why blocked |
|---|---|
| Which of the 226 field-event command IDs shipped scripts use | needs shipped data |
| Whether script fragments are shared across worlds | needs shipped data |
| Whether unused script content exists | needs shipped data |
| Whether any text reference resolves to an empty list | needs shipped data |
| Whether the ending's indexed place is present in shipped data | needs shipped data |
| What `restored/` actually restores | **not blocked — unexamined**, and recoverable statically |

## 9. Coverage against scope

| Area | State |
|---|---|
| Script containers and boundaries | **recovered** |
| Entry-point tables | **recovered** |
| Address spaces and relocation | **recovered** |
| Instruction-boundary identification | **partially recovered** — mechanism known, full length table not enumerated |
| Branch and continuation references | **partially recovered** — traversal understood, not exhaustively traced |
| Interpreter ownership per family | **partially recovered** — family 2 partially, others not re-examined |
| Object identity and lifecycle | **not recovered** |
| Persistent and transient state references | **not recovered** |
| Scheduling, suspension, resumption | **not recovered** |
| Cross-interpreter coordination | **partially recovered** — via R2's scene-list finding |
| Dialogue containers and regional text | **recovered** |
| Control codes and variable substitution | **not recovered** — text codes table absent from the corpus |
| Character-name substitution | **not recovered** |
| Font and glyph dependencies | **partially recovered** — via R2's PKG-MENU |
| Extraction and relocation transformations | **recovered** |
| Validation and rejection | **recovered** |
| Shipped-data coverage | **blocked** — ROM |

**Partially recovered, not complete.** The largest gaps are object lifecycle, state references, and
text control codes — the last of which is blocked by a dispatch table absent from the corpus, not by
ROM.