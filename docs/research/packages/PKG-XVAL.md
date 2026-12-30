# PKG-XVAL — Content Validation and Conversion Completeness

Validation, determinism, provenance, and distribution boundaries
for R3 content research.

## 1. Validation performed in R3

| Check | Result |
|---|---|
| US ROM identification | SHA-1 `de5822f4…` + independent checksum `0x788C` |
| Dispatch tables | 11 tables, 1,416 entries, 0 mismatches vs US ROM |
| Field scripts | 488/488 candidates decompress; 155,200 strict-reachable instructions; 0 unknown/truncated |
| Dialogue | 443/443 `$B8` resolve; 4,475/4,475 terminate; 0 show/ask violations (invariant in PKG-CEVT §10.3) |
| Memory operands | 1,585/1,585 classify into 34 places |
| Place layouts | 201/201 decompress; used tile sets exact sizes (4,096 / 2,048) |
| Enemy scripts | 256/256 decode cleanly (917 parts, 929 conditions, 2,006 actions) |
| Determinism | Analyzer output byte-identical across runs and across corpus pin `f7e8a6a` → `f4e5f42` |
| Research-integrity validator | 68/68 checks pass; 40 unit tests pass |

## 2. Harness validation rules (accepted)

The `verification/rom/` harness is research-support only: read-only,
SHA-1-checked, canonical-address, bounded decompression and
traversal, visited-set cycle protection, explicit malformed-input
recording, synthetic tests before shipped-data use, aggregate-only
output. It is not a production converter and must not become one.

## 3. Provenance and distribution boundaries

- The ROM is read-only, outside both repositories, never copied or
  committed. Nothing extracted from it is committed: findings are
  hashes, offsets, cardinalities, and structural descriptions.
- The reference corpus is read-only; the pin is now `f4e5f42`
  (v1.4 ancestor `f7e8a6a`). The delta is native video rendering
  only; the format inventory rebuilds identically apart from
  provenance.
- OD-R0-04 stands: no reconstructed game source is reproduced.
- No additional ROMs acquired; JP and runtime evidence remain
  unavailable by standing decision.

## 4. Completeness statement

R3 content recovery is **substantively complete for the US static
scope**, with explicit carry-forwards (PKG-CEVT §11, PKG-CFIELD §9,
PKG-CART §5, PKG-CBTL §5, PKG-CSTAT §5, PKG-CAUD §4). Remaining
gaps are either JP-only or runtime-only (genuinely blocked) or
assigned to named follow-on work. PKG-XVAL does not claim
conversion completeness: no converter has been built or run, and
no native format has been decided.
