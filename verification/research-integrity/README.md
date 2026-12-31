# Research Integrity Validation

Research-support tooling. **Not converter or engine code.**

## Why this exists

R2 closed carrying a specific, recorded failure mode: **quantitative claims were typed into prose and
then asserted rather than derived.** A coverage matrix went stale in eleven rows. Requirement counts
were reported as 337 when the records held 343. An evidence-state table summed to 340 against 343. A
material-finding count was stated as three when four were classified material. A membership overlap
was reported as 79 when the arithmetic gave 136.

Every one of those was a number written by hand into a sentence, with nothing checking it against the
records it described.

This utility exists so that class of error fails loudly instead of being published.

## Contents

| File | Role |
|---|---|
| `inventory_rebuild.py` | Derives the authoritative inventory record from the reference corpus by **AST analysis**. Writes `R3-inventory.json`. |
| `validate_research.py` | Checks the R3 research documents against that record, re-deriving every aggregate independently; also runs narrow consistency checks for the R4 owner-review records and the R5 research/ADR/owner-review records. |
| `test_validate_research.py` | **100 regression tests.** Proves the validator rejects the defects it exists to catch, including the R4 and R5 checks (32 R5 regression tests). |
| `R3-inventory.json` | **The single source of truth for inventory figures.** Generated, never hand-edited. |

## The rule this enforces

**Quantitative summaries are generated from structured records, not duplicated across documents.**
A figure that appears in prose must be derivable from `R3-inventory.json`, and the validator
confirms it.

## What is checked

| Area | Checks |
|---|---|
| **Inventory arithmetic** | call sites, distinct names, dynamic-name expressions, primitive totals, category sums |
| **Membership cardinalities** | additional memberships measured against *classified* sections; histogram consistency; multi-category counts |
| **Requirement identifiers** | uniqueness across all packages; a recognised evidence class on every one; full column layout |
| **Question counts** | enumerated prose ("all four are…") matched against the question table it describes |
| **Package counts** | the R3 plan's package table reconciled against packages on disk |
| **Evidence classifications** | class and state vocabulary; heading- and table-style packages both parsed |
| **Stale status** | no document still asserts R2 is open after the owner's disposition |
| **R4 requirements** | 42 definitions with unique `REQ-R4-001…042` IDs and `ESS`/`BND`/`ADV` classes; every `REQ-R4-*` reference resolves; definitions unique across research documents |
| **R4 ADRs** | 14 unique `ADR-R4-001…014` identifiers, headings, required fields and at least one valid requirement reference per ADR; every `ADR-R4-*` reference resolves |
| **R4 owner decisions** | D1–D5 membership agrees between ADR register, owner status register and ADR status lines; group/sub-decision headings exist; proposed-versus-accepted status matches the recorded owner decision |
| **R4 carry-forward and coverage** | 18 disposition rows match the R3 register, dispositions are from the closed vocabulary, summary counts match rows; architecture coverage covers domains A–K and all 14 ADRs; closure audit covers A–K and states a disposition |
| **R5 requirements** | 48 definitions with unique `REQ-R5-001…048` IDs and `ESS`/`BND`/`ADV` classes; every `REQ-R5-*` reference resolves; definitions unique across research documents |
| **R5 ADRs** | 16 unique `ADR-R5-001…016` identifiers, headings, required fields, at least one valid `REQ-R5-*` and at least one accepted `ADR-R4-*` dependency per ADR; all `ADR-R5-*` and `ADR-R4-*` references resolve |
| **R5 decision groups/status** | D1–D5 membership agrees between ADR register, owner status register and ADR status lines; group/sub-decision headings exist; proposed-versus-accepted status matches the recorded owner decision |
| **R5 coverage/scenarios/closure** | Research coverage table covers domains A–L and all 16 ADRs; scenario table covers S1–S14 with valid requirements, accepted R4 ADRs, proposed R5 ADRs and non-empty evaluation fields; closure audit covers A–L and S1–S14, references all 16 R5 ADRs and states `CONDITIONAL PASS` with proposed-only status |

R4 checks are skipped with a note when a research tree has no R4 documents,
and R5 checks are skipped when it has no R5 documents, so older fixtures still
pass unchanged. They check structure and internal consistency only, not the
truth or quality of the prose.

## Failure is blocking

The validator **exits non-zero** on any failure and prints:

```
RESEARCH RECORD IS NOT RECONCILED.
```

An affected package **must not be reported as reconciled** while a check fails. This is the point of
the tool; a validator that only warns is decoration.

## Two deliberate design choices

**Known variances are recorded, not hidden.** Two closed R2 packages carry evidence classes
(`UPSTREAM-DEV`, `INFORMATIONAL`) that differ from the canonical set, each used exactly once. R2 is
closed and was **not reopened** to normalise them. The validator reports them as noted variances
rather than silently accepting or silently rewriting them.

**Corrected claims are quoted, not deleted.** When prose records what an earlier draft got wrong, it
necessarily contains the wrong number. The validator detects correction markers and skips those,
rather than requiring errors to be scrubbed from the record — the project's standing rule is to
preserve withdrawn findings and supersession records.

## Provenance is enforced, not observed

`inventory_rebuild.py` **refuses to write** unless the corpus is at the pinned commit
(`21d4d3d2…`, tag `v1.5` ancestor), has no modifications under the inspected path, and has no untracked
files there. It writes to a temporary file and renames, so a failed run **cannot replace** a good
record. A provenance failure exits **3** and writes nothing.

Recording the revision you happened to observe alongside the one you expected is not enforcement.

## AST, not text matching

The first version used regular expressions. It silently mis-parsed expressions that concatenate
names — reporting `menu_` as though it were a section name, when the source actually builds that
name at run time. **The defect was in the parser, not the tool.** AST analysis finds all fourteen
dynamic name expressions and none of them is a name.

The change moved every figure. Supersession records are kept in the generated JSON rather than
silently overwriting the earlier numbers.

**No figure is asserted for runtime-emitted sections**, and coverage is described as **syntactic**:
the walk sees packing-shaped invocations in the tracked inventory, which is neither proof of emission
nor exhaustive invocation resolution.

**Dynamism and conditionality are separate properties.** Fourteen dynamic names and fourteen
conditional sites share only seven records. The coincidence in count is not a coincidence of meaning.

**The provenance check covers the inspected converter path**, not the whole reference corpus. It
verifies the pinned commit, that the tree is clean there, and that no untracked files sit there —
and the extractor independently refuses to widen its evidence base beyond the tracked inventory.

## Usage

```
python3 inventory_rebuild.py            # regenerate; exits 3 on provenance failure
python3 validate_research.py            # check the documents; non-zero on failure
python3 test_validate_research.py       # run the regression suite
```

Standard library only. **Read-only against the reference corpus** — it never writes there. Set
`CT_CORPUS` if the corpus is not at its default location.

## The validator does not vouch for itself

A clean run means the checks it performs passed. It does not mean a requirement is true, a
classification is right, or an inference is sound.

Informational observations and skipped checks are **reported separately and never counted as
passes**, so a run cannot look healthy by accumulating notes.

## Limits

It validates **internal consistency and derivable figures**. It cannot tell you whether a
requirement is *true*, whether a classification is *correct*, or whether a conclusion is *well
supported*. Those remain judgments. It catches the arithmetic, which is the part that was quietly
wrong.