# R3 Format Inventory — Upstream Conversion Output
| Field | Value |
|---|---|
| Phase | R3 — PKG-CONV |
| Source | **`CT@f7e8a6a`** (v1.4, active baseline) |
| Method | **mechanical parse** of every `pack.<primitive>(...)` call site |
| Status | **Comparative evidence only.** Not an authorized native format. |
## 1. Totals
| Quantity | Value |
|---|---:|
| `pack` call sites | **394** |
| Distinct output sections | **392** |
| Distinct record format strings | **56** |
| Two sections are emitted twice | yes |
## 2. Primitive mix
| Primitive | Count | What it produces |
|---|---:|---|
| `raw` | **161** | bytes, counted in elements of a declared size |
| `numbers` | **98** | a flat array of integers |
| `records` | **92** | fixed-layout structs, **C struct format string** |
| `blocks` | **43** | variable-length data |

`raw` dominating is consistent with the visual-art weighting below: most content is bytes whose structure the engine interprets, not records the container describes.
## 3. By content category
Categorised mechanically by name matching against the R3 content scope. **57 sections fall through to unclassified** and are listed as such rather than forced into a category.
| Category | Sections | Primitive mix |
|---|---:|---|
| **Visual art** | **151** | raw=88, numbers=35, records=19, blocks=9 |
| **Field & world** | **60** | raw=23, records=16, blocks=11, numbers=10 |
| **Battle** | **35** | records=19, raw=7, numbers=5, blocks=4 |
| **Menu & UI** | **38** | records=13, numbers=10, blocks=8, raw=7 |
| **Text & dialogue** | **23** | raw=9, numbers=8, blocks=5, records=1 |
| **Scene & cinematic** | **18** | records=7, numbers=6, raw=4, blocks=1 |
| **Characters & progression** | **6** | numbers=3, records=2, raw=1 |
| **Audio** | **6** | records=3, raw=2, numbers=1 |
| **Other / unclassified** | **57** | raw=20, numbers=20, records=12, blocks=5 |
| | **394** | |
## 4. What the distribution says
- **Visual art is a third of the output** (128 of 394), and three-quarters of it is `raw`. Art is the largest content burden and the least structured one.
- **Battle content is record-heavy** (19 of 35 are `records`) — the most structured category, consistent with R2's finding that battle content is dense tabular data.
- **Audio is six sections.** That is thin next to R2's ~175 recovered audio *routines* — but the asymmetry is expected: the original's audio complexity lives in the SPC700 **driver**, which OD-R2-07 already scoped out as `HW-MECH`. The *content* is compact.
- **Characters and progression is six sections.** Given that R2 spent a package on progression arithmetic, the small content footprint is consistent: the rules are complex, the tables are not.
- **57 unclassified.** A name-matching heuristic, not a taxonomy. Recorded honestly rather than forced.
## 5. Limits of this inventory
It counts what the upstream tool **emits**. It does not establish what the original ROM **contains**, so it cannot answer whether anything was discarded. That question needs ROM supply and remains open.
