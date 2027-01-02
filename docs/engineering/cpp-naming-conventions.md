# First-Party C++ Identifier Naming Conventions

This document is the authoritative convention for first-party C++ identifiers in Gorgon
Ritcher. It supplements the standing requirements in `AGENTS.md` and records the
owner-authorized naming migration from the M8 engineering-consolidation baseline
`6f30b364d8c8a8406271f8ff179e439a605d56f0`. It does not modify the frozen requirements
baseline, accepted ADRs, historical research records or accepted milestone reports.
Historical M1–M8 reports retain their original wording and identifiers; this document is
a successor convention reference for active code and active engineering guidance.

## Authority and scope

The conventions apply to all first-party C++, including public headers, private headers,
implementation files, templates, concepts, type aliases, tools, tests and test support
utilities under `include/`, `src/`, `tools/` and `tests/`. They do not impose C++ naming
rules on Python, Luau, CMake, shell scripts or independently authored C verification models.
Those files retain their language-specific conventions, although references to migrated
C++ identifiers must be updated where they are documentation or source references.

The migration is semantically neutral. It changes internal C++ identifier names and
corresponding active documentation references, not algorithms, ownership, control flow,
serialized content, diagnostics, external APIs, CMake targets, executable names,
command-line options, environment variables or reference outputs.

## Complete naming convention table

PascalCase is also called UpperCamelCase. Ordinary variables use lowerCamelCase, not
snake_case. Private and protected ordinary data members keep one trailing underscore.

| Identifier category | Required convention | Examples |
|---|---|---|
| Namespaces | PascalCase | `CT::Battle`, `CT::ContentIO` |
| Classes | PascalCase | `BattleSession` |
| Structs | PascalCase | `LuauAllocState` |
| Enums and enumeration types | PascalCase | `ErrorCategory` |
| Unions | PascalCase | `SemanticValue` |
| Concepts | PascalCase | `Serializable` |
| Type aliases | PascalCase | `EntityID` |
| Free functions | PascalCase | `LoadROM()`, `CreateSession()` |
| Member functions | PascalCase | `GetEntityID()` |
| Static member functions | PascalCase | `CreateSession()` |
| Named constants | PascalCase | `MaxVMHeapSize`, `DefaultRNGSeed` |
| Enumeration values | PascalCase | `ResourceExhausted`, `Validation` |
| Local variables | lowerCamelCase | `participantCount` |
| Function parameters | lowerCamelCase | `entityID` |
| Lambda parameters | lowerCamelCase | `actionIndex` |
| Mutable globals and namespace-scope variables | lowerCamelCase | `activeSession` |
| Public data members | lowerCamelCase | `currentHP` |
| Private ordinary data members | lowerCamelCase + one `_` | `currentHP_`, `vmHeapSize_` |
| Protected ordinary data members | lowerCamelCase + one `_` | `currentHP_` |
| Template type parameters | PascalCase | `ValueType` |
| Non-type template parameters | PascalCase | `Capacity` |
| Template-template parameters | PascalCase | `TemplateType` |
| Macros | UPPER_SNAKE_CASE | `CT_ASSERT` |
| Header and source filenames | snake_case | `battle_session.cpp` |
| Directory names | snake_case | `src/content_io/` |

Do not introduce Hungarian notation, type prefixes, `m_` member prefixes or `k` constant
prefixes. Preserve meaningful concise identifiers such as `i`, `x`, `y`, `dx` and `dy`.

## Namespace migration

All first-party namespaces use PascalCase, including the root namespace `CT`. Anonymous
namespaces remain anonymous. Dependency-owned namespaces such as `std`, `entt` and
`Luau` are not renamed. Older namespace aliases are not retained as compatibility aliases.
Qualified names, aliases, using declarations/directives, friend declarations, template
specializations, Doxygen references, closing comments and architectural rules follow the
migrated names.

The current first-party namespace inventory is:

- Root and public module namespaces: `CT`, `CT::Core`, `CT::Platform`, `CT::Content`,
  `CT::ContentIO`, `CT::Sim`, `CT::Scripting`, `CT::Campaign`, `CT::Field`,
  `CT::Presentation`, `CT::Battle`.
- Private implementation detail namespaces: `CT::Content::Detail`, `CT::Sim::Detail`,
  `CT::Scripting::Detail`.
- First-party test support namespaces: `CT::TestCheck`, `CT::TestM2`, `CT::TestM3`,
  `CT::TestM3Support`, `CT::TestSupport`.

## Acronym capitalization

Acronyms and initialisms keep full uppercase spelling inside PascalCase and lowerCamelCase
identifiers, except when the acronym is the leading component of a lowerCamelCase
identifier. A leading acronym in lowerCamelCase is lowercased in full.

| PascalCase | lowerCamelCase |
|---|---|
| `ID` | `id` |
| `EntityID` | `entityID` |
| `ROMPath` | `romPath` |
| `ROMRevision` | `romRevision` |
| `VMState` | `vmState` |
| `VMHeapSize` | `vmHeapSize` |
| `RNGSeed` | `rngSeed` |
| `RNGState` | `rngState` |
| `BattleRNGState` | `battleRNGState` |
| `NPCDefinition` | `npcDefinition` |
| `NPCID` | `npcID` |
| `MaxHP` | `maxHP` |
| `CurrentMP` | `currentMP` |
| `UTF8String` | `utf8String` |
| `SDLWindow` | `sdlWindow` |
| `HostAPIVersion` | `hostAPIVersion` |
| `APIContext` | `apiContext` |
| `ECSRegistry` | `ecsRegistry` |
| `SHA256Digest` | `sha256Digest` |
| `CRC32Value` | `crc32Value` |
| `RGBAColor` | `rgbaColor` |
| `UIState` | `uiState` |
| `IOContext` | `ioContext` |

Correct function examples include `GetEntityID()`, `LoadROM()`, `ValidateUTF8()`,
`CreateVM()`, `InitializeSDL()`, `GetRNGState()`, `ResolveNPCAction()`,
`CalculateCRC32()` and `GetHostAPIVersion()`. Private and protected data members apply
the same rules before the trailing underscore: `entityID_`, `vmState_`, `rngSeed_`,
`romPath_`, `hostAPIVersion_`.

Incorrect examples include `GetEntityId()`, `LoadRom()`, `ValidateUtf8()`, `CreateVm()`,
`InitializeSdl()`, `GetRngState()`, `ResolveNpcAction()`, `GetHostApiVersion()`,
`rOMPath`, `vMState`, `rNGSeed`, `nPCDefinition`, `entityId` and `hostApiVersion`.
Do not mechanically interpret every short word as an acronym.

### Recognized acronym vocabulary

The verifier uses a documented, extensible vocabulary rather than a blanket capitalization
heuristic. The current vocabulary is:

`CT`, `ID`, `RNG`, `VM`, `NPC`, `ROM`, `UTF8`, `SDL`, `API`, `ECS`, `SHA256`, `CRC32`,
`RGBA`, `UI`, `IO`, `HP`, `MP`, `ATB`.

The vocabulary includes the active project initialisms observed in migrated identifiers
(`CT`, `ID`, `IO`, `API`, `UI`, `RNG`, `VM`, `SDL`, `NPC`, `UTF8`, `ATB`) and the owner-specified
project vocabulary retained for consistent extension (`ROM`, `ECS`, `SHA256`, `CRC32`,
`RGBA`, `HP`, `MP`). Fixed-width arithmetic suffixes such as `U8`, `U16`, `U24`, `U32` and
`U64` are treated as compound numeric-width words, not as acronyms. Additions require an
update to this section, the verifier vocabulary and focused verifier tests.

### Official proper names

Preserve meaningful official proper-name capitalization, including `Luau`, `EnTT` and
`FNV1a` (and the canonical first-party names `FNV1a64`, `FNV1a64Hasher`,
`FNV1a64OffsetBasis`, `FNV1a64Prime`). The verifier removes recognized proper names before
its acronym segmentation so that identifiers such as `LuauVM`, `EnTTRegistryValue` and
`FNV1a64Hasher` are not misread as acronym violations. Do not invent new proper-name
exceptions merely to bypass the convention.

## Constants and ordinary `const` variables

Named constants use PascalCase without a `k` prefix, whether declared with `constexpr`,
`static constexpr`, `inline constexpr` or another constant declaration. Examples:

```cpp
constexpr std::size_t MaxParticipants = 64;
constexpr std::size_t MaxVMHeapSize = 64 * 1024 * 1024;
constexpr std::uint32_t DefaultRNGSeed = 12345;
constexpr std::size_t MaxROMSize = 4 * 1024 * 1024;
```

Do not use `kMaxParticipants`, `max_participants` or `MAX_PARTICIPANTS` for named
constants. Ordinary variables that happen to be `const` for local immutability remain
ordinary lowerCamelCase variables:

```cpp
constexpr std::size_t MaxParticipants = 64;

const auto participantCount = participants.size();
const auto entityID = participant.GetID();
```

Static class constants use PascalCase without a trailing underscore. The private/protected
trailing underscore applies to ordinary data members, not named class constants. Preserve
existing constant evaluation, linkage, storage duration and initialization semantics; do
not add redundant `inline` to `constexpr` functions.

## Member suffix rules

Private and protected ordinary data members use lowerCamelCase plus exactly one trailing
underscore (`participantCount_`, `sessionID_`, `vmHeapSize_`). Public data members use
lowerCamelCase with no trailing underscore (`currentHP`, `entityID`). Static class constants
and local/namespace constants use PascalCase without a trailing underscore. The suffix is
part of the member name; acronym rules apply before it (`entityID_`, `hostAPIVersion_`).

## Language-mandated and external-interface exceptions

Do not rename language-mandated identifiers or identifiers required by external interface
contracts. Legitimate examples include:

- `main` entry points.
- Constructors and destructors, which follow their associated type names.
- C++ operator functions.
- Standard-library customization points requiring specific identifiers, notably
  `std::hash` specializations in `namespace std`.
- Required external callback or ABI symbols and `extern "C"` declarations.
- Override names mandated by external base classes.
- Standard iterator and range interface names where required by the relevant contract.

Do not introduce PascalCase wrappers around standard-library or third-party functions.
External namespaces `std`, `entt`, `Luau` and `lua` are preserved and excluded from
first-party declaration checks.

## Preserving external and semantic contracts

The migration must not alter established external contracts. Keep unchanged header and
source filenames, include paths, CMake target names and aliases such as `ct::core` and
`ct::content_io`, executable names, command-line options, environment variables, dependency
identifiers (SDL3, EnTT, Luau), serialized content identifiers, package namespaces,
content-family names, authored field names, Luau host API function names, capability tokens,
script entry-point names, diagnostic codes, canonical serialization tokens, trace event
names, fingerprint format identifiers, reference-output filenames and existing reference
outputs.

In particular, `namespace CT::ContentIO` does not rename paths under
`include/ct/content_io/`, the CMake target `ct::content_io` or serialized tokens.
Distinguish internal C++ identifiers from externally observable strings. Internal
enumerators renamed to PascalCase continue to serialize through their established external
token mappings; for example, a resource-exhausted enumerator may still serialize as
`resource_exhausted` where that is the contract. Do not perform indiscriminate textual
replacement.

## Representative complete example

```cpp
namespace CT::Scripting
{

constexpr std::size_t MaxVMHeapSize = 64 * 1024 * 1024;

enum class VMStatus
{
  Ready,
  Running,
  MemoryExhausted
};

struct LuauAllocState final
{
  std::size_t allocatedBytes{0};
  std::size_t peakBytes{0};
  std::size_t memoryLimit{0};
  bool limitEnabled{false};
  bool limitHit{false};
};

class LuauVM final
{
public:
  [[nodiscard]] constexpr VMStatus GetStatus() const noexcept
  {
    return status_;
  }

  [[nodiscard]] constexpr std::size_t GetVMHeapSize() const noexcept
  {
    return vmHeapSize_;
  }

  [[nodiscard]] constexpr std::uint64_t GetContextID() const noexcept
  {
    return contextID_;
  }

private:
  VMStatus status_{VMStatus::Ready};
  std::size_t vmHeapSize_{0};
  std::uint64_t contextID_{0};
};

} // namespace CT::Scripting
```

This example illustrates naming only; it does not authorize introducing those particular
classes, constants or interfaces.

## Mechanical enforcement and configuration

The repository provides two complementary mechanisms:

1. **Authoritative verifier:** `verification/naming/check_naming.py` is a standalone,
   non-mutating, declaration-aware structural tokenizer/parser with no third-party Python
   dependencies. It checks declarations, acronyms, private/protected suffixes, filenames
   and directory names across first-party C++ scopes, skips comments/literals/raw strings
   and dependency namespaces, and reports `path:line:column`, identifier and violated rule.
   Its focused regression tests are `verification/naming/test_check_naming.py`.
2. **Optional clang-tidy configuration:** `.clang-tidy` configures supported
   `readability-identifier-naming` options as a complementary compiler-aware check for
   teams where clang-tidy is installed. clang-tidy is not a mandatory runtime dependency
   and was not installed in the primary migration environment, so the supplementary
   verifier is the mechanical gate of record. The `.clang-tidy` file does not attempt to
   encode the project acronym vocabulary; generic CamelCase validation does not enforce
   the owner's acronym policy.

Verification commands (all non-mutating):

```sh
cmake --build build/dev-debug --target ct_naming_check
cmake --build build/dev-debug --target ct_naming_verifier_tests

# Direct invocation without configuring a build directory:
python3 verification/naming/check_naming.py --root .
python3 verification/naming/test_check_naming.py -v
```

`ct_naming_check` is an explicit custom target; ordinary engine builds do not require
Python. Python 3 (standard library only) is discovered from the system or supplied with
`-DCT_PYTHON_EXECUTABLE=/path/to/python3`; it is never downloaded. The target fails with a
clear diagnostic when Python is absent. The verifier excludes vendored dependencies,
generated artifacts and build outputs, and supports `--exceptions <manifest>` for
legitimate documented exceptions. Results are deterministic and source files are never
modified.

Optional clang-tidy use (when installed) can run `clang-tidy` against first-party
translation units using a compilation database, for example
`clang-tidy -p build/dev-debug path/to/file.cpp`. Do not claim clang-tidy results unless the
command was actually run with the local version; its configuration was written against
documented supported option keys but is not an ordinary build prerequisite.

## Tooling prerequisites

- `ct_naming_check` and `ct_naming_verifier_tests`: any Python 3 interpreter. No pip
  packages, network access, clang-tidy or compiler database are required.
- `.clang-tidy`: optional clang-tidy installation supporting the configured
  `readability-identifier-naming` options, plus a compile-command database if used through
  CMake. Not required for the migration gate.
- Doxygen and clang-format prerequisites remain governed by `README.md` and `AGENTS.md`.

## Known enforcement limitations and manual review

The supplementary verifier is a declaration-aware structural checker, not a full C++
compiler/Clang AST. Known limitations and required manual review are:

- **Acronym vocabulary coverage:** only the documented vocabulary is enforced. New
  domain initialisms or unusual acronym casing outside that vocabulary require an
  explicit vocabulary update plus tests; all-lowercase embedded acronyms without a case
  boundary (for example a hypothetical `entityid`) are not reliably distinguishable from
  ordinary words.
- **Preprocessor and macro-generated identifiers:** macro definitions are checked for name
  and parameter spelling, but preprocessor bodies, token-pasting, stringification and
  macro-generated declarations are not expanded. Review generated names manually.
- **Complex declarators and templates:** function-pointer/pointer-to-member patterns,
  unusual structured bindings, dependent qualified names, template specializations and
  library callback adapters may not be fully parsed. The compiler and focused review must
  catch residual cases; clang-tidy can help when available.
- **External interface boundaries:** first-party declarations matching external ABI,
  standard customization, dependency callback or override contracts need manual review if
  their identifiers do not follow first-party casing. Add a narrow documented exception
  rather than weakening the whole rule.
- **Comments and Doxygen text:** comments, strings, raw strings and serialized tokens are
  deliberately ignored by declaration checks. Manual review must keep active comments and
  Doxygen references synchronized with renamed identifiers without rewriting historical
  reports or external tokens.
- **clang-tidy behavior:** clang-tidy is absent in the primary environment. The
  `.clang-tidy` keys are supported documented options, but local toolchain behavior
  (including option fallbacks, acronym policy and macro contexts) was not mechanically
  verified; do not substitute it for `ct_naming_check`.

Manual review is mandatory for new acronyms/proper names, macro-generated names, external
interface exception requests and any naming change whose legality depends on a C++ lookup,
template or ABI context the structural verifier cannot resolve. Run both
`ct_naming_check` and `ct_naming_verifier_tests` before milestone completion and record
the actual observed results.

## Exception documentation procedure

Legitimate exceptions are recorded in `verification/naming/naming_exceptions.json`:

```json
{
  "version": 1,
  "exceptions": [
    {
      "path": "tests/example.cpp",
      "identifier": "required_external_name",
      "rule": "parameter-case",
      "reason": "Required identifier at an external callback boundary."
    }
  ]
}
```

Each entry must be an object with a non-empty `reason`. `path` is a repository-relative
path or `fnmatch` pattern; `identifier` is an exact identifier or `*`; `rule` is optional
and may name the diagnostic rule code (for example `parameter-case`, `acronym-case`,
`private-member-suffix`) or category and `*` matches all rules for that path/identifier.
Keep exceptions minimal and narrowly scoped; do not add blanket directory or wildcard
exceptions. Every exception must be reviewed with the code that needs it and removed when
no longer required. The current manifest contains no exceptions; external namespaces,
`main` and language-mandated identifiers are handled by the verifier without manifest
entries. Malformed manifest entries fail the check with a clear error.
