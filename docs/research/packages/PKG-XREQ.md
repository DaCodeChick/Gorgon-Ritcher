# PKG-XREQ — Cross-Content Requirements and Dependencies

Cross-cutting requirements that apply to every content domain,
reconciled after the R3 content packages. These are
hardware-independent: they constrain what a conversion must
preserve, not how a native engine is built.

## 1. Requirements by origin package

Requirement statements live in their origin packages and are not
duplicated here (duplication would corrupt the identifier index):
REQ-CEVT-001…006 in PKG-CEVT §6 (relocation, content-dependent
lengths, index-addressed dialogue, regional pairs, coverage
assertion, static ≠ gameplay reachability) and the REQ-CFMT set
in PKG-CFMT (compression is conventional, not self-describing;
decode must be bounded and reject malformed input).

## 2. Cross-domain invariants (R3)

1. **Indices are content.** Layout, tile-set, script, dialogue
   list, figure, enemy, item, and technique indices are all
   references that break if renumbered. Renumbering requires a
   full reference audit, not a local edit.
2. **Unused ≠ invalid.** Unused pointer-table entries are
   zeroed or dangling in shipped data (tile sets, figure
   pointers, over-set slots 8–31). Converters must guard by
   usage, not by table cardinality.
3. **Dispatch verification is not semantics.** All 11 dispatch
   tables are ROM-verified entry-by-entry; handler semantics
   remain separately recovered work.
4. **Static reachability is a floor, not a ceiling.** Four
   implemented field-event commands are unreached by the US
   candidate population yet fully implemented; independently
   authored content may use them.
5. **No SNES memory-map abstraction.** Memory operands are
   classified by address and category; logical state identity
   is recovered per handler, not via a global address map.
6. **JP evidence is unavailable.** Every US-backed result is
   qualified US-only; JP applicability is inferred from shared
   `%at` directives and converter address pairs, never ROM-checked.

## 3. Dependencies between packages

| Depends on | For |
|---|---|
| PKG-CFMT | all content packages (decompression, packed blocks) |
| PKG-EVENT / PKG-STATE | PKG-CEVT carry-forwards CEVT-CF-03, CEVT-CF-04 |
| PKG-WORLD | PKG-CFIELD passability, world traversal |
| PKG-CFIELD | PKG-CART moving tiles (sheet assignment) |
| PKG-CBTL | PKG-CAUD battle effects, PKG-CSTAT enemy looks |
| PKG-CEVT | PKG-XVAL validation baselines |

## 4. Status

PKG-XREQ is **substantively reconciled** from the completed
content packages; it is not a decision document. Final native
formats and Luau integration remain unauthorised decisions.
