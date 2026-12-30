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
| `inventory_rebuild.py` | Derives the authoritative inventory record from the reference corpus. Writes `R3-inventory.json`. |
| `validate_research.py` | Checks the research documents against that record and against each other. |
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

## Usage

```
python3 inventory_rebuild.py            # regenerate the record from the corpus
python3 validate_research.py            # check the documents; non-zero on failure
```

Standard library only. **Read-only against the reference corpus** — it never writes there. Set
`CT_CORPUS` if the corpus is not at its default location.

## Limits

It validates **internal consistency and derivable figures**. It cannot tell you whether a
requirement is *true*, whether a classification is *correct*, or whether a conclusion is *well
supported*. Those remain judgments. It catches the arithmetic, which is the part that was quietly
wrong.