# Gorgon Ritcher

Gorgon Ritcher is a modern, hardware-independent, extensible, PC-class 2D JRPG engine.
Chrono Trigger is its initial reference game, fidelity target and supported content
profile, not its architectural foundation. Preserve the game, not the machine.

**Status:** M1 — Project Foundations accepted. M2 — Deterministic Core accepted by the
owner on 2027-01-01 at `a44720059f0ee0ce4c75ad159f2fb781fb772468`. M3 — Content
Identity, Resolution and Composition accepted by the owner on 2027-01-01 at
`2f570ecbd6e7c3ae2ab5172a9989b79e3a758dde`. M4 — Campaign Lifecycle and ROM-Free Authored
Campaign accepted by the owner on 2027-01-01 at
`a170f6dfd48313eb6db3a79f6174f5f34e04a4b1`. M5 — Host-Managed Event Execution and Luau
Integration, including its engineering refinement, accepted by the owner on 2027-01-01 at
`afacace256c8ee6aa1818160b219d93413738ed7`. M6 — Native Field, World, Actor and Interaction
Systems, including its preimplementation source-tree and C++23 engineering refinement,
accepted by the owner on 2027-01-01 at `888385342b8cec7bdd52289292ee2077afdfeaeb`. M7 —
Logical presentation, text, UI and audio service integration accepted by the owner on
2027-01-01 at `6c98e7665a4aca4da1b55e0c2e981294c4badae3`. M8 — Battle simulation and
replaceable gameplay rules, including the authorized engineering consolidation, standing
DRY review gate and first-party C++ naming migration, was accepted by the owner on
2027-01-02 at `7a1348f7436f7de24a12a879a2783c0e80a1c1a5` (see
[M8 owner acceptance](docs/engineering/M8-owner-acceptance.md)). M9 — Semantic Persistence,
Profile Compatibility and Migration was accepted by the owner on 2027-01-02 at
`a2a36478091cc4247577e20f16cdf294a0471405` (see
[M9 owner acceptance](docs/engineering/M9-owner-acceptance.md)). M10 — Offline ROM Conversion
and Native Content Production implementation, verification and documentation are complete;
M10 formal acceptance remains an owner decision, and M11–M13 and R7 remain unauthorized. No
production rendering backend, audio backend, editor or integrated Chrono Trigger profile exists;
the M10 converter is an offline content-production tool only. M2 provides the reusable deterministic simulation foundation; M3 adds the reusable
content identity, resolution, composition and immutable resolved-content foundation with
synthetic verification fixtures; M4 adds typed campaign content, editable ROM-free
authored content ingestion, campaign bootstrap/lifecycle/progression and an independently
authored demonstration campaign; M5 adds host-managed Luau event execution with
deterministic scheduling, continuations, capability grants, sandboxing, resource budgets,
diagnostics and a scripted demonstration campaign; M6 adds generic authored field/world
content and an EnTT-backed native field runtime with traversal, collision, actor/object
lifecycle, deterministic field interactions, scene handover and an independently authored
field slice campaign; M7 adds backend-neutral logical presentation content and services,
deterministic capability negotiation, logical text/UI/audio timelines and a replaceable
headless provider seam for the independently authored presentation slice campaign; M8 adds
a generic native EnTT battle simulation, replaceable typed gameplay rules profiles, a pure
capability-mediated Luau rule-hook host API v4 capability, campaign/field/presentation
integration, two independently authored battle slices and measured capacity/budget evidence; M9 adds provisional canonical semantic saves, versioned
namespaced package state, explicit compatibility and bounded transactional migrations, staged slot
publication/recovery with fault injection, semantic campaign/field/battle/presentation/RNG
integration, two-profile and authored-extension demonstrations, headless persistence commands and
resource calibration; M10 adds the separately built offline converter with verified source identification,
bounded extraction, strict field-layout structural validation, typed semantic modeling, deterministic
editable native content emission, provenance/coverage/diagnostics, structured staged
validation/publication and recovery reporting, synthetic verification, and non-payload local
actual-ROM verification covering conversion, actual content editing, repeated ROM/converter-denied
startup and sandboxed save/load.

**License:** AGPL-3.0 (see [LICENSE](LICENSE)). Third-party dependency notices are in
[third_party/README.md](third_party/README.md) and `third_party/licenses/`.

## Requirements

Verified primary reference platform: Apple Silicon macOS with Apple Clang C++23,
CMake 4.5.2 and Ninja 1.13.2 (see the [M1 foundation report](docs/engineering/M1-project-foundations.md)
for exact observed versions). Minimum declared build requirements are CMake 3.28, Ninja
and a C++23-capable compiler. Windows x86-64 and Linux x86-64 are planned reference
platforms; they are not yet configured, built or tested.

## Clean checkout setup and build

Dependency resolution uses the system-first, cached-source reuse, pinned-fallback
policy (`CT_DEPENDENCY_MODE`, default `AUTO`). It prefers a compatible installed or
explicitly supplied local dependency, then verified cached sources or archives, then
pinned SHA256-verified acquisition. `SYSTEM` requires installed dependencies only;
`PINNED` uses exact pins from verified cache or permitted acquisition; `OFFLINE` uses
installed or cached dependencies without network access. Reference pins (SDL3 3.4.22,
EnTT 4.0.0, Luau 0.751) are reproducibility/fallback references, not automatic
compatibility bounds: compatible versions are validated by API, target and
representation probes (see [third_party/README.md](third_party/README.md) for validation
criteria, compatibility boundaries and provenance). No dependency sources or build
outputs are committed.

For an explicit project-local pinned acquisition before configuring (the pinned
reference workflow), run:

```sh
cmake -P cmake/AcquireDependencies.cmake
cmake --preset dev-debug
cmake --build --preset dev-debug
ctest --preset dev-debug
```

To reproduce the exact pinned baseline offline from the verified cache:

```sh
cmake -S . -B build/pinned-offline -G Ninja \
  -DCT_DEPENDENCY_MODE=PINNED -DCT_ALLOW_DEPENDENCY_DOWNLOAD=OFF
cmake --build build/pinned-offline
ctest --test-dir build/pinned-offline --output-on-failure
```

Available presets are `dev-debug`, `dev-release` and `dev-asan` (AddressSanitizer and
UndefinedBehaviorSanitizer on first-party targets). Replace `dev-debug` in the commands
above with either other preset to configure, build and test it.

Run the minimal foundation executable:

```sh
./build/dev-debug/bin/gorgon-ritcher --headless
./build/dev-debug/bin/gorgon-ritcher --help
```

The executable initializes and shuts down the SDL3 lifecycle boundary and requires no
graphical window or display. Headless behavior is also the default when no option is
given; `--headless` is accepted explicitly. An unknown option prints usage to stderr and
exits with status 2.

Run the deterministic headless simulation runner (the default scenario links only
`CT::Sim`, `CT::Content` and `CT::Core`; the executable also hosts the authored-campaign
and scripted-event modes below, using `CT::Scripting` only for scripted campaigns; no
SDL3, display, audio device, network, ROM or converted content; non-scripted campaigns
create no Luau VM):

```sh
./build/dev-debug/bin/gorgon-ritcher-headless --ticks 8 --seed 42 --dump-trace
./build/dev-debug/bin/gorgon-ritcher-headless --help
```

The runner executes a bounded synthetic scenario and prints tick count, retained trace-event
count, dropped trace count, alive entity count, synthetic counter, canonical semantic state
fingerprint and canonical diagnostic trace fingerprint. It enables bounded tracing
(`max_events=1024`) explicitly for this verification scenario; ordinary simulation
tracing defaults to disabled. `--dump-trace` also prints the canonical per-event trace
text. Invalid arguments print usage to stderr and exit with status 2.

Run the ROM-free headless M3 content demonstration (synthetic authored content only;
links only `CT::Content`, `CT::ContentModel` and `CT::Core`; no SDL3, Luau, display,
audio device, network, ROM or converted content):

```sh
./build/dev-debug/bin/ct_m3_content_demo
```

The demo resolves three packages from three contributors with explicit dependencies,
cross-definition references, content addition, replacement and ordered overlays. It
prints the content revision, semantic/provenance fingerprints, definitions and
contributor composition history, then demonstrates refusal of malformed identity,
overlapping composition and unresolved-reference inputs. CTest runs
`ct_m3_content_demo` and `ct_m3_content_demo_reproducibility`.

Run the ROM-free independently authored campaign demonstration (`campaigns/aurora_expedition/`,
plain editable `*.ctpkg` text packages; links `CT::Campaign`, `CT::ContentIO`,
`CT::Sim`, `CT::Content`, `CT::ContentModel` and `CT::Core`; non-scripted campaigns
create no Luau VM and need no SDL3, display, audio device, network, ROM or original-game
assets):

```sh
./build/dev-debug/bin/gorgon-ritcher-headless \
  --campaign-root campaigns/aurora_expedition \
  --campaign-id aurora.expedition:campaign.definition/aurora_expedition \
  --seed 42 \
  --input scout_tide --input gather --input prepare --input climb --input raise_beacon

./build/dev-debug/bin/gorgon-ritcher-headless \
  --campaign-root campaigns/aurora_expedition \
  --campaign-id aurora.expedition:campaign.definition/aurora_expedition \
  --seed 42 --input gather --input prepare --input ford

./build/dev-debug/bin/gorgon-ritcher-headless \
  --campaign-root campaigns/aurora_expedition \
  --campaign-id aurora.stormwatch:campaign.definition/storm_watch \
  --seed 43 \
  --input scout_tide --input gather --input prepare --input climb --input shelter
```

The base campaign succeeds through the summit branch (`dawn_discovery`), the missing
tide reading refuses `ford` with `campaign.condition_unmet`, and the composed Storm
Watch variant refuses `climb` under its storm advisory and completes through its
`shelter` outcome. Add `--dump-trace` to print canonical per-tick transition,
condition/effect and outcome observations. The campaign directory is editable text:
changing a progression effect, condition, initial value or outcome in `*.ctpkg` changes
behavior without recompiling `gorgon-ritcher-headless` (verified by CTest
`ct_m4_authored_content`, `ct_m4_campaign` and `ct_m4_headless_reproducibility`).

Run the ROM-free independently authored scripted campaign demonstration
(`campaigns/scripted_expedition/`, editable `.ctpkg` packages and external `.luau`
sources; links `CT::Campaign`, `CT::Scripting`, `CT::ContentIO`, `CT::Sim`, `CT::Content`,
`CT::ContentModel` and `CT::Core`):

```sh
./build/dev-debug/bin/gorgon-ritcher-headless \
  --campaign-root campaigns/scripted_expedition \
  --campaign-id 'scripted.expedition:campaign.definition/expedition' \
  --seed 42 \
  --grant 'scripted.expedition:script.definition/beacon_ritual=state.read,state.write,actor.inspect,rng.draw,wait.request,time.read' \
  --grant 'scripted.expedition:script.definition/tide_probe=state.read' \
  --grant 'scripted.expedition:script.definition/echo_parent=state.read,event.emit' \
  --grant 'scripted.expedition:script.definition/echo_child=state.write' \
  --event scripted_denied --event scripted_fault --event-actor scripted_ritual \
  --event scripted_echo --advance 1 --input scout --advance 1 --advance 1 \
  --input pack --dump-trace
```

The demo exercises host-managed event dispatch, capability grants and denial (including
failed contexts), actor wait/resume across logical ticks, nested event emit, campaign
state mutations, flags, trace output and deterministic session fingerprints. Typed
`script.definition` and `event.definition` content families reference editable `.luau`
sources ingested only when referenced; source edits change behavior without recompiling
the executable (verified by CTest `ct_m5_runtime`, `ct_m5_content`, `ct_m5_campaign`,
`ct_m5_headless_demo` and `ct_m5_headless_reproducibility`). Scripts run in an
in-process Luau sandbox with host-owned capability checks and resource budgets; this is
not OS process isolation or production security certification. Full contracts, decisions,
evidence and limitations are in the
[M5 engineering report](docs/engineering/M5-scripting-execution.md).

Run the ROM-free independently authored field slice demonstration
(`campaigns/field_slice/`, editable `.ctpkg` spatial content and external `.luau` field
interaction scripts; links `CT::Field`, `CT::Campaign`, `CT::Scripting`, `CT::ContentIO`,
`CT::Sim`, `CT::Content` and `CT::Core`; EnTT headers remain private to `CT::Field`):

```sh
./build/dev-debug/bin/gorgon-ritcher-headless \
  --campaign-root campaigns/field_slice \
  --campaign-id 'field.slice:campaign.definition/expedition' \
  --seed 42 \
  --grant 'field.slice:script.definition/guide_talk=field.read,state.read,state.write,actor.inspect,time.read,wait.request' \
  --grant 'field.slice:script.definition/barrier_toggle=field.read,field.write,state.write,actor.inspect' \
  --grant 'field.slice:script.definition/crate_toggle=field.read,field.write' \
  --grant 'field.slice:script.definition/keeper_talk=field.read,state.write,time.read,wait.request' \
  --grant 'field.slice:script.definition/bell_ring=field.read,state.write,time.read,wait.request' \
  --field-move east --field-interact-object crate \
  --field-move east --field-move east --field-move north --field-move west \
  --field-move south --field-move south --field-move east --field-move east \
  --field-interact-object barrier --field-interact-actor guide \
  --advance 1 --advance 1 --field-interact-actor guide \
  --field-leave-actor guide \
  --field-move east --field-move east --field-move east \
  --field-move north --field-move north --field-interact-actor keeper \
  --advance 1 --field-interact-object bell --field-leave-object bell \
  --field-handover camp 1 1 --field-move east \
  --field-handover shrine 3 1 --field-handover shrine -1 1 \
  --field-handover shrine 1 1 --dump-trace
```

The demo exercises two connected authored places, tile and actor/object collision,
state-dependent object interactions, a yielding/resuming field interaction, actor and
object leave-play with continuation invalidation, explicit handover, retained persistent
state and deterministic field/event traces. Authored spatial and script edits change
behavior without recompiling the executable (verified by CTest `ct_m6_field` and
`ct_m6_headless_reproducibility`). Full contracts, decisions, verification evidence and
limitations are in the
[M6 field/world/actor report](docs/engineering/M6-field-world-actors.md); the preceding
source-tree and C++23 refinement is recorded in the
[M6 preimplementation refinement report](docs/engineering/M6-preimplementation-refinement.md).

Run the independently authored logical presentation slice demonstration
(`campaigns/presentation_slice/`, editable `.ctpkg` presentation content and host API v3
script; links `CT::Presentation`, `CT::Campaign`, `CT::Field`, `CT::Scripting`,
`CT::ContentIO`, `CT::Sim`, `CT::Content` and `CT::Core`):

```sh
./build/dev-debug/bin/gorgon-ritcher-headless \
  --campaign-root campaigns/presentation_slice \
  --campaign-id 'presentation.slice:campaign.definition/night_show' \
  --seed 42 --presentation-locale en \
  --grant 'presentation.slice:script.definition/presenter=presentation.emit,time.read' \
  --event present_scene --input begin_show \
  --field-move east --field-move east --field-move east --field-move east \
  --field-handover camp 1 1 --input finish_show --dump-presentation
```

Without `--presentation-capability` options the headless runner uses the
`headless_full` provider, which declares all core, standardized and modern capabilities
plus `studio.parallax_boost`. Repeatable `--presentation-capability <token>@<version>`
options select a custom provider for explicit fallback and refusal verification;
`--presentation-locale` selects the requested locale. The demo exercises multi-layer
logical composition, parallax, animation and effects, localization with font fallback,
UI focus state, a sequence-capable audio cue timeline, explicit capability requirements,
declared fallback, required-capability refusal and field handover retirement. Authored
presentation edits change observable output without recompiling the executable (verified
by CTest `ct_m7_presentation` and `ct_m7_headless_reproducibility`). Full contracts,
decisions, verification evidence and limitations are in the
[M7 logical presentation report](docs/engineering/M7-logical-presentation.md), with
M7-local resolutions in
[M7 deferred decisions](docs/engineering/M7-deferred-decisions.md). No final rendering or
audio backend, original assets or original music playback is selected or implemented.

M8 battle simulation and replaceable gameplay rules are implemented and verified on the
Apple Silicon macOS scope. Headless battle mode runs the independently authored
`campaigns/battle_ct_slice` (ATB) and `campaigns/battle_civic_slice` (round) profiles with
`--battle-provider`, `--battle-encounter`, `--seed`, `--battle-ticks` and
`--grant <script>=rules.hook`; deterministic reference hashes are checked by CTest
`ct_m8_headless_reproducibility` (CT
`a4dec23b958405a1eca92039a4208093f372a20de71c6e57f0c84b02ed8a45de`, civic
`f5b360b3a836c91f7ce76343b2b2bd8e6b766e6b691b20fbc6dd5a2013c8495f`). Capacity and
resource-budget observations are produced by `build/dev-debug/bin/ct_m8_budget`. Full
contracts, R6-DEC-015 resolution, evidence and limitations are in the
[M8 battle gameplay report](docs/engineering/M8-battle-gameplay-rules.md) and
[M8 deferred decisions](docs/engineering/M8-deferred-decisions.md). The engineering
consolidation review (shared private Luau/content/test infrastructure, defensive defect
fixes, full verification and the standing reuse/duplication gate) is recorded in
[M8 engineering consolidation](docs/engineering/M8-engineering-consolidation.md), with
the ongoing procedure in
[engineering reuse and duplication review](docs/engineering/engineering-reuse-and-duplication.md)
and candidate helper `verification/dry/duplication_review.py`. M8 was accepted by the
owner on 2027-01-02 at `7a1348f7436f7de24a12a879a2783c0e80a1c1a5`; M9 was subsequently
accepted and M10 authorized. No final universal rules API, editor or original-game profile is
implemented.

M9 persistence is implemented, corrected and verified on the Apple Silicon macOS scope. Headless
semantic save demonstrations use `build/dev-debug/bin/gorgon-ritcher-persistence` commands
`create`, `inspect`, `load`, `continue`, `compatibility`, `migrate`, `recover` and `diagnostics`
over independently authored ROM-free fixtures (`campaigns/persistence_ct_slice`,
`persistence_civic_slice`, `persistence_field_slice`, `persistence_presentation_slice`,
`persistence_migration_v1`/`persistence_migration_v3`). Exact commands, expected outcomes, fixture
identities, output sizes and SHA-256 reference hashes are documented in sections 56–57 and 70 of
the [M9 semantic persistence report](docs/engineering/M9-semantic-persistence.md) and the
[M9 persistence closure report](docs/engineering/M9-persistence-closure.md), which records the
owner-authorized retained package-version provenance correction, structured publication outcomes
and updated M9 references. Publish/recover output includes an explicit structured `publication`
record (pre-commit failure, committed sync failure/unsupported/success, actual generation,
recoverability and retry semantics); committed synchronization failure exits `3` without automatic
rollback. Deterministic headless references are checked by CTest `ct_m9_headless_reproducibility`,
focused positive, provenance-lifecycle, negative, isolation and publication/recovery fault tests by
`ct_m9_persistence`, and resource calibration by `ct_m9_budget`. The provisional M9-local
resolution of R6-DEC-016 is in [M9 deferred decisions](docs/engineering/M9-deferred-decisions.md);
the format is not declared a final permanent production save format. M9 was formally accepted by
the owner on 2027-01-02 at `a2a36478091cc4247577e20f16cdf294a0471405`; see
[M9 owner acceptance](docs/engineering/M9-owner-acceptance.md). M10 is authorized; M11–M13 and R7
remain unauthorized.

M10 offline ROM conversion and native content production are implemented and verified on the
Apple Silicon macOS scope, including the targeted converter correction and closure verification
recorded in [M10 converter closure](docs/engineering/M10-converter-closure.md). The separately
built `build/dev-debug/bin/gorgon-ritcher-converter` provides `identify`, `convert`, `validate`,
`provenance`, `coverage` and `diagnostics` over the authorized US revision only; output is staged,
validated through ordinary authored-content ingestion/resolution/metadata validation and published
by rename with structured publication, backup/recovery, cleanup and retry-state reporting.
Existing output requires explicit `--replace`; recoverable backups are reported and block unsafe
retries. Strict layout validation refuses incomplete, overlong, truncated or trailing layout data
while retaining conservative `#` representation for valid layouts with unsupported collision
semantics. Converted content uses existing `ct-authored-content-v1` packages, `ct.us` native
identities, generated Luau event/rule scaffolds and non-payload `conversion/` provenance, coverage,
diagnostics and summary artifacts; author edits are reported by validation as modified artifacts
without invalidating provenance mapping. Runtime, headless and persistence targets do not link
converter libraries; ordinary startup never triggers conversion or requires the ROM, converter or
research corpus. Synthetic fixtures, layout/publication regressions and deterministic references
are checked by CTest `ct_m10_converter`; resource observations are produced by `ct_m10_budget`
(optional `--rom` measurements require the authorized local image). Local actual-ROM verification
is separate from ordinary tests:

```sh
python3 verification/rom/verify_m10_actual_conversion.py \
  --converter build/dev-debug/bin/gorgon-ritcher-converter \
  --headless build/dev-debug/bin/gorgon-ritcher-headless \
  --persistence build/dev-debug/bin/gorgon-ritcher-persistence \
  --rom "$HOME/Downloads/Chrono Trigger (USA).sfc"
```

It emits non-payload aggregates only and checks deterministic conversion, validation, provenance,
coverage, actual native text editing observed by the unchanged runtime without reconversion,
repeated headless launches and save/load under macOS sandbox denial of ROM, corpus and converter
access, package immutability, link independence and structured publication outcomes. Converted
artifacts
must remain outside the repository. R6-DEC-017 is resolved M10-locally in
[M10 deferred decisions](docs/engineering/M10-deferred-decisions.md); the formats are not final
frozen production formats. Full contracts, matrices, limitations and evidence are in the
[M10 offline conversion report](docs/engineering/M10-offline-rom-conversion.md) and the current
correction evidence is in [M10 converter closure](docs/engineering/M10-converter-closure.md). M10
formal acceptance remains an owner decision; M11–M13 and R7 remain unauthorized.

Bounded performance/scalability observations (Release build, synthetic scenarios, no
acceptance thresholds): `./build/dev-release/bin/ct_m2_perf_check`; CTest runs the quick
smoke check as `ct_m2_perf_smoke`. Ordinary simulation ticks perform no full-state
snapshot/rollback copy and no tracing work unless explicitly enabled.

### Offline rebuild after acquisition

After verified dependency sources are present (or cached archives can be extracted
locally), `CT_DEPENDENCY_MODE=PINNED -DCT_ALLOW_DEPENDENCY_DOWNLOAD=OFF` or
`CT_DEPENDENCY_MODE=OFFLINE` configures, builds and tests without network acquisition;
a clean build directory does not need `.deps/archives/` when verified sources are
present. `SYSTEM` and `OFFLINE` never invoke download paths.

## Documentation and formatting

Optional Doxygen HTML documentation is generated into the git-ignored `build/doxygen/html`
directory using the repository-root `Doxyfile`. Doxygen is discovered with
`find_package(Doxygen)` and is not required for ordinary builds; Graphviz is not needed
and generated HTML is never committed. Third-party sources, `.deps/`, build outputs,
reference corpora, original-game material and research artifacts are excluded.

```sh
cmake --build build/dev-debug --target ct_docs
```

All first-party C++ source and header files follow the repository-owned `.clang-format`
configuration (LLVM-based, 2-space indentation, Allman braces, 120-column limit, project
include grouping and naming preserved). The configuration uses `RemoveBracesLLVM`, so it
requires clang-format 17 or newer; the configuration was verified with clang-format
23.1.8. Formatting covers engine, platform, simulation, content, content ingestion, campaign,
scripting, field, application, headless tools, tests and first-party performance tools;
third-party, generated, build and research files are excluded.

```sh
cmake --build build/dev-debug --target ct_format         # modifies first-party C++ files
cmake --build build/dev-debug --target ct_format_check   # non-mutating conformance check
```

clang-format is discovered from the system or supplied explicitly with
`-DCT_CLANG_FORMAT=/path/to/clang-format`; it is never downloaded or installed, ordinary
builds do not require it, and an explicit format request fails with a clear diagnostic
when the tool is unavailable. Doxygen can likewise be supplied with
`-DDOXYGEN_EXECUTABLE=/path/to/doxygen`.

First-party C++ identifiers follow the PascalCase/`lowerCamelCase` conventions and
acronym rules in
[docs/engineering/cpp-naming-conventions.md](docs/engineering/cpp-naming-conventions.md),
summarized as standing requirements in `AGENTS.md`. The naming check is non-mutating;
Python 3 is its only required tool, and the optional `.clang-tidy` configuration is
complementary because clang-tidy is not available in every development environment.

```sh
cmake --build build/dev-debug --target ct_naming_check             # verify repository
cmake --build build/dev-debug --target ct_naming_verifier_tests    # focused verifier tests
```

A temporary Python 3 interpreter can be supplied explicitly with
`-DCT_PYTHON_EXECUTABLE=/path/to/python3`; it is never downloaded or installed, and
ordinary engine builds do not require Python.

## Project layout

The canonical C++ root namespace is `CT`; first-party C++ namespaces use PascalCase
(`CT::Core`, `CT::Platform`, `CT::Sim`, `CT::Content`, `CT::ContentIO`, `CT::Campaign`,
`CT::Scripting`, `CT::Field`, `CT::Presentation`, `CT::Battle`). First-party `detail` and
`Detail` sub-namespaces are prohibited; private implementation mechanisms stay in private
headers, anonymous namespaces or their owning domain namespace. CMake namespaced targets
and aliases use the same PascalCase `CT::` domain naming (`CT::Core`, `CT::PlatformSDL`,
`CT::ContentModel`, `CT::Content`, `CT::ContentIO`, `CT::Sim`, `CT::Scripting`,
`CT::Campaign`, `CT::Field`, `CT::Presentation`, `CT::Battle`, `CT::App`, `CT::Headless`),
while underlying unnamespaced build targets keep their established lowercase identifiers
(`ct_core`, `ct_platform_sdl`, `ct_content_model`, `ct_content`, `ct_content_io`,
`ct_sim`, `ct_scripting`, `ct_campaign`, `ct_field`, `ct_presentation`, `ct_battle`,
`ct_app`, `ct_headless`). Target names are not C++ namespaces. First-party headers live
under `include/ct/` and are included as `<ct/...>`. Executables are `gorgon-ritcher` and
`gorgon-ritcher-headless`.

| Path | Responsibility |
|---|---|
| `include/ct/` | Public first-party headers in area hierarchies (`core`, `platform`, `content`, `content_io`, `sim`, `scripting`, `campaign`, `field`, `presentation`, `battle`) included as `<ct/...>`; implementation details stay private under `src/` |
| `src/core/` | `CT::Core` target (`ct_core`, `CT::Core` C++ namespace): dependency-free core foundation library, diagnostics/status, assertions and fixed-width arithmetic helpers |
| `src/platform/` | `CT::PlatformSDL` target (`ct_platform_sdl`, `CT::Platform` C++ namespace): SDL3 lifecycle boundary; SDL3 headers are private |
| `src/content/` | `CT::ContentModel` / `CT::Content` targets (`ct_content_model`/`CT::ContentModel`, `ct_content`/`CT::Content`, `CT::Content` C++ namespace): dependency-free typed content identity/definitions (including campaign, script, event, field.world, presentation and battle.profile families)/immutable resolved content and deterministic package resolution/composition; no filesystem or third-party headers |
| `src/content_io/` | `CT::ContentIO` target (`ct_content_io`, `CT::ContentIO` C++ namespace): editable `ct-authored-content-v1` parsing, canonical serialization, deterministic directory ingestion including referenced `.luau` source loading and authored-campaign resolution helper; links only `CT::Content` |
| `src/scripting/` | `CT::Scripting` target (`ct_scripting`, `CT::Scripting` C++ namespace): session-scoped Luau runtime, host API capability checks, sandbox, deterministic scheduling, continuations, resource accounting, diagnostics and trace integration; links `CT::Sim` publicly and Luau privately; no filesystem or SDL3/EnTT headers |
| `src/campaign/` | `CT::Campaign` target (`ct_campaign`, `CT::Campaign` C++ namespace): campaign bootstrap validation, lifecycle, typed state-dependent progression, isolated simulation/entity/RNG ownership, field runtime and event integration, trace and in-memory snapshot/restore (refused with execution state); links `CT::Sim`, `CT::Scripting`, `CT::Field` and `CT::Presentation`, no filesystem |
| `src/field/` | `CT::Field` target (`ct_field`, `CT::Field` C++ namespace): native EnTT-backed field world runtime with typed components/views, typed field identities, traversal, collision, actor/object lifecycle, deterministic interactions and scene handover, field snapshot validation and semantic fingerprinting; links `CT::Sim` publicly and EnTT privately; no filesystem, SDL3 or Luau headers |
| `src/presentation/` | `CT::Presentation` target (`ct_presentation`, `CT::Presentation` C++ namespace): backend-neutral logical presentation capability catalog/negotiation, display-list/text/UI/audio evaluation, deterministic fingerprints, `PresentationSession` and replaceable `PresentationProvider`/`HeadlessRecordingProvider` seam; links only `CT::ContentModel`; no filesystem, platform, third-party, campaign, scripting or field headers |
| `campaigns/` | Independently authored ROM-free demonstration campaigns (`aurora_expedition` base/Storm Watch variant; `scripted_expedition` package plus external `.luau` scripts; `field_slice` spatial world plus external `.luau` field interactions; `presentation_slice` logical presentation show plus external `.luau` presentation signal script) |
| `src/simulation/` | `CT::Sim` target (`ct_sim`, `CT::Sim` C++ namespace): deterministic logical time, ordering, RNG, semantic state, EnTT-backed entity lifecycle and immutable resolved-content consumption; EnTT headers are private |
| `src/battle/` | `CT::Battle` target (`ct_battle`, `CT::Battle` C++ namespace): generic native EnTT battle simulation, replaceable rules-provider boundary, deterministic scheduling/actions/statuses/equipment/outcomes and presentation/campaign integration; links `CT::Sim` and `CT::Scripting` publicly and EnTT privately, consumes content/core headers within allowed boundaries, and has no presentation or platform dependency |
| `tools/converter/` | Offline `CT::Conversion` / `CT::Converter` converter library and `gorgon-ritcher-converter` executable; depends only on `CT::ContentIO`, `CT::Content` and `CT::Core` and is not linked by runtime/headless tools |
| `tools/m10_budget/` | Converter synthetic and optional authorized-input resource calibration executable (`ct_m10_budget`) |
| `tools/` | `gorgon-ritcher-headless` (`ct_headless`): deterministic headless simulation runner plus authored-campaign, scripted-event and field-slice modes (`--grant`, `--event`, `--event-actor`, `--advance`, `--input`, `--field-move`, `--field-handover`, `--field-interact-actor`, `--field-interact-object`, `--field-leave-actor`, `--field-leave-object`, `--presentation-locale`, repeatable `--presentation-capability`, `--dump-presentation`, `--dump-trace`); `ct_m3_content_demo` synthetic content demo; first-party performance tool in `tools/perf/` |
| `src/app/` | `gorgon-ritcher` (`ct_app`): minimal native executable using only the platform interface |
| `tests/` | CTest smoke, deterministic-core, M3 content foundation, M4 authored-content/campaign/headless verification, M5 scripted runtime/content/campaign/headless negative and reproducibility tests, M6 native field runtime/headless/reproducibility tests, M7 logical presentation/headless/reproducibility tests, M8 battle/headless/budget tests, Luau API probes, boundary checks and dependency-direction/non-goal checks |
| `cmake/` | Pin manifest, dependency cache/probe/resolution helpers and build helper modules |
| `third_party/` | Provenance, update procedure and upstream license notices |
| `docs/research/` | Accepted baseline, architecture, roadmap and research records |
| `docs/engineering/` | M1–M10 engineering reports, M5/M6 refinement reports, M7/M8/M9/M10 deferred-decision records, owner acceptance records, engineering reuse/duplication procedure, the C++ naming convention and migration completion report, and implementation evidence |
| `AGENTS.md` | Repository-root standing engineering instructions for coding agents; authoritative research and engineering documents remain controlling |
| `verification/` | Research-integrity, naming-verifier and reference-corpus support tooling (not engine code) |

Dependency pins, provenance, licenses and the update process are documented in
[third_party/README.md](third_party/README.md). Accepted engineering decisions are in
[docs/research/R6-implementation-entry-decisions.md](docs/research/R6-implementation-entry-decisions.md)
and [docs/research/R6-M1-authorization.md](docs/research/R6-M1-authorization.md).

## Verification records

- **M1 — Project Foundations:** acceptance report, observed toolchain results,
  dependency integration results, sanitizer and offline rebuild evidence, platform
  matrix and limitations are recorded in
  [docs/engineering/M1-project-foundations.md](docs/engineering/M1-project-foundations.md).
- **M2 — Deterministic Core:** original implementation decisions, logical
time/ordering/RNG/state/entity models, headless execution, synthetic reproducibility
  results, verification results and limitations are recorded in
  [docs/engineering/M2-deterministic-core.md](docs/engineering/M2-deterministic-core.md)
  as historical evidence. The owner-authorized naming standardization, dependency policy
  amendment, deterministic-core refinement (ordinary tick path, EnTT entity lifecycle,
  ownership/restoration epochs, optional bounded tracing, failure contract), performance
  observations and final verification are recorded in
  [docs/engineering/M2-refinement.md](docs/engineering/M2-refinement.md).
- **M3 — Content Identity, Resolution and Composition:** identity/definition/reference
  model, logical package manifests, deterministic resolution, explicit composition,
  immutable resolved content, provenance, M2 integration, R6-DEC-005–008 milestone-local
  decisions, ROM-free demo and observed verification results are recorded in
  [docs/engineering/M3-content-foundation.md](docs/engineering/M3-content-foundation.md).
- **M4 — Campaign Lifecycle and ROM-Free Authored Campaign:** typed campaign families,
  editable `ct-authored-content-v1` representation and ingestion, campaign bootstrap and
  lifecycle, isolated sessions, state-dependent progression, authored demonstration
  campaign and composition variant, R6-DEC-009/010 resolutions, exact headless commands,
  verification results and completion report are recorded in
  [docs/engineering/M4-campaign-lifecycle.md](docs/engineering/M4-campaign-lifecycle.md).
  The owner accepted M4 on 2027-01-01 at
  `a170f6dfd48313eb6db3a79f6174f5f34e04a4b1`; acceptance remains limited to the verified
  Apple Silicon macOS scope.
- **M5 — Host-Managed Event Execution and Luau Integration:** typed script/event families
  and trusted source ingestion, session-scoped Luau embedding, host API capability
  enforcement, sandbox and threat model, host-owned contexts/continuations, deterministic
  scheduling/waits, resource budgets, diagnostics, campaign/headless integration,
  independent scripted campaign demonstration, R6-DEC-011/021 M5-local resolutions,
  verification results, limitations and completion report are recorded in
  [docs/engineering/M5-scripting-execution.md](docs/engineering/M5-scripting-execution.md).
  Accepted by the owner on 2027-01-01 at   `afacace256c8ee6aa1818160b219d93413738ed7`,
  including its engineering refinement. M6–M13/R7 remain unauthorized at that revision. The bounded
  engineering refinement (standing agent instructions, shared-utility consolidation,
  runtime review, tick-failure reconciliation and verification) is recorded in
  [docs/engineering/M5-engineering-refinement.md](docs/engineering/M5-engineering-refinement.md).
- **M6 — Native Field, World, Actor and Interaction Systems:** source-tree organization,
  C++23 engineering review, standing conventions and verification gate are recorded in
  [docs/engineering/M6-preimplementation-refinement.md](docs/engineering/M6-preimplementation-refinement.md).
  Authored `field.world` content, EnTT-backed field runtime, traversal/collision,
  actor/object lifecycle, field interactions and waits, scene handover, host API version 2
  field operations, snapshot validation, the independently authored `field_slice`
  demonstration, exact headless commands, deterministic reference-output hash, verification
  results, limitations and completion report are recorded in
  [docs/engineering/M6-field-world-actors.md](docs/engineering/M6-field-world-actors.md).
  Accepted by the owner on 2027-01-01 at `888385342b8cec7bdd52289292ee2077afdfeaeb`,
  including its preimplementation engineering refinement. M7 is authorized; M8–M13 and R7
  remain unauthorized.
- **M7 — Logical Presentation, Text, UI and Audio Service Integration:** backend-neutral
  presentation content families, logical resource/scene/layer/camera/animation/effect/
  text/font/UI/audio/cue/show contracts, explicit capability categories and deterministic
  negotiation with declared fallback/refusal, replaceable headless provider seam, host API
  v3 presentation signals, campaign/field observation and handover retirement, the
  independently authored `presentation_slice` demonstration, exact headless commands,
  deterministic reference-output hash, verification results, limitations and completion
  report are recorded in
  [docs/engineering/M7-logical-presentation.md](docs/engineering/M7-logical-presentation.md).
  M7-local resolutions of R6-DEC-012/013/014 are in
  [docs/engineering/M7-deferred-decisions.md](docs/engineering/M7-deferred-decisions.md).
  Accepted by the owner on 2027-01-01 at `6c98e7665a4aca4da1b55e0c2e981294c4badae3`,
  including its documented logical/synthetic scope and limitations. M8 is authorized;
  M9–M13 and R7 remain unauthorized.
- **M8 — Battle Simulation and Replaceable Gameplay Rules:** generic EnTT battle session,
  typed `battle.profile` rules-provider family, replaceable rules via pure bounded Luau
  hooks under host API v4 capability `rules.hook`, ATB/round scheduling, attributes,
  actions, targeting, statuses, equipment, movement, enemy decisions, outcomes, rewards,
  progression, campaign handover/outcome state and presentation observation mapping, two
  authored profile slices, focused/budget/reproducibility tests, exact headless commands,
  reference hashes, verification evidence, limitations and M8-local R6-DEC-015 resolution
  are recorded in [docs/engineering/M8-battle-gameplay-rules.md](docs/engineering/M8-battle-gameplay-rules.md)
  and [docs/engineering/M8-deferred-decisions.md](docs/engineering/M8-deferred-decisions.md).
  Accepted by the owner on 2027-01-02 at `7a1348f7436f7de24a12a879a2783c0e80a1c1a5` as
  part of M8 formal acceptance; M9 was subsequently authorized and accepted, and M10–M13 and R7 remain unauthorized.
- **M8 — First-Party C++ Naming Migration:** the owner-authorized first-party C++ naming
  migration from `6f30b364d8c8a8406271f8ff179e439a605d56f0`, standing convention
  amendments, mechanical verifier, boundary checks and full regression-gate results are
  recorded in
  [docs/engineering/M8-cpp-naming-migration.md](docs/engineering/M8-cpp-naming-migration.md).
  Accepted by the owner on 2027-01-02 at `7a1348f7436f7de24a12a879a2783c0e80a1c1a5`;
  see [docs/engineering/M8-owner-acceptance.md](docs/engineering/M8-owner-acceptance.md).
- **M9 — Semantic Persistence, Profile Compatibility and Migration:** authorized by the
  owner on 2027-01-02 at `7a1348f7436f7de24a12a879a2783c0e80a1c1a5`; implementation, verification and
  completion documentation are complete under the frozen R6 baseline. Provisional semantic save
  representation `ct-save-v1`, namespaced state lifecycle, compatibility/migration contracts,
  staged publication/recovery, independent profile and migration fixtures, headless commands,
  deterministic references, verification evidence, limitations and the milestone-local resolution
  of R6-DEC-016 are recorded in
  [docs/engineering/M9-semantic-persistence.md](docs/engineering/M9-semantic-persistence.md),
  [docs/engineering/M9-persistence-closure.md](docs/engineering/M9-persistence-closure.md) and
  [docs/engineering/M9-deferred-decisions.md](docs/engineering/M9-deferred-decisions.md).
  Formally accepted by the owner on 2027-01-02 at `a2a36478091cc4247577e20f16cdf294a0471405`;
  see [docs/engineering/M9-owner-acceptance.md](docs/engineering/M9-owner-acceptance.md). M10 is
  authorized, and M11–M13 and R7 remain unauthorized.
- **M10 — Offline ROM Conversion and Native Content Production:** authorized by the owner on
  2027-01-02 at `a2a36478091cc4247577e20f16cdf294a0471405`; separately built `CT::Conversion` /
  `CT::Converter` library and `gorgon-ritcher-converter` tool, revision identification, bounded
  reading/decompression, typed semantic model, deterministic native package emission, provenance,
  coverage, diagnostics, validation, staged publication, synthetic fixtures and local actual-ROM
  verification script are implemented and verified. R6-DEC-017 resolution, scope, conversion
  matrices, references, limitations and verification evidence are recorded in
  [docs/engineering/M10-offline-rom-conversion.md](docs/engineering/M10-offline-rom-conversion.md)
  and [docs/engineering/M10-deferred-decisions.md](docs/engineering/M10-deferred-decisions.md).
  M10 formal acceptance remains an owner decision; M11–M13 and R7 remain unauthorized.
