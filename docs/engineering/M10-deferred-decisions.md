# M10 Deferred Decisions

This record resolves `R6-DEC-017` as a concrete M10-local implementation contract. The
representations below are preliminary converter formats and diagnostic schemas. They are
not declared permanently frozen production formats and may be revised by a later
authorized milestone. M10 formal acceptance remains an owner decision.

## R6-DEC-017 resolution

**Authoritative deferred decision:** Define converter revision identification, native-output
intermediate representation, provenance mapping schema and unknown-construct reporting
details.

**Owner authorization:** M10 authorizes selecting appropriate preliminary converter
structures and provenance representations for offline conversion and native content
production. The runtime remains independent of converter libraries, source addresses and
converter record formats.

### Revision identification contract

- `RevisionIdentification` records the input size, SHA-256, legacy 160-bit digest, CRC-32,
  map mode, chip type, revision byte, developer byte, stored complement and stored checksum.
  It never relies on a file name.
- `RevisionStatus` distinguishes `supported`, `unsupported_revision`, `unknown_revision`,
  `invalid_image`, `truncated_image`, `unexpected_copier_header`,
  `header_inconsistency`, `unsupported_mapping` and `io_error`.
- Identification checks file bounds, cryptographic identity, internal header fields,
  map-mode/mapping consistency and the supported revision catalog. A copier header is not
  stripped or normalized; an image with the unexpected 512-byte copier offset is refused.
- The production catalog `SupportedRevisions()` contains only the authorized US revision
  (4,194,304 bytes; SHA-256
  `06d1c2b06b716052c5596aaa0c2e5632a027fee1a9a28439e509f813c30829a9`; map mode `0x31`;
  chip `0x02`; developer `0x33`; revision `0x00`; checksum `0x788C`; complement `0x8773`).
  The command-line converter has no bypass option. The explicit-catalog library overload
  exists only for independently authored synthetic fixtures and explicit verification.
- Extraction refuses any image that is not `supported`. Synthetic fixtures exercise other
  statuses without containing original ROM data.

### Defensive binary-reading contract

- `ROMReader` owns a bounded copy of the input after enforcing `maxInputBytes` (4 MiB by
  default). Fixed-width little-endian reads (`ReadU8`, `ReadU16LE`, `ReadU24LE`,
  `ReadU32LE`), ranges (`ReadSpan`, `ReadText`), canonical source addresses and pointer-table
  reads (`ReadPointerTableEntry`, `ReadU16Table`) use checked arithmetic and explicit bounds.
  There is no reinterpret-cast of untrusted input as a native struct and no host-endian or
  packing dependency.
- Accepted source addresses are only the canonical `0xC00000..0xFFFFFF` domain used by the
  scoped source formats. Translation is `fileOffset = address - 0xC00000` with bounds
  checked against the owned image. No memory bus, mirrors or general-purpose hardware map
  is modeled. Original addresses remain converter diagnostics/provenance only.
- `DecompressAt` decodes the recovered framed literal/back-reference stream with strict part
  boundaries, strict part monotonicity, bounded input (256 KiB), bounded output (256 KiB),
  bounded part count (4096), valid non-zero back-reference distances, overlap-safe copies,
  explicit termination and consumed-byte reporting. Malformed framing, ranges, back-references
  or exhaustion produce structured errors and never partial valid output.

### Native-output intermediate representation contract

- `ir.hpp` defines converter-local typed domain structs: `PlaceModel`, `LayoutModel`,
  `ExitModel`, `ChestModel`, `TextModel`, `ScriptOperation`, `ScriptFunctionModel`,
  `EnemyModel`, `AudioSongModel`, `AudioEffectModel`, `VisualPaletteModel` and
  `SemanticModel`. It is a typed semantic model, not a universal property bag.
- `SemanticModel` distinguishes recovered values, source offsets/sizes, supported records,
  refused/unsupported accounting totals and extraction counts. Original addresses and
  pointer-table details stay in provenance records. The runtime never reads this IR.
- Native output always uses the existing authored-content package grammar, content IDs,
  definitions, references, canonical serialization, ingestion and resolution. Converted
  content uses no special registry or resolver.

### Stable native identity contract

- Native IDs use family-aware typed namespaces rooted at `ct.us`, for example
  `ct.us.field.world_000:field.world/places_000`,
  `ct.us.presentation.text_00:presentation.text/dialogue_list00_entry0000`,
  `ct.us.battle:battle.profile/ct_us_modeled` and
  `ct.us.scripts:script.definition/field_000_0020`.
- Identity components derive from deterministic source family coordinates (record/list/
  entry/script/function offsets and indices) and fixed semantic names. They never derive from
  localized display text, raw ROM addresses, output directory, host, wall clock or allocation
  order. Duplicate ID collisions are detected during native validation and refused.
- IDs are revision-scoped by the `ct.us` namespace and converter version is recorded
  separately. Repeated conversion of the same revision and configuration produces identical
  IDs and byte-identical canonical output.

### Provenance mapping schema contract

- `ct-conversion-provenance-v1` is a canonical line-oriented text artifact. Each record
  identifies the native ID, native family, origin (`source`, `derived` or `generated`),
  transformation token, native component, evidence class, optional limitation token and
  source evidence (`family`, record token, optional byte range, pointer-table token and
  compressed-range token where available).
- Source-origin records require an in-bounds ROM range. Derived records can carry a source
  range or an explicit unranged source record. Generated records carry no source range and
  use `E3_authored_scaffold` or converter-generated metadata labels; they are never
  attributed to original bytes.
- The schema supports one source record producing multiple native definitions (layouts,
  text, events), multiple source records contributing to one native definition, shared
  pointer/resource evidence, derived semantic fields and generated campaign/presentation
  scaffolding. Granularity is record-or-component level; the converter does not claim
  field-level provenance for every emitted value and records limitation tokens where only
  coarse geometry, metadata or subset semantics apply.
- `ValidateProvenanceCoverage` verifies every resolved native ID has provenance, every
  source range lies inside the identified image, origin/native-family/transformation/evidence
  relationships are consistent, no original-derived ID is missing and generated records
  have no source byte range. Serialized artifacts are paired with `ct-conversion-summary-v1`
  containing revision, converter version and artifact SHA-256 hashes.

### Coverage and unknown-construct reporting contract

- Coverage rows use `ct-conversion-coverage-v1` with separate dimensions: discovered,
  examined, supported, converted, refused, unsupported, unexamined, native records,
  provenance-covered, validated, classification and limitation tokens. Families are never
  collapsed into an overall percentage; deferred and unexamined rows remain explicit.
- Diagnostics use `ct-conversion-diagnostics-v1` and carry source revision, source family,
  source record token, optional byte range, category, conversion stage, optional native
  identity, refusal flag, non-payload structural detail and evidence-limitation token.
- `DiagnosticCategory` separates malformed input, unknown source construct, known
  unsupported construct, unsupported revision, missing semantic mapping, missing native
  capability, unresolved reference, resource exhaustion and internal defect.
- Unknown or unsupported content is never replaced by no-ops, guessed glyphs or arbitrary
  defaults. A supported profile/script/text is converted only when its whole scoped semantic
  unit passes validation; otherwise dependent output is refused and diagnosed. Diagnostic
  and coverage artifacts contain no original payload bytes or expressive text.

### Publication and runtime-independence contract

- `ConvertROMToDirectory` stages output beside the destination, validates the complete
  staged tree through ordinary authored ingestion/resolution/provenance validation, then
  publishes by rename. Existing output requires explicit `--replace`; replacement moves the
  previous directory aside, renames the stage, restores on failure and then removes the
  backup. Path validation rejects symlinks, repository worktrees, paths containing or inside
  the input image directory, root/dot destinations and unsafe relative paths. Normal error
  paths remove staging output.
- Guarantees are limited to validated staging and rename publication on one filesystem.
  There is no `fsync` durability guarantee, crash journal or automatic recovery of stale
  staging/backup directories left by process termination.
- `CT::Converter` depends only on `CT::ContentIO`, `CT::Content` and `CT::Core`; no runtime,
  headless or persistence target links or includes converter headers. Converted native
  packages contain no original payload dependency and are consumed by the ordinary runtime
  without ROM access.

### Resolution status

`R6-DEC-017` is resolved M10-locally by these executable contracts and their synthetic,
actual-ROM, provenance, round-trip, editing and ROM-absence verification. The resolution does
not freeze a final production converter format, final asset representation, final audio
representation or complete Chrono Trigger fidelity policy.
