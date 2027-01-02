# M8 Engineering Consolidation and Standing DRY Verification

**Status:** engineering consolidation and full verification complete; **M8 owner acceptance
remains pending**. M1–M7 remain accepted. M9–M13 and R7 remain unauthorized.

## 1. Starting and final revisions

Starting revision: `4bb8051601896bc802cdcefcfdfffb58af0bfa62` (M8 battle completion
documentation). This refinement starts from that revision and does not reopen M8
functional acceptance. Local commits are listed in section 41; the final revision is the
documentation commit containing this report.

## 2. Review methodology

The review covered the entire first-party tree, not only M8 files. It combined:

1. Repository inventory of headers, sources, tools, tests and verification scripts.
2. Automated deterministic token-window candidate discovery with a temporary analysis
   script and the retained standard-library helper
   `verification/dry/duplication_review.py`.
3. Semantic inspection of implementation bodies, callers, ownership, diagnostics,
   ordering, serialization and security contracts.
4. Consolidation of confirmed equivalent mechanisms at the narrowest appropriate layer.
5. Focused regression coverage and the complete verification gate.

No new foundational dependency, external clone detector, universal schema, framework or
property bag was introduced.

## 3. Actual first-party source inventory

Inventory at completion: 127 non-binary files under `include/`, `src/`, `tools/`, `tests/`
and `verification/` (120 before refinement, plus 7 new files: private Luau infrastructure
header/source, private authored-parse helper, two shared test headers and the DRY reviewer
script/README). First-party C++ headers and sources under `include/`, `src/`, `tools/` and
`tests/` total 46,536 lines (down from 46,725). Modules inspected:

- `include/` and `src/`: core, platform, content, content IO, scripting, simulation,
  field, presentation, campaign, battle and app.
- `tools/`: headless runner, M3 content demo, M2 performance check and M8 budget tool.
- `tests/`: 21 focused executables plus CMake checks and shared harness files.
- `verification/`: research-integrity scripts/data, ROM synthetic tests, independent C
  hit-chance models and the new DRY candidate helper.
- CMake target/link allowlists and supporting verification infrastructure.

Vendored dependencies, build artifacts and protected research records were excluded from
modification.

## 4. Automated duplication candidate discovery

The retained helper normalizes comments, literals, preprocessor/using/namespace
declaration lines and reports deterministic cross-file windows of 28 tokens. At the
final revision it reports 2,789 raw overlapping windows
(`python3 verification/dry/duplication_review.py --summary`). This raw count is not a
quality metric: overlapping windows from one small repeated idiom produce many hits, and
declaration/idiom candidates require semantic rejection. The helper is a repeatable
candidate finder, not an acceptance threshold. Detailed output gives deterministic file
and token locations for manual inspection.

## 5. Semantic review methodology

Each significant candidate was inspected for source locations, existing implementations,
semantic similarities/differences, ownership and dependency implications, justification,
authoritative owner after refinement and verification requirements. Confirmed equivalents
were consolidated only when contracts matched. Similar code with different canonical
formats, security policies, diagnostics, ownership or failure behavior was deliberately
retained and documented in section 22. The review inspected callers and behavior, not only
names or declarations.

## 6. Confirmed duplication inventory

| # | Original source locations | Duplicated mechanism | Semantic differences | Disposition | Authoritative implementation after refinement | Verification evidence |
|---|---|---|---|---|---|---|
| 1 | `src/scripting/event_runtime.cpp`, `src/scripting/rule_runtime.cpp` | Luau allocator callback/state, byte accounting, peak tracking, limit checks | None; both enforce hard VM heap limits | Consolidated | `src/scripting/luau_infrastructure.{hpp,cpp}` `luau_tracked_alloc` / `LuauAllocState` | M5 memory tests, M8 memory-limit regression, full CTest |
| 2 | `src/scripting/event_runtime.cpp`, `src/scripting/rule_runtime.cpp` | Bounded excerpt normalization and validation/resource status construction | Runtime-specific error codes/messages only; category construction identical | Consolidated | `luau_bounded_excerpt`, `luau_validation_error`, `luau_resource_error` | Compile/load diagnostic tests, M5/M8 suites |
| 3 | `src/scripting/event_runtime.cpp`, `src/scripting/rule_runtime.cpp` | VM creation, restricted library removal, math RNG removal, `luaL_sandbox`, callback installation, memory-limit initialization | Event/rule interrupt policy and host exposure differ, not common setup | Consolidated | `create_sandboxed_luau_vm` in `luau_infrastructure.cpp` | M5 sandbox/resource tests, M8 sandbox regression, full CTest |
| 4 | `src/scripting/event_runtime.cpp`, `src/scripting/rule_runtime.cpp` | Compiler invocation/options, source-size check, compiled artifact bound, compile-error excerpt | Event accumulates per-script artifacts; rule stores one; shared per-source contract identical | Consolidated | `compile_luau_source` in `luau_infrastructure.cpp` | Compile-failure/size-limit tests M5/M8; hashes unchanged |
| 5 | `src/battle/battle_session.cpp`, `src/simulation/trace.cpp`, `src/content/resolved_content.cpp`, `tools/m3_content_demo.cpp` | Fixed-width 16-digit hexadecimal formatting | Battle tokens/rng state are lowercase; simulation/content/tool fingerprints uppercase | Consolidated with explicit case | `ct::core::hex_digit`, `append_hex_u64`, `hex_u64`; `sim::hex_u64` delegates | Shared-utility tests/static_assert, M8 hashes unchanged |
| 6 | `src/field/field_world.cpp`, `src/content/field_definition.cpp`, `src/content/presentation_definition.cpp` | Lowercase local-token validation | Different limit/context fields but identical grammar | Consolidated | `ct::content::is_valid_local_token` (`include/ct/content/identity.hpp`) | Static_assert invalid/valid cases, M3/M6/M7 tests |
| 7 | `src/content/campaign_definition.cpp`, `field_definition.cpp`, `presentation_definition.cpp` | Definition identity-family and content-limit diagnostics | Domain word in limit message; campaign helper's payload family was always equal | Consolidated | `detail::check_definition_family`, `detail::content_limit_error` (`content_text.hpp`) | Content validation tests passed; script special case retained |
| 8 | `src/content_io/presentation_parse.hpp`, `src/content_io/battle_parse.hpp` | Positive-u32, typed i64 and typed bool field parsing | Diagnostic line context identical once parameterized | Consolidated | `src/content_io/authored_parse_common.hpp` | Authored-content tests, M7/M8 headless hashes |
| 9 | `src/battle/battle_session.cpp` | Five near-identical `find_*` profile-definition scans | Only definition type/vector differed | Consolidated | Local typed `find_definition` template | M8 battle suite, budget, hashes |
| 10 | `tests/test_m2_common.hpp`, `tests/test_m3_common.hpp` | Test check/check_ok/check_error assertion helpers | M3 additionally has message substring assertion; macros/namespaces kept | Consolidated | `tests/test_check_support.hpp` with thin namespace aliases | All 37 CTest cases |
| 11 | Six tests and `tools/m8_budget/main.cpp` | Temporary directory, binary read/write, tree copy/replace-once fixtures | Directory collision prefixes differ; shared constructor takes explicit prefix | Consolidated | `tests/test_file_support.hpp` | M4–M8 tests and budget tool passed |
| 12 | `src/field/field_world.cpp`, `src/battle/battle_session.cpp` | Entity handle resolution and EnTT access already via `EntityStoreAccess` | Field/battle component/lifecycle policies differ | Reused existing owner; no new ECS layer | `ct::sim::detail::EntityStoreAccess` / EnTT | M6/M8 stale/foreign-handle and lifecycle tests |

## 7. Significant near-duplication candidates

- Repeated thin `validation_error`/`resource_error` wrappers across modules construct the
  same `Status::error` shape but bind module-specific categories/codes/messages; retained
  as intentional local diagnostic adapters.
- Content family block parsers repeat field-presence loops. Their required fields,
  duplicate rules, allowed keywords, collection limits and diagnostics differ; only
  scalar/typed field primitives were consolidated. The loops remain explicit by family.
- Test/tools have similar `report`/`require_ok` failure formatting; tool outputs and exit
  behavior differ and are small independent verification adapters.
- Field, presentation and battle run deterministic loops over ordered collections; their
  scheduling and mutation semantics differ and were not merged.
- Research/ROM Python verification scripts share path/config idioms; they remain
  independent verification paths intentionally separated from engine code.

## 8. Luau runtime infrastructure comparison

The event runtime and pure rule-hook runtime previously duplicated allocator accounting,
bounded text normalization, allocator-limit VM creation, identical restricted-global and
math-RNG removal, sandboxing, callback installation, source-size validation, compiler
options, compiled-byte limit checks, artifact ownership and compile-error extraction.
They differed in execution environment, contexts/coroutines/waits, host operations,
capability mediation, active-context interrupt callback, safepoint budget ownership,
top-level probing/loading, RNG access and mutation authority. Shared mechanisms moved to
private `src/scripting/luau_infrastructure.{hpp,cpp}`; execution engines stayed separate.

## 9. Shared Luau mechanisms introduced

- `LuauAllocState` and `luau_tracked_alloc` — byte/peak accounting, hard limit with
  sticky limit-hit flag and allocator-failure handling.
- `luau_bounded_excerpt`, `luau_validation_error`, `luau_resource_error` — bounded ASCII
  control replacement and structured `script.*` status construction.
- `luau_remove_global`, `LuauVmSetup`, `create_sandboxed_luau_vm` — common restricted
  library base, math RNG removal, `luaL_sandbox`, callback userdata/interrupt wiring,
  memory-limit activation and cleanup on failure.
- `compile_luau_source` — source-size check, compiler options, artifact allocation guard,
  empty/error artifact translation, per-artifact compiled limit and bytecode output.

## 10. Preserved runtime-specific security policies

Event runtime keeps host-owned scheduling, actor scope, coroutines, logical waits,
capability-mediated host operations, engine RNG access through `host.random`, context
invalidation, shared VM heap accounting, host callbacks and context interrupt budgets.
Rule runtime keeps bounded typed hook inputs/outputs, restricted environment without
host table, no RNG/OS/filesystem/native pointer access, no unrestricted engine mutation
and explicit hook failure. No shared mutable globals, combined VM or cross-runtime
communication was introduced. Focused regressions: M5 sandbox/capability tests and new M8
sandbox probe plus 4096-byte memory-limit activation test.

## 11. Field and battle ECS consolidation

Both domains already shared `sim::detail::EntityStoreAccess`, `EntityStore` ownership,
stable handle validation, registry access, deterministic ordering and EnTT storage. Field
actors/objects and battle participants retain distinct components, lifecycle, occupancy,
movement, targeting, pending-action invalidation and snapshot contracts. The only new
native consolidation is the battle profile definition lookup helper; no generic gameplay
abstraction, parallel ECS, inheritance hierarchy or property-bag replacement was added.

## 12. Content-ingestion consolidation

`authored_parse_common.hpp` now owns shared typed scalar field parsing
(`parse_i64_field`, `parse_bool_field`, `parse_positive_u32_field`) used by battle and
presentation families. Existing shared tokenizer, line validation, UTF-8 checks, quote
escaping and `reference_from_id` were reused. The file sorts before family parser
inclusions so clang-format ordering cannot break the private inclusion contract. Family
payload loops and validation differences are retained explicitly.

## 13. Validation and reference-resolution consolidation

Shared definition identity/limit helpers in `content_text.hpp` now serve campaign, field
and presentation guards. Existing `ContentId::parse`, `ContentReference` validation,
`reference_from_id` and package/resolver validation were reused unchanged. Script
definition identity validation intentionally retains its existing diagnostic precedence
(invalid identity reported as `content.definition_family_mismatch`) because M5 tests and
public diagnostics depend on it. `is_valid_local_token` became the single public
constexpr grammar for lowercase local tokens used by content, field identities and
presentation.

## 14. Canonical serialization and fingerprint consolidation

Existing `ct::core::Fnv1a64`/`fnv1a64`, `append_canonical_text` and `hex_u64` primitives
are reused. New `core::hex_digit`/`append_hex_u64`/`hex_u64` centralize fixed-width
hexadecimal formatting; battle's lowercase token/rng format and simulation/content's
uppercase format are preserved explicitly. Domain-specific escaping (content canonical
backslash escaping, event canonical escape, presentation percent field escaping) remains
separate because formats differ. No accepted fingerprint version or canonical format was
changed; all reference outputs match.

## 15. Campaign lifecycle consolidation

Campaign session lifecycle guards, content-reference checks, handover, failure
propagation, snapshot eligibility and pending-operation invalidation were reviewed. They
already reuse simulation, field, presentation, scripting and battle services. No second
lifecycle model or universal subsystem manager was added; accepted partial-mutation
failure semantics remain unchanged. Campaign content definition now uses shared
identity/limit helpers.

## 16. Presentation infrastructure review

Presentation lookup, capability validation/negotiation, fallback/refusal, ordered
timelines, scene retirement, resource-reference validation, text/locale resolution,
diagnostics and fingerprints were reviewed against content/campaign/simulation utilities.
Presentation already reuses core hash/text and content definitions. It keeps its distinct
canonical escape/field formats and presentation schedule; only local-token validation
reuses the shared content grammar. Presentation stays independent of authoritative
gameplay state and no rendering/audio backend was selected.

## 17. Standard-library replacements

No forced rewrites of clear loops were made. Existing standard-library use was retained
and extended: `std::find_if` for battle definition lookup, `std::in_range`/`<limits>` for
numeric safety, `<charconv>` for decimal parsing, `std::filesystem` error-code operations
in test fixtures, `std::string_view`/`span` non-owning views and standard containers.
Locale-sensitive `<cctype>` was not introduced; deterministic ASCII predicates remain
authoritative. Deterministic text/error helpers are `constexpr` where supported.

## 18. Approved dependency reuse

- EnTT remains the native ECS/registry/storage/view/query layer through the existing
  access boundary; no custom ECS recreation was added.
- Luau remains embedded through host-owned VMs/threads; shared compiler/allocator/sandbox
  setup uses Luau APIs directly rather than reimplementing them.
- SDL3 remains isolated in the platform boundary; no SDL3 headers or services entered
  simulation/content.
- No dependency was added for duplication detection or consolidation.

## 19. Constexpr and function-contract improvements

- `ct::content::is_valid_local_token` is `constexpr noexcept` with static_assert cases
  for valid, empty, uppercase, leading-digit, hyphen and space inputs.
- `ct::core::hex_digit` and `append_hex_u64` are `constexpr`; static_assert covers nibble
  case and runtime tests cover full 64-bit uppercase/lowercase formatting.
- Shared private helpers carry `[[nodiscard]]` where results are statuses or strings,
  `noexcept` only on non-allocating/index operations, documented parameters and
  preserved `std::move` semantics. No `noexcept` was added to allocating operations.

## 20. Ownership and lifetime improvements

`LuauVmSetup`/`create_sandboxed_luau_vm` centralize VM ownership failure cleanup: VM
creation exceptions are caught consistently (the rule runtime previously called
`lua_newstate` outside its local try block), failed post-creation limit setup closes the
VM, and callers receive a null VM on failure. Bytecode is owned by `std::vector<char>`
during compilation and moved into runtime-owned artifacts; the compiler artifact remains
guarded by a `unique_ptr` with `std::free`. Event teardown regression and all session
ownership/stale-handle tests pass.

## 21. Test and verification infrastructure consolidation

Shared `tests/test_check_support.hpp` provides assertion helpers used through the existing
`test_m2`/`test_m3` namespaces and macros; `test_m3_common.hpp` adds only its message
matcher alias. Shared `tests/test_file_support.hpp` provides prefixed-scope
`TemporaryDirectory`, `read_text`, `write_text`, `copy_tree` and `replace_once`; explicit
prefixes preserve parallel-CMake collision avoidance. Focused sandbox and memory-budget
tests were added to M8. Expected outputs and negative assertions were not weakened or
regenerated.

## 22. Significant intentionally retained duplication

- **Dual Luau execution engines:** event context/coroutine/wait/capability state machine
  and pure hook VM evaluation remain separate for distinct security/lifetime/scheduling
  contracts. Only common VM/compiler/allocator infrastructure is shared.
- **Different canonical formats:** content/event canonical escaping, presentation percent
  escaping, lowercase battle tokens and uppercase fingerprints intentionally differ.
- **Content family payload loops:** each family's required fields, duplicate handling,
  collection limits and diagnostics differ; forcing a generic block framework would add
  complex machinery and obscure contracts.
- **Field/battle ECS components and policies:** traversal/collision/actor lifecycle and
  battle movement/participant lifecycle/outcomes are different domain contracts.
- **Script identity diagnostic precedence:** script definitions report invalid identity
  as family mismatch by accepted contract; other content families report invalid identity.
- **Thin module error adapters:** local `validation_error`/`resource_error`/`limit_error`
  wrappers bind stable module codes/messages around `Status::error`; they are adapters,
  not duplicated algorithms.
- **Independent verification adapters:** M2/M3 test namespaces/macros, tool output
  helpers and Python research/ROM verification scripts preserve independent evidence
  paths and interfaces.

## 23. Shared implementation placement and rationale

- `src/scripting/luau_infrastructure.{hpp,cpp}`: private to the scripting module, shared
  only by its two runtime translations; compiled into `ct_scripting`; no public API.
- `src/content_io/authored_parse_common.hpp`: private content-ingestion header included
  in the parser anonymous namespace; no public schema.
- `src/content/content_text.hpp`: existing private content helper location, extended for
  family identity and limit diagnostics.
- `include/ct/content/identity.hpp`: public constexpr token predicate belongs with
  content identity grammar.
- `include/ct/core/text.hpp`: fixed-width hexadecimal formatting is domain-neutral core
  text functionality.
- `tests/test_check_support.hpp` and `tests/test_file_support.hpp`: test-only shared
  fixtures; the budget verification tool includes the latter relatively without exposing
  public engine API.
- `verification/dry/duplication_review.py`: repository-local verification aid, standard
  library only.

## 24. Architectural dependency preservation

Module link allowlists and include boundaries are unchanged except adding the private
scripting translation unit to `ct_scripting`. No new public dependency, no core-to-consumer
dependency, no third-party header leakage, no public/private header collapse and no SDL3
contamination occurred. Boundary and dependency-direction CTest checks pass.

## 25. Concrete defects discovered and corrected

- Rule-hook `initialize_vm` previously called `lua_newstate` outside a `try` block unlike
  the event runtime; shared VM setup now translates allocation exceptions consistently to
  `script.memory_budget_exhausted`/VM init failure and cleans up partial VM creation.
- The shared authored-parse header initially sorted after `battle_parse.hpp` under
  clang-format include ordering, making compilation depend on include order. Renaming it
  to `authored_parse_common.hpp` places it before all family parser headers and removes
  the coupling.
- Script-definition identity diagnostic precedence was identified during verification
  and preserved as an intentional contract rather than silently changed.
- No reference-output defect required correction; all hashes remained unchanged.

## 26. Performance measurements where applicable

No source-line count is claimed as a performance improvement. Shared Luau setup/compiler
logic runs once per script/runtime as before; per-hook invocation paths and allocation
patterns were not materially changed. `ct_m8_budget` shows identical semantic outcomes,
hook invocation counts, compiled bytes and semantic fingerprints. Safepoint counts and
current/peak VM allocation bytes retain normal run-to-run Luau/allocator variance.
Trace-disabled behavior remains free of tracing work and no per-tick snapshot/copy was
introduced.

## 27. Battle budget and capacity verification

Final Debug observations from `build/dev-debug/bin/ct_m8_budget`:

- CT: participants=4, ticks=29, actions_resolved=8, hook_invocations=1734, host_calls=0,
  safepoints≈54980, vm_bytes=523184, vm_peak_bytes=588672, compiled_bytes=2875,
  observations=66, semantic_bytes=5987, untraced_events=0, traced_events=225,
  traced_bytes=17060, trace_invariance=1, rng_streams=1, fingerprint
  `1E1739BA58F26187`.
- Civic: participants=5, ticks=5, actions_resolved=5, hook_invocations=425, host_calls=0,
  safepoints≈14800, vm_bytes=525232, vm_peak_bytes=557976, compiled_bytes=2681,
  observations=49, semantic_bytes=5925, untraced_events=0, traced_events=71,
  traced_bytes=5939, trace_invariance=1, rng_streams=1, fingerprint
  `5118D5A07BE10A5E`.
- Capacity: participants=64, pending=64, hook_invocations=1344, safepoints≈44301,
  vm_bytes≈521136–553880, vm_peak_bytes=586624, encounter_participants=64.
- Status growth: participants=2, active_statuses=16, status_changed_events=16,
  status_limit=64, hook_invocations=3935, safepoints≈124271.
- Limits unchanged: participants=256, statuses=64, actions=128, attributes=128,
  pending=256, ticks=10000, hook_calls_per_tick=100000, deltas_per_hook_output=256,
  rule_hook_calls=50000.

## 28. Source-size and duplication metrics where meaningful

29 existing files modified and 7 files added before this report/README update. The net
C++ line count decreased by 189 lines despite adding 603 lines of shared private
infrastructure, test helpers and the reviewer, showing removal of larger duplicate
blocks (not a quality threshold). The reviewer's raw window count is noisy and is not
used as a KPI. Authoritative duplication findings and dispositions are the matrix in
section 6 and retained list in section 22.

## 29. Focused regression tests

Existing M5 runtime tests cover both sandbox restrictions, capability denial, host RNG,
memory exhaustion, step budgets, teardown and session isolation. M8 tests now additionally
verify the consolidated rule sandbox has no `os`/`debug`/`print`/loaders/environment/RNG/
`host` access and that a 4096-byte memory limit fails activation with structured
`script.memory_budget_exhausted` before creating a session. New shared utilities have
compile-time token/hex checks and runtime formatting assertions. All prior battle,
handover, content, presentation and reproducibility tests remain.

## 30. Existing reference-output hash comparison

Accepted M8 reference outputs were not regenerated and match exactly:

- CT-compatible: `a4dec23b958405a1eca92039a4208093f372a20de71c6e57f0c84b02ed8a45de`
- Civic: `f5b360b3a836c91f7ce76343b2b2bd8e6b766e6b691b20fbc6dd5a2013c8495f`

All existing M2–M8 deterministic reference-output and reproducibility CTest checks pass
unchanged across Debug, Release, ASan+UBSan and clean pinned offline Release.

## 31. Debug, Release and sanitizer results

- Debug build and CTest: 37/37 passed.
- Release build and CTest: 37/37 passed.
- ASan+UBSan build and CTest (`ASAN_OPTIONS=detect_leaks=0`): 37/37 passed.
- Clean pinned offline Release build and CTest: 37/37 passed.
- M8 hashes identical in all four configurations.

## 32. Actual sanitizer coverage and disabled checks

Measured from `build/dev-asan/compile_commands.json`: **56/56 first-party translation
units are instrumented** with `-fsanitize=address,undefined` and
`-fno-sanitize-recover=all` (including the new `src/scripting/luau_infrastructure.cpp`);
**0/187 third-party translation units** are instrumented. Leak detection remains disabled
on macOS via `ASAN_OPTIONS=detect_leaks=0`, so leak freedom is not claimed. Verification
is limited to Apple Silicon macOS.

## 33. Clean pinned offline verification

A fresh clean directory `/tmp/ct-m8-consolidation-pinned` configured with
`CT_DEPENDENCY_MODE=PINNED -DCT_ALLOW_DEPENDENCY_DOWNLOAD=OFF` and local `.deps` sources
built Release and passed 37/37 CTest without network acquisition.

## 34. Doxygen and clang-format compliance

`ct_docs` completes with zero warnings; new public token/hex helpers and private shared
headers have complete documentation, and private/free helper documentation complies with
Doxygen rules. `ct_format_check` reports all first-party C++ files conform to
`.clang-format`.

## 35. Research-integrity and ROM synthetic results

Research validator: 605 checks executed, 605 passed. Research-integrity regression:
121 tests passed. ROM synthetic suite: 34 tests passed. Protected research corpus,
baseline and accepted ADR records were not modified.

## 36. Standing engineering convention updates

`AGENTS.md` now makes the reuse/duplication gate mandatory before implementation, during
implementation, before completion and in completion evidence. It remains concise and
points to the detailed procedure in
`docs/engineering/engineering-reuse-and-duplication.md`, which lists authoritative
owners, candidate discovery, semantic review, placement rules, intentional exceptions and
verification/evidence requirements.

## 37. Mandatory future DRY verification procedure

Every subsequent implementation milestone and substantial change must: inspect existing
primitives and authoritative owners before coding; avoid duplicating infrastructure for a
new domain; evaluate consolidation when a second equivalent implementation appears;
review added/modified code with the candidate helper plus semantic inspection before
completion; resolve unjustified duplication; document intentional retention; and include
the required reuse/duplication review in its completion report. Detailed steps are in
`docs/engineering/engineering-reuse-and-duplication.md`.

## 38. Verification tooling changes or rationale for omission

`verification/dry/duplication_review.py` was added using only the Python standard library.
It deterministically normalizes comments/literals, excludes includes/using/namespace
boilerplate, reports cross-file token windows with file/token locations, and has no
percentage threshold or automatic pass/fail verdict. `verification/dry/README.md`
documents invocation and semantic obligations. It is intentionally not a CTest gate;
reviewers run it and inspect candidates.

## 39. Remaining limitations and risks

The candidate detector reports many overlapping/boilerplate windows and is only a review
aid; semantic review remains mandatory. Some similar adapters and family parser loops are
intentionally retained and may look repetitive. The consolidation does not add gameplay
features, persistence, converter, editor, final rendering/audio backend, or original-game
fidelity. Active battle snapshots remain unsupported; third-party translation units are
not sanitizer-instrumented; leak detection is disabled; platform verification is Apple
Silicon macOS only. No statistical RNG or cross-platform claim is made.

## 40. Scope compliance

The refinement modifies only existing first-party implementation, shared infrastructure,
tests/tools, verification helper, engineering conventions and completion documentation.
It preserves M1–M7 acceptance, five-layer/module boundaries, EnTT/approved-dependency
ownership, deterministic simulation, diagnostics, research protection and M8 gameplay
behavior. It does not accept M8 on the owner's behalf and does not start M9; M8 owner
acceptance and M9–M13/R7 authorization remain pending.

## 41. Local commits and clean working-tree status

- `4bb8051` — starting M8 completion revision (not amended).
- `f8e6f90` — consolidate private Luau VM infrastructure.
- `ed64333` — consolidate shared core and content utilities.
- `eeaea90` — reuse shared typed lookup in battle session.
- `067453e` — consolidate test fixtures and add DRY candidate tool.
- `db22c3f` — establish mandatory DRY review gate.
- Final documentation commit — README and this completion report.

No push, force-push, amend, rebase or history rewrite was performed. The working tree is
clean after the final documentation commit.
