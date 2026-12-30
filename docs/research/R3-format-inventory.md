# R3 Format Inventory — Upstream Conversion Output

| Field | Value |
|---|---|
| Phase | R3 — PKG-CONV |
| Source | **`CT@f7e8a6a`** (v1.4, active baseline) |
| Method | **mechanical parse** of every `pack.<primitive>(...)` call site |
| Status | **Comparative evidence only.** Not an authorized native format. |

## 1. What is counted, and what is not

**"How many sections are there?" does not have a single answer.** The table below separates the
quantities that were previously conflated. Every figure is generated from the reference corpus by
`verification/research-integrity/inventory_rebuild.py` and checked by `validate_research.py`.

<!-- **INVENTORY-FIGURE** block. Machine-readable: the validator reads these directly, so the
     figures cannot go stale behind reworded prose. -->
<!-- INVENTORY-FIGURE call_sites = 398 -->
<!-- INVENTORY-FIGURE literal_named_call_sites = 384 -->
<!-- INVENTORY-FIGURE dynamic_named_call_sites = 14 -->
<!-- INVENTORY-FIGURE missing_name_arguments = 0 -->
<!-- INVENTORY-FIGURE unresolved_name_arguments = 0 -->
<!-- INVENTORY-FIGURE distinct_literal_names = 384 -->
<!-- INVENTORY-FIGURE total_memberships = 460 -->
<!-- INVENTORY-FIGURE classified_records = 328 -->
<!-- INVENTORY-FIGURE unclassified_records = 70 -->
<!-- INVENTORY-FIGURE additional_memberships = 132 -->
<!-- INVENTORY-FIGURE multi_category_records = 125 -->

| Quantity | Value |
|---|---:|
| **Packing call sites** (AST-verified) | **398** |
| — with a literal section-name argument | **384** |
| — with a **dynamic** name expression | **14** |
| **Distinct literal section names** | **384** |
| **Repeated literal names** | **none** |
| **Sections emitted at run time** | **not determined** |

### The method changed, and with it the figures

An earlier version of this inventory used **regular expressions** over the tool's source. It has
been replaced with **AST analysis**, and the change moved several figures:

| Figure | Regex | **AST** | Why |
|---|---:|---:|---|
| call sites | 394 | **398** | text matching missed call forms it could not fit its pattern |
| distinct literal names | 392 | **384** | the regex matched a *fragment* of expressions that concatenate names |
| dynamic expressions | 1 (assumed) | **14** | the regex silently mis-parsed 13 of them |
| repeated literal names | 2 | **none** | both were regex artifacts, not real repeats |
| memberships | 473 | **460** | fewer records carry a literal name |
| unclassified | 57 | **70** | dynamic expressions have no literal name to match |

**The `menu_` finding was wrong, and instructively so.** It was reported as "a prefix whose full
name is assembled at run time". In fact there is no such name: the source contains an *expression*
of the form a menu name concatenated with a suffix, and the regex matched the leading string
fragment and recorded it as though it were a complete section name.

**The real defect was in the parser, not the tool.** AST analysis identifies all fourteen dynamic
expressions correctly and none of them is a name.

### No bound is asserted on emitted sections

**An earlier version stated "at least 392 sections."** That was a lower bound inferred from a static
call-site count, which does not support one.

**Dynamism and conditionality are different properties and must not be conflated.** Fourteen call
sites have a *dynamically computed name* and fourteen sit inside a *conditional* — and these are
**not the same fourteen**. Only seven are in common. A dynamic name says how a label is computed; a
conditional site says whether the call runs. They coincide in count here by accident.

**Coverage is syntactic, not exhaustive.** The AST walk sees packing-shaped `pack.*` invocations in
the tracked Python inventory. It is not proof of runtime emission, and it does not resolve calls
reached through an alias or a dynamically resolved attribute. Six packing-shaped calls on other
receivers are recorded as unresolved rather than silently dropped — five are the container's own
internal delegation, one is an ambiguous same-named method.

**No figure for runtime-emitted sections is given, and none should be inferred from this document.**

### Categories are a heuristic, not a taxonomy

The category figures below are **keyword-derived memberships**. They are a navigation aid for
reading a large output surface. **They are not a verified classification of content**, they overlap
by construction, and they must not be quoted as though they described what the content *is*.

## 2. What a section count does and does not tell you

**A section count is a count of named output units. It is not a measure of size, and it is not a
measure of difficulty.** Three distinct quantities, none of which can be read off another:

| Quantity | Known here? | Note |
|---|---|---|
| **Number of sections** | **yes — 392+** | what this inventory counts |
| **Content bytes per section** | **no** | requires extraction; needs ROM supply |
| **Conversion complexity** | **no** | not derivable from any static count |

One category can hold a hundred tiny sections or two enormous ones. Visual art having the most
sections is consistent with it being the largest content burden, but **that is an inference, not a
measurement**, and it is recorded as such below.
## 3. Primitive mix

| Primitive | Call sites | What it produces |
|---|---:|---|
| `raw` | **160** | bytes, counted in elements of a declared size |
| `numbers` | **102** | a flat array of integers |
| `records` | **94** | fixed-layout structs, expressed as a C struct format string |
| `blocks` | **42** | variable-length data |

`raw` dominating is consistent with a visual-art weighting, though it does not establish one.

## 4. By content category — membership, not partition

**125 of 398 records belong to more than one category.** A forced partition is therefore not
available, and any table presenting one is an artifact of keyword ordering.

Overlap is measured against **classified** records, because the unclassified ones contribute zero
memberships and must not dilute the figure:

```
460 memberships  −  328 classified records  =  132 additional memberships
```

| Records matching | Count |
|---|---:|
| no category | **70** |
| exactly one | **203** |
| exactly two | **118** |
| exactly three | **7** |

Membership counts, with overlap disclosed:

| Category | Records | Primitive mix |
|---|---:|---|
| **Visual art** | **149** | raw=86, numbers=35, records=19, blocks=9 |
| **Field & world** | **82** | raw=34, records=19, blocks=15, numbers=14 |
| **Menu & UI** | **70** | raw=24, records=18, numbers=18, blocks=10 |
| **Battle** | **53** | records=25, raw=17, blocks=6, numbers=5 |
| **Text & dialogue** | **48** | raw=23, numbers=15, blocks=9, records=1 |
| **Scene & cinematic** | **36** | raw=19, numbers=9, records=7, blocks=1 |
| **Characters & progression** | **12** | numbers=5, records=4, raw=3 |
| **Audio** | **9** | records=5, numbers=2, raw=2 |
| **Shell & platform** | **1** | blocks=1 |
| *unclassified* | *70* | *no keyword match* |

Sum of memberships **460** across **328** classified records — **132** additional memberships.

## 5. Corrections made to this section

| Earlier claim | Correct |
|---|---|
| visual art = **128** sections | **151** — the 128 came from a different keyword ordering |
| visual art is "**three-quarters**" raw | **58.3%** raw (88 of 151) |
| categories partition the 394 | **they do not** — 129 sections match two or more |
| overlap stated as **79** | **136** — the earlier figure used all 394 sections as the denominator instead of the 337 classified ones |
| "at least 392 named sections" | an inequality, now separated into four distinct quantities (§1) |

The 128-versus-151 discrepancy was the symptom; **an order-dependent classifier** was the disease.

## 6. What survives scrutiny

- **Audio: 9 section memberships.** Thin — but see §7 before drawing a conclusion from it.
- **Characters and progression: 12.** Also thin. R2 spent a whole package on progression arithmetic
  because the *rules* are complex, not the tables. Consistent.
- **57 unclassified, retained.** They are listed rather than forced, and are scheduled for semantic
  classification once their generating modules are read by name rather than matched by keyword.

## 7. Audio — a distinction that matters

It is tempting to read "audio is a handful of sections" as *audio content is small, the real
material is the driver we scoped out*. **That inference is not available.**

OD-R2-07 excludes the **SPC700 driver** — a hardware mechanism. It does **not** exclude
**musically significant semantics**: tempo, note and rest durations, channel and voice assignment,
song structure and ordering, instrument identity, loop points, and the relationship between a song
and the sample set it addresses.

**Those are content, not hardware.** A small section count says nothing about whether they are
present, and R3 must not treat audio as bounded by the count. Tracing them is **PKG-CAUD**'s
purpose, and it is not yet started.
## 8. Limits

- Counts what the upstream tool **emits**. Cannot say what the ROM **contains**, so cannot bound
  what was discarded.
- Names parsed literally; **dynamically constructed section names are undercounted.**
- Categorisation is keyword-based and **overlapping by construction**.
- No byte sizes, no complexity estimates, and none should be inferred from this document.
