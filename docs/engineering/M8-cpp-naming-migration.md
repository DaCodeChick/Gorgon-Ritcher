# M8 First-Party C++ Naming Migration

This report records the owner-authorized first-party C++ identifier naming migration
from M8 engineering consolidation revision
`6f30b364d8c8a8406271f8ff179e439a605d56f0`, the standing convention amendments
(including the owner amendment that eliminated first-party `detail`/`Detail` namespaces
and migrated first-party namespaced CMake targets to `CT::*`), mechanical enforcement,
full verification gate and completion status. Sections 1–37 record the initial migration;
sections 38–49 record the owner amendment and final evidence, and supersede conflicting
statements in those earlier sections. It does not accept M8 on the owner's behalf.
M1–M7 remain accepted; M8 acceptance remains pending; M9–M13 and R7 remain unauthorized.

## 1. Starting and final revisions

- Starting revision: `6f30b364d8c8a8406271f8ff179e439a605d56f0` (`Document M8 engineering
  consolidation and verification`).
- Initial migration completion revision: `8ccf650f3148bf118fac5922d8d461e0ef8b93d6`
  (`Document M8 naming migration completion`), parent
  `bc35374f1982e0c92b0b685ecfc66b18180248df`. The initial commit chain is
  `d0a9cc14d32d47eb016bfbb969acab568fb6a537` (conventions),
  `387cc4dc3d5244e33e365a5e8e9e22f97fadcc0c` (C++ migration),
  `bc35374f1982e0c92b0b685ecfc66b18180248df` (enforcement),
  `8ccf650f3148bf118fac5922d8d461e0ef8b93d6` (completion).
- Amendment base revision: `8ccf650f3148bf118fac5922d8d461e0ef8b93d6`.
- Final revision: the local amendment completion-documentation commit that extends this
  report (`Document M8 naming migration owner amendment`), whose parent is
  `79674e82409872ebb9c53b6b74d2a93a4b3b69e1`. The amendment commit chain is
  `46fdf83bf2faa2d6a746b615d7b4bde2161ee1d6` (detail flattening),
  `5a93785d95c8b949fd14c5192377bea80e7ab635` (CMake/AGENTS/docs),
  `79674e82409872ebb9c53b6b74d2a93a4b3b69e1` (verification) and the completion commit.
  Because a file cannot contain its own commit hash, the final HEAD hash is reported in
  the handoff; section 49 records the commit chain and clean working-tree requirement.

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

Nineteen explicit first-party namespace declarations existed at the baseline and were
initially migrated to PascalCase. The owner amendment then eliminated the three
first-party `detail` sub-namespaces and moved their declarations into the owning domain
namespaces; sections 39–42 record the final inventory and visibility. Anonymous
namespaces and dependency namespaces `std`, `entt`, `Luau` and `lua` were preserved.

| Before | After |
|---|---|
| `ct` (root) | `CT` |
| `ct::core` | `CT::Core` |
| `ct::platform` | `CT::Platform` |
| `ct::content` | `CT::Content` |
| `ct::content::detail` | eliminated; moved to `CT::Content` |
| `ct::content_io` | `CT::ContentIO` |
| `ct::sim` | `CT::Sim` |
| `ct::sim::detail` | eliminated; moved to `CT::Sim` |
| `detail` (nested in `ct::sim`) | eliminated; moved to `CT::Sim` |
| `ct::scripting` | `CT::Scripting` |
| `ct::scripting::detail` | eliminated; moved to `CT::Scripting` |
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

## 17. Preserved filesystem and unnamespaced build identifiers

All 102 first-party C++ filenames and directory names remain unchanged; headers stay
under `include/ct/` with snake_case names such as `include/ct/content_io/` and
`src/content_io/`. Unnamespaced build targets (such as `ct_core`, `ct_content_io` and
`ct_format_check`), executable names (`gorgon-ritcher`, `gorgon-ritcher-headless`,
`ct_m3_content_demo`, `ct_m8_budget`), CLI options and environment variables retain
their established conventions. The owner amendment migrates all 13 first-party
namespaced target aliases from lowercase `ct::*` to PascalCase `CT::*`; see sections
43–45. `CMakeLists.txt` adds `include(Naming)` and the naming verification targets
(`ct_naming_check`, `ct_naming_verifier_tests`) only; the target dependency graph is
unchanged (section 44). C++ namespace organization and filesystem paths remain distinct.

## 18. Mechanical enforcement configuration

- `verification/naming/check_naming.py`: authoritative standalone, declaration-aware,
  deterministic structural verifier with no third-party Python dependency. It tokenizes
  first-party C++ while skipping comments, literals and raw strings, checks declaration
  categories and acronym/suffix rules, preserves external namespaces and reports
  `path:line:column`, identifier and violated rule. The owner amendment adds
  `detail-namespace`, `detail-namespace-reference`, `cmake-target-namespace-case`,
  `cmake-target-case`, `cmake-target-consistency` and `cmake-target-unknown` checks
  (section 47).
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
- `tests/boundary_checks.cmake`: rejects lowercase first-party C++ namespace
  declarations/qualified uses (`retired_cpp_namespace`), first-party `detail`/`Detail`
  namespace declarations/references (`retired_detail_namespace`) and lowercase `ct::`
  CMake target aliases/references, while retaining existing dependency boundaries and
  architectural include/link allowlists; see sections 25 and 47.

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
ct_naming_check: first-party C++ identifiers conform to naming conventions; first-party CMake namespaced targets conform to PascalCase CT conventions (319 declared type names, 13 CMake namespaced target aliases inspected)
```

The check is non-mutating, deterministic, scoped to `include/`, `src/`, `tools/` and
`tests/`, excludes vendored dependencies/build outputs and supports documented
path/identifier/rule exceptions with mandatory reasons. `ct_naming_verifier_tests`
reported `Ran 6 tests ... OK` after the amendment added detail/CMake cases.

## 20. Enforcement coverage

The verifier checks declarations and declarators for namespaces, classes, structs, enums,
unions, concepts, type aliases, free/member/static functions, named constants, enumeration
values, variables/parameters/structured bindings/lambda parameters, public/private/
protected data members and trailing underscores, template parameters, macros and
snake_case filenames/directories. The amendment additionally verifies lowercase C++
namespace declarations, first-party `detail`/`Detail` declarations and references,
lowercase `ct::` CMake targets/references, CMake target casing/domain consistency and
alias declarations in active CMake files, while ignoring comments, strings, historical
docs and third-party identifiers. It distinguishes declarations from comments and
strings, preserves external namespaces and language-mandated identifiers, and reports
actionable locations and rule names. The repository run inspected 319 declared type names
and 13 CMake namespaced target aliases and passed; the focused fixtures demonstrate both
conforming and violating declarations.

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
- CMake target verification is lexical over active `CMakeLists.txt`, `cmake/**/*.cmake`
  and `tests/**/*.cmake` files with comments stripped; it does not expand variables,
  generator expressions or dynamically constructed target names, and it does not scan
  historical docs or third-party CMake targets. Review those manually.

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

`AGENTS.md` contains the mandatory section titled exactly
`## C++ identifier naming conventions`. It records 19 numbered requirements after the
owner amendment: PascalCase namespaces including `CT`; prohibition of first-party
`detail`/`Detail` namespaces and equivalent catch-all namespaces (`Internal`, `Impl`,
`Private`, `Helpers`, `Utilities`); private implementation placement in private headers,
anonymous namespaces or the owning domain namespace; namespace organization not
substituting for visibility, linkage or architectural dependency enforcement; PascalCase
types/functions/constants/enumerators; lowerCamelCase variables and public members;
trailing-underscore private/protected data members; PascalCase template parameters;
UPPER_SNAKE_CASE macros; snake_case filenames, directories and filesystem paths;
unnamespaced build targets retaining their conventions; full acronym casing and lowercase
leading acronyms; proper-name and external-interface preservation; unnamespaced/external
contract preservation; first-party CMake namespaced targets/aliases using PascalCase
`CT::*` domain naming without lowercase aliases while preserving graph/linkage/include
visibility/compile definitions/third-party isolation; mandatory naming verification before
milestone completion (including detail and CMake checks); and documented justified
exceptions. It includes the required examples (`CT::ContentIO`, `EntityID`, `LoadROM()`,
`GetRNGState()`, `MaxVMHeapSize`, `entityID`, `romPath`, `rngState`, `hostAPIVersion`,
`vmHeapSize_`) and explicit prohibitions. Active namespace/target references elsewhere in
`AGENTS.md` were updated to `CT::*`; see section 46.

## 24. Authoritative engineering documentation amendments

Added and amended `docs/engineering/cpp-naming-conventions.md` covering the complete
naming table, acronym rules and vocabulary, proper names, constants versus ordinary
`const` variables, member suffix rules, language/external exceptions, filesystem/CMake
distinctions, the eliminated detail namespaces and their destination/linkage scope, the
complete 13-target CMake migration table, serialized/content token preservation,
correct/incorrect examples, enforcement configuration and rules, commands, prerequisites,
limitations, manual review and exception procedure. Updated `README.md` with `CT::*`
namespace and CMake target guidance, naming verification commands and layout; updated
`docs/engineering/engineering-reuse-and-duplication.md` to refer to `CT::Core` and
`CT::Sim::EntityStoreAccess`; the completion commit adds the verification-record link to
this report. Historical research records, frozen requirements and accepted milestone
reports were not rewritten.

## 25. Architectural boundary verification

`ct_m1_boundary_checks` passed in Debug, Release, ASan+UBSan and pinned offline
configurations as part of all 37 CTest cases. `tests/boundary_checks.cmake` rejects
retired lowercase first-party C++ namespace declarations and qualified uses with
`retired_cpp_namespace`, rejects first-party `detail`/`Detail` namespace declarations and
references with `retired_detail_namespace`, and rejects lowercase `ct::` CMake target
aliases/references in active build files, while preserving existing include-root
dependency allowlists, link/dependency direction and non-goal checks. Migrated `CT::*`
CMake names are distinguished from C++ namespaces. Dependency boundaries and
public/private header separation were not weakened.

## 26. Standing DRY review evidence

`python3 verification/dry/duplication_review.py --summary` reported
`normalized token window=28; cross-file candidates=2802` in the final amendment run
(2804 at initial migration completion). Token-window changes reflect namespace
flattening, CMake/doc updates and renamed identifiers, not new logic. Full candidate
output was inspected semantically: the amendment moves helpers into their owning
namespaces, updates visibility-preserving declarations and migrates namespaced targets;
it adds no C++ logic, helper, parser, wrapper or shared mechanism beyond Doxygen comments
on existing private content helpers. Existing shared mechanisms remain the authoritative
ones (`CT::Core`, private content/content_io/scripting helpers, `CT::Sim::EntityStoreAccess`,
test support helpers); no new unjustified duplication was introduced.

## 27. Focused naming-verifier tests

`verification/naming/test_check_naming.py` contains 6 passing tests:
`test_conforming_code_passes_and_external_interfaces_are_preserved`,
`test_bad_declarations_and_acronyms_fail_with_actionable_locations`,
`test_exception_manifest_documents_legitimate_exception`,
`test_exception_manifest_requires_a_reason`,
`test_detail_namespaces_and_references_are_rejected` and
`test_cmake_namespaced_targets_and_aliases_are_enforced`. The amendment tests cover
first-party `detail`/`Detail` declarations/references rejected while external
`entt::detail`, local `detail` variables, comments, strings and historical docs are
allowed; they also cover valid `CT::*` aliases/references and rejection of lowercase
`ct::*` aliases/references, inconsistent `CT::ContentIo` versus `CT::ContentIO`
capitalization and undeclared `CT::*` targets. Both `ct_naming_verifier_tests` and direct
Python execution passed with `Ran 6 tests ... OK`. The initial tests cover conforming
declarations, external `std`/`extern "C"` preservation, invalid declarations, acronym
violations including `Atb` versus `ATB`, enumerator/private-suffix violations,
documented exceptions and missing-reason rejection.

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

A fresh Release build directory `/tmp/ct_m8_naming_amend.r5eB8P` was configured with
`-DCT_DEPENDENCY_MODE=PINNED -DCT_ALLOW_DEPENDENCY_DOWNLOAD=OFF` and
`-DCT_DEPS_DIR="$PWD/.deps"` after the amendment. Configuration exit was 0; SDL3
3.4.22, EnTT 4.0.0 and Luau 0.751 were all reported as cached-source exact pins with
no configure download allowed. The clean build completed 410 steps with exit 0 and
CTest passed `37/37`; the temporary directory was removed afterward. The initial
migration used fresh directory `/tmp/ct_m8_naming_pinned.LHPlxZ` with the same result.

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

No reference output was regenerated or modified. The amendment's final Release verification
recomputed all nine reference outputs again with the exact commands, including
`--dump-trace` for M4 Storm Watch; all nine SHA-256 values matched the table above
byte-for-byte.

## 35. Remaining limitations

- Mechanical enforcement is a structural declaration verifier plus optional clang-tidy
  configuration; complex C++ constructs, macro-generated names, external ABI/callback
  boundaries and new acronyms/proper names require the documented manual review. Detail
  namespace and CMake target checks are lexical/declaration-aware and do not evaluate
  variables, generator expressions or dynamically constructed target names.
- clang-tidy is absent in the primary environment, so its configuration and local
  behavior were not run or verified.
- Sanitizer coverage is limited to first-party translation units; third-party code was
  not instrumented and LeakSanitizer detection was disabled.
- Verification was observed only on the primary Apple Silicon macOS arm64 platform; no
  claim is made for untested platforms. M8 owner acceptance remains pending and M9–M13
  and R7 remain unauthorized.

## 36. Confirmation of semantic neutrality

The migration (including the owner amendment) changed internal C++ identifier names,
removed first-party `detail`/`Detail` namespaces, migrated first-party namespaced CMake
target aliases and references, and updated corresponding active comments, Doxygen
references, documentation, formatting and naming-verification infrastructure only. It did
not change algorithms, ownership, control flow, gameplay semantics, serialized/
content-facing contracts, external APIs, unnamespaced build target names, target
dependency graphs, executable names, options, filenames or reference outputs. Final
Debug, Release, ASan+UBSan and fresh pinned-offline Release build/CTest configurations
all passed (37/37 each), the 6 focused verifier tests passed, the full validator,
regression, ROM and budget checks passed, and all nine deterministic reference hashes
matched unchanged. This is consistent with a semantically neutral owner-authorized naming
migration and amendment.

## 37. Local commits and clean working-tree status

Local commits, in order, all local with no push, force-push, amend or history rewrite:

| Commit | Subject | Scope |
|---|---|---|
| `d0a9cc14d32d47eb016bfbb969acab568fb6a537` | `Document first-party C++ identifier naming conventions` | `AGENTS.md`, `README.md`, naming convention and reuse docs |
| `387cc4dc3d5244e33e365a5e8e9e22f97fadcc0c` | `Migrate first-party C++ identifiers to the naming conventions` | 100 migrated C++ files under `include/`, `src/`, `tools/`, `tests/` |
| `bc35374f1982e0c92b0b685ecfc66b18180248df` | `Add mechanical C++ naming verification infrastructure` | `.clang-tidy`, CMake naming targets, boundary check, verifier and tests |
| `8ccf650f3148bf118fac5922d8d461e0ef8b93d6` | `Document M8 naming migration completion` | initial report and `README.md` verification-record link |
| `46fdf83bf2faa2d6a746b615d7b4bde2161ee1d6` | `Eliminate first-party detail namespaces` | 20 C++ files flattening content/simulation/scripting detail namespaces |
| `5a93785d95c8b949fd14c5192377bea80e7ab635` | `Migrate first-party CMake namespaced targets to CT naming` | `CMakeLists.txt`, `AGENTS.md`, `README.md`, naming convention and reuse docs |
| `79674e82409872ebb9c53b6b74d2a93a4b3b69e1` | `Extend naming verification for detail namespaces and CT targets` | verifier, verifier tests and boundary checks |
| completion commit (HEAD, parent `79674e82409872ebb9c53b6b74d2a93a4b3b69e1`) | `Document M8 naming migration owner amendment` | this report and final amendment evidence |

The working tree is clean after the completion commit. M8 formal owner acceptance is not
claimed; M9–M13 and R7 have not been started.

## 38. Owner amendment scope and superseding decisions

The owner amendment to the naming migration authorized eliminating first-party `detail`
sub-namespaces, migrating first-party namespaced CMake targets to PascalCase `CT::*`,
extending standing requirements and active documentation, extending mechanical
verification and extending this completion report. It preserved the initial migration
commits and all earlier verification discipline. No M9 work was authorized or started;
M8 owner acceptance remains pending.

Decisions applied throughout the amendment:

- Eliminated namespaces are not renamed to `Detail` and no catch-all replacement
  (`Internal`, `Impl`, `Private`, `Helpers`, `Utilities`) is introduced.
- Relocated declarations go to their owning domain namespace, with private headers,
  anonymous namespaces, access specifiers, internal linkage and existing module/dependency
  boundaries providing privacy. No private implementation type is newly exposed through a
  public header.
- The 13 actual first-party namespaced CMake aliases use PascalCase `CT::` domain names
  preserving target suffixes and distinctions (`CT::PlatformSDL`, `CT::ContentModel`,
  `CT::ContentIO`, `CT::App`, `CT::Headless`). No lowercase `ct::` compatibility aliases
  are retained.
- Underlying unnamespaced build targets, executables, options, environment variables,
  filenames, directories and third-party CMake targets keep their existing conventions.
- Third-party `detail` namespaces, historical research records and accepted historical
  milestone reports are not modified.

## 39. Amendment evidence 1: complete inventory of eliminated first-party detail namespaces

Three explicit first-party `detail` namespaces existed after the initial PascalCase
migration and were eliminated completely:

| Eliminated namespace | Files containing declarations | Relocated declarations |
|---|---|---|
| `CT::Content::Detail` | `src/content/content_text.hpp`; call sites in `campaign_definition.cpp`, `definition.cpp`, `field_definition.cpp`, `identity.cpp`, `presentation_definition.cpp`, `resolver.cpp` and `script_definition.cpp` | Constant `DiagnosticExcerptLimit`; helper functions `IsTokenChar`, `ValidLowerToken`, `ValidDottedTokens`, `ValidProfileName`, `HasAsciiControl`, `IsPathSegmentChar`, `ReferenceFamilyShapeValid`, `ReferenceTargetShapeValid`, `ReferenceShapeValid`, `DiagnosticExcerpt`, `CheckDefinitionFamily` and `ContentLimitError` (12 functions and 1 constant) |
| `CT::Sim::Detail` | Public forward declarations in `include/ct/sim/entity_store.hpp` and `include/ct/sim/simulation.hpp`; private declarations/definitions in `src/simulation/entity_store_access.hpp`, `src/simulation/entity_store_access.cpp` and `src/simulation/entity_store_internal.hpp`; references in `src/simulation/entity_store.cpp`, `src/field/field_world.cpp` and `src/battle/battle_session.cpp` | Forward declarations/types `EntityStoreAccess`, `EntityStoreState` and `SimulationAccess`; private types `LivePosition` and `EntityStoreState`; namespace-scope atomic `nextEntityStoreToken`; friend declarations and `using ComponentRegistry` reference |
| `CT::Scripting::Detail` | Private header `src/scripting/luau_infrastructure.hpp` and implementation `src/scripting/luau_infrastructure.cpp`; call-site `using` declarations removed from `src/scripting/event_runtime.cpp` and `src/scripting/rule_runtime.cpp` | Types `LuauAllocState` and `LuauVMSetup`; functions `LuauTrackedAlloc`, `LuauValidationError`, `LuauResourceError`, `LuauBoundedExcerpt`, `LuauRemoveGlobal`, `CreateSandboxedLuauVM` and `CompileLuauSource` (2 types and 7 functions) |

No other first-party `detail` or `Detail` namespace declarations or references remain in
first-party C++. Ordinary local variables named `detail` (for example in
`src/presentation/presentation.cpp`) and ordinary prose in comments are not namespaces.
Third-party `std`, `entt` and `Luau` detail namespaces are untouched. All closing
comments, Doxygen references, friends, using declarations and active documentation
references were updated to the owning namespaces.

## 40. Amendment evidence 2: destination namespace and linkage scope

| Eliminated namespace | Destination namespace | Destination files and linkage/visibility scope |
|---|---|---|
| `CT::Content::Detail` | `CT::Content` | Helpers moved into the private header `src/content/content_text.hpp`, outside the public `include/` hierarchy. The constant and helpers retain their existing `inline constexpr`/`constexpr`/`inline` definitions; no new public declaration or public header is added. Translation-unit-local helpers and anonymous namespaces elsewhere in the content module remain unchanged. |
| `CT::Sim::Detail` | `CT::Sim` | `EntityStoreAccess` and `SimulationAccess` definitions remain in private header `src/simulation/entity_store_access.hpp` (with `EntityStoreAccess::Resolve` in `src/simulation/entity_store_access.cpp`); `LivePosition`, `nextEntityStoreToken` and `EntityStoreState` remain in private header `src/simulation/entity_store_internal.hpp`. Public headers keep only minimal forward declarations of `EntityStoreAccess`, `EntityStoreState` and `SimulationAccess` in `CT::Sim` for friend declarations and PImpl ownership, with definitions kept private. |
| `CT::Scripting::Detail` | `CT::Scripting` | Types and declarations moved to private header `src/scripting/luau_infrastructure.hpp`; function definitions remain in `src/scripting/luau_infrastructure.cpp` with external linkage so both event and rule-hook runtime translation units share them. Removed `using Detail::*` declarations are replaced by direct calls in `CT::Scripting`; no replacement organizational namespace or anonymous wrapper was introduced. |

The `CT::Sim` friend declarations and PImpl member types now name the `CT::Sim` types
directly (`friend class EntityStoreAccess`, `friend class SimulationAccess`,
`std::unique_ptr<EntityStoreState> impl_`), preserving the same friendship and ownership
contract. `CT::Sim::EntityStoreAccess` is the private native access boundary documented in
`AGENTS.md`; EnTT remains private to `src/simulation/` and allowed private module headers.

## 41. Amendment evidence 3: naming collisions discovered and resolved

No first-party naming collisions were discovered during namespace flattening, so no
collision-specific renames were required. Publishing the check rather than assuming
cleanliness: every relocated type, function, constant and variable was compared against
declarations already in `CT::Content`, `CT::Sim` and `CT::Scripting`; the compiler checked
all redeclarations and overload resolution; friend declarations, `using` declarations,
argument-dependent lookup and unqualified calls were reviewed and the complete Debug,
Release, ASan+UBSan and pinned-offline builds compiled without ambiguity or lookup
failure. The relocated content helper names did not collide with public `CT::Content`
functions, the simulation access types are unique in `CT::Sim`, and the Luau
infrastructure names are unique in `CT::Scripting`. No replacement namespaces were
introduced to hide a collision.

## 42. Amendment evidence 4: public/private visibility preservation

- Public include headers remain the same set of files. `include/ct/sim/entity_store.hpp`
  and `include/ct/sim/simulation.hpp` only move the existing minimal forward declarations
  from `namespace Detail` into `CT::Sim` and update friends/PImpl references; no private
  class or struct definition is exposed in a public header.
- `src/content/content_text.hpp`, `src/simulation/entity_store_access.hpp`,
  `src/simulation/entity_store_internal.hpp` and `src/scripting/luau_infrastructure.hpp`
  remain private headers under `src/`, not part of the public include hierarchy.
- Existing C++ access specifiers, friend relationships, PImpl ownership, EnTT privacy,
  Luau privacy and dependency direction are preserved. No public API, header path,
  serialized contract or module boundary was changed.
- Linkage is preserved as described in section 40: inline/`constexpr` content helpers,
  private simulation types and access methods, and externally linked scripting
  infrastructure shared across translation units. No new conversion, serialization or
  third-party privilege was introduced.
- Doxygen documentation comments were added only to the existing private content helpers
  in `src/content/content_text.hpp` so the flattened private namespace remains fully
  documented under the existing `WARN_IF_UNDOCUMENTED`/`WARN_AS_ERROR` policy; this adds
  comments, not public declarations or behavior.

## 43. Amendment evidence 5: complete first-party CMake namespaced target migration inventory

All 13 first-party namespaced target aliases present in the baseline CMake definitions
were migrated. No other first-party `ct::*` alias exists in `CMakeLists.txt`, `cmake/` or
`tests/`.

| Previous target alias | Required and final target alias | Underlying unnamespaced target (unchanged) |
|---|---|---|
| `ct::core` | `CT::Core` | `ct_core` |
| `ct::platform_sdl` | `CT::PlatformSDL` | `ct_platform_sdl` |
| `ct::content_model` | `CT::ContentModel` | `ct_content_model` |
| `ct::content` | `CT::Content` | `ct_content` |
| `ct::content_io` | `CT::ContentIO` | `ct_content_io` |
| `ct::presentation` | `CT::Presentation` | `ct_presentation` |
| `ct::sim` | `CT::Sim` | `ct_sim` |
| `ct::scripting` | `CT::Scripting` | `ct_scripting` |
| `ct::field` | `CT::Field` | `ct_field` |
| `ct::battle` | `CT::Battle` | `ct_battle` |
| `ct::campaign` | `CT::Campaign` | `ct_campaign` |
| `ct::headless` | `CT::Headless` | `ct_headless` |
| `ct::app` | `CT::App` | `ct_app` |

Updated in the same migration: all 13 `add_library`/`add_executable` alias declarations;
all 37 `target_link_libraries` calls; all 11 `get_target_property(... LINK_LIBRARIES)`
dependency checks/allowlist blocks and their `STREQUAL` checks; `tests/boundary_checks.cmake`;
`README.md`, `AGENTS.md`, `docs/engineering/cpp-naming-conventions.md` and active build
instructions. No first-party export or installation configuration existed to update.
Third-party targets (`ct_dependency_sdl3`, `ct_dependency_entt`, `ct_dependency_luau` and
their upstream targets), unnamespaced first-party targets, executable output names,
options, environment variables, directories and filenames were not renamed.

## 44. Amendment evidence 6: target dependency graphs remain unchanged

The baseline `git show 8ccf650f3148bf118fac5922d8d461e0ef8b93d6:CMakeLists.txt` was
normalized only by replacing the 13 old alias tokens with their new `CT::*` tokens and
compared with the final `CMakeLists.txt`:

- Extracted aliases equal: all 13 mappings, including left-hand alias and right-hand
  underlying target.
- Extracted `target_link_libraries` calls equal: all 37 calls, including target, visibility
  keyword (`PUBLIC`/`PRIVATE`) and complete dependency list ordering.
- Dependency-allowlist `if(NOT dependency STREQUAL "...")` checks equal: all 10 target
  guard checks; all 11 `LINK_LIBRARIES` property queries equal.
- Zero other normalized CMake lines changed.

Thus target dependency edges, public/private linkage visibility, include visibility,
compile definitions and third-party isolation are unchanged; only the names of the 13
namespaced aliases and their references changed. CMake configured and built all four
verified configurations using the migrated names, and `ct_m1_boundary_checks` retained and
passed its dependency-direction/include-allowlist checks.

## 45. Amendment evidence 7: obsolete lowercase target aliases are absent

- Alias declarations in `CMakeLists.txt` contain exactly the 13 `CT::*` names listed in
  section 43; no lowercase `ct::*` declaration or active reference remains in
  `CMakeLists.txt`, `cmake/*.cmake` or `tests/*.cmake`.
- Mechanical verification inspected 13 CMake namespaced target aliases and reported zero
  `cmake-target-namespace-case`, `cmake-target-case`, `cmake-target-consistency` or
  `cmake-target-unknown` findings. The boundary check also scanned active build files for
  lowercase `ct::` tokens and passed.
- The repository search for lowercase `ct::` finds only intentional prohibition text,
  historical report evidence, documentation mapping tables, verifier rule code and
  regression-test fixtures; none is an active CMake alias or reference. The focused
  negative test confirms a lowercase `ct::` alias and reference are rejected, while the
  positive fixture confirms `CT::*` aliases pass.
- No legacy lowercase alias was retained for convenience. The unnamespaced `ct_*` names
  remain ordinary build targets, not `ct::*` aliases.

## 46. Amendment evidence 8: updated AGENTS.md requirements

`AGENTS.md` now explicitly establishes in its mandatory `## C++ identifier naming
conventions` section:

- First-party C++ namespaces use PascalCase, with root namespace `CT`.
- First-party CMake namespaced targets and aliases use the same PascalCase domain naming,
  with root namespace `CT` (`CT::Core`, `CT::ContentIO`, `CT::PlatformSDL`, `CT::App`,
  `CT::Headless`) and no lowercase `ct::*` aliases.
- First-party `detail` and `Detail` namespaces are prohibited.
- Equivalent catch-all namespaces (`Internal`, `Impl`, `Private`, `Helpers`, `Utilities`)
  must not be introduced to circumvent the prohibition.
- Private implementation mechanisms belong in private headers outside the public include
  hierarchy, translation-unit-local anonymous namespaces or the appropriate owning domain
  namespace.
- Namespace organization must not substitute for actual visibility, linkage or
  architectural dependency enforcement.
- Filesystem paths and unnamespaced build targets retain their established naming
  conventions (`include/ct/core/`, `ct_core`, `ct_format_check`).

The numbering now has 19 requirements: the original 18 naming categories remain covered
and point 17 establishes CMake target/domain naming and graph/linkage preservation, point
18 extends mandatory naming verification coverage, and point 19 keeps documented
exceptions. The `Naming, directories and targets` summary and `EnTT-first ECS` reference
were synchronized (`CT::Sim::EntityStoreAccess`). `docs/engineering/cpp-naming-conventions.md`,
`README.md` and `docs/engineering/engineering-reuse-and-duplication.md` were synchronized;
active docs distinguish migration mappings/prohibitions from obsolete lowercase usage.

## 47. Amendment evidence 9: updated naming enforcement coverage

The declaration-aware verifier `verification/naming/check_naming.py` now enforces:

| Rule | Coverage |
|---|---|
| `namespace-case` | Remaining first-party lowercase C++ namespace declarations (including `namespace detail`); external dependency namespaces are skipped. |
| `detail-namespace` | First-party `detail` and `Detail` namespace declarations; dependency namespaces such as `entt::detail` are excluded. |
| `detail-namespace-reference` | Qualified references and using directives naming eliminated first-party detail namespaces; ordinary local words/comments/strings and third-party references are not flagged. |
| `cmake-target-namespace-case` | Lowercase `ct::` CMake aliases and references in active CMake files. |
| `cmake-target-case` | Invalid PascalCase/acronym syntax for first-party `CT::*` namespaced targets. |
| `cmake-target-consistency` | Inconsistent capitalization between C++ `CT::*` domain namespaces and namespaced CMake targets (for example `CT::ContentIo` versus `CT::ContentIO`). |
| `cmake-target-unknown` | Undeclared first-party `CT::*` target/alias references. |

Scope and distinctions: C++ tokenization skips comments, literals and raw strings and
preserves third-party namespaces; CMake checks cover root `CMakeLists.txt`,
`cmake/**/*.cmake` and `tests/**/*.cmake`, strip comments, and parse actual
`add_library`/`add_executable` alias declarations and literal target tokens. Historical
documentation (`README.md`, migration records, research documents), generated/build files
and third-party sources are not treated as first-party declarations; the CMake lexical
limitation (no variable/generator-expression expansion) is documented. Focused tests
increased from 4 to 6 and cover detail declarations/references, external detail and
local words, CMake good/bad aliases/references, capitalization mismatch, undeclared
targets, comments and historical text. `tests/boundary_checks.cmake` adds
`retired_detail_namespace` and lowercase `ct::` build-file rejection while preserving all
existing include-root, dependency-direction, public/private and non-goal checks.

## 48. Amendment evidence 10: all nine deterministic reference-output hashes unchanged

All nine reference outputs were recomputed in the final Release build after the
amendment, using the exact campaign fixtures and commands (including `--dump-trace` for
M4 Storm Watch), and matched the recorded values byte-for-byte:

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

No reference output was regenerated or modified, and `campaigns/` is unchanged.

## 49. Final amendment verification gate and clean status

Observed final results after all amendment commits (commits A–C above, before this report
completion commit):

- Naming: `ct_naming_check` and direct `python3 verification/naming/check_naming.py`
  passed with `319 declared type names` and `13 CMake namespaced target aliases`
  inspected; `ct_naming_verifier_tests` and direct Python execution passed `6/6`.
- Boundary: `ct_m1_boundary_checks` passed in Debug, Release, ASan+UBSan and fresh pinned
  offline configurations; its final output confirmed include-root, core/platform/
  content/simulation/headless boundaries, dependency allowlist, CT C++/CMake naming and
  detail-namespace prohibition clean.
- Builds and tests: Debug, Release and ASan+UBSan builds exited 0 with `37/37` CTest
  cases passing each (`ASAN_OPTIONS=detect_leaks=0`); the fresh pinned-offline Release
  build in `/tmp/ct_m8_naming_amend.r5eB8P` configured with `CT_DEPENDENCY_MODE=PINNED`,
  `CT_ALLOW_DEPENDENCY_DOWNLOAD=OFF` and `CT_DEPS_DIR=$PWD/.deps` (SDL3 3.4.22, EnTT
  4.0.0, Luau 0.751 exact cached-source pins), built 410 steps and passed `37/37`, then
  was removed. ASan `compile_commands.json` had 243 entries: all 56 first-party
  translation units instrumented and 0/187 third-party entries instrumented; no
  third-party sanitizer coverage or LeakSanitizer claim is made.
- Documentation, formatting and whitespace: `ct_docs` exited 0 with the final Doxygen
  policy (after private helper comments were added); `ct_format_check` exited 0 with
  `102 first-party C++ files conform to .clang-format`; `git diff --check` passed.
- Integrity/regression evidence: research validator `605 checks executed: 605 passed,
  0 failed`; research-integrity unit tests `Ran 121 tests ... OK`; ROM library tests
  `Ran 34 tests ... OK`; DRY review `normalized token window=28; cross-file
  candidates=2802`; `ct_m8_budget` exited 0 with `m8-budget: all measurements completed`
  and the same profile, capacity, status-growth and limit observations as section 33
  (`trace_invariance=1` for both profiles). No file under `docs/research/` or
  `campaigns/` and no historical M1–M8 report was changed.
- Commit/status discipline: the amendment added only local commits
  `46fdf83bf2faa2d6a746b615d7b4bde2161ee1d6` (detail flattening),
  `5a93785d95c8b949fd14c5192377bea80e7ab635` (CMake target/AGENTS/docs) and
  `79674e82409872ebb9c53b6b74d2a93a4b3b69e1` (verification), followed by the local
  completion report commit. No push, force-push, amend or history rewrite was performed.
  The working tree is clean after the completion commit. M8 formal owner acceptance
  remains pending; M9–M13 and R7 have not been started.
