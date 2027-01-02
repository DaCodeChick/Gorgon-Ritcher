# M10 Offline ROM Conversion and Native Content Production

**Status:** M10 implementation, verification and completion documentation are complete. M10
formal acceptance remains an owner decision. M11–M13 and R7 remain unauthorized.

> **Correction notice:** The targeted M10 converter correction and closure verification
> recorded in [M10-converter-closure.md](M10-converter-closure.md) superseded several
> details of this historical completion report. Field-layout structural validation is
> stricter, converter publication and recovery outcomes are explicit, actual ROM-derived
> content editing and repeated ROM/converter-denied startup are verified, and actual-ROM
> coverage counts, artifact hashes and five provisional M10 references changed. The
> historical results below are preserved as original completion evidence; use
> [M10-converter-closure.md](M10-converter-closure.md) for current contracts and evidence
> (see the cross-reference index in section 80).

## 1. Starting and final revisions

- Starting revision: `a2a36478091cc4247577e20f16cdf294a0471405` (accepted M9 revision).
- Implementation and verification local commits:
  `b2afa21` (native LF text and audio metadata extension), `cdcd160` (M9 acceptance record),
  `9e3fa69` (offline converter, synthetic verification and calibration) and `a646352`
  (non-payload actual-ROM verification driver).
- Completion documentation commit: the local `HEAD` containing this report, which also adds
  `docs/engineering/M10-deferred-decisions.md` and updates `README.md`.
- Nothing was pushed, amended, rewritten or rebased.

## 2. M9 formal acceptance record

The owner formally accepted M9, including semantic campaign persistence, namespaced state
ownership and lifecycle, profile/content-set compatibility, bounded declarative migrations,
transactional validation, publication/recovery, package-version provenance correction,
structured publication outcomes and closure verification at
`a2a36478091cc4247577e20f16cdf294a0471405`. The acceptance is recorded in
[M9-owner-acceptance.md](M9-owner-acceptance.md); historical M9 reports remain unchanged.
M10 was authorized within the frozen R6 baseline, and M11–M13/R7 remain unauthorized.

## 3. Authorized M10 scope

M10 implements `REQ-GR-024`, `REQ-GR-025` and `REQ-GR-026`: an offline converter that
identifies the authorized US revision, defensively extracts supported families into a typed
converter-local semantic model, emits validated deterministic editable native content with
provenance and explicit diagnostics, publishes safely and proves ROM-free runtime
consumption. It is an offline content-production tool, not an emulator, hardware layer,
upstream wrapper, runtime ROM loader, original interpreter port, content-distribution
mechanism or second content architecture.

## 4. Requirements and ADR traceability

- Requirements: `REQ-GR-024` (offline conversion), `REQ-GR-025` (version/revision and
  provenance traceability) and `REQ-GR-026` (editable native conversion without runtime ROM
  dependence).
- Exercised accepted ADRs: `ADR-R4-004` (host-managed script execution),
  `ADR-R4-011` (offline conversion into validated native content),
  `ADR-R4-014` (bounded/defensive data handling), `ADR-R5-002` (provenance distinct from
  runtime identity), `ADR-R5-004` (canonical/editable native content), `ADR-R5-005`
  (explicit validation and diagnostics), `ADR-R5-010` (runtime independence) and
  `ADR-R5-016` (offline tooling boundary).
- `R6-DEC-017` is resolved M10-locally in [M10-deferred-decisions.md](M10-deferred-decisions.md).
- `R6-DEC-018` and `R6-DEC-022`–`R6-DEC-030` remain deferred; M10 does not claim complete
  original-runtime equivalence or final production asset/audio/editor formats.

## 5. R6-DEC-017 resolution

[M10-deferred-decisions.md](M10-deferred-decisions.md) records concrete executable contracts
for revision identification, defensive reading/address translation/decompression, the typed
IR, stable identities, provenance schema/granularity, coverage/unknown-construct reporting,
publication guarantees and runtime independence. These are preliminary M10-local
representations, not permanently frozen production formats.

## 6. Architectural mandate

Converted Chrono Trigger content becomes first-class native content governed by the same
`ct-authored-content-v1` grammar, content IDs, validation, resolution, composition, scripting,
presentation, gameplay and persistence infrastructure as independently authored campaigns.
The engine remains usable for unrelated games and total conversions without Chrono Trigger
content or ROM access. Original payloads and expressive content remain outside the repository.

## 7. Authorized ROM identity

Independently verified from the read-only local file before conversion and again by the
verification driver:

| Property | Observed value |
|---|---|
| Path (local, outside repository) | `~/Downloads/Chrono Trigger (USA).sfc` |
| Size | 4,194,304 bytes |
| Copier header | Absent |
| SHA-256 | `06d1c2b06b716052c5596aaa0c2e5632a027fee1a9a28439e509f813c30829a9` |
| SHA-1 | `de5822f4f2f7a55acb8926d4c0eaa63d5d989312` |
| CRC32 | `2D206BF7` |
| Map mode / mapping | `0x31` / HiROM |
| Chip / developer / revision | `0x02` / `0x33` / `0x00` |
| Header checksum / complement | `0x788C` / `0x8773` |

The file was never modified, patched, renamed, relocated or overwritten. No other ROM,
Japanese ROM or external image was acquired or accessed.

## 8. Original-content handling policy

All converted native packages, generated Luau, metadata payloads, previews and temporary
extraction artifacts were written only to isolated directories under `/tmp` or fresh
temporary work roots outside the repository. The repository contains only source code,
independently authored synthetic fixtures, format/semantic documentation, hashes, offsets,
aggregate counts, structural results, non-payload summaries and provenance statistics.
Staged changes were inspected before each commit and `.gitignore` was not used as the sole
protection. No original payload bytes or expressive content were committed.

## 9. Upstream corpus boundaries

The pinned R0–R3/R6 research evidence and existing structural verification were used
read-only. No upstream game or converter was built or executed, no nativeshvc runtime was
imported or linked, no upstream source was copied wholesale, no upstream repository was
modified, no corpus pins were changed and no comprehensive reverse-engineering was reopened.
The converter was implemented from recovered formats, documented semantics and independently
verifiable counts/structures.

## 10. Source-family inventory

Inventoried families cover: revision/header metadata; field places, layouts, exits and
chests; actor/object placement (field places/chests and generated campaign scaffold);
dialogue lists and dialogue text; event script entries/functions and controls; enemy
attributes and enemy loot; audio song/effect metadata; palettes/visual metadata and font
coverage; plus deferred items, techniques, battle formations, world maps, menu/help/world
text, progression data and original runtime behavior. The preimplementation review used
R0–R3 format, field/event, content-format, dependency, carry-forward and supplemental-ROM
records together with the accepted M3–M9 native content contracts. Family counts and
limitations are recorded in sections 52 and 68–70.

## 11. Native-family inventory

Native output uses existing families: `campaign.definition`, `campaign.bootstrap`,
`campaign.stage`, `campaign.counter`, `campaign.flag`, `field.world` (maps, places,
connections, actors, objects), `presentation.text`, `presentation.font`,
`presentation.visual`, `presentation.audio` (native `Metadata` representation),
`presentation.scene`, `presentation.ui`, `presentation.show`, `battle.profile`,
`battle.attribute`, `battle.action`, `script.definition` and `event.definition`. Two generic
native extensions were added: LF support in presentation text validation/parsing and the
non-playable `Metadata` audio representation. Both are independently usable by authored
content without converter or ROM access (covered by existing tests and round-trip fixtures).

## 12. Supported conversion scope

Supported scoped subsets: authorized US revision identification; field places with
conservative coarse passability; layout coarse grid geometry; same-world single-cell exits;
non-aliased chest positions and persistence; plain dialogue glyphs/newlines/common words;
showing-only linear event functions with `presentation.emit` and optional `wait.request`;
enemy core attributes mapped into a modeled battle profile; audio song/effect metadata;
palette metadata surfaces; font coverage metadata; deterministic campaign/presentation
scaffolding. Coverage is partial per family and is never reported as complete game
conversion.

## 13. Unsupported and deferred families

Explicitly refused/unsupported: aliased chest lists, unrecovered chest rewards/loot, text
with unsupported controls/pages/names, unsupported event commands/operands/unresolved
references/resource-capped scripts, same-world/unsupported exit forms, invalid/unsupported
places/layouts and palette pixel/tile data. Deferred with zero conversion: items, techniques,
battle formations, world maps, menu text, help text, world text, progression data and
original runtime behavior. Each remains in coverage rows with limitation tokens and diagnostics.

## 14. Converter architecture

Separately built offline library `CT::Converter` (`tools/converter/`, C++ namespace
`CT::Conversion`) and executable `gorgon-ritcher-converter` (`ct_converter_tool`). Modules:
`rom.*` (SHA-256/legacy digest/CRC-32, revision identification, bounded `ROMReader`, address
translation, decompression), `conversion_types.hpp` (typed limits, diagnostics, provenance,
coverage and report), `ir.hpp` (typed semantic model), `extract.cpp` (family extraction),
`emit.cpp` (native package/script emission), `provenance.*` (serialization/parsing and
coverage validation), `publish.cpp` (offline validation, staging, publication), `main.cpp`
(CLI) and `converter_internal.*` (shared converter-private helpers). Conversion requires no
SDL3 initialization and no network access.

## 15. Module and dependency boundaries

`ct_converter` links only `CT::ContentIO`, `CT::Content` and `CT::Core`, enforced at CMake
configure time. `ct_converter_tool`, `ct_m10_test_converter` and `ct_m10_budget` add only
`CT::Converter` and those content/core libraries. Runtime, headless, persistence, campaign,
field, presentation, scripting and battle targets neither link nor include converter
headers; `ct_m1_boundary_checks` enforces the source include boundary. `otool -L` verified
that `gorgon-ritcher-headless` and `gorgon-ritcher-persistence` do not link converter code.
Converter code does not include runtime/presentation/battle/scripting/platform headers.

## 16. Revision identification

`IdentifyROMBytes`/`IdentifyROMPath` check exact size, cryptographic digest, legacy digest,
CRC-32, header map mode/chip/developer/revision, stored checksum/complement consistency,
mapping and expected catalog. `RevisionStatus` distinguishes supported, unsupported,
unknown, invalid, truncated, unexpected copier header, header inconsistency, unsupported
mapping and I/O error. The production catalog supports only the authorized US revision and
never strips a copier header or normalizes unknown input. The CLI has no bypass; the
explicit-catalog overload exists only for synthetic tests. Extraction refuses non-supported
input with `validation/conversion.revision_unsupported`.

## 17. Defensive binary reading

`ROMReader` enforces `maxInputBytes` (4 MiB), owns a bounded copy and provides checked
fixed-width little-endian reads (`U8`, `U16LE`, `U24LE`, `U32LE`), ranges, strings, canonical
address reads, pointer-table entries and U16 tables. Checked arithmetic rejects overflow and
out-of-range spans; no native struct casts, host-endian assumptions or untrusted pointer
arithmetic exist. Truncated/out-of-range/malformed-table cases are covered by synthetic tests.

## 18. Source-address translation

Only canonical `0xC00000..0xFFFFFF` source addresses are accepted; translation is
`fileOffset = address - 0xC00000` with bounds validation against the owned image. No memory
bus, mirroring, register model or hardware map is reconstructed. Source addresses and file
offsets appear only in converter diagnostics/provenance, never in native identities,
runtime state, dispatch or persistent save keys. Invalid/bank-invalid addresses are refused.

## 19. Compression and decompression

`DecompressAt` decodes the recovered framed literal/back-reference stream with strict first
part boundary validation, narrow/wide back-reference modes, strict part monotonicity,
bounded compressed input (256 KiB), decompressed output (256 KiB), part count (4096),
non-zero bounded back-reference distance, overlap-safe copying, explicit termination and
consumed-byte reporting. Malformed/truncated/back-reference/boundary/exhaustion errors reject
the stream rather than publishing partial output. Synthetic tests cover valid, multi-part,
invalid command, invalid back-reference, truncation and limits. Actual layout structural
counts align with the recorded extraction population (197 valid layouts of 201 probed).

## 20. Intermediate semantic representation

`ir.hpp` defines typed `PlaceModel`, `LayoutModel`, `ExitModel`, `ChestModel`, `TextModel`,
`ScriptOperation`/`ScriptOperationKind`, `ScriptFunctionModel`, `EnemyModel`,
`AudioSongModel`, `AudioEffectModel`, `VisualPaletteModel` and aggregate `SemanticModel`
with discovered/examined/refused totals. Source offsets/sizes and pointer details remain
explicit fields for provenance. The IR is converter-local, not a runtime format or untyped
property bag; native emission always produces ordinary engine content packages.

## 21. Stable native identity generation

Identity rules are deterministic, family-aware, typed and namespaced under `ct.us`, for
example `ct.us.field.world_000:field.world/places_000`,
`ct.us.presentation.text_00:presentation.text/dialogue_list00_entry0000`,
`ct.us.battle:battle.profile/ct_us_modeled`,
`ct.us.scripts:script.definition/field_000_0020` and
`ct.us.presentation:presentation.visual/palette_000`. Components derive from stable family
indices/list/entry/script/function offsets and fixed names, never display text, output path,
host, clock, allocation order or raw ROM addresses. Collision detection and duplicate
rejection are enforced during native validation; repeated conversion yields identical IDs.

## 22. Provenance schema

`ct-conversion-provenance-v1` records native ID, native family, origin (`source`, `derived`
or `generated`), transformation, component, evidence class, optional limitation and source
evidence (family, record token, optional byte range, pointer-table and compressed-range
tokens). Source/derived records validate ranges inside the identified image; generated
records carry no source range and are marked `E3_authored_scaffold`. `ct-conversion-summary-v1`
records revision, converter version and artifact hashes. Original-derived and generated
metadata are explicitly distinguished.

## 23. Provenance granularity

Granularity is record/component level, with per-family entries covering semantic components
such as geometry, place records, exit connection, chest position, text content, script
behavior, trigger binding, enemy attributes, audio metadata, palette metadata and font
coverage. It is not field-level for every emitted value; coarse/partial limitations are
recorded and documented in section 69. Provenance entries support one source record producing
multiple native definitions (layout/world maps, script/event pairs), multiple records
contributing to one definition, shared resources and generated scaffolding.

## 24. Provenance coverage verification

`ValidateProvenanceCoverage` verifies every resolved native identity has provenance, source
ranges lie inside the identified image, origin/native-family/transformation/evidence
relationships are consistent, native identities resolve, no original-derived record lacks
provenance and no generated record claims a source range. It runs on every staged conversion
and on `validate`/`provenance`/`coverage`/`diagnostics`; synthetic mutation tests prove
refusal for invalid ranges, missing provenance, generated source ranges, malformed metadata,
invalid coverage and duplicate package identities. Actual coverage has 1,855 distinct native
definitions, 3,120 provenance records (1,789 source, 1,311 derived, 20 generated) and zero
validation failures.

## 25. Field/world conversion

Places (512 records from `0x360000`, 14 bytes each) map to native `field.world` packages
split into bounded world groups (at most 64 places, 32 layouts and 240 chests per world).
Layouts are decompressed via the pointer table at `0xF61E00` and reduced to conservative
coarse grid dimensions/rows/passability; places/actors use native definitions and explicit
connections. 510 of 512 places convert; 197 layouts convert to 270 emitted map blocks.
Field artifacts pass native validation and are consumed by headless without ROM access.
Original memory layouts, tiles and hardware registers are not reproduced; grid geometry is
coarse and not original collision.

## 26. Actor/object conversion

Supported actor/object semantics map to native `field.world` places, a generated persistent
leader placeholder actor and converted chest objects where valid. Chests (249 records, 244
supported, 79 converted) preserve position and persistent classification; aliased chest
lists (165 refused) and reward semantics (5 unsupported; all 256 loot records refused) are
not invented. No original actor-slot limit or memory structure is universal; persistent
classification is not inferred from incidental storage. Unsupported behavior is diagnosed,
not replaced with arbitrary defaults.

## 27. Event script conversion

Recovered script pointer/entry tables are analyzed within the showing-only linear subset.
Each supported function emits readable editable Luau using `host.presentation.emit(...)`
and optional `host.wait(1)` for stay-here behavior, plus native `script.definition` and
`event.definition` bindings with `host_api 3` and explicit capabilities `presentation.emit`
and `wait.request`. No opaque original bytecode executes in the runtime and no original
opcode interpreter is implemented. 24 scripts/80 supported entry slots deduplicate to 64
native functions; the remainder is explicitly refused/unsupported.

## 28. Event control-flow validation

Extraction validates operand boundaries, text-list/entry references, command subset,
entry-slot aliasing, instruction count and control-flow node limits before emission. Invalid
branches, truncated operands, unsupported commands, unresolved text references, unmodeled
operations, ambiguous/dynamic flow and over-budget functions refuse the dependent function
with structured `KnownUnsupportedConstruct`, `UnresolvedReference`, `MalformedInput` or
`ResourceExhausted` diagnostics. No no-op substitution or apparently executable unresolved
script is emitted.

## 29. Generated Luau and capability mediation

Generated event Luau uses only `host.presentation.emit` and `host.wait` under declared
capabilities and host API 3; generated battle rule scaffolds use host API 4 capability
`rules.hook` with empty callbacks that never expose unrestricted host access, pointers,
filesystem operations or original memory. Generated source is bounded by
`maxGeneratedSourceBytes` (64 KiB per file), validated through ordinary source ingestion and
Luau infrastructure, and capped/refused explicitly on budget overflow. Synthesized scaffolds
are labeled generated, not original behavior.

## 30. Text conversion

26 US dialogue lists and 4,475 entries are examined. Supported plain US glyphs, newline and
common-word subset convert to native `presentation.text` definitions with LF-preserving
`default_text` and font references; 1,279 texts convert and 3,196 are explicitly refused for
controls/pages/names/unsupported glyph semantics with diagnostics. Unknown controls are
never flattened into ordinary characters or replacement glyphs. Dialogue text remains only
in local conversion artifacts; tests use synthetic `A\nB`/`Edited\nText` strings. List/entry
identity and distinct text streams are preserved.

## 31. Visual and font conversion

88 palettes convert to native indexed `presentation.visual` metadata definitions with
palette entries and logical dimensions; no original pixels or tiles are extracted as
payloads. A generated dialogue coverage font definition (1) maps coverage metadata without
bitmaps. The native LF text and audio metadata extensions are generic. Pixel-level fidelity,
tile decoding, PPU/VRAM/OAM layouts and final rendering/asset formats are not selected;
presentation scenes/UI/cues are generated scaffolding consumed by logical presentation.

## 32. Battle and gameplay conversion

256 enemy records convert core attributes (HP, level, stamina, speed, magic, accuracy,
evasion, magic defence, attack, defence) into typed `battle.attribute` definitions under a
modeled `battle.profile/ct_us_modeled`; the profile is explicitly modeled, not verified
original formulas or the M11 compatibility catalog. Enemy loot (256) is refused
(`reward_semantics_deferred`). Items, techniques, formations, progression and battle reward
semantics remain deferred. No Chrono Trigger-specific arithmetic or capacity becomes a
universal engine rule; native battle tests continue to pass.

## 33. Audio conversion boundary

83 songs and 256 effects convert only resource metadata descriptors to
`presentation.audio` definitions using the added non-playable `Metadata` representation.
No SPC700/DSP emulation, audio-driver execution, sequence/sample payload conversion,
playback descriptor invention or perceptual fidelity claim exists. `R6-DEC-030` and F4 audio
obligations remain deferred; original audio payloads remain outside the repository.

## 34. Native output representation

Output uses `ct-authored-content-v1` packages with canonical version `1.0.0`, contributor
`ct_converter`, explicit namespaces/dependencies, typed definitions and references. The
generated root `ct_us_base.ctpkg` declares `persistence_profile ct_us_converted 1` and
depends on field, presentation, battle and script packages. Field worlds are split into
`ct_us_field_world_NNN.ctpkg`; text packages are per list; font, presentation, battle and
script packages are separate. Generated Luau is external referenced source ingested by
ordinary content IO. No special converted-content registry/resolver/loading path exists.

## 35. Package manifests and dependencies

Packages carry explicit `package`, `version`, `contributor`, `namespace`, `dependency`
edges, `persistence_profile` only on the root, and native definition blocks. Manifest
dependency closure resolves through `CT::ContentIO::ResolveAuthoredCampaign`; all
cross-package references, duplicate identities, missing definitions and family mismatches
are checked by existing validation. Conversion artifact layout includes `conversion/`
provenance, coverage, diagnostic and summary files plus package and script files (46 files,
4,160,303 bytes for the authorized actual run).

## 36. Family-aware editability

Converted content exposes typed editable definitions: field maps/places/connections/actors
and chest objects; presentation text default strings/font references; visual palette/layer
metadata; typed battle profile/attributes/actions; external editable Luau event and rules
sources; package manifests and semantic references. Authors edit ordinary text content and
validate without ROM bytes or rerunning conversion. No M12 editor UI is implemented.

## 37. Native semantic round-trip

Synthetic tests convert, ingest through `IngestAuthoredContentDirectory`, resolve through
`ResolveAuthoredCampaign`, parse/canonicalize/serialize every package and verify canonical
package equality, semantic identity, typed text/world/battle/script/visual/audio/font
definitions, stable content revision and resolved semantic fingerprint equality. Reference
`roundtrip-revision` is
`e7c0438f1ceef6207be9499ebef84a208bf86a8c1b7b54f9f7666fd1e58287d3`. This is canonical
semantic equality, not original ROM byte equality.

## 38. Author-level editing demonstration

A local copy of a validated synthetic converted root edits `default_text` and a map row
through ordinary package text, validates with existing validation and consumes with
existing headless tooling without recompilation, converter rerun or ROM access. The edited
content revision/fingerprint changes, blocked movement changes runtime output (`leader=0,0`
vs `leader=1,0`) and edited text appears; original conversion artifact hashes remain
recorded and differ from the edited payload hash. References: original runtime output
`8c4da655e2848fe626e9ec477aa115dd33fc5daca3f1cf34bdbcd344099c2122`, edited output
`0ac8bfe4ec95c61805a7693bebc0b7660517fe5105129e104d2cc04e49fe019e`. Actual-derived edits
remain local/outside repository; synthetic editing fixtures are committed.

## 39. Reference resolution

All references resolve through existing typed `ContentReference`/`ContentID` infrastructure.
Validation verifies definition existence, family match, package dependency satisfaction,
duplicate identity rejection, resolved composition, explicit cross-references and provenance
relationships. Synthetic mutations cover missing references, duplicate native packages,
malformed metadata and invalid coverage with structured failures. Missing/disabled
definitions cannot silently resolve; no arbitrary defaults or last-loaded-wins behavior is
introduced; converter output receives no validation bypass.

## 40. Unknown-construct diagnostics

`ct-conversion-diagnostics-v1` entries carry family, record token, optional byte range,
category (`malformed_input`, `unknown_source_construct`, `known_unsupported_construct`,
`unsupported_revision`, `missing_semantic_mapping`, `missing_native_capability`,
`unresolved_reference`, `resource_exhausted`, `internal_defect`), stage, optional native ID,
refusal flag, non-payload detail and limitation token. Actual run records 4,233 diagnostics;
synthetic tests verify unsupported script command, unresolved text reference/index,
malformed layout, chest alias, unknown text control and loot refusal. Unknown constructs never
silently become valid native content; diagnostics contain no payload text.

## 41. Conversion completeness accounting

`ct-conversion-coverage-v1` has 24 deterministic family rows with separate discovered,
examined, supported, converted, refused, unsupported, unexamined, native, provenance-covered,
validated, classification and limitations dimensions. Actual rows are shown in sections 68
and 69. The converter reports 130,102 discovered records, 130,102 examined, 3,029 converted
conversions by family count, 3,120 provenance records and 1,855 distinct native definitions.
No overall conversion percentage is computed and structurally parsed but unsupported data is
not marked converted.

## 42. Output staging and publication

`ConvertROMToDirectory` validates destination safety (non-root dedicated directory, no
symlink destination, outside repository worktree, not the ROM directory or containing the
ROM, existing output refused without `--replace`, stale/live stage collision retried),
writes a unique sibling staging directory, writes all files with normal flush/close checks,
validates the complete staged tree through ordinary content resolution/provenance, and
publishes by rename. Existing replacement renames the previous directory to a sibling
backup, renames stage into place, restores backup on failure and removes backup after
success. Normal error paths remove staging files. Guarantees are validated local staging plus
rename publication on one filesystem; there is no `fsync` durability guarantee, crash journal
or automatic recovery of stale stage/backup directories after process termination. All
permission, traversal, replacement, collision, stale-name and failure cases are tested
synthetically.

## 43. Converter command-line interface

`gorgon-ritcher-converter` (target `ct_converter_tool`) supports:

```sh
gorgon-ritcher-converter identify --rom <path>
gorgon-ritcher-converter convert --rom <path> --out <directory> [--replace]
gorgon-ritcher-converter validate --content <directory>
gorgon-ritcher-converter provenance --content <directory> [--list]
gorgon-ritcher-converter coverage --content <directory>
gorgon-ritcher-converter diagnostics --content <directory>
```

`--help` prints usage and exits 0. Input/output paths are explicit; there is no automatic
ROM discovery, network access, SDL initialization or revision-validation bypass. `identify`
exits 3 for recognized-unsupported/unknown statuses, 1 for I/O/error and 0 only for the
authorized supported revision. `convert` reports revision, converter version, output files,
artifact hashes and coverage rows. `--content` commands validate without a source image.
Deterministic outputs contain no machine-specific absolute paths.

## 44. Runtime ROM-absence verification

Local verification identified the authorized ROM, converted twice, validated native content
and provenance, terminated converter processes, then launched fresh headless processes with
only the generated package. On macOS, `sandbox-exec` profile
`(version 1)(allow default)(deny file-read* (literal "<authorized ROM>"))` denied `/bin/cat`
of the ROM (`Operation not permitted`, exit 1) while sandboxed `gorgon-ritcher-headless`
exited 0 with output byte-identical to the plain run (`5532` bytes, SHA-256
`c36e6d9eba0d0839c0108e438b3861acec8e54b32a96ddc31e56171f2e55b0f4`). The headless output
showed campaign, field and presentation-text markers. `otool -L` confirmed headless and
persistence executables do not link converter code; converter headers are not included by
runtime sources. Upstream corpus was not required. This establishes OS-level read denial on
this host, not general cross-platform isolation certification.

## 45. Native campaign integration

Generated `ct.us.core:campaign.definition/us_reference` uses profile `ct_us_converted`, root
`ct_us_base`, bootstrap to an exploration stage, first converted world, generated preview
show/scene/UI and initial counter/flag scaffolding. Headless consumes it without ROM and
persistence create/load succeeds with `directly_compatible` and `loaded lifecycle=active`.
The campaign is explicitly labeled generated scaffolding, not an original Chrono Trigger
story scene or M11 vertical slice.

## 46. Original-derived versus generated scaffolding

Coverage/provenance distinguishes `source` (1,789), `derived` (1,311) and `generated` (20);
generated campaign/stage/counter/flag/presentation show/UI/cue/scene and battle-rule
scaffolds use `E3_authored_scaffold` with no source byte range or explicit
generated/wrapper evidence only where a generated trigger wrapper binds ROM-derived script
behavior. They are never labeled original game data. Generated defaults are explicit and
bounded; original-derived entries carry source family/record/range evidence.

## 47. Persistence compatibility

Covered converted content has stable native identities, campaign identity, explicit
`persistence_profile ct_us_converted 1`, package versioning, namespaced state ownership,
content-set compatibility, provenance and semantic references through the accepted M9
architecture. No ROM offset is used as a save key or required to load a native save. Actual
headless/persistence verification created and loaded a save with
`directly_compatible`/`active`; synthetic test reference `persistence-load-output`
`787c5f7db3d44fd8f5514c10edeef9674cb4f3f8b01a8466263d84bc841273d2` exercises the boundary.
M9 was not reopened and no original SRAM import was attempted.

## 48. Independently authored content compatibility

All existing campaigns and fixtures (M3–M9, including CT-compatible synthetic battle profile,
civic profile, field/presentation fixtures, scripted fixtures and persistence/migration
fixtures) continue to pass CTest unchanged. The LF text and audio `Metadata` native
extensions are generic and round-trip through authored ingestion without converter/ROM.
No generic startup dependency on a converted Chrono Trigger package was introduced; all M10
fixtures are independently authored synthetic data.

## 49. Deterministic conversion

Repeated conversion of the same input/configuration into separate directories produced
byte-identical trees and identical identities both synthetically and for the actual US image.
Output excludes wall clocks, absolute paths, temp names, unordered iteration, thread
scheduling, filesystem enumeration order, process IDs and random identities. Artifact files
are emitted in sorted order with canonical token formatting and SHA-256 summary. Actual
consecutive conversions took ~0.745–0.746 s each and matched tree digest
`ac5fcd60d18dc6c90b49beb1f03978eff4dff944d864fd85164f78e7939dc9ca` (46 files, 4,160,303
bytes; summary SHA-256 `2d16b2c16b66a5e62f8643eeb42b85c6dd8faa416b08abd1de80a117da1f87e4`).

## 50. Defensive resource limits

`ConversionLimits` defaults: input 4 MiB; compressed input 256 KiB; decompressed output
256 KiB; compressed parts 4,096; pointer-table entries 4,096; family records 8,192; text
1,024 bytes; script instructions 512; control-flow nodes 1,024; native definitions per
package 1,024; total native definitions 4,096; provenance 16,384; diagnostics 16,384;
generated source 64 KiB/file; output files 256; output bytes 8 MiB. Checked arithmetic and
pre-allocation bounds are used; path traversal/unsafe output names and repository worktree
destinations are refused. These are modern converter bounds, separate from original
source-format limits and not imposed on the universal runtime; 4,233 actual diagnostics and
3,120 provenance records stay within limits via structured aggregation/deduplication.

## 51. Resource and performance calibration

`ct_m10_budget` measures synthetic revision identification, binary reading, decompression,
extraction, emission, provenance validation, deterministic conversion, malformed rejection,
limit rejection and observed max RSS; optional `--rom` adds actual identification,
conversion and validation measurements. Debug synthetic observations: identification
~216 ms, reader ~11.5 ms, decompression ~30 µs (1,288 decoded/1,452 consumed), extraction
~10 ms (512 places, 201 layouts, 4,475 texts, 256 enemies, 1 song, 256 effects, 4,475
diagnostics), emission ~7 ms (16 files/173,376 bytes/1,059 provenance), provenance validation
~53 ms, full synthetic conversion first ~400 ms/second ~399 ms (20 files/1,733,386 bytes/281
identities), 100 malformed rollbacks ~123 ms, output-byte-limit refusal ~333 µs, observed
`ru_maxrss` 64,094,208 (debug; platform-specific units/measurement). Optional actual ROM
measurements: identification ~239 ms, conversion 46 files/4,160,303 bytes/1,855 native
definitions/3,120 provenance/4,233 diagnostics/24 coverage rows, observed `ru_maxrss`
96,190,464. These are debug/tool calibration observations, not complete-game performance
claims; converter work is never in runtime ticks.

## 52. Synthetic converter verification

`tests/test_m10_support.hpp` builds an independently authored 4 MiB synthetic image (US-like
header, compressed layout stream, 512 places, exit, chest, enemy, song/effect, palette,
26 dialogue lists with 4,475 texts, script function) with helper IO. `tests/test_m10_converter.cpp`
runs identification/cryptography, bounded reading/address translation/decompression
(valid/multipart/invalid/limits), synthetic production-pipeline conversion, typed
validation, determinism, identity/no-bypass, unknown/malformed/reference cases, native
round-trip, author editing/headless/persistence/CLI, provenance/resolution mutations,
publication/path/symlink/staging/stale-stage/replacement/collision cases and resource
limits. Production extraction/validation paths are used; no test-only converter substitutes
exist. Existing synthetic fixture references are enforced by `VerifyReferences()`; CTest
`ct_m10_converter` passes.

## 53. Authorized actual-ROM verification

Actual debug conversion using the authorized read-only image succeeded twice identically
(`0.746`/`0.745` s, 46 files, 4,160,303 bytes, 1,855 native definitions, 3,120 provenance
records: 1,789 source/1,311 derived/20 generated, 4,233 diagnostics, 24 coverage rows).
`validate`, `provenance`, `coverage` and `diagnostics` exit 0; native validation and
provenance coverage pass. Actual coverage: 510/512 places, 197/197 layouts, 150/814 exits,
79/249 chests (165 refused/5 unsupported), 26 lists, 1,279/4,475 texts, 24 scripts and 80
supported entries producing 64 functions, 256 enemies, 0/256 loot, 83 songs, 256 effects,
88 palettes, 1 font coverage definition. `verify_m10_actual_conversion.py` verified
identity, byte-identical repeated trees, CLI validation, headless markers/determinism,
sandboxed ROM denial/headless identity, `otool -L` independence and persistence
create/load, emitting non-payload JSON only. All generated outputs remain in local `/tmp`
directories outside the repository.

## 54. Evidence classification

M10 distinguishes static R0–R3 source/format evidence (`E4`/research records), ROM-backed
structural evidence from actual extraction counts and ranges, derived semantic
interpretation (`E4_rom_backed`), independently authored synthetic execution
(`E3_authored`/synthetic fixtures), converted-content native execution, generated
scaffolding (`E3_authored_scaffold`) and unresolved/conditional claims. Upstream-reported
behavior was not newly observed by executing upstream software, and original-runtime
behavior was not executed or independently observed. No E4 claim is upgraded to original
runtime equivalence.

## 55. Original-runtime fidelity limitations

M10 validates modeled native content, provenance and runtime consumption only. It does not
claim complete Chrono Trigger compatibility, complete script behavioral equivalence, exact
battle formulas/timing, exact visual/tile/collision fidelity, exact audio/playback fidelity,
complete content coverage, final asset formats, final rendering/audio backend or Japanese
parity. Partial families, refused records and deferred families remain explicitly recorded
for M11 and F4 work.

## 56. Japanese-version boundary

Only the authorized US revision is supported and converted. No Japanese ROM was acquired,
inspected, executed or converted, and no Japanese-version parity or compatibility claim is
made. The production revision catalog contains exactly one US spec; other revisions remain
unsupported and synthetic fixtures cover refusal without original payloads.

## 57. Standing DRY review

`python3 verification/dry/duplication_review.py --summary` reported 4,352 cross-file
token-window candidates (window 28) over first-party `include/`, `src/`, `tools/`,
`tests/`. Full candidate output was reviewed semantically. The only converter cross-file
candidates repeated the local `Fail(ErrorCategory, string, string)` wrapper across
`extract.cpp`, `provenance.cpp`, `publish.cpp` and `rom.cpp`; it was consolidated into the
converter-private `converter_internal.hpp/.cpp` helper. Existing engine patterns (Status
constructors, decimal parsing, diagnostic printing, module-local validation helpers) were
intentionally retained as established shared/boilerplate conventions outside M10's
consolidation scope, and converter-specific extraction logic was not copied into runtime.
Synthetic fixture builders/tests remain independent verification code. No repository-wide
consolidation project was started.

## 58. Naming convention verification

`ct_naming_check` passed (397 declared type names and 17 CMake namespaced target aliases
inspected); `ct_naming_verifier_tests` passed 6 tests. Converter code uses `CT::Conversion`,
`ROMReader`, `ROMRevisionSpec`, `IdentifyROM`, `Evaluate`, `MaxROMBytes`-style acronyms,
PascalCase types/functions/constants/enumerators, lowerCamelCase variables/members with
trailing underscores for private members, no `detail`/`Detail` catch-all namespaces and
PascalCase CMake target aliases (`CT::Converter`, `CT::ConverterTool`).

## 59. Architectural boundary verification

`ct_m1_boundary_checks` passed, including new converter include restrictions (converter
cannot include battle/campaign/field/presentation/persistence/scripting/sim/platform/app
headers) and runtime/universal include prohibition (`converter`, `conversion_types`,
`converter_internal`, `ir`, `provenance`, `rom` headers). CMake configure assertions and
`otool -L` confirm `ct_converter` links only `CT::ContentIO`, `CT::Content`, `CT::Core` and
runtime/headless/persistence do not link converter. No SNES emulator/hardware layer,
original interpreter, original SRAM import or upstream runtime integration was added.

## 60. Debug and Release verification

- Debug (`build/dev-debug`): full build and CTest 42/42 passed (including M10 synthetic and
  budget tests; all historical M1–M9 tests and reference reproducibility tests).
- Release (`build/dev-release`): full build and CTest 42/42 passed.
- Actual local verification was executed against the debug binaries (converter, headless,
  persistence), with release build/tests also passing; no platform beyond Apple Silicon
  macOS was claimed.

## 61. Sanitizer results and actual coverage

`build/dev-asan` configured with `CT_ENABLE_SANITIZERS=ON`, built all first-party targets
with `-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all` and ran
CTest 42/42, with no ASan/UBSan findings. Converter translation units (`rom.cpp`,
`provenance.cpp`, `converter_internal.cpp`, `extract.cpp`, `emit.cpp`, `publish.cpp`), the
converter tool, synthetic converter test and budget tool are first-party targets and were
compiled/linked with ASan+UBSan (confirmed in `build/dev-asan/compile_commands.json`).
Disabled/instrumentation boundaries: third-party dependencies (SDL3, EnTT, Luau) are not
instrumented by project sanitizer flags; `ct_m2_perf_check` allocation counting is disabled
when sanitizers are enabled (`CT_PERF_COUNT_ALLOCATIONS`); MSVC branch uses ASan only and was
not tested on this host; no sanitizer suppression file exists.

## 62. Fresh pinned offline verification

Fresh build directory `build/m10-pinned-offline` configured with
`-DCT_DEPENDENCY_MODE=PINNED -DCT_ALLOW_DEPENDENCY_DOWNLOAD=OFF` (Release, Ninja). Configure
log records mode `PINNED`, download `OFF`, cached verified pins SDL3 3.4.22, EnTT 4.0.0 and
Luau 0.751 with exact-pin SHA-256 verification. Build and CTest passed 42/42. The pinned
offline build contract is preserved; no dependency acquisition occurred.

## 63. Doxygen and clang-format results

`ct_docs` (Doxygen 1.19.0) completed with zero warnings/errors after documenting all public
converter IR members and synthetic fixture fields. `ct_format_check` reports all 132
first-party C++ files conform to `.clang-format` (clang-format 23.1.8); new and modified
converter/test/audio/text files were formatted and the non-mutating check passed.

## 64. Research-integrity and ROM synthetic results

- `python3 verification/research-integrity/validate_research.py`: 605 checks executed, 605
  passed, 0 failed.
- `python3 -m unittest verification/research-integrity/test_validate_research.py`: 121 tests
  passed.
- `python3 -m unittest verification/rom/test_romlib.py`: 34 tests passed (ROM synthetic
  regression suite without original payloads).
- `python3 verification/dry/duplication_review.py`: completed, 4,352 candidates reviewed as
  recorded in section 57.
- Existing research records and frozen R6 baseline were not modified.

## 65. Existing M8 and M9 verification

All CTest entries passed, including `ct_m8_battle`, `ct_m8_budget`,
`ct_m8_headless_reproducibility`, `ct_m9_persistence`, `ct_m9_budget` and
`ct_m9_headless_reproducibility`, plus M7/M6/M5/M4/M3/M2 reference checks. M8 battle budget
and CT/civic battle profile references and all M9 persistence lifecycle/fault-injection,
deterministic headless, migration and publication checks remain unchanged.

## 66. All accepted reference-output comparisons

Nine accepted M2–M8 deterministic references remain unchanged (verified by CTest):

| Reference | Accepted SHA-256 |
|---|---|
| M2 deterministic headless | `737d63265ddbf8d49a7cf0c75e9534868696eb0074155f00bea198763e624d1d` |
| M3 content demo | `5e25e07896ca57ffc4c49fc17df40e09fe23a45e6f0401343d90f7c7d64b34bb` |
| M4 base campaign | `4f9c4b56b47e90981126966e14cfd67cbb2166d9cb55012bfc93c2e9337039ea` |
| M4 Storm Watch | `81427c0ee9810c76666fecb6472931749f3f84a20444ac1a8c1a09e566341f53` |
| M5 scripted demo | `51b9107f39790bfdfa55a05492db30d24960615ce4abcafb18175405d8b8bb31` |
| M6 field/world demo | `abb4eb7b4972b02b322d2061ce6348f3172c8b904492436ffc8da19b73671c8e` |
| M7 logical presentation | `9f5e1e548ba4ed76549d8e40ecc16d7b72e88fb59ddcc1dd0ff61cd14a6d2376` |
| M8 CT-compatible profile | `a4dec23b958405a1eca92039a4208093f372a20de71c6e57f0c84b02ed8a45de` |
| M8 civic profile | `f5b360b3a836c91f7ce76343b2b2bd8e6b766e6b691b20fbc6dd5a2013c8495f` |

Complete accepted M9 reference set at `a2a36478091cc4247577e20f16cdf294a0471405`
(`tests/m9_demo_check.cmake`) remains unchanged.

Deterministic stdout SHA-256 references:

| M9 output | SHA-256 |
|---|---|
| Legacy create | `8a8891e4edea40be282202e7d692bbd48eb904c648db1f48cdab5c6d8776b14c` |
| Migration | `cf286ab8a2c73b8fd5fa7b15180cb993ec88e7b60f563787c15cfc844b98c4dc` |
| Migrated inspect | `eaad69662395a8cf11e5b6fb7fbac478e6fba8d8483d0f091d0fb8ea2feaa623` |
| Migrated load | `5bad8c61245eed7a0510c9af4828180a166b0838daab59d3a9a2ad6f586cf270` |
| Legacy compatibility | `1551089940aca9da751d8653ad7cde0b3db195b387ea2d0779d4a8a33556e2ef` |
| Migrated continuation | `ee7b68da72f37c7ca1f8e632bfd607720bbefc20b9d0657c27538e8b1dc3767e` |
| CT published create | `5c9976d507c103ccdcfe2fe451da75bf6a90fd4da3dc21745b3bb516590aeb6e` |
| CT inspect | `3a871305c99517bef803d882ef514a068ebe41f8c6919d32b93970b17f48d36e` |
| CT load | `451c5e946177827610d7489da36695ad3a628776417236567bd4c527b44c7946` |
| CT compatibility | `8018af5e4d777abf0b737b065a2527b9983813e03d47be4d3471d8cb49112b46` |
| CT continuation | `e88537415c4431fc49050954b0277ab7b912f66290f23beaf9da07af4851f383` |
| CT slot diagnostics | `a5979662178f4a26ed950c3a4b8bc89c997cbb277c7ba552f69a574db89d9518` |
| CT recovery | `24f7378538d762b7acb7c393adb7aa49d526f6411f153bfd18d0cde9e9bc5884` |

Save artifact SHA-256 references: legacy `old.save` 968 bytes
`907241eb57ef7b6ed30a60a50ec9b4fb04abd0bc4ae15b7995aea648a904ae2c`; migrated
`new.save` 994 bytes `f7c51b6aaa3a431a4813327aa7f75ce1c64111f2ff8bc404a890045119be33a4`;
CT `ct.save` 1721 bytes
`e72f9631000799a7698307da4a9858cc37ae1381eaee208319f2b264aaae3658`.

## 67. New M10 deterministic references

Synthetic fixture references enforced by `ct_m10_converter` (`VerifyReferences()`, 24):

| Label | SHA-256 |
|---|---|
| identification-supported | `3b090deb44cdf13e3bcc7a8b85bb18139226b3b1e463548c7ee3dbab692b5357` |
| identification-unsupported | `454539f0ccd1930461a0e860628804755a9453da72439e89121b8dd1579a695f` |
| decompression-supported | `df0d77e861255cc4bf83cda8dd9d8bc305a3945c582200893988c494ef8037e0` |
| synthetic-conversion-summary | `5a061a339b7760817f92ca06ae24507ae58ca8706dc824c2a2e5d002d50ac6df` |
| synthetic-provenance | `9e1e83b93d75ad3ac4d69f82a4cccaa0370d266199c9b8351c68e87db5f372cc` |
| synthetic-diagnostics | `c6ce3deeaa0eab229e2e2be774ba1904f92a371153614e699af6fb8b42e3dee9` |
| synthetic-coverage | `e0807c457d4a70c060adac60c8b784c4b616c9a48cda5a384259450a8f29fcbe` |
| unknown-construct-diagnostics | `bafb4cb5939f86d7cf68143586818ca70eae3f7c33017e2a32231b9cb5ed967a` |
| unresolved-text-diagnostics | `96a596ec63ee33e39dc8c49f4e992a2ef1b5cf3ca5815a987c1eb37ef53688e7` |
| malformed-layout-diagnostics | `e280e80432e59abb1d0d670e919a8bfa6aec119dc340b607bf36fd1f1a4fa44b` |
| chest-alias-diagnostics | `f46d6bdd0770e763e922d3d51ed2d4af902461f2779c1a1cecbfc249013fb0c4` |
| roundtrip-revision | `e7c0438f1ceef6207be9499ebef84a208bf86a8c1b7b54f9f7666fd1e58287d3` |
| edited-content-summary | `5a061a339b7760817f92ca06ae24507ae58ca8706dc824c2a2e5d002d50ac6df` |
| runtime-original-output | `8c4da655e2848fe626e9ec477aa115dd33fc5daca3f1cf34bdbcd344099c2122` |
| runtime-edited-output | `0ac8bfe4ec95c61805a7693bebc0b7660517fe5105129e104d2cc04e49fe019e` |
| persistence-load-output | `787c5f7db3d44fd8f5514c10edeef9674cb4f3f8b01a8466263d84bc841273d2` |
| refusal-invalid-provenance-range | `365b649fa87741f22c144de901c3427f1dfad18c3a83a20ac482efda4476bd4c` |
| refusal-missing-provenance | `dd5d26a501f46f8d73c62a916d587740375ea7bea3cedac836e1839eba257d75` |
| refusal-generated-source-range | `bdc5719ecd4bd590da8ece5fde351d4175ff2201b56aec7fea83b948980bfd00` |
| refusal-missing-resolution-reference | `b368c2df008f550194cc6742368b1e4df5f6b89c686e324b5bc8f23f74d2c174` |
| refusal-duplicate-native-package | `4d8f53274becfe5729f144572f6866c14cc4aa3e7f4061533c635f6347eb1aaf` |
| refusal-malformed-metadata | `830660a179d241da7181ee0762c04a58a651629cb69945d757c1d07200915ece` |
| refusal-invalid-coverage | `e726f53e743f7065c2a1a1bfeb6afd9a36dece34ea77fe21ff75eeb579d3a4bd` |
| resource-limit-refusals | `a1fab11c9f4e89898c4c5274f97925d6644f9fbc58d312a20116d8e9d92ef0b5` |

Actual local non-payload evidence: input identity hashes above; converter `0.1.0-m10`;
coverage file SHA-256
`7d24d3fae5e5ce38231319103c790a861aaa717f6a2928c9782392b4858bf1af`; diagnostics file
`c13d01ac69cfb88d055a82a07fa2dd3172a18eb05fc1838c7059c46d866fe603`; provenance file
`957305c442be7cd01fed9a9d7ec5d672ebc0a14918204e15316f0a1513b48777`; summary/tree hashes in
section 49; runtime output hash in section 44; converted save artifact
`95dff62521de5ab6c4ebdf8819c5f52ead27408942c4d2fa3ee61a98873f0c29`. Reproducibility
commands: CTest `ct_m10_converter`, `ct_m10_budget`, and the local
`verification/rom/verify_m10_actual_conversion.py` command in README. Ordinary tests need no
ROM; actual-ROM verification is separately authorized local verification.

## 68. Content-family conversion matrix

Legend: D=discovered, E=examined, S=supported, C=converted, R=refused, U=unsupported,
N=native records; all values are actual aggregate rows from `/tmp` output (not payload).
Dimensions are separate; unsupported/deferred rows remain visible.

| Source family | Source representation / evidence | Record identity | D | E | S | C | R | U | N | Native family / transformation | Identity / provenance / validation / editability / round-trip / runtime | Unknown constructs / limitations / M11 / F4 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| input_revision | Full image + header; R3/ROM header | SHA-256 identity | 1 | 1 | 1 | 1 | 0 | 0 | 0 | Revision metadata; identify/validate | Revision hash; none; identification round-trip; CLI/headless; F4 none | Other revisions/mappings refused; US only; M11 revision pin |
| field_places | 14-byte records at `0x360000`; R3 field tables | place index | 512 | 512 | 512 | 510 | 0 | 2 | 510 | `field.world` place/map; coarse passability | `places_NNN`; source record-level; native field validation; authored text; canonical round-trip; headless field_state | 2 unsupported invalid layout; coarse passability, no original collision/slopes; M11 field collision/actor semantics; F4 tiles/slopes/passability |
| field_layouts | Pointer table `0xF61E00`, compressed streams; R3 formats | layout index | 197 | 197 | 197 | 197 | 0 | 0 | 270 | Native map blocks; decompress + coarse grid | `layouts_NNN`; derived layout range; map validation; editable rows; canonical round-trip; headless movement | Coarse grid only, tiles/slopes not converted; M11 native visual/collision mapping; F4 tile/layer/resource relations |
| field_exits | Exit index/data tables; R3 field/event | place/record index | 814 | 814 | 814 | 150 | 0 | 664 | 150 | `field.world` connect; same-world single-cell | Connection record; derived exit range; connection validation; editable connect; round-trip; headless field | 664 unsupported exits; facing not converted; M11 world traversal/transitions; F4 exit semantics/facing |
| field_chests | Chest index/data tables; R3 objects | place/chest index | 249 | 249 | 244 | 79 | 165 | 5 | 79 | `field.world` object; position/persistent | `objects`/chest index; derived record; native object validation; editable object; round-trip; field_state | Aliased lists refused 165; 5 unsupported; rewards not mapped; M11 item/reward semantics; F4 chest contents/object behavior |
| dialogue_lists | 26 US table descriptors; R3 text formats | list index | 26 | 26 | 26 | 26 | 0 | 0 | 0 | Native text namespace grouping; list extraction | Text list token; grouping only; text package validation; editable text packages; canonical round-trip; headless text | US dialogue tables only; M11 menu/world/help text integration; F4 other lists/controls |
| dialogue_texts | Compressed/string text streams; R3 text | list/entry index | 4475 | 4475 | 1279 | 1279 | 0 | 3196 | 1279 | `presentation.text`; plain glyph/newline/common-word decode | `dialogue_listNN_entryNNNN`; source text range; text/font validation; editable default_text; canonical round-trip; headless presentation_text | Controls/pages/names refused 3196; plain subset only; M11 control tokens/names/pages; F4 glyph/control/localization semantics |
| field_event_scripts | Script pointer/entry tables; R3 field-event/dispatch | script/function offset | 489 | 489 | 24 | 24 | 0 | 465 | 64 | `script.definition` + Luau; showing subset | `field_NNN_OFFSET`; derived pointer/stream; Luau/content validation; editable `.luau`; round-trip; headless event consumption | Unsupported scripts 465; dialogue-presentation subset only; M11 full event behaviors; F4 opcodes/operands/control flow |
| field_event_entries | Entry slots/commands; R3 dispatch | entry slot/function | 122400 | 122400 | 80 | 80 | 744 | 121576 | 64 | `event.definition` binding; deduplicated showing functions | Same function ID suffix; derived trigger wrapper; event validation; editable trigger/source; round-trip; campaign event binding | 744 refused, 121576 unsupported; linear/showing only; M11 dynamic dispatch/wait/actors; F4 complete command semantics |
| enemy_records | 23-byte records at `0x0C4700`; R3/gameplay | enemy index | 256 | 256 | 256 | 256 | 0 | 0 | 1 | `battle.attribute` + modeled `battle.profile` | attribute IDs/profile; derived record; battle validation; editable profile/attributes; canonical round-trip; M8 battle infrastructure | Core attributes only; modeled profile not original formulas; M11 compatibility policy catalog; F4 battle formulas/decisions/rewards |
| enemy_loot | 7-byte reward table at `0x0C5E00`; R3 | enemy index | 256 | 256 | 0 | 0 | 0 | 256 | 0 | Refused; no native record | none; diagnostic + coverage only; n/a | Reward semantics deferred (1 aggregate refusal diagnostic); M11 reward layer; F4 loot/drop semantics |
| audio_songs | Song count/pointer table; R3 audio | song index | 83 | 83 | 83 | 83 | 0 | 0 | 83 | `presentation.audio` kind music `Metadata`; header metadata | `presentation.audio/song_NNN`; derived block range; audio metadata validation; editable kind/representation; round-trip; presentation validation (no playback) | Metadata only, no sequence/playback; M11/M12 audio integration; F4 R6-DEC-030 sequences/loops/samples |
| audio_effects | Effect set at `0xC74309`; R3 audio | effect index | 256 | 256 | 256 | 256 | 0 | 0 | 256 | `presentation.audio` kind sound_effect `Metadata`; block metadata | `presentation.audio/effect_NNN`; derived block range; audio validation; editable metadata; round-trip; presentation validation | Metadata only, no sample payload/playback; M11 audio cues; F4 samples/music driver |
| field_palettes | Palette table `0x3624C0` (210 bytes); R3 visuals | palette index | 88 | 88 | 88 | 88 | 0 | 0 | 88 | `presentation.visual` indexed layer metadata | `presentation.visual/palette_NNN`; derived palette range; visual validation; editable palette; canonical round-trip; presentation scene scaffold | Palette metadata only, no pixels/tiles; M11 visual fidelity; F4 tile/animation/scene composition |
| font_glyphs | Font/glyph mappings; R3 text/visual | coverage summary | 0 | 0 | 0 | 0 | 0 | 0 | 1 | Generated `presentation.font/us_dialogue` coverage metadata | `font` identity; derived research range; font validation; editable font definition; canonical round-trip; presentation text reference | No glyph bitmaps or per-glyph mapping extraction; M11 font rendering/mapping; F4 glyph bitmaps/encodings |
| items | Item/equipment tables; R3/requirements | none | 0 | 0 | 0 | 0 | 0 | 0 | 0 | Deferred | none; coverage limitation; n/a | Unsupported evidence/mapping; M11 item/equipment profile; F4 item semantics |
| techniques | Ability/technique data; R3/requirements | none | 0 | 0 | 0 | 0 | 0 | 0 | 0 | Deferred | none; coverage limitation; n/a | Unsupported evidence/mapping; M11 ability profile; F4 technique effects |
| battle_formations | Encounter/formation data; R3/requirements | none | 0 | 0 | 0 | 0 | 0 | 0 | 0 | Deferred | none; coverage limitation; n/a | Unsupported evidence/mapping; M11 encounter integration; F4 encounter/formation data |
| world_maps | World traversal data; R3/requirements | none | 0 | 0 | 0 | 0 | 0 | 0 | 0 | Deferred | none; coverage limitation; n/a | Unsupported evidence/mapping; M11 world traversal; F4 overworld representation |
| menu_text | Menu string tables; R3/requirements | none | 0 | 0 | 0 | 0 | 0 | 0 | 0 | Deferred | none; coverage limitation; n/a | Distinct family not silently flattened; M11 menus; F4 menu string/command boundaries |
| help_text | Help string tables; R3/requirements | none | 0 | 0 | 0 | 0 | 0 | 0 | 0 | Deferred | none; coverage limitation; n/a | Distinct family not silently flattened; M11 UI text; F4 help tables/glyphs |
| world_text | World map text; R3/requirements | none | 0 | 0 | 0 | 0 | 0 | 0 | 0 | Deferred | none; coverage limitation; n/a | Distinct family not silently flattened; M11 world text; F4 world text encoding |
| progression_data | Event/progression flags; R3/requirements | none | 0 | 0 | 0 | 0 | 0 | 0 | 0 | Deferred (generated campaign scaffold only) | generated scaffold IDs/provenance; coverage limitation; n/a | Original progression not extracted; M11 progression profile; F4 progression semantics |
| original_runtime_behavior | Upstream runtime behavior; requirements | none | 0 | 0 | 0 | 0 | 0 | 0 | 0 | Deferred / not modeled | none; coverage limitation; n/a | Runtime equivalence not established; M11 fidelity program; F4 original-runtime evidence |

Provenance granularity is record/component-level, not field-level; matrix entries are
modeled native semantics, not claims of original-runtime equivalence. Native output and
runtime evidence for supported subsets: synthetic round-trip/headless/persistence tests and
actual headless sandbox verification; actual canonical artifacts remain outside repository.

## 69. Provenance coverage matrix

Actual coverage rows have `provenanceCovered == nativeRecords == validated` for every
supported/partial row; deferred/refused rows have zero native records. Distinct native
definitions: 1,855; provenance records: 3,120.

| Coverage family | Native records | Provenance covered | Validated | Classification | Provenance origins observed |
|---|---:|---:|---:|---|---|
| input_revision | 0 | 0 | 0 | supported | revision metadata only |
| field_places | 510 | 510 | 510 | partial | source:`field_place` 510 |
| field_layouts | 270 | 270 | 270 | partial | derived:`field_layout` 270 |
| field_exits | 150 | 150 | 150 | partial | derived:`field_exit` 150 |
| field_chests | 79 | 79 | 79 | partial | derived:`field_chest` 79 |
| dialogue_lists | 0 | 0 | 0 | supported | grouping only |
| dialogue_texts | 1279 | 1279 | 1279 | partial | source:`dialogue_text` 1279 |
| field_event_scripts | 64 | 64 | 64 | partial | derived:`field_event_script` entries (script/event pair, 128 total) |
| field_event_entries | 64 | 64 | 64 | partial | same script/event provenance family |
| enemy_records | 1 | 1 | 1 | partial | derived:`enemy_record` 256 (attribute records) |
| enemy_loot | 0 | 0 | 0 | refused | none |
| audio_songs | 83 | 83 | 83 | partial | derived:`audio_song` 83 |
| audio_effects | 256 | 256 | 256 | partial | derived:`audio_effect` 256 |
| field_palettes | 88 | 88 | 88 | partial | derived:`field_palette` 88 |
| font_glyphs | 1 | 1 | 1 | partial | derived:`font_coverage` 1 |
| items | 0 | 0 | 0 | deferred | none |
| techniques | 0 | 0 | 0 | deferred | none |
| battle_formations | 0 | 0 | 0 | deferred | none |
| world_maps | 0 | 0 | 0 | deferred | none |
| menu_text | 0 | 0 | 0 | deferred | none |
| help_text | 0 | 0 | 0 | deferred | none |
| world_text | 0 | 0 | 0 | deferred | none |
| progression_data | 0 | 0 | 0 | deferred | generated scaffold provenance only (20 generated entries across campaign/presentation scaffolds) |
| original_runtime_behavior | 0 | 0 | 0 | deferred | none |

Exact provenance totals: source 1,789; derived 1,311; generated 20 (all generated entries
have no source byte range and `E3_authored_scaffold`/wrapper evidence as applicable).

## 70. Unknown-construct and refusal matrix

| Construct/input | Family | Classification / diagnostic | Refusal behavior |
|---|---|---|---|
| Unsupported script command | field_event_entries | `KnownUnsupportedConstruct`, `supported_dialogue_ops_only` | Function/script refused; no Luau emitted |
| Unresolved text list/index | field_event_entries | `UnresolvedReference`, `text_list_reference` / `text_entry_not_converted` | Function refused |
| Malformed layout compression/framing | field_layouts | `MalformedInput`, `layout_compression`/layout codes | Layout/place refused, no partial valid layout |
| Aliased chest list marker | field_chests | `KnownUnsupportedConstruct`, `chest_alias_refused` | Chest refused (actual: 165 refused, 5 unsupported) |
| Unsupported text controls/pages/names | dialogue_texts | `KnownUnsupportedConstruct`, `text_decode` | 3,196 texts refused (no replacement glyphs) |
| Enemy loot/reward semantics | enemy_loot | `KnownUnsupportedConstruct`, `reward_semantics_deferred` | 256 unsupported records; 1 aggregate diagnostic |
| Event resource limit | field_event_entries | `ResourceExhausted`, `script_instruction_limit`/analysis limit | Function refused; 37 resource diagnostics actual |
| Event script analysis unsupported/unresolved | field_event_entries | `KnownUnsupportedConstruct`/`UnresolvedReference` | 528 unsupported + 299 unresolved diagnostics actual; dependent output refused |
| Unsupported exits/global constraints | field_exits | `KnownUnsupportedConstruct`/`MissingNativeCapability` | 664 unsupported records; diagnostics record refused/non-refused as recorded |
| Other revision / copier header / invalid header / truncated image | input_revision | revision statuses and `conversion.revision_unsupported`/identification errors | No extraction/output published |
| Invalid provenance range / missing provenance / generated source range | metadata validation | validation refusal codes (`conversion.provenance_range`, etc.) | Content root rejected |
| Missing resolved reference / duplicate native package / malformed metadata / invalid coverage | native/artifact validation | structured validation failures | Content root rejected |
| Path traversal, symlink, repository destination, ROM-directory containment, existing output, output collision, stale stage | publication | validation/refusal codes | No published output; staging cleaned where applicable |
| Resource exhaustion (input/pointer/text/script/package/provenance/diagnostic/output/generated source limits) | all | `ResourceExhausted` codes | Conversion/validation refused without partial publication |

Synthetic unknown/refusal deterministic diagnostics hashes are in section 67; actual
diagnostic aggregate counts sum to 4,233 and are non-payload.

## 71. Native round-trip and editability matrix

| Family | Native validation/ingestion | Canonical package round-trip | Author editing demonstration | Runtime consumption evidence |
|---|---|---|---|---|
| field.world maps/places/actors/chests | `FieldWorldDefinition` validation and resolve | Package parse/serialize equality and semantic fingerprint | Synthetic map row edited (`#` block) changes resolved content and movement | Synthetic headless original/edited outputs; actual headless field_state |
| presentation.text | Text/font/reference validation | Canonical reparse equality; LF default_text typed check | Synthetic `default_text` edited to `Edited\nText` | Synthetic headless original/edited outputs; actual headless presentation_text |
| presentation.visual | Layer/palette metadata validation | Canonical package equality | Editable palette/layer definitions in package (synthetic fixture) | Synthetic presentation conversion/validation; actual presentation scaffold validation |
| presentation.audio | Audio metadata validation | Canonical package equality; `Metadata` round-trip | Editable kind/representation metadata | Presentation content validation/scene scaffold; no audio playback claim |
| presentation.font | Font coverage validation | Canonical package equality | Editable font definition metadata | Text font reference validation |
| battle.profile/attributes/actions | Typed battle definition validation | Canonical package equality | Editable modeled profile/attributes/rules source | M8 battle infrastructure and synthetic content resolution |
| script/event definitions + Luau | Script/event content validation and Luau ingestion | Canonical package equality; external source editability | Editable generated `.luau`/trigger package | Synthetic event script conversion/headless; actual deterministic conversion/validation |

## 72. Runtime dependency and ROM-absence evidence

- Source/CMake boundaries: converter links only content/IO/core; runtime/headless/persistence
  do not include/link converter; boundary CTest passes.
- Link inspection: `otool -L` on headless and persistence found no converter library.
- OS access control: macOS `sandbox-exec` denied read of the authorized ROM for `/bin/cat`
  (`Operation not permitted`, exit 1); fresh sandboxed headless using generated native content
  only exited 0 with byte-identical output to plain execution (hash in section 44).
- Converter processes terminated before fresh headless process; upstream corpus not required;
  converter libraries required by neither runtime nor content artifacts.
- Persistence create/load used generated content root only and reported
  `directly_compatible`/`active`.
- Scope caveat: this is host-specific OS-level verification on macOS; other platforms were
  not certified.

## 73. Original-content repository exclusion evidence

Before each commit staged file lists and diffs were inspected: all added files are C++/CMake
source, synthetic test fixtures/builders, documentation, Python verification tooling or
boundary checks; no binary ROM/graphics/fonts/audio/dialogue/maps/scripts/packages/previews
were staged. Synthetic fixtures contain only independently authored bytes/strings. Actual
conversion output was kept under `/tmp` or fresh temp directories outside the repository;
the verification script emits only non-payload aggregate JSON to stdout. No `.gitignore`
reliance was used for protection; `git status --short` was clean after completion commit and
`git diff --check` found no whitespace defects.

## 74. M11 integration prerequisites

M11 needs: complete Chrono Trigger compatibility policy catalog and business rules model;
full field/world collision/traversal, actor/object behavior and world map semantics; full
event command/operand/control-flow/dispatch/wait/actor-scoped execution mapping; full text
control/page/name/localization conversion and menu/help/world text; tile/pixel/font/animation/
scene composition and final target representation decisions; battle formulas, enemy
decisions, formations, items, techniques, statuses, rewards, progression and encounter
integration; audio sequence/sample/loop/cue fidelity and playback representation; an
integrated CT profile vertical narrative/gameplay slice with labeled evidence; and use of
M10 generated native packages without ROM dependence.

## 75. Remaining F4 evidence obligations

Remaining F4 obligations include `R6-DEC-018` and `R6-DEC-022`–`R6-DEC-030` scope: full
field/world passability/slope/tile semantics; complete event instruction/operand/control-flow
and actor-scoped behavior; text control/glyph/localization semantics; visual/tile/palette/
animation/scene fidelity; battle attribute/formula/decision/reward/progression semantics;
audio sequence/sample/loop/driver semantics and `R6-DEC-030`; original timing/observable
runtime behavior; and any Japanese-version boundary claims (still unaddressed/unauthorized).
These remain evidence obligations, not M10 failures concealed by defaults.

## 76. Known limitations

M10 supports one authorized US revision, partial field/world coarse grids and connections,
79/249 chests without rewards, 1,279/4,475 plain texts, 24 supported showing-only scripts
deduplicated to 64 native functions, 256 enemy attribute records under a modeled profile,
metadata-only audio/palette/font coverage, generated campaign/presentation/battle/script
scaffolding, and no items/techniques/formations/world maps/menu/help/world text/progression
or runtime-equivalence proof. Conversion `Fail`/validation errors, diagnostic aggregation,
publication has no fsync/crash recovery, and all results are Apple Silicon macOS Debug/
Release/ASan+UBSan/pinned plus local actual verification. No complete Chrono Trigger
conversion, final production asset/audio format, rendering/audio backend, M12 editor, or
M11 fidelity claim is made.

## 77. Remaining deferred decisions

`R6-DEC-017` is resolved M10-locally (not permanently frozen). `R6-DEC-018` and
`R6-DEC-022`–`R6-DEC-030` remain deferred to later authorized work; M10 does not resolve the
M11 CT compatibility policy catalog, final audio/music representation (including
`R6-DEC-030`), final production save/asset formats, final rendering/audio backend, editor
UI or complete original-runtime equivalence. M11–M13 and R7 remain unauthorized.

## 78. Local commit sequence and clean working-tree status

1. `b2afa21` — Add native LF text and audio metadata content support.
2. `cdcd160` — Record M9 formal owner acceptance and M10 authorization.
3. `9e3fa69` — Implement offline converter and synthetic conversion verification (converter
   library/tool, CMake/boundary integration, synthetic fixtures/tests, calibration tool).
4. `a646352` — Add non-payload authorized actual-ROM verification script.
5. Final documentation commit = local `HEAD` containing this report, adding
   `M10-deferred-decisions.md`, M10 completion report and README updates.

No push, force-push, amend or history rewrite was performed. After the final commit the working
tree is clean; generated actual-ROM artifacts remain outside the repository.

## 79. M10 acceptance readiness assessment

M10 is ready for owner acceptance review against its authorized scope: R6-DEC-017 has a
concrete documented resolution; the authorized US ROM is correctly identified and malformed/
unsupported inputs are refused; bounded extraction produces validated native semantic content
with stable identities and provenance; unsupported constructs produce explicit diagnostics and
coverage accounting; native content is editable and round-trips through existing authoring
validation; converted content is consumed by fresh runtime/headless processes under
OS-level ROM-read denial without converter linkage; independently authored campaigns and
existing M2–M9 references remain intact; conversion is deterministic and resource-bounded;
original content remains outside the repository; and all applicable builds, sanitizers, pinned
offline, formatting, Doxygen, naming, boundary, DRY-review, research, ROM synthetic, M8/M9,
M10 and actual local verification gates passed. Formal M10 acceptance and any authorization
of M11–M13/R7 remain owner decisions; no complete Chrono Trigger conversion or original-runtime
equivalence is claimed.

This assessment was conditional on the targeted converter correction and closure verification
recorded in [M10-converter-closure.md](M10-converter-closure.md), which resolved the owner's
three findings and re-ran the full gate. Historical pre-correction actual-ROM counts and hashes
above remain comparison baselines only.

## 80. Targeted correction cross-reference index

The owner-authorized targeted correction at starting revision
`232fccc909f178a0f92900199231f139eb44154a` supersedes the following historical descriptions
without rewriting the original completion evidence:

- Sections 17, 19 and 25: layout structural validation now enforces the recovered exact
  decoded cell contract and refuses truncated, incomplete, overlong, malformed or trailing
  layout data; see closure sections 5–11. The historical five-layout padding behavior is
  recorded as upstream converter convenience, not source-format authorization.
- Section 38: the historical synthetic editing demonstration is retained as regression
  evidence, but actual ROM-derived native content editing and repeated ROM- and
  converter-denied startup are now verified in closure sections 20–28.
- Sections 42 and 43: publication now returns structured dispositions, recovery paths,
  cleanup state and retry safety, with explicit CLI output and exit statuses; see closure
  sections 12–19.
- Sections 44 and 72: runtime ROM-absence evidence is extended with converter-execution
  denial, corpus denial, repeated launches, package immutability and sandboxed save/load
  for original and edited content; see closure sections 25–28.
- Sections 53, 67, 68, 69 and 70: actual-ROM counts, hashes, coverage/provenance rows and
  the five changed provisional M10 reference hashes are superseded by closure sections 11,
  35 and 36. The pre-correction baseline remains 46 files, 4,160,303 bytes, 1,855
  definitions, 3,120 provenance records and 4,233 diagnostics; the corrected result is 46
  files, 4,140,810 bytes, 1,855 definitions, 3,098 provenance records and 4,238
  diagnostics with five layouts and nine dependent places refused.
- Sections 57, 58, 59, 60, 61, 62, 63 and 64: DRY review, naming, boundaries, build/test
  counts, sanitizer coverage, pinned offline verification, documentation/format and
  research/ROM results are refreshed in closure sections 30–33.
- Sections 73, 76, 78 and 79: original-content exclusion and remaining limitations are
  restated with the correction history and clean-tree evidence in closure sections 29, 37,
  38 and 39.

M9 acceptance and all M2–M9 references remain unchanged. M11–M13 and R7 remain
unauthorized, and M10 formal acceptance remains an owner decision.
