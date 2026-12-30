# R3 Closure Audit

| Field | Value |
|---|---|
| Corpus pin | `f4e5f42038dc3b1c8fbc3a8276f394045cc90602` (v1.4 ancestor `f7e8a6a`) |
| ROM | US, SHA-1 `de5822f4f2f7a55acb8926d4c0eaa63d5d989312`, checksum independently computed `0x788C` |
| Audit date | 2026-12-30 |
| Disposition | **CONDITIONAL PASS** |

## 1. Scope coverage

All ten R3 packages have substantive recovery: PKG-CONV, PKG-CFMT,
PKG-CFIELD, PKG-CART, PKG-CEVT, PKG-CBTL, PKG-CSTAT, PKG-CAUD,
PKG-XREQ, PKG-XVAL. Cinematic/campaign/ending coverage is made
explicit in `R3-CINEMATIC-COVERAGE.md`. No package is closed by
harness passage alone; each carries a coverage table with
recovered / partial / carried / blocked distinctions.

## 2. Package completeness

- **Closed for US static scope**: PKG-CEVT (with carry-forwards),
  PKG-CONV, PKG-CFMT.
- **Substantively recovered, not closed**: PKG-CFIELD, PKG-CART,
  PKG-CBTL, PKG-CSTAT, PKG-CAUD — each with named carry-forwards.
- **Reconciled**: PKG-XREQ, PKG-XVAL.

## 3. Requirements traceability

359 requirement identifiers checked by the research-integrity
validator (343 table-style, 16 heading-style). REQ-CEVT-001…006
trace to ROM-backed evidence in PKG-CEVT §10; no identifier is
duplicated across packages. 68/68 validator checks pass; 40
regression tests pass.

## 4. Cross-content dependency coverage

`R3-dependency-register.md` §4 records seven ROM-verified
reference chains (field scripts, dialogue, memory, layouts,
enemy scripts, techniques, scene program). PKG-XREQ §3 records
the package dependency graph. Original vs extracted vs converted
representations are kept apart per the register's seven-way
distinction.

## 5. Original vs converted representation distinctions

Maintained throughout: ROM representation, source offsets,
extracted intermediates, converted layouts, logical identifiers,
and consumer interpretation are never conflated (notably the
23-byte world record vs the 14-byte converter place record).

## 6. ROM-backed verification scope

- Dispatch: 11 tables, **782 entries** (mechanically summed),
  0 mismatches.
- Field scripts: 488/488 candidates; 155,200 structural /
  119,830 conservative instructions; 220 of 224 implemented
  commands structurally reachable.
- Dialogue: 443/443 `$B8` resolve; 4,475/4,475 terminate.
- Memory: 1,585/1,585 classify.
- Layouts: 201/201 decompress; tile sets exact sizes.
- Enemy scripts: 256/256 decode.
- World records: 8 unique, contiguous, 23 bytes.
- VER-020 resolved: field and battle permutations byte-identical.

## 7. Static vs runtime evidence

All findings are E4 (ROM content) or S1/S2 (static). No S4
claim exists. Population 7 (gameplay-observed) and all runtime
observability questions remain explicitly blocked.

## 8. Regional and revision applicability

US only. JP applicability is inferred from shared `%at`
directives and converter address pairs, never ROM-checked.
Corpus adoption `f7e8a6a` → `f4e5f42` is recorded with impact
assessment (`CORPUS-UPDATE-f7e8a6a-f4e5f42.md`); the delta is
native video rendering only.

## 9. Unresolved questions and carry-forwards

Consolidated in `R3-CARRY-FORWARD.md` (18 items): 6 statically
recoverable, 2 partially, 1 dispositioned (driver semantics),
9 genuinely blocked (JP ROM or unauthorized execution). No
item is classified blocked merely for lack of attempt — each
states its missing evidence and whether static recovery is
possible.

## 10. Provenance integrity

ROM read-only and unchanged (SHA-1 re-verified at audit);
corpus clean at the pin; format inventory rebuilds identically
apart from provenance; analyzer output byte-identical across
runs and across the pin change.

## 11. Research-harness correctness and reproducibility

`verification/rom/`: 34 synthetic tests pass, including bounds
regressions for `$2E`/`$88` kind 8, minimum-length enforcement,
header-target rejection, overlapping boundaries, and
conservative `$00` handling. Malformed input produces controlled
`RomError`, never `struct.error` or invalid advancement.

## 12. Distribution boundaries

No ROM images, raw extracted content, bytecode, or upstream
source reproduction is tracked. Findings are hashes, offsets,
cardinalities, and structural descriptions. The staged diff was
inspected for prohibited reproduction.

## 13. Readiness for R4

**Ready for R4 architecture research** on the recovered
structural and semantic findings, subject to the conditions
below. R4 must not assume encounter generation, ending
selection, JP parity, runtime observability, or driver
semantics.

## Disposition: CONDITIONAL PASS

Conditions (all recorded in `R3-CARRY-FORWARD.md`):

1. Statically recoverable carry-forwards (CEVT-CF-01, -03, -04,
   CBTL-CF-01, CART-CF-01, VER-011) should be attempted before
   architecture decisions that depend on them.
2. JP-dependent and runtime-dependent items remain blocked
   pending owner decisions on ROM supply / execution
   authorization. They do not block R4 architecture research
   that does not depend on them.
3. No PASS is claimed for conversion completeness or semantic
   preservation — no converter has been built or run.

## Verification commands and results

```bash
python3 -m unittest discover -s verification/rom -p 'test_*.py'          # 34 tests OK
timeout 120 python3 verification/rom/analyze_field_scripts.py \
    --rom "/Users/schala/Downloads/Chrono Trigger (USA).sfc" \
    --corpus ~/Documents/GitHub/chronotrigger --out /tmp/rom.json        # deterministic
python3 -m unittest discover -s verification/research-integrity -p 'test_*.py'  # 40 tests OK
python3 verification/research-integrity/validate_research.py             # 68 checks, 0 failed
sha1sum "/Users/schala/Downloads/Chrono Trigger (USA).sfc"               # de5822f4… (unchanged)
```

Failures: none. Skips: none. Blocked activities: 9 carry-forwards
(JP/runtime). Informational: 37 validator notes (pre-existing).
