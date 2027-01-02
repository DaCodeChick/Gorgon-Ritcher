# M8 First-Party C++ Naming Migration

This report records the owner-authorized first-party C++ identifier naming migration
from M8 engineering consolidation revision
`6f30b364d8c8a8406271f8ff179e439a605d56f0`, the standing convention amendments,
mechanical enforcement, full verification gate and completion status. It does not accept
M8 on the owner's behalf. M1–M7 remain accepted; M8 acceptance remains pending; M9–M13
and R7 remain unauthorized.

## 1. Starting and final revisions

- Starting revision: `6f30b364d8c8a8406271f8ff179e439a605d56f0` (`Document M8 engineering
  consolidation and verification`).
- Final revision: the local completion-documentation commit that adds this report
  (`Document M8 naming migration completion`), whose parent is
  `bc35374f1982e0c92b0b685ecfc66b18180248df`. The commit chain is
  `d0a9cc14d32d47eb016bfbb969acab568fb6a537` (conventions),
  `387cc4dc3d5244e33e365a5e8e9e22f97fadcc0c` (C++ migration),
  `bc35374f1982e0c92b0b685ecfc66b18180248df` (enforcement) and the completion commit.
  Because a file cannot contain its own commit hash, the final HEAD hash is reported in
  the handoff; section 37 records the commit chain and clean working-tree requirement.

## 2. Authorized migration scope

Authorized work was limited to first-party C++ identifier naming, corresponding active
source/documentation references, mechanical naming enforcement, necessary build and
verification infrastructure, standing engineering convention amendments and full
regression verification. No gameplay functionality, architectural redesign, accepted
semantic contract or external interface was changed. Historical research records and
accepted milestone reports were preserved as historical evidence.

## 3. Actual first-party source inventory

All first-party C++ files under `include/`, `src/`, `tools/` and `tests/` were inspected:

| Scope | Files | Lines |
|---|---:|---:|
| `include/` | 32 `.hpp` | 7,589 |
| `src/` | 39 (30 `.cpp`, 9 `.hpp`) | 24,387 |
| `tools/` | 4 `.cpp` | 2,440 |
| `tests/` | 27 (22 `.cpp`, 5 `.hpp`) | 11,980 |
| **Total** | **102** | **46,396** |

The migration commit changed 100 of the 102 C++ files. `include/ct/core/assert.hpp` and
`tests/test_entt.cpp` needed no identifier rename (their existing macros/external EnTT
spellings already conformed). No C++ source or header filename was changed.

## 4. Authoritative naming convention table

| Identifier category | Required convention | Examples |
|---|---|---|
| Namespaces | PascalCase | `CT::Battle`, `CT::ContentIO` |
| Classes and structs | PascalCase | `BattleSession`, `LuauAllocState` |
| Enums and unions | PascalCase | `ErrorCategory`, `SemanticValue` |
| Concepts and type aliases | PascalCase | `Serializable`, `EntityID` |
| Free, member and static member functions | PascalCase | `LoadROM()`, `GetEntityID()`, `CreateSession()` |
| Named constants | PascalCase, no `k` prefix | `MaxVMHeapSize`, `DefaultRNGSeed` |
| Enumeration values | PascalCase | `ResourceExhausted`, `Validation` |
| Local variables, parameters and lambda parameters | lowerCamelCase | `participantCount`, `entityID`, `actionIndex` |
| Mutable global/namespace-scope variables | lowerCamelCase | `activeSession` |
| Public data members | lowerCamelCase | `currentHP` |
| Private/protected ordinary data members | lowerCamelCase + trailing `_` | `currentHP_`, `vmHeapSize_` |
| Template type and non-type parameters | PascalCase | `ValueType`, `Capacity` |
| Macros | UPPER_SNAKE_CASE | `CT_ASSERT` |
| Header/source filenames and directories | snake_case | `battle_session.cpp`, `src/content_io/` |

Hungarian notation, type prefixes, `m_` member prefixes and `k` constant prefixes are
prohibited. Concise conventional names such as `i`, `x`, `y`, `dx` and `dy` were kept.

## 5. Namespace migration inventory

Nineteen explicit first-party namespace declarations existed at the baseline, all
migrated to PascalCase; the enclosing root `ct` is now `CT` (also implied by every
`namespace CT::*` declaration). Anonymous namespaces and dependency namespaces `std`,
`entt`, `Luau` and `lua` were preserved.

| Before | After |
|---|---|
| `ct` (root) | `CT` |
| `ct::core` | `CT::Core` |
| `ct::platform` | `CT::Platform` |
| `ct::content` | `CT::Content` |
| `ct::content::detail` | `CT::Content::Detail` |
| `ct::content_io` | `CT::ContentIO` |
| `ct::sim` | `CT::Sim` |
| `ct::sim::detail` | `CT::Sim::Detail` |
| `detail` (nested in `ct::sim`) | `Detail` (`CT::Sim::Detail`) |
| `ct::scripting` | `CT::Scripting` |
| `ct::scripting::detail` | `CT::Scripting::Detail` |
| `ct::campaign` | `CT::Campaign` |
| `ct::field` | `CT::Field` |
| `ct::presentation` | `CT::Presentation` |
| `ct::battle` | `CT::Battle` |
| `test_check` | `TestCheck` |
| `test_m2` | `TestM2` |
| `test_m3` | `TestM3` |
| `test_m3_support` | `TestM3Support` |
| `test_support` | `TestSupport` |

All qualified names, using declarations, forward/friend declarations, template
specializations, closing comments, Doxygen references and boundary rules were updated.
No compatibility aliases for old namespaces were introduced.

## 6. Type and concept migration

Representative actual changes from the migrated source:

| Before | After |
|---|---|
| `ContentId` | `ContentID` |
| `PackageId` | `PackageID` |
| `ContributorId` | `ContributorID` |
| `EntityId` | `EntityID` |
| `FieldPlaceId` | `FieldPlaceID` |
| `FieldMapId` | `FieldMapID` |
| `FieldActorId` | `FieldActorID` |
| `FieldObjectId` | `FieldObjectID` |
| `ContextId` | `ContextID` |
| `SdlLifecycle` | `SDLLifecycle` |
| `RngStreamSnapshot` | `RNGStreamSnapshot` |
| `RngService` | `RNGService` |
| `LuauVmSetup` | `LuauVMSetup` |
| `PresentationUiReplacement` | `PresentationUIReplacement` |
| `PresentationUiElementDefinition` | `PresentationUIElementDefinition` |
| `PresentationUiDefinition` | `PresentationUIDefinition` |
| `PresentationUiState` | `PresentationUIState` |
| `Fnv1a64` class | `FNV1a64Hasher` class |

Classes, structs, scoped enums and type aliases were migrated across public headers,
private headers, sources, tools and tests. The baseline/current codebase contains no
named `union` or named `concept` declarations; the verifier's focused fixtures exercise
both categories.

## 7. Function migration

Representative actual changes:

| Before | After |
|---|---|
| `to_string` | `ToString` |
| `Status::ok()` | `Status::Ok()` |
| `advance_tick` | `AdvanceTick` |
| `cancel_action` | `CancelAction` |
| `submit_action` | `SubmitAction` |
| `create_session` | `CreateSession` |
| `resolve_action` | `ResolveAction` |
| `find_definition` | `FindDefinition` |
| `is_valid_local_token` | `IsValidLocalToken` |
| `append_hex_u64` | `AppendHexU64` |
| `parse_i64_field` | `ParseI64Field` |
| `luau_tracked_alloc` | `LuauTrackedAlloc` |
| `create_sandboxed_luau_vm` | `CreateSandboxedLuauVM` |
| `compile_luau_source` | `CompileLuauSource` |

Free functions, member functions, static member functions, constexpr functions, private
helpers, test functions and tool functions follow PascalCase. `main`, constructors,
destructors, operators, standard customization interfaces and required external callback
names were preserved.

## 8. Constant migration

Representative actual changes:

| Before | After |
|---|---|
| `kBattleProfileFamily` | `BattleProfileFamily` |
| `kBattleAttributeFamily` | `BattleAttributeFamily` |
| `kCampaignDefinitionFamily` | `CampaignDefinitionFamily` |
| `kScriptHostApiVersion` | `ScriptHostAPIVersion` |
| `kMinScriptHostApiVersion` | `MinScriptHostAPIVersion` |
| `kFnv1a64OffsetBasis` | `FNV1a64OffsetBasis` |
| `kFnv1a64Prime` | `FNV1a64Prime` |
| `kMask24` | `Mask24` |
| `kMaxTick` | `MaxTick` |
| `kInvalidEntityBits` | `InvalidEntityBits` |
| `kDigits` | `Digits` |
| `kFocusPrefix` | `FocusPrefix` |

Named constants use PascalCase without `k`, including static class constants. Ordinary
`const` local variables remain lowerCamelCase. Existing constexpr, linkage, storage and
initialization semantics were preserved; no redundant `inline` was added.

## 9. Enumeration migration

Representative actual changes:

| Before | After |
|---|---|
| `ErrorCategory::validation` | `ErrorCategory::Validation` |
| `ErrorCategory::unsupported` | `ErrorCategory::Unsupported` |
| `ErrorCategory::resource_exhausted` | `ErrorCategory::ResourceExhausted` |
| `ErrorCategory::malformed_input` | `ErrorCategory::MalformedInput` |
| `ErrorCategory::internal_defect` | `ErrorCategory::InternalDefect` |
| `ErrorCategory::refused` | `ErrorCategory::Refused` |
| `BattleScheduling::atb` | `BattleScheduling::ATB` |
| `BattleScheduling::round` | `BattleScheduling::Round` |
| `BattleController::manual` | `BattleController::Manual` |
| `BattleController::enemy` | `BattleController::Enemy` |
| `CampaignLifecycle::active` | `CampaignLifecycle::Active` |
| `NegotiationStatus::supported` | `NegotiationStatus::Supported` |

Explicit underlying types, numeric values, ordering, bitmask values, serialization
mappings, diagnostic mappings and switch behavior were preserved. For example,
`ErrorCategory::ResourceExhausted` still serializes as `"resource_exhausted"` in
`src/core/status.cpp`, and `BattleScheduling::ATB` still serializes as `"atb"` in
`src/content/battle_definition.cpp`.

## 10. Variable and member migration

Representative actual changes:

| Category | Before | After |
|---|---|---|
| Public data member | `max_participants` | `maxParticipants` |
| Public data member | `battle_id` | `battleID` |
| Public data member | `enable_trace` | `enableTrace` |
| Public data member | `script_sources` | `scriptSources` |
| Public data member | `action_pending` | `actionPending` |
| Public data member | `pending_action` | `pendingAction` |
| Public data member | `battle_token` | `battleToken` |
| Private data member | `campaign_id_` | `campaignID_` |
| Private data member | `content_revision_` | `contentRevision_` |
| Private data member | `outcome_success_` | `outcomeSuccess_` |
| Private data member | `transition_count_` | `transitionCount_` |

Locals, parameters, lambda parameters, structured bindings, loop and exception variables,
namespace-scope variables and mutable statics were migrated with the same rules. Private
and protected ordinary data members kept exactly one trailing underscore; public data
members have none. Ownership, visibility, mutability and storage duration were unchanged.

## 11. Acronym capitalization policy

Acronyms and initialisms keep full uppercase spelling inside PascalCase and
lowerCamelCase (`EntityID`, `LoadROM()`, `GetRNGState()`, `hostAPIVersion`,
`vmHeapSize_`). A leading acronym in lowerCamelCase is fully lowercase (`entityID`,
`romPath`, `rngState`, `hostAPIVersion`). Partial lowercase or title-cased forms such as
`GetEntityId()`, `LoadRom()`, `rOMPath`, `vMState` and `entityId` are rejected.
`Luau`, `EnTT` and official `FNV1a` capitalization are preserved. Fixed-width arithmetic
suffixes such as `U8`, `U16`, `U24`, `U32` and `U64` are treated as numeric-width
compound words, not as acronyms. The `ATB` initialism used by the battle scheduling
domain was added to the vocabulary and `Atb` was corrected to `ATB`.

## 12. Recognized acronym vocabulary

The documented, extensible verifier vocabulary is:

`CT`, `ID`, `RNG`, `VM`, `NPC`, `ROM`, `UTF8`, `SDL`, `API`, `ECS`, `SHA256`, `CRC32`,
`RGBA`, `UI`, `IO`, `HP`, `MP`, `ATB`.

Recognized proper names are `Luau`, `EnTT`, `FNV1a64` and `FNV1a`. Additions require an
update to `docs/engineering/cpp-naming-conventions.md`, the verifier vocabulary in
`verification/naming/check_naming.py` and focused verifier tests.

## 13. Migration methodology

The migration used symbol-aware clangd semantic tokens where practical and inspected,
curated fallback edits for private implementation headers and places where tooling was
unavailable. Candidate renames were checked for collisions before application. A
declaration-aware standalone verifier was then developed and run across all first-party
C++ scopes, followed by `clang-format`, full builds, tests, boundary checks and all nine
reference hash comparisons. Internal identifiers were distinguished from strings,
comments, diagnostics, content tokens and external interfaces; no indiscriminate textual
replacement or compatibility wrapper was used. Temporary migration/analysis helpers were
not committed.

## 14. Naming collisions discovered and resolved

Actual collisions and ambiguity discovered during the rename:

- Baseline class `Fnv1a64` and function `fnv1a64` would both become `FNV1a64`; resolved as
  class `FNV1a64Hasher` and function `FNV1a64`. Baseline constants
  `kFnv1a64OffsetBasis`/`kFnv1a64Prime` became `FNV1a64OffsetBasis`/`FNV1a64Prime`.
  An intermediate erroneous `Fnv1A64` spelling was corrected to the official `FNV1a`
  spelling.
- `Simulation::trace_options()` getter collided with type `TraceOptions`; resolved as
  `Simulation::GetTraceOptions()`.
- Presentation validation function `negotiation_status()` collided with enum
  `NegotiationStatus`; resolved as `ValidateNegotiationStatus`.
- Test helper `battle_options(...)` collided with alias `BattleOptions`; resolved as
  `MakeBattleOptions(...)`.

Overload resolution, lookup behavior and semantic behavior were preserved and verified by
the build and tests.

## 15. External-interface exceptions

Language-mandated and externally required identifiers were preserved without wrappers or
manifest exceptions, including `main`, constructors/destructors, `operator==`, global
`operator new`/`operator delete` in the performance tool, and `std::hash` specializations
for content types. Dependency API names from SDL3, EnTT, Luau and standard library
namespaces remain unchanged. No first-party naming exception was needed; the documented
manifest `verification/naming/naming_exceptions.json` is empty.

## 16. Preserved serialized and content-facing identifiers

No external token, serialized field, authored content file, diagnostic code, capability
token, host API name, trace event name, fingerprint format or reference output was
changed. Examples preserved verbatim include:

- Authored tokens and content identities such as `"atb"`, `"round"`,
  `battle.ct:battle.profile/ct_compat`, `battle.civic:battle.profile/civic_round`,
  `field.slice:campaign.definition/expedition` and
  `presentation.slice:campaign.definition/night_show`.
- Capability and host API tokens such as `rules.hook`, `field.read`, `presentation.emit`
  and `host.set_counter`.
- Diagnostic codes such as `content.invalid_namespace`, `content.invalid_identity`,
  `content_io.invalid_format`, `campaign.condition_unmet`, `capability.denied` and
  `battle.no_pending_action`.
- Canonical trace observation names such as `battle_observation`, `field_move` and
  `presentation_frame`.
- Internal enumerator `ErrorCategory::ResourceExhausted` still serializes as
  `resource_exhausted`; `BattleScheduling::ATB` still serializes as `atb`.

The deterministic reference outputs were not regenerated. Campaign fixtures and Luau
scripts under `campaigns/` were untouched.

## 17. Preserved filesystem and CMake identifiers

All 102 first-party C++ filenames and directory names remain unchanged; headers stay
under `include/ct/` with snake_case names such as `include/ct/content_io/` and
`src/content_io/`. All CMake targets, aliases (such as `ct::core`, `ct::content_io` and
`ct::battle`), executable names (`gorgon-ritcher`, `gorgon-ritcher-headless`,
`ct_m3_content_demo`, `ct_m8_budget`), CLI options and environment variables are
unchanged. `CMakeLists.txt` only adds `include(Naming)`; new targets are limited to
naming verification (`ct_naming_check`, `ct_naming_verifier_tests`). A C++ namespace
rename does not rename filesystem paths or CMake targets.

## 18. Mechanical enforcement configuration

- `verification/naming/check_naming.py`: authoritative standalone, declaration-aware,
  deterministic structural verifier with no third-party Python dependency. It tokenizes
  first-party C++ while skipping comments, literals and raw strings, checks declaration
  categories and acronym/suffix rules, preserves external namespaces and reports
  `path:line:column`, identifier and violated rule.
- `.clang-tidy`: complementary optional configuration for the available supported
  `readability-identifier-naming` keys (namespace, class/struct/enum/type alias, enum
  constants, functions/member functions, constants, local variables, parameters, members,
  private/protected member suffix, template parameters and macros), with the documented
  `StructIgnoredRegexp` for the hash helper. clang-tidy was not installed in the primary
  environment and is not a build or runtime prerequisite; its local behavior was not
  claimed as verified.
- `cmake/Naming.cmake` and `cmake/NamingCheck.cmake`: explicit non-mutating CMake custom
  targets `ct_naming_check` and `ct_naming_verifier_tests`; Python 3 is discovered or
  supplied with `-DCT_PYTHON_EXECUTABLE`, never downloaded, and ordinary builds do not
  require it. `verification/naming/naming_exceptions.json` is the version-1 exception
  manifest.
- `tests/boundary_checks.cmake`: added `retired_cpp_namespace` to reject lowercase
  first-party C++ namespace declarations/qualified uses while retaining existing
  dependency boundaries and CMake target names.

## 19. Naming verification target and procedure

Commands:

```sh
cmake --build build/dev-debug --target ct_naming_check
cmake --build build/dev-debug --target ct_naming_verifier_tests
python3 verification/naming/check_naming.py --root .
python3 verification/naming/test_check_naming.py -v
```

`ct_naming_check` passed with:

```text
ct_naming_check: first-party C++ identifiers conform to naming conventions (320 declared type names inspected)
```

The check is non-mutating, deterministic, scoped to `include/`, `src/`, `tools/` and
`tests/`, excludes vendored dependencies/build outputs and supports documented
path/identifier/rule exceptions with mandatory reasons. `ct_naming_verifier_tests`
reported `Ran 4 tests ... OK`.

## 20. Enforcement coverage

The verifier checks declarations and declarators for namespaces, classes, structs, enums,
unions, concepts, type aliases, free/member/static functions, named constants, enumeration
values, variables/parameters/structured bindings/lambda parameters, public/private/
protected data members and trailing underscores, template parameters, macros and
snake_case filenames/directories. It distinguishes declarations from comments and
strings, preserves external namespaces and language-mandated identifiers, and reports
actionable locations and rule names. The repository run inspected 320 declared type names
and passed; the focused fixtures demonstrate both conforming and violating declarations.

## 21. Known enforcement limitations

- The verifier is a declaration-aware structural tokenizer/parser, not a full C++ compiler
  or Clang AST. Complex function-pointer/pointer-to-member declarators, unusual
  structured bindings, dependent names, template specializations and library callback
  adapters require compiler/focused review.
- Macro definitions are checked, but preprocessor bodies, token pasting, stringification
  and macro-generated declarations are not expanded. Generated names require manual
  review.
- Acronym enforcement uses the documented vocabulary, not blanket heuristics; new
  initialisms require a vocabulary update and tests. Embedded all-lowercase words without
  a case boundary cannot be reliably identified as acronyms.
- External ABI/override/customization boundaries may need a narrow documented exception
  and manual review. Comments and Doxygen references are intentionally ignored by
  declaration checks and must be kept synchronized manually.
- `.clang-tidy` configuration could not be run because clang-tidy is absent in the
  primary environment; its supported keys are documented as an optional complement, not
  as proven enforcement. The standalone verifier is the mechanical gate of record.

## 22. Documented naming exceptions

`verification/naming/naming_exceptions.json` currently contains:

```json
{"version":1,"exceptions":[]}
```

No exception entries were needed. The manifest supports path or `fnmatch` pattern,
identifier, optional rule code and non-empty reason; malformed entries or missing reasons
fail verification. Language-mandated identifiers and external namespaces are handled by
the verifier without manifest entries. Exceptions must be narrow, reviewed with the code
and removed when no longer required.

## 23. AGENTS.md amendments

`AGENTS.md` now contains the mandatory section titled exactly
`## C++ identifier naming conventions`. It records all 18 required requirements:
PascalCase namespaces including `CT`, PascalCase types/functions/constants/enumerators,
lowerCamelCase variables and public members, trailing-underscore private/protected data
members, PascalCase template parameters, UPPER_SNAKE_CASE macros, snake_case filenames
and directories, full acronym casing and lowercase leading acronyms, proper-name and
external-interface preservation, external contract preservation, mandatory naming
verification before milestone completion and documented justified exceptions. It includes
the required examples (`CT::ContentIO`, `EntityID`, `LoadROM()`, `GetRNGState()`,
`MaxVMHeapSize`, `entityID`, `romPath`, `rngState`, `hostAPIVersion`, `vmHeapSize_`) and
explicit prohibitions. Active namespace references elsewhere in `AGENTS.md` were updated
to `CT::*`.

## 24. Authoritative engineering documentation amendments

Added `docs/engineering/cpp-naming-conventions.md` covering the complete naming table,
acronym rules and vocabulary, proper names, constants versus ordinary `const` variables,
member suffix rules, language/external exceptions, filesystem/CMake distinctions,
serialized/content token preservation, correct/incorrect examples, enforcement
configuration, commands, prerequisites, limitations, manual review and exception
procedure. Updated `README.md` with `CT::*` namespace guidance, naming verification
commands and layout; updated `docs/engineering/engineering-reuse-and-duplication.md` to
refer to `CT::Core` and `CT::Sim::Detail::EntityStoreAccess`; the completion commit adds
the verification-record link to this report. Historical research records, frozen
requirements and accepted milestone reports were not rewritten.

## 25. Architectural boundary verification

`ct_m1_boundary_checks` passed in Debug, Release, ASan+UBSan and pinned offline
configurations as part of all 37 CTest cases. `tests/boundary_checks.cmake` now rejects
retired lowercase first-party C++ namespace declarations and qualified uses with
`retired_cpp_namespace` while preserving existing include-root allowlists, dependency
direction and non-goal checks. Existing CMake target/alias names are not mistaken for C++
namespaces. Dependency boundaries and public/private header separation were not weakened.

## 26. Standing DRY review evidence

`python3 verification/dry/duplication_review.py --summary` reported
`normalized token window=28; cross-file candidates=2804`. The baseline snapshot had 2789
raw candidates; the difference is token-window churn from renamed identifiers (the
earlier set comparison showed 2414 added/2399 removed windows because renames change
normalized token strings), not new logic. Full candidate output was inspected
semantically: the migration only renames identifiers, updates comments/Doxygen and
applies formatting; it adds no C++ logic, helper, parser, wrapper or shared mechanism.
Existing shared mechanisms remain the authoritative ones (`CT::Core`, private
content/content_io/scripting helpers, `CT::Sim::Detail::EntityStoreAccess`, test support
helpers); no new unjustified duplication was introduced.

## 27. Focused naming-verifier tests

`verification/naming/test_check_naming.py` contains 4 passing tests:
`test_conforming_code_passes_and_external_interfaces_are_preserved`,
`test_bad_declarations_and_acronyms_fail_with_actionable_locations`,
`test_exception_manifest_documents_legitimate_exception` and
`test_exception_manifest_requires_a_reason`. They cover conforming declarations,
external `std`/`extern "C"` preservation, invalid declarations, acronym violations
including `Atb` versus `ATB`, enumerator/private-suffix violations, documented exceptions
and missing-reason rejection. Both `ct_naming_verifier_tests` and direct Python execution
passed with `Ran 4 tests ... OK`.

## 28. Debug and Release verification

- Debug build: exit 0; Debug CTest `100% tests passed out of 37`.
- Release build: exit 0; Release CTest `100% tests passed out of 37`.
- Commands: `cmake --build build/dev-debug -j 8`,
  `cmake --build build/dev-release -j 8`,
  `ctest --test-dir build/dev-debug --output-on-failure -j 8` and
  `ctest --test-dir build/dev-release --output-on-failure -j 8`.
- Strict first-party compiler diagnostics passed in both configurations.

## 29. Sanitizer verification and actual coverage

ASan+UBSan build exited 0 and CTest passed `37/37` with
`ASAN_OPTIONS=detect_leaks=0`. Inspection of `build/dev-asan/compile_commands.json` found
243 compile entries: all 56/56 first-party translation units were instrumented with
sanitizer flags, while 0/187 third-party translation unit entries were instrumented.
LeakSanitizer detection was disabled through `ASAN_OPTIONS=detect_leaks=0`; third-party
sanitizer coverage is not claimed. No other sanitizer configuration is claimed.

## 30. Clean pinned offline verification

A fresh Release build directory `/tmp/ct_m8_naming_pinned.LHPlxZ` was configured with
`-DCT_DEPENDENCY_MODE=PINNED -DCT_ALLOW_DEPENDENCY_DOWNLOAD=OFF` and
`-DCT_DEPS_DIR="$PWD/.deps"`. Configuration exit was 0; SDL3 3.4.22, EnTT 4.0.0 and Luau
0.751 were all reported as cached-source exact pins with no configure download allowed.
The clean build completed 410 steps with exit 0 and CTest passed `37/37`.

## 31. Doxygen, clang-format and whitespace results

- `cmake --build build/dev-debug --target ct_docs` exited 0 and generated HTML with no
  first-party Doxygen warnings in the build log.
- `cmake --build build/dev-debug --target ct_format_check` exited 0:
  `ct_format_check: 102 first-party C++ files conform to .clang-format`.
- During migration `ct_format` formatted 102 first-party C++ files; third-party,
  generated, build and research files were excluded.
- Whitespace verification passed with no trailing-whitespace or tab violations; the
  migration's tracked/untracked change set was checked with `git diff --check`.

## 32. Research-integrity and ROM synthetic results

- `python3 verification/research-integrity/validate_research.py`: `605 checks executed:
  605 passed, 0 failed`.
- `python3 -m unittest discover -s verification/research-integrity -p 'test_*.py'`:
  `Ran 121 tests ... OK`.
- `python3 -m unittest discover -s verification/rom -p 'test_romlib.py'`: `Ran 34 tests
  ... OK`.
- No file under `docs/research/` or `campaigns/` was changed.

## 33. Battle budget and capacity results

`build/dev-release/bin/ct_m8_budget` exited 0 with `m8-budget: all measurements completed`
and these observed results:

```text
budget profile=ct participants=4 ticks=29 actions_resolved=8 hook_invocations=1734 host_calls=0 safepoints=54604 vm_bytes=555928 vm_peak_bytes=588672 compiled_bytes=2875 observations=66 semantic_bytes=5987 untraced_events=0 traced_events=225 traced_bytes=17060 trace_invariance=1 rng_streams=1 fingerprint=1E1739BA58F26187
budget profile=civic participants=5 ticks=5 actions_resolved=5 hook_invocations=425 host_calls=0 safepoints=14738 vm_bytes=525232 vm_peak_bytes=557976 compiled_bytes=2681 observations=49 semantic_bytes=5925 untraced_events=0 traced_events=71 traced_bytes=5939 trace_invariance=1 rng_streams=1 fingerprint=5118D5A07BE10A5E
budget capacity participants=64 pending=64 hook_invocations=1344 safepoints=44001 vm_bytes=553880 vm_peak_bytes=586624 encounter_participants=64
budget status_growth participants=2 active_statuses=16 status_changed_events=16 status_limit=64 hook_invocations=3935 safepoints=123273
budget limits participants=256 statuses=64 actions=128 attributes=128 pending=256 ticks=10000 hook_calls_per_tick=100000 deltas_per_hook_output=256 rule_hook_calls=50000
```

Both profiles retained `trace_invariance=1`, and capacity/status-growth measurements
completed without limit regressions.

## 34. All nine reference-output hash comparisons

All nine reference outputs were recomputed in the final Release build and matched their
recorded SHA-256 values byte-for-byte. The M4 Storm Watch command includes `--dump-trace`
to match the recorded hash; M6, M7 and M8 CTest checks also assert their recorded hashes.

| Reference | Recomputed SHA-256 | Match |
|---|---|---|
| M2 deterministic headless (`--ticks 8 --seed 42 --dump-trace`) | `737d63265ddbf8d49a7cf0c75e9534868696eb0074155f00bea198763e624d1d` | yes |
| M3 content demo | `5e25e07896ca57ffc4c49fc17df40e09fe23a45e6f0401343d90f7c7d64b34bb` | yes |
| M4 base campaign (`--dump-trace`) | `4f9c4b56b47e90981126966e14cfd67cbb2166d9cb55012bfc93c2e9337039ea` | yes |
| M4 Storm Watch (`--dump-trace`) | `81427c0ee9810c76666fecb6472931749f3f84a20444ac1a8c1a09e566341f53` | yes |
| M5 scripted demo with trace | `51b9107f39790bfdfa55a05492db30d24960615ce4abcafb18175405d8b8bb31` | yes |
| M6 field/world demo | `abb4eb7b4972b02b322d2061ce6348f3172c8b904492436ffc8da19b73671c8e` | yes |
| M7 logical presentation demo | `9f5e1e548ba4ed76549d8e40ecc16d7b72e88fb59ddcc1dd0ff61cd14a6d2376` | yes |
| M8 CT-compatible profile | `a4dec23b958405a1eca92039a4208093f372a20de71c6e57f0c84b02ed8a45de` | yes |
| M8 civic profile | `f5b360b3a836c91f7ce76343b2b2bd8e6b766e6b691b20fbc6dd5a2013c8495f` | yes |

No reference output was regenerated or modified.

## 35. Remaining limitations

- Mechanical enforcement is a structural declaration verifier plus optional clang-tidy
  configuration; complex C++ constructs, macro-generated names, external ABI/callback
  boundaries and new acronyms/proper names require the documented manual review.
- clang-tidy is absent in the primary environment, so its configuration and local
  behavior were not run or verified.
- Sanitizer coverage is limited to first-party translation units; third-party code was
  not instrumented and LeakSanitizer detection was disabled.
- Verification was observed only on the primary Apple Silicon macOS arm64 platform; no
  claim is made for untested platforms. M8 owner acceptance remains pending and M9–M13
  and R7 remain unauthorized.

## 36. Confirmation of semantic neutrality

The migration changed internal C++ identifier names, corresponding active comments and
Doxygen references, formatting and naming-verification infrastructure only. It did not
change algorithms, ownership, control flow, gameplay semantics, serialized/content-facing
contracts, external APIs, CMake targets, executable names, options, filenames or
reference outputs. All four build/CTest configurations passed (37/37 each), the focused
verifier tests passed, the full validator/regression/ROM/budget checks passed, and all
nine deterministic reference hashes matched unchanged. This is consistent with a
semantically neutral owner-authorized naming migration.

## 37. Local commits and clean working-tree status

Local commits, in order, all local with no push, force-push, amend or history rewrite:

| Commit | Subject | Scope |
|---|---|---|
| `d0a9cc14d32d47eb016bfbb969acab568fb6a537` | `Document first-party C++ identifier naming conventions` | `AGENTS.md`, `README.md`, naming convention and reuse docs |
| `387cc4dc3d5244e33e365a5e8e9e22f97fadcc0c` | `Migrate first-party C++ identifiers to the naming conventions` | 100 migrated C++ files under `include/`, `src/`, `tools/`, `tests/` |
| `bc35374f1982e0c92b0b685ecfc66b18180248df` | `Add mechanical C++ naming verification infrastructure` | `.clang-tidy`, CMake naming targets, boundary check, verifier and tests |
| completion commit (HEAD, parent `bc35374f1982e0c92b0b685ecfc66b18180248df`) | `Document M8 naming migration completion` | this report and `README.md` verification-record link |

The working tree is clean after the completion commit. M8 formal owner acceptance is not
claimed; M9–M13 and R7 have not been started.
