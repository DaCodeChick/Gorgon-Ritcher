# PKG-XVAL — Content Validation and Conversion Completeness

Validation, determinism, provenance, and distribution boundaries
for R3 content research.

## 1. Validation performed in R3

| Check | Result |
|---|---|
| US ROM identification | SHA-1 `de5822f4…` + independent checksum `0x788C` |
| Dispatch tables | 11 tables, **782 entries** (mechanically summed per table), 0 mismatches vs US ROM |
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

## 4. Validation requirements inventory

Distinguish **original-ROM conversion validation** (must prove the
source image and its decoded content) from **independently
authored content validation** (must prove authored content is
well-formed without depending on ROM identities or cartridge
restrictions). Both require rigorous validation; only the first
may use ROM hashes, `%at` maps, or shipped cardinalities.

| Obligation | Demonstrated by R3 harness | Future requirement |
|---|---|---|
| ROM identity and revision selection | Yes — SHA-1 + independent checksum | Pin + checksum for any source image |
| Address and pointer resolution | Yes — canonical HiROM, bank-context checks | Address-space declaration per content kind |
| Container boundaries | Yes — header, entry tables, cumulative starts | Explicit container schemas (future phase) |
| Compression correctness | Yes — bounded decode, part monotonicity, termination | Same bounds on authored packed data |
| Instruction decoding | Yes — length model, unknown/truncated recording | Decoder conformance tests per interpreter family |
| Reference integrity | Yes — `$B8`, memory, layout, enemy-script walks | Cross-reference validation on authored content |
| Content cardinality | Yes — per-table mechanical sums (782 dispatch entries) | Cardinality assertions derived, never transcribed |
| Regional applicability | Partial — US only; JP inferred | Per-region evidence classes |
| Sentinel handling | Yes — `0xFF`, header entries, `$B2`/`$00` terminals | Sentinel rules documented per container |
| Malformed-input rejection | Yes — controlled `RomError`, no `struct.error` leaks | Fuzz-style malformed-input tests (future) |
| Deterministic analysis | Yes — byte-identical analyzer runs | Deterministic build/analysis requirement |
| Conversion completeness | No — no converter built or run | End-to-end conversion audit (future phase) |
| Semantic preservation | No — structural only | Behavioural equivalence evidence (future, runtime) |
| Provenance and distribution boundaries | Yes — read-only, no extracted content committed | Provenance record per artefact |

A passing research-integrity validator is **not** evidence that
all content semantics have been recovered; it validates the
research record, not the game.

## 5. Completeness statement

R3 content recovery is **substantively complete for the US static
scope**, with explicit carry-forwards (PKG-CEVT §11, PKG-CFIELD §9,
PKG-CART §5, PKG-CBTL §5, PKG-CSTAT §5, PKG-CAUD §4). Remaining
gaps are either JP-only or runtime-only (genuinely blocked) or
assigned to named follow-on work. PKG-XVAL does not claim
conversion completeness: no converter has been built or run, and
no native format has been decided.
