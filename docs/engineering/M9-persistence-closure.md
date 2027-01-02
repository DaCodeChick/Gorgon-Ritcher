# M9 targeted persistence correction and closure verification

This report records the owner-authorized corrections for inactive package-state version
provenance and explicit publication outcomes. It supplements
`docs/engineering/M9-semantic-persistence.md` and does not replace the historical M9
completion report or declare formal acceptance.

## 1. Starting and final revisions

- Starting revision: `f4ce7b709bb40c7d2b7ed03ab8649ad0894ffad3`.
- Implementation commit: `4fe0e68b89ae8393a70ffb2f5bdb51fc699fe4d7`.
- Documentation and M9 reference commit: local `HEAD` containing this report.

Both corrections share production types and one regression file
(`tests/test_m9_persistence.cpp`), so their implementation and tests are one coherent
local commit. The M9 reference updates and documentation are a second local commit.
Nothing was pushed, amended or rewritten.

## 2. Authorized correction scope

The work is limited to:

1. Preserving the historical owner package version of inactive namespaced state
   (Finding A).
2. Reporting publication outcomes explicitly across the storage commit boundary
   (Finding B).
3. Focused lifecycle and storage fault-injection regression tests.
4. Corresponding active M9 contract, API, README and reference updates.

M9's accepted architecture, M1–M8 behavior, frozen R6 requirements and accepted ADRs
were not reopened. M9 formal acceptance remains pending, and M10–M13 and R7 remain
unauthorized.

## 3. Finding A source-level investigation

Before correction, `NamespaceSection` stored the namespace, owner package identity,
schema version, lifecycle state and fields, but no owner package version. The canonical
`namespace` line therefore had no durable place for the historical version.

`SaveEnvelope::packages` records currently selected packages. `CaptureCampaignSave()`
builds those records from selected content and `PrepareSaveForLoad()` rebuilds them from
currently resolved packages. After package A was removed and the loaded state was
published again, its envelope record was absent. Replacement evaluation read the saved
owner version from the envelope package record, so the retained section had lost the
version required to match an explicit replacement declaration.

The defect reproduced in source: removing package A, retaining its inactive section,
re-saving without A and reloading left no section-scoped historical version. A separate
pre-correction executable run was not archived; the new end-to-end regression asserts
the behavior that the old representation could not preserve.

## 4. Finding A reproduction results

`TestRetainedPackageVersionProvenance` now exercises the complete sequence through actual
serialization, parsing, compatibility evaluation, migration, storage publication and
fresh-session restoration:

1. Install package A at `1.0.0` and create meaningful state in A's namespace.
2. Publish a campaign save.
3. Remove A from selected content and load with A absent.
4. Confirm the section remains inactive and retains its fields.
5. Save again without A, release the session and parse the published file.
6. Confirm the section still carries owner package A and version `1.0.0`.
7. Install package B with an exact replacement declaration for A `1.0.0` and the
   namespace, then migrate into B's destination namespace.
8. Confirm destination namespace, owner, package version, schema version, active state
   and migrated field values.
9. Publish and reload in a fresh session and confirm the active transferred state.

The regression passes after correction. Repeated absent save/load cycles preserve the
same provenance.

## 5. Retained ownership provenance design

`NamespaceSection` now has
`std::optional<Content::PackageVersion> ownerPackageVersion`. This is the historical
package version associated with that retained section, separate from:

- selected package version in `SaveEnvelope::packages`;
- namespaced state `schemaVersion`;
- profile version;
- save envelope version.

The canonical namespace line is now:

`namespace "ns" "owner" <schema> "state" "version"`

The final quoted version is omitted only when historical provenance is unrecoverable.
`SaveEnvelope::packages` remains selected-only and was not redefined as a mixture of
selected and historical records.

Active section creation records the current owner package version. Successful direct
compatibility or migration updates the section to the destination package version.
Inactive sections keep their source version while absent, including across repeated
saves, loads, compatible or incompatible reinstallations and failed replacements. A
failed migration leaves the source section, fields and provenance unchanged.

## 6. Serialization compatibility implications

The adjustment is the minimal provisional `ct-save-v1` representation change authorized
by the owner; it does not select a final production save format. The parser accepts both
six-token canonical lines and legacy five-token lines:

- Six-token lines parse and validate the explicit package version.
- A legacy five-token line recovers the version only when a matching selected envelope
  package record exists during parsing.
- If no matching record exists, `ownerPackageVersion` stays absent. No version is
  inferred from installed content, schema version, filename, display name or a default.

The canonical encoder emits the explicit token for new and re-saved sections. The
integrity hash covers the complete canonical body including this token. Existing
documents remain readable, and ambiguity is handled explicitly rather than invented.

## 7. Historical provenance validation

Persisted provenance is treated as untrusted input:

- An invalid supplied version fails with `save.invalid_section_provenance`.
- An active section whose explicit version conflicts with its selected envelope package
  record fails with `save.inconsistent_section_provenance`.
- A legacy missing-provenance section that needs replacement triggers
  `save.missing_package_provenance`. The inactive section is retained and replacement is
  not authorized.

This non-cryptographic integrity check detects corruption or editing; it is not proof of
trusted historical ownership.

## 8. Removal and repeated-save lifecycle verification

`TestRetainedPackageVersionProvenance` covers removal followed by one and multiple
save/load cycles with the original package absent. It verifies the inactive lifecycle,
unchanged field values and retained owner package and version after destroying the
runtime session and re-reading the published file. It also verifies active state
survives new saves and reloads normally.

## 9. Reinstallation verification

The same regression verifies:

- Compatible reinstallation activates the retained section against the declared schema.
- Incompatible reinstallation keeps the state inactive and preserves its fields and
  original provenance.
- Multiple retained namespaces with distinct historical package versions retain each
  version independently.
- Slot and campaign isolation remain intact across these transitions.

## 10. Replacement authorization verification

Replacement tests confirm exact package-version matching, source namespace ownership,
destination namespace ownership, explicit replacement declarations, deterministic chain
resolution, source and destination schema checks, cross-namespace authorization,
duplicate and ambiguous replacement rejection, and preservation of source state on
failure. Incorrect-version attempts, missing migration chains, ambiguous declarations
and legacy input without recoverable provenance remain refused or retained inactive.
Retained provenance never activates an absent package or grants runtime capabilities.

## 11. Migration failure preservation

Failed migration cases assert that source namespace, owner, package version, schema
version, inactive state and field values stay untouched. This includes failed conversion
or schema validation and replacement attempts where exact authorization is missing.
Successful migration updates ownership provenance to the destination package version.

## 12. Finding B source-level investigation

Before correction, `SaveToSlot()` renamed the validated staging file to `current.save`
and only then synchronized the slot directory. It assigned the output generation only
after synchronization succeeded and returned a generic error on synchronization failure.
A caller could therefore receive an error even though the new generation was already
visible as the active save, with no machine-readable way to know whether the commit
boundary had been crossed or whether a retry would publish another generation.

## 13. Structured publication result contract

`PublicationResult` carries:

- `Core::Status status` with the existing structured diagnostic when not ok;
- `PublicationDisposition disposition`;
- `boundaryCrossed`;
- actual committed `generation` (zero only when not committed);
- `PublicationSyncOutcome synchronization`;
- `previousRecoverable`;
- `recoveryRecommended`;
- `retryMayPublishAnotherGeneration`.

`PublicationDisposition` has `NotCommitted`,
`CommittedSynchronizationFailed`, `CommittedSynchronizationUnsupported` and
`CommittedSynchronized`. `PublicationSyncOutcome` has `NotAttempted`, `Complete`,
`Unsupported` and `Failed`. Canonical `ToString` overloads support diagnostics and
headless output. `RecoveryReport` now includes `PublicationResult publication`.

Successful synchronization is reported as completed applicable synchronization, not as
a universal guarantee against power loss.

## 14. Exact publication commit boundary

The commit boundary is the successful atomic rename of the validated staging file to
`current.save`. Rotation of an existing valid `current.save` to `previous.save` occurs
before that rename. All failures before the staging-to-current rename return
`NotCommitted`; successful publication sets `boundaryCrossed` and the actual new
generation regardless of later synchronization outcomes.

## 15. Pre-commit failure behavior

Staging creation failure, partial write, write failure, staged-file synchronization
failure, invalid staged data, backup rename failure, publication rename failure and
failed rollback report `NotCommitted`, `boundaryCrossed=false`, generation zero and
synchronization `NotAttempted`. Expected previous-save recoverability is reported in
`previousRecoverable`; a failed rollback sets `recoveryRecommended=true` and preserves
the backup when possible. Diagnostics keep existing stable codes such as
`save.publish_failed`. Retrying a not-committed operation cannot duplicate the new
generation because none was published.

No automatic rollback is attempted solely to normalize a post-commit failure.

## 16. Post-commit synchronization failure behavior

After successful publication, a directory synchronization failure returns
`CommittedSynchronizationFailed`, `boundaryCrossed=true`, the actual published
generation, synchronization `Failed`, status diagnostic `save.directory_sync_failed`,
`recoveryRecommended=true` and `retryMayPublishAnotherGeneration=true`. The previous
generation remains reported recoverable when it remains active or available as a backup.
The API and headless output never imply that the old generation is still current or that
rollback occurred when it did not.

## 17. Successful publication behavior

Successful publication with completed synchronization returns
`CommittedSynchronized`, `boundaryCrossed=true`, the published generation,
synchronization `Complete` and `retryMayPublishAnotherGeneration=true`. When directory
synchronization is unsupported, the publication still succeeds with status ok and
reports `CommittedSynchronizationUnsupported` with synchronization `Unsupported`.

## 18. Recovery publication behavior

Recovery promotion of a validated `previous.save` now reports its own structured
publication result. A promoted save followed by directory synchronization failure
reports the committed disposition, actual generation, failed synchronization, diagnostic
and recovery recommendation; repeated recovery is tested, and the promoted artifact is
not treated as a pre-commit failure. Unsupported directory synchronization during
recovery is reported explicitly. Recovery publication does not claim that retrying
publishes another generation. Idle recovery reports `NotCommitted` with generation zero
and synchronization `NotAttempted`, as shown in the pinned recover output.

## 19. Caller and headless integration

`SaveToSlot()` and `SaveCampaignToSlot()` return `PublicationResult` directly; callers no
longer receive an ambiguous status plus out-parameter generation. Migration and recovery
paths propagate the structured result. `SaveCampaignToSlot()` also copies its campaign
identity before moving the document into `SaveToSlot()`, removing an evaluation-order
bug that could produce a false campaign mismatch.

The persistence tool prints:

`publication disposition=... boundary_crossed=... generation=... synchronization=... previous_recoverable=... recovery_recommended=... retry_new_generation=...`

and its section output prints `owner_version=<version|unknown>`. Exit status is `0` for
successful publication (including unsupported synchronization) and no-error inspection,
`1` for pre-commit failure, and `3` for a committed publication with failed
synchronization.

## 20. Fault-injection evidence

The extended storage suite drives actual production storage paths in isolated temporary
directories. It covers staging creation failure, partial write, write failure,
staged-file synchronization failure, invalid staged data, backup rename failure,
publication rename failure, successful rollback after publication rename failure,
recoverable backup when rollback cannot complete (`StorageFault::RollbackRename`),
directory synchronization failure after publication, unsupported directory
synchronization (`StorageFault::DirectorySyncUnsupported`), successful publication and
synchronization, recovery publication with synchronization failure and unsupported
synchronization, repeated recovery, migration publication with synchronization failure,
and facade capture failure. Each case checks disposition, generation, actual current and
previous artifacts, recoverability, diagnostic code, boundary crossing and retry
duplication implications where applicable.

These are fault-injection checks of repository behavior, not proof of real power-loss
behavior.

## 21. Security and ownership considerations

The correction preserves exact replacement version matching and does not broaden
migration authorization. Provenance is validated structurally and semantically before
use. Missing legacy provenance cannot authorize replacement; ambiguous or duplicate
replacements stay refused. Cross-package transfers still require explicit declarations
and destination ownership. Inactive state remains inactive until validation and
migration succeed. No package capability is activated from retained metadata, and no
new package registry or parallel migration path was introduced.

## 22. Resource-limit implications

The deterministic M9 budget passed all configured bounds after the change. Representative
pinned Release measurements: 64 sections serialize to 15,893 bytes (0.077 ms) and parse
in 0.165 ms; 64 payload sections serialize to 1,078,933 bytes in 5.346 ms and parse in
7.366 ms; an 18-version migration chain is rejected with
`migration_resource_exhausted`; recovery rejects an over-limit artifact set; 50
save/load iterations complete with fingerprint `90601CDCCB4AFF7`; configured rejections
are 5/5; peak observed RSS is 17,104,896 bytes. Adding the optional version token changes
only the canonical section line length and remains covered by existing byte, section,
field and migration-work limits.

## 23. Standing DRY review

The standing detector reported 3,931 cross-file candidates after the change (baseline
around 3,950). Semantic review of the affected persistence code found no new duplicate
implementation requiring extraction: provenance uses existing package identity/version
types and serialization/parser helpers; replacement uses existing resolution and
migration evaluation; publication uses existing status/diagnostic and fault-injection
storage seams; recovery reuses the same publication classification helper. No
repository-wide consolidation was undertaken.

## 24. Naming and architectural boundary verification

- `ct_naming_check`: passed; 365 declared type names and 15 CMake namespaced target
  aliases inspected.
- `ct_naming_verifier_tests`: 6/6 passed.
- `ct_m1_boundary_checks`: passed in Debug, Release, ASan+UBSan and fresh pinned offline
  Release.
- `ct_format_check`: passed; 116 first-party C++ files conform to `.clang-format`.
- Doxygen target `ct_docs`: completed with zero warnings.
- `git diff --check`: passed.

## 25. Complete regression results

All four configurations built and passed CTest 40/40:

- Debug (`build/dev-debug`): 40/40, 9.08 s.
- Release (`build/dev-release`): 40/40, 4.73 s.
- ASan+UBSan (`build/dev-asan`): 40/40, 17.95 s.
- Fresh pinned offline Release (`build/m9-pinned-closure`, configured with
  `-DCT_DEPENDENCY_MODE=PINNED -DCT_ALLOW_DEPENDENCY_DOWNLOAD=OFF` and cached `.deps`):
  40/40, 6.99 s.

`ct_m9_persistence` contains 386 `TEST_CHECK`, 303 `TEST_OK` and 51 `TEST_ERROR` checks
(740 total) and passes in every configuration, including migration and storage
fault-injection coverage. `ct_m9_headless_reproducibility`, `ct_m9_budget`,
`ct_m8_budget`, `ct_m8_battle`, all M1–M8 tests and boundary checks pass.

Additional verification: research-integrity validator 605/605 checks passed; research
regression suite 121/121 passed; ROM synthetic regression suite 34/34 passed; M8 battle
budget and capacity verification completed all measurements; M9 budget completed all
measurements.

## 26. Actual sanitizer coverage

ASan+UBSan used the Debug sanitizer configuration (`CT_ENABLE_SANITIZERS=ON`) with
`ASAN_OPTIONS=detect_leaks=0` and
`UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1`. The compile database contains 64
first-party translation units instrumented with sanitizer flags: 35 under `src/`, 23
tests and 6 tools. Third-party translation units are not instrumented (0); sanitizer
coverage is not claimed for SDL3, EnTT or Luau. No sanitizer diagnostic occurred.
LeakSanitizer was disabled by environment on this macOS host.

## 27. All nine accepted reference hash comparisons

All nine accepted M2–M8 outputs were recomputed on the fresh pinned offline Release build
and remained byte-identical to the accepted values:

| Reference | Recomputed SHA-256 | Result |
|---|---|---|
| M2 deterministic headless | `737d63265ddbf8d49a7cf0c75e9534868696eb0074155f00bea198763e624d1d` | unchanged |
| M3 content demo | `5e25e07896ca57ffc4c49fc17df40e09fe23a45e6f0401343d90f7c7d64b34bb` | unchanged |
| M4 base campaign | `4f9c4b56b47e90981126966e14cfd67cbb2166d9cb55012bfc93c2e9337039ea` | unchanged |
| M4 Storm Watch | `81427c0ee9810c76666fecb6472931749f3f84a20444ac1a8c1a09e566341f53` | unchanged |
| M5 scripted demo | `51b9107f39790bfdfa55a05492db30d24960615ce4abcafb18175405d8b8bb31` | unchanged |
| M6 field/world demo | `abb4eb7b4972b02b322d2061ce6348f3172c8b904492436ffc8da19b73671c8e` | unchanged |
| M7 logical presentation | `9f5e1e548ba4ed76549d8e40ecc16d7b72e88fb59ddcc1dd0ff61cd14a6d2376` | unchanged |
| M8 CT-compatible profile | `a4dec23b958405a1eca92039a4208093f372a20de71c6e57f0c84b02ed8a45de` | unchanged |
| M8 civic profile | `f5b360b3a836c91f7ce76343b2b2bd8e6b766e6b691b20fbc6dd5a2013c8495f` | unchanged |

M2–M5 were also hashed directly from the fresh pinned binaries; M6–M8 are pinned by
`ct_m6_headless_reproducibility`, `ct_m7_headless_reproducibility` and
`ct_m8_headless_reproducibility`, which passed in that build.

## 28. M9 reference hash comparisons and justified changes

The M9 references are provisional. Every changed reference below is explained by the
authorized correction. The changed save artifacts gain the canonical quoted owner
version token (8 bytes per affected section). Changed stdout/continuation lines gain
`owner_version=<version>` (20 characters where shown) and the create/publication path
adds the structured `publication` line; the diagnostics output changes because
`ct.save` grew from 1,705 to 1,721 bytes; the recover output gains the structured
publication line.

| Reference / command | Old bytes → new bytes | Old SHA-256 | New SHA-256 |
|---|---:|---|---|
| Legacy create stdout (`--command create`, migration v1 fixture, seed 5, advance 2, `progress=250`, `--out old.save`) | 888 → 908 | `76945767a867bf37334c727f373fb71291e1499438431dc3a045be4128803778` | `8a8891e4edea40be282202e7d692bbd48eb904c648db1f48cdab5c6d8776b14c` |
| `old.save` artifact | 960 → 968 | `3fc2880f013154d5743423e28164ff9666791b14c6d49d464cffa0df21229d1e` | `907241eb57ef7b6ed30a60a50ec9b4fb04abd0bc4ae15b7995aea648a904ae2c` |
| Migration stdout (`--command migrate` v3 destination, `old.save` → `new.save`) | 1158 → 1178 | `a9e4ccaf7b4a0cfe71ec15acdffa62148561af2b375c41f4a2d397d02e0eea98` | `cf286ab8a2c73b8fd5fa7b15180cb993ec88e7b60f563787c15cfc844b98c4dc` |
| `new.save` artifact | 986 → 994 | `601627414eaf767caa45ca1ec9e29bb0e1fac55bb335c26babcf4d6ceb5f3252` | `f7c51b6aaa3a431a4813327aa7f75ce1c64111f2ff8bc404a890045119be33a4` |
| Migrated inspect stdout (`--command inspect --save new.save`) | 942 → 962 | `c4243bdd87857f8ea88d9ca3bd4ee6babe800df484296fd6e37d752c9c281bf6` | `eaad69662395a8cf11e5b6fb7fbac478e6fba8d8483d0f091d0fb8ea2feaa623` |
| Migrated continue stdout (`--command continue` v3, advance 2) | 500 → 520 | `dfd7e68af76ebd335abb4cced71306b94c27eeb17545aecea23b900fb8a92b60` | `ee7b68da72f37c7ca1f8e632bfd607720bbefc20b9d0657c27538e8b1dc3767e` |
| CT create/publish stdout (`--command create` CT fixture, seed 42, grant rules, 2 sections with fields, `--root ... --slot one --out ct.save`) | 1783 → 1996 | `1c2c5762d196946c50c6951f99e6ba488315d802bd1e03452887f981ad3db455` | `5c9976d507c103ccdcfe2fe451da75bf6a90fd4da3dc21745b3bb516590aeb6e` |
| `ct.save` artifact | 1705 → 1721 | `ef2c13952e868f7e796bdd47fbcfc4c6a575e2cdde37a5fc74f289f33fcad9df` | `e72f9631000799a7698307da4a9858cc37ae1381eaee208319f2b264aaae3658` |
| CT inspect stdout (`--command inspect --save ct.save`) | 1781 → 1821 | `f1dfbe99b7676667c629b376b835c91cfcba11753936eeed68dac64d821778b8` | `3a871305c99517bef803d882ef514a068ebe41f8c6919d32b93970b17f48d36e` |
| CT continue stdout (`--command continue` CT fixture, advance 2) | 998 → 1038 | `3ae774e89503e60ed7e801d0128f8210401b2365c57d7f0460845bf26be90c51` | `e88537415c4431fc49050954b0277ab7b912f66290f23beaf9da07af4851f383` |
| CT diagnostics stdout (`--command diagnostics --root saves --slot one`) | 318 → 318 | `a6ba2f30d32e35e7c986fcfbcc1eca7aace33ef9fbf10e499ab439f1ffdf3a48` | `a5979662178f4a26ed950c3a4b8bc89c997cbb277c7ba552f69a574db89d9518` |
| CT recover stdout (`--command recover --root saves --slot one`) | 73 → 242 | `369a977421c3a52720d2d929458de927e51f34bb5ebb4cbc357e6605245cb2a2` | `24f7378538d762b7acb7c393adb7aa49d526f6411f153bfd18d0cde9e9bc5884` |

Affected evidence is the changed canonical section representation and publication
reporting in commit `4fe0e68b89ae8393a70ffb2f5bdb51fc699fe4d7`; `tests/m9_demo_check.cmake`
pins every value. Unaffected M9 references were preserved: migrated load stdout remains
168 bytes / `5bad8c61245eed7a0510c9af4828180a166b0838daab59d3a9a2ad6f586cf270`;
legacy compatibility stdout remains 211 bytes /
`1551089940aca9da751d8653ad7cde0b3db195b387ea2d0779d4a8a33556e2ef`; CT load stdout
remains 168 bytes / `451c5e946177827610d7489da36695ad3a628776417236567bd4c527b44c7946`;
CT compatibility stdout remains 96 bytes /
`8018af5e4d777abf0b737b065a2527b9983813e03d47be4d3471d8cb49112b46`.

## 29. Remaining limitations

- Verification was performed only on Apple Silicon macOS with Apple Clang 21.0.0.21000503,
  CMake 4.5.2, Ninja 1.13.2, Doxygen 1.19.0 and clang-format 23.1.8; Windows and Linux
  were not run.
- LeakSanitizer was disabled by environment; ASan and UBSan were active for first-party
  instrumented translation units only.
- Fault injection verifies repository publication/recovery behavior and diagnostics. It
  does not establish real power-loss durability or universal filesystem guarantees.
- Successful directory synchronization is reported as applicable synchronization
  completion, not as a universal power-loss guarantee.
- Legacy save documents lacking both explicit section provenance and a matching envelope
  package record cannot authorize replacement; state remains inactive with
  `save.missing_package_provenance`.
- The save representation adjustment is provisional and does not select the final
  production save format.
- A pre-correction binary reproduction run was not retained; the defect was confirmed
  from source and the post-correction regression covers the full production path.

## 30. Local commit sequence and clean working-tree status

- `4fe0e68b89ae8393a70ffb2f5bdb51fc699fe4d7` — retained provenance and publication
  outcome corrections with lifecycle, storage and recovery regressions, tool support and
  test helper updates.
- Final documentation/reference commit — local `HEAD` containing this report, updated
  M9 contracts, deferred decisions, README and `tests/m9_demo_check.cmake`.

No push, force-push, amend or history rewrite occurred. The working tree is clean after
the final commit; no build artifacts, dependency caches, temporary saves, ROM data or
unauthorized content were committed.

## 31. M9 formal acceptance readiness assessment

Both findings are resolved against production source and covered by focused production
path regressions. All required builds and tests passed, all nine accepted M2–M8 hashes
are unchanged, every changed provisional M9 reference is justified individually, and
documentation describes the corrected contracts and limitations. M9 is ready for formal
owner acceptance; formal acceptance remains an owner decision. M10–M13 and R7 were not
started.
