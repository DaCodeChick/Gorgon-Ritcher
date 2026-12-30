# R3 Format Inventory — Upstream Conversion Output

| Field | Value |
|---|---|
| Phase | R3 — PKG-CONV |
| Source | **`CT@f7e8a6a`** (v1.4, active baseline) |
| Method | **mechanical parse** of every `pack.<primitive>(...)` call site |
| Status | **Comparative evidence only.** Not an authorized native format. |

## 1. Four different quantities, not one number

**"How many sections are there?" has four different answers, and conflating them is how this
section went wrong twice.**

| Quantity | Value | What it counts |
|---|---:|---|
| **Call sites** | **394** | invocations of a packing primitive in the tool's source |
| **Distinct literal names** | **392** | distinct string literals passed as the section name |
| **Dynamic naming expressions** | **1** | a literal that is a *prefix*, not a name |
| **Actual emitted sections** | **≥ 392** | sections the tool really produces at run time |

The two lower rows explain the gap between the first two, and neither is a rounding artifact:

| Name | Why it repeats |
|---|---|
| `menu_` | **not a section name at all.** It is a prefix; the full name is assembled at run time. The parse captures only literal arguments, so a dynamically-built name enters the count truncated. **This is a defect in the inventory method, not a property of the tool.** |
| `title_tiles` | emitted from **two modules** — a genuine second emission site for one name. |

**The last row is the honest one and it is an inequality.** Because at least one name is built at
run time, the true section count is **higher than 392** by however many further names the tool
assembles. **That remainder is not bounded here** and no figure in this document should be read as
the exact section count. The validator therefore checks *call sites* and *literal names*, which are
derivable, and does not assert a total it cannot derive.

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
| `raw` | **161** | bytes, counted in elements of a declared size |
| `numbers` | **98** | a flat array of integers |
| `records` | **92** | fixed-layout structs, expressed as a C struct format string |
| `blocks` | **43** | variable-length data |

`raw` dominating is consistent with a visual-art weighting, though it does not establish one.
## 4. By content category — membership, not partition

**The obvious way to present this is wrong, and an earlier version of this section used it.**
Assigning each section to one category by ordered first-match produces numbers that **change with
the order of the keyword list**. My own first pass reported visual art as 128 sections; a different
ordering of the same list reports **151**. Neither is right, because:

| Sections matching | Count |
|---|---:|
| no category | **57** |
| exactly one | **208** |
| **two or more** | **129** |

**129 of 394 sections genuinely belong to more than one category.**

The overlap is measured against **classified** sections, not against all of them — the 57
unclassified sections contribute zero memberships and must not dilute the figure:

```
473 memberships  −  337 classified sections  =  136 additional memberships
```

**An earlier version reported 79.** That figure subtracted 394, silently treating the 57
unclassified sections as though they each held one membership. It could not coexist with the 129
multi-category figure stated beside it, which is how the error surfaced. **136 is correct.**

A forced partition is therefore not available, and any table presenting one is an artifact of
keyword ordering.

Membership counts, with overlap disclosed:

| Category | Sections | Primitive mix |
|---|---:|---|
| **Visual art** | **151** | raw=88, numbers=35, records=19, blocks=9 |
| **Field & world** | **83** | raw=35, records=19, blocks=15, numbers=14 |
| **Battle** | **54** | records=26, raw=17, blocks=6, numbers=5 |
| **Menu & UI** | **73** | raw=25, records=19, numbers=19, blocks=10 |
| **Text & dialogue** | **54** | raw=27, numbers=15, blocks=11, records=1 |
| **Scene & cinematic** | **36** | raw=19, numbers=9, records=7, blocks=1 |
| **Characters & progression** | **12** | numbers=5, records=4, raw=3 |
| **Audio** | **9** | records=5, numbers=2, raw=2 |
| **Shell & platform** | **1** | blocks=1 |
| *unclassified* | *57* | *no keyword match* |

Sum of memberships **473** across **337** classified sections — **136** additional memberships.
A further **57** sections match no category and are retained unclassified.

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
