# M10 Converter Closure Report

**Status:** Targeted M10 converter correction and closure verification complete. M10 formal
acceptance remains an owner decision. M11–M13 and R7 remain unauthorized. Historical M1–M9
acceptance records remain unchanged.

## 1. Starting and final revisions

- Starting revision: `232fccc909f178a0f92900199231f139eb44154a` (working tree clean).
- Correction commit 1: `542a3d2970676b219813b71ae7b3b4864b7acdee` — field-layout structural
  validation and regression coverage.
- Correction commit 2: `01a328257622bf125f4a5694b0aa63366763faeb` — structured converter
  publication and recovery reporting.
- Correction commit 3: `ed24249ef55d28a22634a69551438894b4cc3da4` — actual converted-content
  editing and repeated-startup verification.
- Final revision: the local documentation commit containing this report (commit 4, `HEAD`
  after AGENTS.md, active contract, deferred-decision, README and closure documentation
  updates). Nothing was pushed, force-pushed, amended or rewritten.

## 2. Authorized correction scope

The owner authorized three narrowly scoped closures without reopening M10 architecture or
expanding supported content families: Finding A (field-layout structural validation), Finding B
(explicit converter publication/recovery outcome reporting) and Finding C (actual ROM-derived
native-content editing and repeated ROM-free startup verification). The correction also
permanently records the one-time offline conversion contract in `AGENTS.md`, updates active
contracts/documentation, runs the complete verification gate, preserves all accepted M2–M9
references, justifies changed provisional M10 references and keeps original-derived artifacts
outside the repository. No full collision fidelity expansion, automatic reconversion, M11–M13
work or R7 work was performed.

## 3. Permanent one-time conversion contract

ROM conversion is an explicitly invoked offline content-production operation, not ordinary
engine startup or gameplay. Converted packages are persistent, independently editable native
content usable across process launches and system restarts; they are not disposable runtime
caches. After conversion, the runtime, headless consumer and persistence require neither the
original ROM, the converter executable/libraries nor the upstream research corpus. Ordinary
startup and campaign selection never trigger conversion, runtime extraction, lazy extraction,
ROM discovery, ROM-backed providers or converter-version-triggered reconversion. Native content
modifications survive ordinary launches, and reconversion requires explicit invocation,
destination and replacement authorization and must not silently overwrite author changes.
Original-derived and authored content use the same runtime content infrastructure; original
hardware representations remain converter-local unless independently justified. Future
milestones must preserve and verify these boundaries.

## 4. AGENTS.md amendment

`AGENTS.md` now has a permanent **One-time offline ROM conversion contract** section after
architectural dependency boundaries. It establishes explicit offline invocation, persistent
native output, ROM/converter/corpus-free loading, no startup conversion, surviving edits,
no silent overwrite, unified content infrastructure, converter-local hardware representations
and future-milestone preservation/verification. It cross-references this closure report,
[M10-offline-rom-conversion.md](M10-offline-rom-conversion.md) and
[M10-deferred-decisions.md](M10-deferred-decisions.md) without duplicating the converter
specification.

## 5. Finding A source-level investigation

Pre-correction `DecodeLayout` in `tools/converter/extract.cpp` clipped a run to remaining cells
with `std::min<std::size_t>(run, tileCount - properties.size())` and padded short streams with
`properties.resize(tileCount, closed)`, then set `out.valid = true`. Incomplete or overlong
ground streams therefore produced apparently valid native layouts. Tests covered malformed
compressed framing but not decoded layout structural validity. Recovery of the source-format
contract from `docs/research/packages/PKG-CFIELD.md` §2 and actual-stream analysis confirmed
that clipping/padding was upstream converter convenience, not source authorization.

## 6. Recovered layout-format contract

`PKG-CFIELD` §2 documents the six setting bytes (two-bit layer dimensions of 16/32/48/64 tiles,
layer-3 presence and flags), row-major layer-1/2/3 tile grids (`width * height` bytes per
present layer) and a ground-property stream of three bytes per layer-1 cell with run-length
encoding: the high bit of the first byte marks a run with a following count byte, and count
`0` means 256 cells. The documented five short layouts are padded by the upstream converter with
closed ground `(0,0,0)`; this is implementation convenience, not evidence that padding or
clipping is legal source data. The ground stream has no explicit terminator: its logical boundary
equals the decompressed layout block boundary after exactly `width * height` cells; trailing
bytes are unexpected. No zero-length run can be encoded (byte 0 means 256), and actual streams
contain no overlong runs or trailing data. Compressed-stream framing/termination remains handled
by `DecompressAt`. Analysis of the authorized US image found all 201 layout streams decompress;
196 decode to exact cell counts; five are short: indices 29 (243/256), 58 (496/512), 98
(2033/2048), 191 (3961/4096) and 193 (1006/1024). All five are referenced by nine places;
the count byte 0 occurs 74 times (maximum run 256).

## 7. Finding A reproduction results

A temporary pre-correction harness outside the repository linked the old converter library
against independently authored synthetic 16x16 fixtures:

| Fixture | Pre-correction result | Corrected result |
|---|---|---|
| Run 200 + run 100 (overlong) | `extract_ok=1 layout_valid=1 place0_valid=1 rows=16 diagnostics=4475` | extraction Ok, layout invalid, `layout_ground_overlong`, layout refused=1, dependent places unsupported, structured layout diagnostic present |
| Run 200 only (incomplete) | `extract_ok=1 layout_valid=1 place0_valid=1 rows=16 diagnostics=4475` | extraction Ok, layout invalid, `layout_ground_incomplete`, layout refused=1, dependent places unsupported |

The new regression fixtures preserve these pre-correction failure cases as refusal assertions.

## 8. Structural validation correction

`DecodeLayout` now requires a six-byte header, bounded encoded dimensions, checked layer and
cell-count arithmetic, complete non-truncated layer bytes, exactly `width * height` ground
cells, legal run counts (0 = 256), no run beyond remaining cells, no invalid encoding and no
trailing bytes. Failures return structured statuses; `ExtractField` records `field_layouts`
diagnostics naming `layout_NNN` with category, stage, refusal flag and limitation tokens
(`layout_header`, `layout_layers`, `layout_ground_incomplete`, `layout_ground_truncated`,
`layout_ground_overlong`, `layout_ground_trailing`, etc.), increments layout refusal accounting
and leaves dependent places invalid/unsupported. No partial valid layout or field world is
emitted. Error paths preserve existing bounded readers, resource limits and diagnostics;
shared checked-arithmetic and line-splitting helpers were reused through
`converter_internal.hpp/.cpp`. Defensive header/dimension/encoding branches remain for
malformation outside the bounded bit-field domain; the supported decompressor minimum decoded
part is 8 bytes, so sub-six-byte decoded headers are not reachable through production
compression, and two-bit dimensions are always in range.

## 9. Structural validity versus semantic approximation

Four categories remain distinct: (1) structurally valid layouts within supported coarse
passability; (2) structurally valid layouts containing ground triples outside the supported
subset, counted in `unsupportedGroundCells` and conservatively rendered `#`; (3) malformed or
incomplete layouts refused with structured diagnostics; (4) semantic families deferred or
unsupported by scope. Conservative coarse passability (`place.passable` is false only when no
supported passable cell remains) is never used to conceal malformed layout bytes. Full original
collision/traversal fidelity was not added.

## 10. Layout regression evidence

`ct_m10_converter` now covers exact decoded cell count, valid single-run layout with count byte
0 meaning 256, multi-run layout, maximum explicit run 255 plus literal, overlong run, incomplete
cell count, truncated ground triple, truncated run count, trailing data, short layer data,
maximum 64x64 encoded dimensions, checked helper compile-time boundaries, resource-limit
exhaustion (`conversion.decompressed_limit`), legal zero-count interpretation (no zero-length
run encoding), valid layout with one unsupported collision cell (valid, counted, `#` row cell,
place passable), and dependent-place refusal/coverage. Diagnostics and coverage rows are
asserted for each failure. All pass in Debug, Release, ASan+UBSan and fresh pinned offline
CTest.

## 11. Actual-ROM layout comparison

Corrected extraction of the verified US image changes only field-layout/dependent results:

| Measure | Pre-correction | Corrected |
|---|---:|---:|
| Layouts discovered/examined (used) | 197 | 197 |
| Layouts supported/converted | 197 | 192 |
| Layouts refused | 0 | 5 |
| Layouts unsupported | 0 | 0 |
| Layout native records/provenance/validated | 270 | 264 |
| Places discovered/examined | 512 | 512 |
| Places supported | 512 | 503 |
| Places converted | 510 | 501 |
| Places unsupported | 2 | 11 |
| Exits converted | 150 | 143 |
| Exits unsupported | 664 | 671 |
| Diagnostics | 4,233 | 4,238 |
| Files / bytes | 46 / 4,160,303 | 46 / 4,140,810 |

The five refused layouts emitted `layout_ground_incomplete` diagnostics with decoded counts
above; dependent places removed are `place_329`, `place_330`, `place_337`, `place_354`,
`place_356`, `place_378`, `place_386`, `place_389` and `place_447` (per-layout counts: 29→1,
58→3, 98→1, 191→2, 193→2). World packing boundaries shifted after removal: field world packages
005–008 changed, eight previously converted exits were removed and `place_412_exit_722`
(source place 412, target 418) became same-world because place 418 moved from old world 007
to world 006. Presentation `palette_069` changed from 512×512 to the 16×16 fallback because its
only places (329, 330, layout 193) were refused. All other artifacts and count rows are
unchanged; definitions remain 1,855, provenance records fall 3,120→3,098 (source origins
1,789→1,780; derived 1,311→1,298; generated 20 unchanged). Corrected metadata hashes:
summary `6981b3c01f0c3a29641c91ffbcc463426f555b12457cae65723cf70e49ac702c`; provenance
`16b94d0bbb31159a8022f761ab2e710863aedf7fe2a7f6334ebdd76bb3064453`; coverage
`ec826d32b0bac58dccbe4ef2ff1381ebe89b2c045cc5cdfd7758eeb67eac3e43`; diagnostics
`ba1f34fa19dfd11ea32a9065e63ec057c93d7dab9aa4c36b09aeb4ce1ae3bd4d`; tree
`6adc56f4efa4c4227c01cf88eec829c69ebd1eb534ca1b0641cfe20a5017e224`; converted save
`e2bbbbaf7d45aeb831da3d04a668c6d8ca73e3d9b221bf6a27bdc78fb01ffa92` (3,284 bytes);
repeated conversion produces byte-identical output.

## 12. Finding B source-level investigation

Pre-correction `ConvertROMToDirectory` moved an existing destination to a backup, renamed the
validated stage to the destination, attempted restoration on publication failure and ignored
restoration errors; backup cleanup errors were also ignored. There was no structured outcome
distinguishing refusal, pre-boundary failure, restored failure, unrestored failure, published
cleanup incomplete or clean publication, and no backup path reporting or retry guard. Existing
tests covered only basic replacement and stale-stage flow. M9 persistence publication was
reviewed for reusable structured-outcome, diagnostic and path-safety patterns; converter
directory ownership/recovery differs from save-slot generations/migrations and was kept
separate.

## 13. Structured converter publication contract

`converter.hpp` now defines `ConverterPublicationDisposition` (`RefusedBeforeStaging`,
`FailedBeforeDestinationModified`, `FailedPreviousRestored`, `FailedPreviousNotRestored`,
`PublishedCleanupIncomplete`, `Published`), stable lowercase `ToString` tokens,
`ConverterPublicationResult` (status, disposition, new artifact publication, previous
moved/restored/at-destination/recoverable flags, actual `recoverableBackupPath` and
`stagingPath`, cleanup completion, recovery recommendation, retry safety), `ConversionFault`,
`ConversionFaultInjector` (independent fault points that may be combined) and `ModifiedArtifact`.
`ConversionOutcome` carries `publication` and `modifiedArtifacts`; every conversion attempt
populates its publication result.

## 14. Exact publication boundary

The publication boundary is the successful rename of the validated staging directory
(`.ctconvert-stage-<pid>-<attempt>`) to the destination. Before crossing it: destination and
recovery safeguards, source identity, extraction, emission, metadata serialization, output
limits, staging writes and complete `ValidateNativeContentRoot` ingestion/resolution/provenance/
coverage/diagnostics/summary validation must succeed. Failures before the rename never report
the new artifact published. The converter does not perform file/directory synchronization and
makes no crash-durability claim.

## 15. Backup restoration behavior

For an existing destination with explicit `--replace`, the previous directory is moved to
`.ctconvert-backup-<pid>-<attempt>-<token>` (token = first 16 hex characters of SHA-256 of the
destination filename). If the stage-to-destination rename fails, restoration renames the backup
back to the destination; successful restoration reports `FailedPreviousRestored` with
`previousRestored=true`, `previousAtDestination=true`, `previousRecoverable=true` and no backup
path. Staging cleanup state is reported independently; cleanup failure preserves and reports the
staging path. After successful publication the backup is removed; cleanup failure reports
`PublishedCleanupIncomplete` with `newArtifactPublished=true` and the actual preserved backup
path, never claiming rollback.

## 16. Failed restoration and recoverability reporting

If restoration fails, the result is `FailedPreviousNotRestored`, `previousMoved=true`,
`previousRestored=false`, `previousAtDestination=false`, `previousRecoverable=true`,
`recoverableBackupPath` equal to the existing backup directory (verified to contain the exact
previous tree including an author note), `recoveryRecommended=true`, cleanup state accurate and
status diagnostic `conversion.restore_failed`. A later conversion targeting that destination is
refused before staging with `conversion.recovery_required`, reports the same backup path,
recommends recovery and preserves the backup; only after explicit manual recovery/removal may an
explicitly authorized replacement proceed. The only remaining valid previous artifact is never
deleted for cleanup.

## 17. Author-modification protection

An existing output directory is refused with `conversion.output_exists` unless explicit
replacement authorization is provided. Replacement authorization is never inferred from package
identity, ROM hash, converter version, provenance, conversion metadata or apparent freshness.
Refusals leave author-modified directories byte-identical. Matching-token recoverable backups
block retries; stale staging directories are ignored and never promoted; unrelated-destination
backups are preserved. Existing containment/symlink/repository/input-directory and safe-relative
path refusals remain enforced.

## 18. CLI integration

`convert` always prints `converted true|false` and the structured publication line
(`disposition`, `published`, `previous_moved`, `previous_restored`, `previous_at_destination`,
`previous_recoverable`, `cleanup_complete`, `staging_artifacts_remain`,
`recovery_recommended`, `retry_may_overwrite_recoverable`), prints `recovery_path`/
`staging_path` only when present and reports status errors/paths on stderr. Exit statuses:
`0` published with complete cleanup; `3` published cleanup incomplete; `4` failed with previous
restored; `5` failed after moving previous without restoration/recovery required; `1`
refused/failed before destination modification; `2` usage. `validate` prints `authorModified`,
`modifiedArtifacts N` and `modified <path> <originalHash> <currentHash|missing>`. Local
recovery paths are actionable output and never deterministic semantic reference output; no
original payloads are printed.

## 19. Publication fault-injection evidence

Focused tests use production `ConvertROMToDirectory` and isolated temporary directories with
independently authored synthetic content, asserting both returned state and actual filesystem
trees:

- Existing destination without replacement and with author modifications: refused before
  staging, previous preserved at destination/recoverable, cleanup complete, author note and tree
  unchanged.
- Invalid staged artifact (`InvalidStagedData`): failed before destination modified, previous
  preserved, staging cleaned, no backup/stage leftovers.
- Staging creation failure (`StagingCreate`): `conversion.staging_failed`, destination
  unchanged.
- Limit/validation failure before publication (`maxNativeDefinitionsTotal=1`): structured
  resource failure before publication, destination unchanged, cleanup complete.
- Backup rename failure (`BackupRename`): `conversion.backup_rename_failed`, destination
  preserved, previous not moved, staging cleaned.
- Publication rename failure (`PublishRename`): `FailedPreviousRestored`,
  `conversion.publish_failed`, exact previous tree restored, no backup/staging left.
- Restoration failure (`RestoreRename`): `FailedPreviousNotRestored`,
  `conversion.restore_failed`, exact previous tree at reported backup path, destination absent,
  retry refused `conversion.recovery_required`, manual restoration succeeds, later authorized
  replacement publishes clean tree.
- Cleanup failure after publication (`CleanupBackup`): `PublishedCleanupIncomplete`,
  `conversion.cleanup_failed`, new tree at destination, previous tree at reported backup path,
  cleanup incomplete, retry refused, replacement succeeds after acknowledged backup removal.
- Staging cleanup failure (`InvalidStagedData` + `CleanupStaging`): failure reports existing
  staging directory path, destination unchanged, recovery recommended; manual removal leaves no
  temporary artifacts.
- Explicitly authorized replacement: `Published`, new artifact published, backup removed,
  clean tree.
- Collision handling: stale stage ignored/not promoted; same-destination backup blocks retry;
  unrelated-destination backup preserved; regular-file and symlink destinations refused before
  staging; repository/input containment and traversal checks remain covered.
- Synchronization failure is not applicable because the converter performs no synchronization;
  no real power-loss durability is claimed.

## 20. Finding C investigation

The historical M10 completion report verified editing through the synthetic test and actual-ROM
verification checked conversion, validation, plain/sandboxed headless consumption and
persistence, but the actual-ROM driver did not edit converted content or test repeated launches
with converter execution denied. That was a real evidence gap for actual converted-content
editability. The synthetic editing test remains valuable regression coverage; the actual-ROM
verification script (`verification/rom/verify_m10_actual_conversion.py`) was extended instead of
expanding milestone scope.

## 21. Actual converted-content editing procedure

Using the authorized ROM (verified size 4,194,304; SHA-256
`06d1c2b06b716052c5596aaa0c2e5632a027fee1a9a28439e509f813c30829a9`; SHA-1
`de5822f4f2f7a55acb8926d4c0eaa63d5d989312`; CRC32 `2D206BF7`) and the release converter
`build/dev-release/bin/gorgon-ritcher-converter` (`0.1.0-m10`):

1. Verified input identity and converter identification.
2. Converted twice into isolated work directories outside the repository; publication
   disposition was `published` with 46 files, 4,140,810 bytes and byte-identical trees.
3. Validated native content/provenance/coverage/diagnostics and summary hashes; fresh
   validation reported `authorModified=false`, `modifiedArtifacts=0` and 24 coverage rows.
4. Recorded converter-produced artifact hashes from `conversion/summary.ctsummary` and matched
   every artifact against its recorded hash.
5. Recorded runtime executable hashes and confirmed the synchronous converter process
   terminated before editing/runtime activity.
6. Copied the converted root to a separate local editable copy inside the work directory.
7. Launched the unchanged headless runtime against the unmodified copy and recorded deterministic
   output (5,532 bytes, SHA-256
   `f01531b4e88cae65326458817731369a4ff2e7691fdac1fe3bba6ad29a333132`).
8. Edited the ordinary authored definition
   `ct.us.presentation.text_00:presentation.text/dialogue_list00_entry0000`'s `default_text` in
   `ct_us_presentation_text_00.ctpkg` to the synthetic marker `M10 closure edit`.
9. Confirmed only that native artifact changed: original converter hash
   `203e27356ea187107b631b81032da2741c6e52ea1c0f7f0c3f47bfa7a054209e` became
   `34a295983c492eb89a229ab66ba0313ccf7e1a24bce80ddb39fc1feef25b0c8e`; provenance and
   summary bytes were unchanged; all other 45 files matched the original tree.
10. Launched the same runtime executable against the edited copy (ordinary runtime content
    ingestion/resolution/validation exit 0), observed the intended marker change and a changed
    deterministic output (5,500 bytes, SHA-256
    `3e5df27e05ae0dc771ef90d06c6eb03c803e16e0906eec578c266dcb3d52aaa3`).
11. Verified the runtime executable hash was unchanged, the converter was not invoked after
    editing, the original converted tree and ROM were unchanged, and the edited copy remained
    usable under sandbox ROM/converter/corpus denial.

## 22. Observable native semantic change

The edited `default_text` marker appears in headless presentation/trace observation for
`dialogue_list00_entry0000`; unmodified output does not contain it. The output hash changed
from `f01531b4...` to `3e5df27e...` while campaign identity and field-state markers remained
present. No original dialogue payload is printed to logs or stored in the repository; only the
synthetic marker, hashes, lengths and non-payload metadata are recorded.

## 23. Provenance treatment after editing

`ValidateNativeContentRoot` now parses `ct-conversion-summary-v1` (header, revision/converter
matching provenance, safe unique artifact paths, 64-lowercase-hex hashes) and compares current
artifact hashes, reporting mismatches/missing files as `modifiedArtifacts` while still
validating ordinary author-edited content. Malformed/missing/unsafe summaries fail validation
with structured codes. Provenance `origin="source"` records the converter-time mapping to a
source record; it is not a claim that the edited value equals its ROM source or original
converter value. The original converter value remains recorded in the summary hash; current
edited bytes and hash are reported separately. Authors do not edit the ROM, rerun conversion,
change provenance or use a privileged path. Synthetic tests verify CLI validate reports
`authorModified true`/`modifiedArtifacts 2` with original/current hashes after text and map
edits; the actual-ROM script verifies summary/provenance immutability and mismatched hashes
directly without calling the converter after editing. Summary/provenance are not
cryptographically authenticated; no complete authoring-history system or editor is introduced.

## 24. Runtime executable hash comparison

Release runtime hashes observed before and after editing, repeated launches and persistence:
converter `4681b59dab334822e6d0090fa0e73b38b7e0cd6892da49dc120978df5e450d0c`; headless
`62cab9fc4a231f67c21de53ec1d928c4109dc053c3e716c4c1f96ef6cf17f57b`; persistence
`c52aa9833f84a5ff7b30c6cabbc0dc83ae55e82115587089d0b1a7d982ddd71a`. They remained
unchanged after editing and all runtime/persistence activity. Converter SHA-256 was also
unchanged and the converter was not invoked after the edit; the script's sandbox profile denies
converter execution during runtime launches.

## 25. Repeated startup without conversion

Under macOS `sandbox-exec` with ROM read, research-corpus read and converter execution/file
read denied, the script launched three independent sandboxed headless processes on the
unmodified converted root and three on the edited copy. All exited 0 with no stderr and
byte-identical outputs to their respective plain runs; the original and edited tree digests,
file counts and byte sizes were unchanged after all launches and persistence activity; no
`.ctconvert-stage-*` or `.ctconvert-backup-*` artifacts were created; no converter process was
invoked. Author edits survived all subsequent launches.

## 26. ROM and converter access-denial evidence

The macOS sandbox profile was:
`(version 1)(allow default)(deny file-read* (literal ROM))(deny file-read* (subpath
<repo>/docs/research))(deny process-exec (literal converter))(deny file-read* (literal
converter))`. Probes confirmed: `/bin/cat ROM` exited 1 with `Operation not permitted`; corpus
file read exited 1 with `Operation not permitted`; converter execution probe exited nonzero with
`Operation not permitted`. Repeated sandboxed headless launches and sandboxed persistence
create/load succeeded using native content only. This evidence is host-specific Apple Silicon
macOS `sandbox-exec` verification; no broader OS-level isolation or cross-platform claim is
made.

## 27. Runtime dependency verification

`otool -L` on headless and persistence found no converter linkage. CMake configure assertions and
`ct_m1_boundary_checks` (passed in the 42-test CTest run) enforce converter include restrictions
and prohibit converter headers/linkage in runtime, headless or persistence targets; `CT::Converter`
links only `CT::Core`, `CT::Content` and `CT::ContentIO`. Converted packages contain only
native content and conversion metadata, with no ROM payloads, source addresses as runtime
references or converter library dependency.

## 28. Save/load independence evidence or limitations

Using the existing M9 persistence architecture, sandboxed (ROM, corpus and converter denied)
`persistence create` followed by `load` succeeded for both the unmodified converted root and
the edited copy: both exited 0 with `compatibility disposition=directly_compatible` and
`loaded lifecycle=active`. Save hashes were `e2bbbbaf7d45aeb831da3d04a668c6d8ca73e3d9b221bf6a27bdc78fb01ffa92`
(original) and `d16c08424d65c497bf5ce2944b03946dbbc9c7da22476022983191e58e85356e` (edited);
saves contain the native campaign identity, native `ct_us_*` package manifest, content revision
and profile, with no `source_offset`, conversion/provenance path or original ROM identifiers.
No active battle restoration, suspended coroutine restoration or original SRAM import was
added; scope remains the existing M9 semantic campaign persistence boundary.

## 29. Original-content repository exclusion

Actual converted packages, edited copies, runtime outputs and save artifacts were kept under
`/tmp/m10closure-work` and `/tmp/m10closure-release` outside the repository and are not
committed. Staged changes before each commit contained only converter source, synthetic
fixtures/regression tests, verification tooling, hashes/counts/structural diagnostics and
engineering documentation; no ROM bytes, original graphics/fonts/audio/dialogue/maps/scripts,
converted packages, IR payloads, build outputs, dependencies or temporary artifacts were
staged. `git diff --check` passed; final working-tree cleanliness is recorded in section 38.

## 30. Standing DRY review

`python3 verification/dry/duplication_review.py --limit 10000` reported 4,522 cross-file
token-window candidates (window 28) over first-party sources/tools/tests. Candidates involving
changed files were inspected semantically. The principal groups were: converter-local
`Fail(ErrorCategory, string, string)` wrapper matching existing module-local wrappers in
persistence/presentation (retained because converter cannot share private module helpers and
the wrapper preserves converter diagnostic formatting); test fixture layout-dimension bit
decoding matching `DecodeLayout` dimension formulas (intentional independent test fixture
computation, not a production decoder copy); synthetic ROM table constants in test support
matching converter tables (existing independent fixture data); protected helper
declaration/definition signature tokens; and ordinary `std::ofstream` boilerplate. New checked
arithmetic and line splitting helpers were consolidated in `converter_internal.hpp/.cpp`;
publication/summary/layout validation code has no unjustified duplicate implementation, and
converter directory publication was not copied from or merged with M9 save-slot machinery. No
repository-wide consolidation cycle was started.

## 31. Naming and architectural boundary verification

- `ct_naming_check` passed: first-party C++ identifiers conform; 403 declared type names and
  17 CMake namespaced target aliases inspected.
- `ct_naming_verifier_tests` ran 6 tests OK.
- `ct_format_check` passed: 132 first-party C++ files conform to `.clang-format` (clang-format
  23.1.8).
- `ct_m1_boundary_checks` passed in CTest, including converter/runtime include and link
  restrictions; no boundary allowlist was weakened.
- New public converter types/fields use PascalCase types/enumerators, PascalCase functions and
  lowerCamelCase data members; no `detail`/`Detail` namespaces or prohibited identifiers were
  introduced.

## 32. Complete regression results

All commands were run from the repository root on Apple Silicon macOS:

| Verification | Result |
|---|---|
| Debug build and `ctest --test-dir build/dev-debug --output-on-failure` | 42/42 passed (30.30 s final run) |
| Release build and `ctest --test-dir build/dev-release --output-on-failure` | 42/42 passed (9.38 s) |
| ASan+UBSan build and `ctest --test-dir build/dev-asan --output-on-failure` | 42/42 passed (67.62 s) |
| Fresh pinned offline Release configure/build/CTest (`build/m10-converter-closure-pinned-offline`, `CT_DEPENDENCY_MODE=PINNED`, `CT_ALLOW_DEPENDENCY_DOWNLOAD=OFF`) | 42/42 passed (14.25 s); SDL3 3.4.22, EnTT 4.0.0, Luau 0.751 cached verified pins |
| `ct_docs` Doxygen | completed with zero warnings/errors |
| `ct_format_check` | 132 files conform |
| `ct_naming_check` / `ct_naming_verifier_tests` | passed (403 types, 17 targets) / 6 tests OK |
| Architectural boundary checks | passed via CTest `ct_m1_boundary_checks` |
| DRY detector and semantic review | 4,522 candidates; changed-file groups reviewed; recorded in section 30 |
| Research validator / validator tests / ROM synthetic tests | 605 checks passed / 121 tests passed / 34 tests passed |
| M8 battle budget/capacity, M9 resource/lifecycle/fault/reference tests | included in 42/42 CTest pass |
| M10 converter synthetic/layout/publication tests (`ct_m10_converter`) | passed in all four configurations |
| M10 converter resource calibration (`ct_m10_budget`) | passed in all four configurations |
| Authorized actual-ROM verification (release binaries; script extended) | exit 0; deterministic conversion, editing, repeated sandboxed launches, save/load and probes passed |
| Native round-trip/provenance coverage/metadata validation | passed through synthetic and actual validation plus `ct_m10_converter` |
| Whitespace (`git diff --check`) and staged original-content inspection | passed before commits; final status clean |

## 33. Actual sanitizer coverage

`build/dev-asan` used `CT_ENABLE_SANITIZERS=ON` with
`-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all`; all 42 CTest
entries passed with no ASan/UBSan findings. Converter translation units (`rom.cpp`,
`provenance.cpp`, `converter_internal.cpp`, `extract.cpp`, `emit.cpp`, `publish.cpp`), converter
tool, `ct_m10_test_converter` and `ct_m10_budget` were compiled/linked with both sanitizers as
confirmed in `build/dev-asan/compile_commands.json`. Third-party dependencies (SDL3, EnTT, Luau)
are not instrumented by project sanitizer flags; `ct_m2_perf_check` allocation counting is
disabled when sanitizers are enabled; MSVC ASan-only configuration was not tested on this host
and no sanitizer suppression file exists.

## 34. All accepted M2–M9 reference comparisons

All nine accepted M2–M8 references were recomputed by CTest and remain unchanged:

| Reference | SHA-256 |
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

The complete accepted M9 reference set recorded at
`a2a36478091cc4247577e20f16cdf294a0471405` in `tests/m9_demo_check.cmake` was inventoried: 16
unique SHA-256 references (13 deterministic stdout references and 3 save-artifact references).
The file and all M2–M9 test/reference files are unchanged since `a2a3647` (diff empty), and
`ct_m9_persistence`, `ct_m9_budget`, `ct_m9_headless_reproducibility` passed:

- Stdout: legacy create `8a8891e4edea40be282202e7d692bbd48eb904c648db1f48cdab5c6d8776b14c`;
  migration `cf286ab8a2c73b8fd5fa7b15180cb993ec88e7b60f563787c15cfc844b98c4dc`;
  migrated inspect `eaad69662395a8cf11e5b6fb7fbac478e6fba8d8483d0f091d0fb8ea2feaa623`;
  migrated load `5bad8c61245eed7a0510c9af4828180a166b0838daab59d3a9a2ad6f586cf270`;
  legacy compatibility `1551089940aca9da751d8653ad7cde0b3db195b387ea2d0779d4a8a33556e2ef`;
  migrated continuation `ee7b68da72f37c7ca1f8e632bfd607720bbefc20b9d0657c27538e8b1dc3767e`;
  CT published create `5c9976d507c103ccdcfe2fe451da75bf6a90fd4da3dc21745b3bb516590aeb6e`;
  CT inspect `3a871305c99517bef803d882ef514a068ebe41f8c6919d32b93970b17f48d36e`;
  CT load `451c5e946177827610d7489da36695ad3a628776417236567bd4c527b44c7946`;
  CT compatibility `8018af5e4d777abf0b737b065a2527b9983813e03d47be4d3471d8cb49112b46`;
  CT continuation `e88537415c4431fc49050954b0277ab7b912f66290f23beaf9da07af4851f383`;
  CT slot diagnostics `a5979662178f4a26ed950c3a4b8bc89c997cbb277c7ba552f69a574db89d9518`;
  CT recovery `24f7378538d762b7acb7c393adb7aa49d526f6411f153bfd18d0cde9e9bc5884`.
- Saves: legacy `old.save` 968 bytes `907241eb57ef7b6ed30a60a50ec9b4fb04abd0bc4ae15b7995aea648a904ae2c`;
  migrated `new.save` 994 bytes `f7c51b6aaa3a431a4813327aa7f75ce1c64111f2ff8bc404a890045119be33a4`;
  CT `ct.save` 1721 bytes `e72f9631000799a7698307da4a9858cc37ae1381eaee208319f2b264aaae3658`.

## 35. M10 reference comparisons and justified changes

`ct_m10_converter` still enforces 24 references. Exactly five changed because the synthetic
fixture's literal stream now encodes exact decoded layout length (necessary for strict layout
validation); all values are fixed-width hex, so output sizes are unchanged:

| Label | Previous SHA-256 (size) | New SHA-256 (size) | Exact affected command | Changed behavior and reason |
|---|---|---|---|---|
| identification-supported | `3b090deb44cdf13e3bcc7a8b85bb18139226b3b1e463548c7ee3dbab692b5357` (74) | `3933ba7f29414677b1360850a05b37a50086f30c135a7fcf612afab48e5936f4` (74) | `build/dev-debug/bin/ct_m10_test_converter` (`TestIdentification`; CTest `ct_m10_converter`) | Synthetic image SHA-256 changed because exact-length literal fixture bytes differ; identity status/format unchanged |
| synthetic-conversion-summary | `5a061a339b7760817f92ca06ae24507ae58ca8706dc824c2a2e5d002d50ac6df` (2,113) | `9236c634b9e029f95bc7b220dd6fb10b3e177e93ecb02a9f4305d9c921a9b564` (2,113) | same executable, `TestSyntheticConversion` reading `conversion/summary.ctsummary` | Summary revision and artifact hashes change with fixture byte change; line structure unchanged |
| synthetic-provenance | `9e1e83b93d75ad3ac4d69f82a4cccaa0370d266199c9b8351c68e87db5f372cc` (396,973) | `b783a1eb0a03e1deb904251545b2489596ec853f847a511b0af041f2f00f3afe` (396,973) | same executable, `TestSyntheticConversion` reading `conversion/provenance.ctprov` | Provenance revision line changes with synthetic image SHA-256; records identical |
| synthetic-diagnostics | `c6ce3deeaa0eab229e2e2be774ba1904f92a371153614e699af6fb8b42e3dee9` (1,154,969) | `1937efaebf62df94cc46c7bdece9e61bcb0222f0d23d7853c6d0e2fc95181530` (1,154,969) | same executable, `TestSyntheticConversion` reading `conversion/diagnostics.ctdiag` | Diagnostic revision identity changes with fixture SHA-256; diagnostic records/count unchanged |
| edited-content-summary | `5a061a339b7760817f92ca06ae24507ae58ca8706dc824c2a2e5d002d50ac6df` (2,113) | `9236c634b9e029f95bc7b220dd6fb10b3e177e93ecb02a9f4305d9c921a9b564` (2,113) | same executable, `TestEditingRoundTripAndRuntime` reading edited copy `conversion/summary.ctsummary` | Summary copied from conversion changes only as above; author edit still does not rewrite summary |

The other 19 references (including coverage, refusal diagnostics, runtime original/edited
outputs, persistence output, refusal codes and resource-limit refusals) are unchanged and
verified by `VerifyReferences()`.

## 36. Actual-ROM conversion coverage changes

Baseline (pre-correction) versus corrected actual results: 46 files unchanged; bytes
4,160,303→4,140,810 (-19,493); native definitions 1,855 unchanged; provenance records
3,120→3,098 (-22: source 1,789→1,780, derived 1,311→1,298, generated 20 unchanged);
diagnostics 4,233→4,238 (+5 layout diagnostics); coverage rows 24 unchanged. Changed coverage
rows are only `field_layouts` (supported/converted 197→192, refused 0→5, native records/validated
270→264), `field_places` (supported 512→503, converted 510→501, unsupported 2→11, native
records/validated 510→501) and `field_exits` (converted 150→143, unsupported 664→671, native
records/validated 150→143). All other family rows (chests 79/249, texts 1,279/4,475, scripts
24/64, enemies 256, audio 83/256, palettes 88, font 1, deferred rows) are unchanged. Changed
metadata/artifact hashes and sizes:

| Artifact | Pre-correction hash (size) | Corrected hash (size) |
|---|---|---|
| summary | `2d16b2c16b66a5e62f8643eeb42b85c6dd8faa416b08abd1de80a117da1f87e4` (4,994) | `6981b3c01f0c3a29641c91ffbcc463426f555b12457cae65723cf70e49ac702c` (4,994) |
| provenance | `957305c442be7cd01fed9a9d7ec5d672ebc0a14918204e15316f0a1513b48777` (1,265,742) | `16b94d0bbb31159a8022f761ab2e710863aedf7fe2a7f6334ebdd76bb3064453` (1,257,579) |
| coverage | `7d24d3fae5e5ce38231319103c790a861aaa717f6a2928c9782392b4858bf1af` (6,059) | `ec826d32b0bac58dccbe4ef2ff1381ebe89b2c045cc5cdfd7758eeb67eac3e43` (6,060) |
| diagnostics | `c13d01ac69cfb88d055a82a07fa2dd3172a18eb05fc1838c7059c46d866fe603` (1,119,782) | `ba1f34fa19dfd11ea32a9065e63ec057c93d7dab9aa4c36b09aeb4ce1ae3bd4d` (1,121,087) |
| field_world_005 | `29cd319c2dda6bac4f7649cfd3a8566bf3c0ffc93318db822652d6d6659f5e3f` (62,337) | `e66afea51c99d95e9600e6fa69c40ce37ad68da42cbfa7605aa61acbc3ea841d` (64,846) |
| field_world_006 | `2d6ed5ce0a407f0721105113d0437bdd133e3590925ff678b3d50b13e5c4b703` (87,011) | `2ff886aeed05b37a0599309c64d0b501f22ebe4f1f59d125f744b7bf4f573cc3` (80,804) |
| field_world_007 | `51db6f1d601fc9101b4b549024a2fb4b6cd07bdc47e5bdd65bf35ca9a3c8a207` (58,067) | `508bd6ba5abc3ed4bb26e584840178c118621e3587ae02a97fa2ea197cf9111c` (60,653) |
| field_world_008 | `ced7d68801eb77b25d9c3d70450aa8091827760edfa85c184e8823cc99a934d9` (42,411) | `21ec42b443510716d71a8b3cce120e85f1bf374aa0e0e2b31aeb80abcc1ac478` (30,889) |
| presentation | `6c358beb8e757a13386ec1a9e74877464afb86bd458ab1f7558d663aa51cd19f` (149,678) | `c1271aada39d3cd7f9f923fdc44716521f05eaec57e5f490544bb1d8589d325c` (149,676) |

Tree hash changed from `ac5fcd60d18dc6c90b49beb1f03978eff4dff944d864fd85164f78e7939dc9ca` to
`6adc56f4efa4c4227c01cf88eec829c69ebd1eb534ca1b0641cfe20a5017e224`; converted save
hash changed from `95dff62521de5ab6c4ebdf8819c5f52ead27408942c4d2fa3ee61a98873f0c29` to
`e2bbbbaf7d45aeb831da3d04a668c6d8ca73e3d9b221bf6a27bdc78fb01ffa92` (3,284 bytes). The
world-package and presentation-package differences follow directly from the removed dependent
places and resulting world packing/palette fallback described in section 11; no unsupported
content expansion or validation weakening was used to preserve earlier counts.

## 37. Remaining limitations

The correction preserves M10 scope: five actual short layouts are refused as structurally
incomplete (reported, not padded); coarse passability remains a conservative subset and does not
model complete original collision/traversal; world packing/palette fallback shifts are accepted
consequences of refusing dependent places; publication provides validated rename outcomes and
fault-injected recovery reporting but no `fsync`/crash-durability guarantee; synchronization
fault injection is not applicable; access-denial evidence is macOS `sandbox-exec`-specific;
third-party dependencies are not sanitizer-instrumented; summary/provenance are not
cryptographically authenticated and no authoring-history/editor feature was added; actual edited
copy validation uses runtime ingestion/resolution rather than invoking the converter after the
edit (converter CLI validation reporting is covered synthetically); no full Chrono Trigger
conversion, final production formats, M11–M13 or R7 claims are made.

## 38. Local commit sequence and clean working-tree status

1. `542a3d2970676b219813b71ae7b3b4864b7acdee` — Enforce field layout structural validation.
2. `01a328257622bf125f4a5694b0aa63366763faeb` — Report structured converter publication and
   recovery outcomes.
3. `ed24249ef55d28a22634a69551438894b4cc3da4` — Verify actual converted-content editing and
   repeated startup.
4. Final documentation commit containing this report, AGENTS.md amendment, active/deferred
   contract updates, historical report cross-references and README updates.

No push, force-push, amend or history rewrite was performed. Staged diffs/name lists were
inspected before each commit; no original-derived content or build/temp artifacts were
committed. After the final commit the working tree is clean and generated artifacts remain
outside the repository.

## 39. M10 formal acceptance readiness assessment

All three findings are resolved against production source with executable evidence: malformed
layout structures are refused with conservative approximation explicitly separated; converter
publication reports exact recovery/restoration/cleanup state and preserves/reports recoverable
backups while blocking unsafe retries; actual ROM-derived native content is edited, observed
through the unchanged runtime without reconversion, and consumed across repeated ROM-, corpus-
and converter-denied launches including sandboxed save/load. The permanent one-time offline
conversion contract is in `AGENTS.md`, original content remains outside the repository, all
accepted M2–M9 references are unchanged, changed provisional M10 references are individually
justified, and the complete verification gate passed with no sanitizer findings. M10 is ready
for formal owner acceptance review; formal acceptance remains an owner decision and M11–M13/R7
remain unauthorized.
