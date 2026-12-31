# R5 Modding, Extensibility and Content Authoring Research

| Field | Value |
|---|---|
| Status | R5 research record — derived requirements and architecture directions. Owner R5 conditional acceptance and qualifications A/B are recorded. Decision Groups D1–D3 were decided on 2026-12-31 (all options 1); ADR-R5-001–011 are accepted as conceptual directions. Decision Group D4 is presented and awaits the owner response; D5 remains prepared only; the other 5 ADRs remain proposed. |
| Authority | R4 final acceptance and R5 authorization (owner, 2026-12-31); R4 owner decisions complete at commit `033717a`; R5 provisional CONDITIONAL PASS acceptance, targeted qualifications A/B and R5 owner decision review authorization (owner, 2026-12-31) |
| Evidence baseline | R0–R4 research records; accepted R4 ADRs ADR-R4-001–014; active corpus pins `CT@21d4d3d294a559fdac7b7f01661db0d1b462fdd7` (v1.5) and `NSHVC@4bd88999197840fb145c3bacb028a2e7639bbf5d` (6.43.1); prior static US ROM findings only |
| Scope limit | Research and architectural planning only. No production implementation, engine scaffolding, converter construction, editor development, backend/runtime prototypes, final public APIs, schemas, serialization formats or mod package formats, original-game execution, upstream converter execution, JP ROM use, visual/audio capture, R6 work or push. |

## 1. Purpose, scope, methodology and evidence rules

R5 researches how Gorgon Ritcher becomes a general-purpose, extensible 2D JRPG
engine. It must faithfully support Chrono Trigger as one content set and also
support substantially different authored games. The engine must not become a
Chrono Trigger recreation with superficial modding attached afterward. The
governing principle is: **preserve the game, not the machine; preserve the
expressive capabilities, not the hardware limitations.**

This record derives new project-level extensibility requirements. It does not
present new engine capabilities as historically recovered Chrono Trigger
functionality. R5 findings are **derived requirements, project goals, proposed
design recommendations, assumptions or unresolved questions** unless they cite
an accepted R4 decision or an earlier research record. R5 adds no new S1–S4
evidence about original-game behavior.

**Governing engine mandate (owner, 2026-12-31).** Gorgon Ritcher is a modern,
hardware-independent, PC-class 2D JRPG engine. It is not a SNES compatibility
engine, emulator, source port or Chrono Trigger-specific runtime. Chrono
Trigger is the initial reference game and supported content profile, not the
upper bound of the engine's capabilities: **Chrono Trigger establishes the
fidelity baseline, not the capability ceiling.** Preserve observable original
gameplay semantics where required, but do not reproduce historical hardware
limitations as universal engine constraints. Every proposed engine-wide
restriction must have an independent modern engineering justification;
historical precedent alone is insufficient. Converted original content and
independently authored content remain first-class participants in the same
engine and authoring ecosystem. This mandate governs all R5 owner decisions
and subsequent architectural planning.

**Targeted owner qualifications (2026-12-31).** Qualification A (gameplay
extensibility and native scalability) strengthens Domain F and ADR-R5-012:
retain the five-way separation; replace unlimited-capacity claims with
dynamically scalable capacities subject to justified modern engineering,
safety, performance and resource constraints; require ordinary gameplay
innovation within the declared JRPG capability scope to be possible without
modifying or recompiling the C++ engine; keep the native-versus-Luau rules
boundary an explicit deferred decision; and retain deterministic, capability-
scoped, budgeted and mod-aware execution. Qualification B (modern presentation
without lowest-common-denominator restrictions) strengthens Domain J and
ADR-R5-015: retain the backend-neutral logical presentation direction
(ADR-R4-009) and qualified audio direction (ADR-R4-010), but allow modern
logical capabilities beyond SNES limits with explicit capability negotiation,
permitted fallback and diagnostics/refusal, while keeping all backend, shader,
effects, audio-engine and format choices deferred. Qualifications A and B
create no new requirement or ADR identifiers.

### 1.1 Authority and standing constraints

All accepted R4 ADRs remain governing architecture inputs, with their
qualifications, evidence boundaries and deferred decisions retained. The
standing constraints remain: C++23, SDL3 and Luau; AGPL-3.0; hardware-independent
native execution; offline ROM conversion; no ROM during normal runtime; no SNES
emulation or hardware compatibility layer; no native dependence on original
memory layouts, cartridge addresses or hardware resource limits; no dependency
on the upstream native port or nativeshvc; no reproduction of upstream
reconstructed source, copyrighted ROM contents or extracted assets in the
repository; no silent correction of original observable behavior; original
limitations and compatibility behaviors belong to the applicable content/rules
profile; deterministic simulation with independently paced presentation;
converted and authored content remain first-class, editable, inspectable and
composable; no unrestricted native-code mod execution as the default extension
mechanism.

### 1.2 Reference corpus reconciliation

Before substantive R5 work, both reference corpora were inspected read-only on
2026-12-31:

| Corpus | Working tree | HEAD | Describe | Active recorded pin | Result |
|---|---|---|---|---|---|
| `~/Documents/GitHub/chronotrigger` | clean (`main...origin/main`, no changes) | `21d4d3d294a559fdac7b7f01661db0d1b462fdd7` | `v1.5-1-g21d4d3d` | `21d4d3d294a559fdac7b7f01661db0d1b462fdd7` | **Matches**; no advance, no delta audit needed |
| `~/Documents/GitHub/nativeshvc` | clean (`main...origin/main`, no changes) | `4bd88999197840fb145c3bacb028a2e7639bbf5d` | `exact-console-3.0-177-g4bd8899` | `4bd88999197840fb145c3bacb028a2e7639bbf5d` | **Matches**; no advance, no delta audit needed |

No corpus changed. Historical citations stay at their original revisions.
Previously authorized static inspection of the supplied US ROM is permitted
within existing boundaries, but R5 performed no new ROM-backed measurement.
No original-game execution, upstream converter execution, JP ROM use or
visual/audio capture was performed or authorized.

### 1.3 Evidence discipline

R5 keeps the following categories distinct:

| Category | Meaning in R5 |
|---|---|
| Recovered original behavior | S1/S2 source-derived findings from R1–R4; not extended by R5 |
| Static ROM-backed findings | E4 ROM-resident content from R3/R4; not extended by R5 |
| Accepted owner architecture decisions | ADR-R4-001–014, conceptual directions only |
| New project-level extensibility requirements | `REQ-R5-*`, derived from accepted R4 decisions, project goals and stated needs |
| Proposed design recommendations | Provisional R5 ADR recommendations; no authority until owner acceptance |
| Assumptions | Explicit, unproven conditions in §19 |
| Unresolved questions | Open items and gaps in §19 |
| Blocked verification | Runtime/original-game/JP/capture evidence that remains unauthorized |

Evidence state labels: **S1** static implementation fact, **S2** derived
behavioral semantics, **S3** upstream-reported verification, **S4**
independently executed verification, **S5** inference requiring runtime
confirmation, **S6** unresolved question. Activity classes remain **E1** static
resolution, **E2** execution without ROM/corpus, **E3** execution requiring the
ROM, **E4** ROM-resident content. R5 records no new S3/S4 result. Synthetic or
static R5 proposals never constitute original-game equivalence evidence.

### 1.4 Methodology

Each domain starts from accepted R4 boundaries and relevant project goals,
identifies required capabilities and ownership boundaries, compares at least
two viable candidates with advantages/disadvantages, states a provisional
recommendation and gaps, and derives traceable unique requirements. Fourteen
concrete hypothetical authoring scenarios (§17) test the set of proposals
together. R5 ends at a bounded closure audit and owner-decision preparation; it
does not start the owner decision process.

## 2. R5 research plan, work packages and completion criteria

| Work package | Scope | Primary basis | Output | Completion criterion |
|---|---|---|---|---|
| WP-R5-00 | Reference corpus reconciliation | Local read-only corpus status and active pins | §1.2; closure §5 | Both corpora inspected; match recorded; no unnecessary re-audit |
| WP-R5-A | Content identity and resource resolution | R4-003, R4-011, R4-013; Domain A | Domain A; REQ-R5-001–004; ADR-R5-001–002 | Identity, scope, provenance, resolution and migration issues addressed |
| WP-R5-B | Mod packaging and dependency management | R4-001, R4-013; Domain B | Domain B; REQ-R5-005–008; ADR-R5-005–006 | Manifest, dependency, profile and delivery alternatives compared without final format |
| WP-R5-C | Content composition and conflict resolution | R4-011, R4-013; Domain C | Domain C; REQ-R5-009–012; ADR-R5-003–004 | Add/replace/extend/conflict/trace mechanisms compared; no universal last-wins |
| WP-R5-D | Luau execution, capabilities and sandbox | R4-002, R4-003, R4-004, R4-006, R4-013, R4-014 | Domain D; REQ-R5-013–016; ADR-R5-008–009 | Host, actor, capability, budget, isolation and continuation limits addressed |
| WP-R5-E | Editable converted content and authoring semantics | R4-004, R4-011, R4-013 | Domain E; REQ-R5-017–020; ADR-R5-010 | Converted/authored shared semantics and representation alternatives compared |
| WP-R5-F | Gameplay rules and profile extensibility | R4-008, R4-011, R4-013 | Domain F; REQ-R5-021–024; ADR-R5-012 | Service/rules/content/profile/extension distinction explicit; no CT-only schema |
| WP-R5-G | Original campaigns and total conversions | Project goal; R4-001, R4-004, R4-008, R4-011–013 | Domain G; REQ-R5-025–028; ADR-R5-013 | ROM-independent campaign requirements and R4 seam gaps identified |
| WP-R5-H | Editor architecture and authoring workflows | R4-001, R4-003, R4-004, R4-011, R4-014 | Domain H; REQ-R5-029–032; ADR-R5-011 | Capabilities, alternatives and deferred UI/format choices addressed |
| WP-R5-I | Mod-aware persistence and migration | R4-003, R4-012, R4-013 | Domain I; REQ-R5-033–036; ADR-R5-014 | Ownership, versioning, migration, removal and recovery addressed |
| WP-R5-J | Presentation, audio and localization extensibility | R4-007, R4-009, R4-010, R4-013 | Domain J; REQ-R5-037–040; ADR-R5-015 | Backend-neutral and audio-qualified extensions preserved |
| WP-R5-K | Security, trust and failure isolation | R4-004, R4-013, R4-014 | Domain K; REQ-R5-041–044; ADR-R5-007, ADR-R5-009 | Engine protections separated from platform policy; signing not treated as safety |
| WP-R5-L | Modding verification and compatibility testing | R4-014; Domain L | Domain L; REQ-R5-045–048; ADR-R5-016 | Evidence layers and testable properties separated; no original-equivalence claim |
| WP-R5-SCN | Cross-domain capability scenarios | All R5 domains | §17; closure §3 | Scenarios 1–14 evaluated for capabilities, ADRs, mechanisms, ownership, validation, compatibility/security, gaps and owner decisions |
| WP-R5-ADR | ADR register and owner decision review | All domains | [R5-ADR-register.md](R5-ADR-register.md), [R5-owner-decisions.md](R5-owner-decisions.md) | 16 ADRs with required fields, grouped D1–D5; D1–D3 decided (ADR-R5-001–011 accepted as conceptual directions); D4 presented; 5 proposed |
| WP-R5-VER | Narrow R5 research-integrity validation | Existing validator/tests | `verification/research-integrity/`; closure §5 | R5 structural checks and regression tests pass; older checks preserved |
| WP-R5-CLOSE | Closure audit | All R5 records and checks | [R5-closure-audit.md](R5-closure-audit.md) | Bounded disposition; D1–D3 decided; D4 presented; stop |

**Coverage rule.** A domain is covered when its required questions are
addressed, at least two viable approaches are compared, dependencies on
accepted R4 ADRs are identified, derived requirements are traceable, and gaps
and deferrals are explicit. **Termination rule.** R5 ends with the closure
audit and owner-review preparation. It does not begin the owner decision
process, R6, implementation, converter construction, editor development,
prototypes, final formats/APIs or captures.

## 3. Derived R5 requirements

Classes follow the established convention: **ESS** = established requirement
necessary for the project goal or accepted architectural boundary; **BND** =
boundary/evidence/scope constraint; **ADV** = architectural quality or
extension requirement recommended for owner consideration. IDs are research
IDs, separate from package `REQ-*`, `REQ-R3-*` and `REQ-R4-*` identifiers.
Every requirement below derives from accepted R4 directions, standing
constraints or explicit R5 project goals; none is presented as recovered
Chrono Trigger functionality.

| ID | Class | Requirement | Basis / traceability |
|---|---|---|---|
| REQ-R5-001 | ESS | Give content stable semantic identifiers scoped by namespace and owning content set, independent of cartridge addresses, numeric ROM indices, converter section names and physical storage paths. | Domain A; R4-011 scoped IDs; project goal |
| REQ-R5-002 | BND | Resolve every content reference within a declared namespace, ownership and visibility scope or declared dependency; report unresolved, ambiguous or colliding references; do not rely on an implicit global namespace. | Domain A; R4-011, R4-013 |
| REQ-R5-003 | ESS | Retain conversion provenance and original-source mapping as metadata attached to semantic identities, without constraining authored identifiers or requiring original identifiers for authored content. | Domain A; R4-004, R4-011; project goal |
| REQ-R5-004 | ADV | Support renaming and identity migration through declared alias, supersession and validation rules with deterministic resolution and diagnostics; separate logical identity from physical storage. | Domain A; R4-011, R4-012 |
| REQ-R5-005 | ESS | Require content sets and mods to declare identity, version, compatibility and dependencies in a manifest; do not finalize the manifest or archive format in R5. | Domain B; R4-013 hands mod surface to R5 |
| REQ-R5-006 | ESS | Resolve dependencies deterministically with required, optional and incompatible constraints, transitive closure, ordering, cycle detection and missing-dependency diagnostics. | Domain B; R4-013; Domain C |
| REQ-R5-007 | BND | Support local development directories and distributed artifacts under one logical package and resolution model; do not require a centralized distribution service. | Domain B; project constraint; R4-013 |
| REQ-R5-008 | ADV | Support reproducible mod profiles that pin resolved content sets, versions, order and integrity, and diagnose upgrade, downgrade, removal and migration effects. | Domain B; R4-012, R4-014 |
| REQ-R5-009 | ESS | Allow content sets to add, replace, extend, disable or remove resources through explicit dependency-aware composition, not arbitrary last-loaded-wins precedence. | Domain C; R4-011, R4-013 |
| REQ-R5-010 | ESS | Detect and report composition conflicts with source ownership; make precedence explicit and deterministic; avoid order-dependent outcomes unless an explicit order is declared. | Domain C; R4-011, R4-013 |
| REQ-R5-011 | ADV | Support structured semantic modifications and compatibility patches, restrict whole-resource replacement to an explicit operation, and constrain conditional modifications to declared conditions. | Domain C; R4-011, R4-013 |
| REQ-R5-012 | ESS | Keep the resolved content graph reproducible from a profile and traceable to contributing content sets and operations; make the final content inspectable. | Domain C; R4-011, R4-014 |
| REQ-R5-013 | ESS | Run Luau in host-owned, capability-scoped execution contexts and distinguish trusted engine functionality from untrusted authored scripts; provide no ambient filesystem or network access. | Domain D; R4-004, R4-013; Domain K |
| REQ-R5-014 | ESS | Preserve actor-scoped functions, host-owned continuation/wait/preemption/invalidation and deterministic RNG/state mediation for Luau composition; do not equate a Luau coroutine with a recovered interpreter continuation or introduce two unequal content classes. | Domain D; R4-002, R4-003, R4-004, R4-006 |
| REQ-R5-015 | BND | Isolate script failures with deterministic diagnostics, enforce declared capabilities, execution budgets and resource limits, and confine cross-mod communication to explicit mediated interfaces; do not finalize the public API or sandbox implementation. | Domain D; R4-013, R4-014 |
| REQ-R5-016 | ADV | Support clear script ownership, declared event subscription and dispatch, source mapping/debugging, capability/API versioning and script composition or replacement semantics. | Domain D; R4-004, R4-013 |
| REQ-R5-017 | ESS | Keep converted original content editable and inspectable as native semantic content, not opaque bytecode, while preserving family-specific execution semantics. | Domain E; R4-004, R4-011 |
| REQ-R5-018 | ESS | Let converted and authored content share validation, provenance and authoring participation where semantics overlap, without claiming direct Luau translation is semantically equivalent. | Domain E; R4-004, R4-011 |
| REQ-R5-019 | BND | Preserve source/conversion provenance and evidence mapping across edits, keep identities stable across edits, and treat round-trip editing as native semantic content rather than reconstruction of an original ROM. | Domain E; R4-004, R4-011, R4-014 |
| REQ-R5-020 | ADV | Evaluate human-readable semantic data, textual scripting, intermediate representations and structured editors; provide authoring diagnostics; do not finalize an IR or script representation in R5. | Domain E; R4-004, R4-011 |
| REQ-R5-021 | ESS | Retain the five-way separation of fundamental engine services, replaceable gameplay rules, content-defined behavior, original-profile compatibility policies and future engine-extension capabilities; do not impose one universal combat schema; allow ordinary gameplay extensions within the engine's declared JRPG capability scope without modifying or recompiling the C++ engine, and treat genuinely new engine primitives as explicit future native extensions. | Domain F; R4-008, R4-011, R4-013; owner qualification A (2026-12-31) |
| REQ-R5-022 | ESS | Let a rules profile or content set meaningfully define or vary character attributes, progression and experience, equipment and inventory rules, ability and status-effect mechanics, damage, healing and other combat calculations, target selection, party composition and participant management, encounter construction, action scheduling and turn policies, enemy decision-making, movement and traversal rules, victory/defeat/reward conditions and campaign-specific mechanics while engine services own timing, state, execution and content resolution; do not reduce extensibility to configuring predefined Chrono Trigger formulas or values in a fixed Chrono Trigger combat schema. | Domain F; R4-008, R4-011, R4-013; owner qualification A (2026-12-31) |
| REQ-R5-023 | BND | Keep original Chrono Trigger limitations and compatibility quirks in the original content/rules profile, not as universal engine restrictions. Use dynamically scalable capacities subject to justified modern engineering, safety, performance and resource constraints so authored content does not inherit original limits on playable characters, active party members, battle participants, enemy types, items and equipment, abilities and techniques, status effects, maps and world regions, event objects, script instances, campaign progression or presentation and audio resources. Distinguish original-profile compatibility policies from actual engine capacity and resource-budget policies; require any engine-wide limit to have an independent modern justification; never silently correct original observable behavior. | Domain F; R4-008, R4-011, standing constraints; owner qualification A (2026-12-31) |
| REQ-R5-024 | ADV | Express movement, collision, world traversal, campaign-specific mechanics and transition conditions through content/profile rules and declared extension points; record required future engine extensions explicitly; do not promise that every conceivable mechanic is expressible without new native capability, but ensure ordinary extensions within the declared JRPG capability scope do not require an engine fork. | Domain F; R4-001, R4-008, R4-013; owner qualification A (2026-12-31) |
| REQ-R5-025 | ESS | An authored campaign must require no Chrono Trigger ROM, assets, character definitions, maps, encounters, story progression, numeric resource identifiers, cartridge limits or memory limits. | Domain G; project goal; R4-011 |
| REQ-R5-026 | ESS | Treat campaign identity, initialization, starting characters/state, world/maps, story/events, scenes/endings, gameplay profile, localization, presentation/audio resources and campaign selection/launch as first-class content/profile definitions. | Domain G; R4-005, R4-007, R4-008, R4-009, R4-010, R4-011 |
| REQ-R5-027 | BND | Isolate saves per campaign/content profile, support standalone distribution of authored campaigns, and allow a campaign to mix converted and newly authored content without requiring original content. | Domain G; R4-011, R4-012 |
| REQ-R5-028 | ADV | Identify gaps in accepted R4 seams for total conversions explicitly and record new R5 proposals or future engine extensions instead of silently expanding accepted R4 decisions. | Domain G; owner R5 authorization §11 |
| REQ-R5-029 | ESS | An authoring environment must be able to manage projects and content sets, maps/tilesets/collision, traversal, characters/animation, items/equipment/abilities, encounters/enemy behavior, events/scripts, dialogue/localization, scenes/cinematics, audio, gameplay profiles, dependencies/overlays, validation/diagnostics and debugging/simulation inspection. | Domain H; project goal; Domains A–J |
| REQ-R5-030 | BND | Do not commit in R5 to an editor UI framework, final layout, implementation language or specific content file format; editor development is not authorized in R5. | Domain H; owner R5 authorization; R4-011 |
| REQ-R5-031 | ADV | Use a shared authoring model and headless validation usable by editor and engine; support undo/redo, transactional edits, autosave/recovery, import/export, source-control-friendly content, external editing/interoperability and extensible editor tooling. | Domain H; R4-003, R4-011, R4-014 |
| REQ-R5-032 | ADV | Keep preview and simulation inspection on the same content semantics as runtime; support inspecting and editing converted content; consider accessibility and keyboard/mouse usability without choosing UI technology. | Domain H; R4-004, R4-014 |
| REQ-R5-033 | ESS | Store mod-owned persistent state in namespaced, versioned, validated sections tied to declared content sets and dependencies; isolate campaigns and support deterministic restoration. | Domain I; R4-003, R4-012, R4-013 |
| REQ-R5-034 | ESS | Handle save compatibility with strict validation, explicit migrations and declared compatibility ranges; never use silent state loss or corruption as a default; diagnose missing, incompatible, renamed or removed content with recovery guidance. | Domain I; R4-012; project goal |
| REQ-R5-035 | BND | Preserve ADR-R4-012 and atomic persistence; keep original-save import deferred unless separately authorized; do not finalize a save format in R5. | Domain I; R4-012 |
| REQ-R5-036 | ADV | Handle mod installation, removal, update and downgrade during a campaign through explicit profile/migration/compatibility policy and diagnostic recovery workflows. | Domain I; R4-012, R4-013; Domain B |
| REQ-R5-037 | ESS | Allow authored content and mods to extend or replace visual resources, animation definitions, presentation effects, UI resources/layouts, fonts/glyphs, dialogue/localization, music/SFX, audio cues/sync metadata and campaign presentation policies, including conceptually modern logical capabilities such as high-resolution rendering, widescreen and configurable aspect ratios, full-color resources, resolution-independent UI and text, additional visual layers, flexible animation, advanced blending and masking, programmable visual effects, 2D-appropriate dynamic lighting, particle effects, richer transitions, modern camera behavior, higher-resolution assets, independently paced presentation and modern audio resources and playback capabilities. | Domain J; R4-007, R4-009, R4-010, R4-013; owner qualification B (2026-12-31) |
| REQ-R5-038 | BND | Preserve backend-neutral rendering (ADR-R4-009) and the qualified audio direction (ADR-R4-010) without turning backend neutrality into a lowest-common-denominator capability restriction; do not prematurely select SDL_Renderer versus SDL_GPU, a final rendering backend, a shader language or interface, a final effects architecture, an audio engine, an original-music playback representation, final visual or audio resource formats, capability declaration syntax or a final fallback policy. | Domain J; R4-009, R4-010; owner qualification B (2026-12-31) |
| REQ-R5-039 | ESS | Do not limit authored presentation, audio or localization to original hardware capabilities; content declares logical requirements and policies, including modern presentation requirements, while backends and resource providers realize them; keep original palette behavior, screen effects, layering semantics and other observable presentation characteristics supported where required by the original content profile without treating them as the engine's maximum expressive capability. | Domain J; R4-009, R4-010; project goal; owner qualification B (2026-12-31) |
| REQ-R5-040 | ADV | Keep localization resources separable from content logic and moddable; make font/glyph coverage, fallback and layout policies declarative; negotiate presentation capabilities across core engine-required, additional standardized, optional provider-supported and content-required capabilities, with explicit permitted fallback and diagnostics or refusal for unsupported requirements; make silent degradation unacceptable as a universal default and keep backend-specific handles, APIs and hardware state out of the ordinary content-authoring interface. | Domain J; R4-007, R4-009, R4-010, R4-013; owner qualification B (2026-12-31) |
| REQ-R5-041 | ESS | Treat user-supplied packages and scripts as untrusted and provide mandatory engine protections for malformed resources, path traversal/unsafe extraction, excessive consumption, dependency impersonation/identity conflicts, capability escalation, unauthorized filesystem/network access, unsafe cross-mod interaction, script failure isolation, deterministic failures, validation boundaries, provenance/integrity and safe recovery. | Domain K; R4-004, R4-013, R4-014 |
| REQ-R5-042 | BND | Distinguish mandatory engine protections from optional distribution-platform policies; package signing alone does not establish trust or safety; do not implement a security subsystem in R5. | Domain K; project constraint |
| REQ-R5-043 | ADV | Ingest packages through a safe validation/extraction boundary, apply least-privilege capabilities, detect identity conflicts/impersonation, and keep failure handling deterministic, diagnosable and recovery-oriented. | Domain K; R4-013, R4-014 |
| REQ-R5-044 | ADV | Make the trusted engine versus untrusted script boundary explicit; permit cross-mod interaction only through declared mediated interfaces and deterministic resource accounting. | Domain K; R4-004, R4-013 |
| REQ-R5-045 | ESS | Verification must cover synthetic authored campaigns, original-content modifications, dependency resolution, overlay composition, conflict detection, deterministic mod execution, capability enforcement/sandbox isolation, state migration, missing dependencies, invalid content, cross-version compatibility, mod interaction, total conversions and content provenance/traceability. | Domain L; R4-014 |
| REQ-R5-046 | BND | Separate structural validation, semantic validation, synthetic execution, recovered-behavior expectations and independently observed runtime evidence; never claim original-game equivalence from synthetic fixtures or static analysis. | Domain L; R4-014; evidence discipline |
| REQ-R5-047 | BND | Build on ADR-R4-014; no production test harness or runtime prototype is authorized in R5. | Domain L; R4-014; owner R5 authorization |
| REQ-R5-048 | ADV | Run verification against the resolved-content model and profiles, including capability/budget enforcement, deterministic failure, migration, package-integrity and traversal tests, while defining future independently observed runtime evidence seams. | Domain L; R4-014; Domains B, C, D, I, K |

## 4. Dependencies and interactions with accepted R4 decisions

| R5 area | Accepted R4 dependencies | Interaction / constraint retained |
|---|---|---|
| Identity (ADR-R5-001–002) | R4-003, R4-011, R4-013 | Extends R4-011 scoped IDs into namespaces, references and provenance; keeps semantic state identity separate from storage and ROM addresses |
| Packaging/dependencies (ADR-R5-005–006) | R4-001, R4-011, R4-012, R4-013 | Builds on content-layer and extension seams; does not change runtime architecture or select an archive format |
| Composition (ADR-R5-003–004) | R4-004, R4-011, R4-013 | Extends editable/convertible semantic content and provider seams with explicit operations, conflicts and trace; does not reopen D2.1/D4.1 |
| Luau/sandbox (ADR-R5-008–009) | R4-002, R4-003, R4-004, R4-006, R4-013, R4-014 | Builds on shared semantic execution foundation, host continuations and sandboxed Luau tier; keeps deterministic timing/state and no final public API |
| Editable converted content (ADR-R5-010) | R4-004, R4-011, R4-014 | Realizes editability direction; family executors remain authoritative; no ROM reconstruction or direct-Luau equivalence claim |
| Rules/profiles (ADR-R5-012) | R4-002, R4-003, R4-008, R4-011, R4-013 | Extends R4-008 event-interface split and profile/content data; keeps deterministic clock/state and content resolution; Qualification A adds dynamically scalable capacities, meaningful author-level rules extensibility without C++ engine forks, and a deferred native-versus-Luau boundary |
| Campaigns/total conversions (ADR-R5-013) | R4-001, R4-004, R4-005, R4-007–011, R4-013 | Uses scene/text/presentation/audio/content/persistence boundaries; campaign bootstrap/selection gaps flagged as new R5 proposals |
| Authoring/editor (ADR-R5-011) | R4-001, R4-003, R4-004, R4-011, R4-014 | Shared authoring model uses content resolution, deterministic simulation and validation; editor itself is not authorized or implemented |
| Mod-aware persistence (ADR-R5-014) | R4-003, R4-012, R4-013 | Extends semantic versioned saves with namespaced mod state; retains atomic slots, migrations, no silent loss and deferred original-save import |
| Presentation/audio/localization (ADR-R5-015) | R4-007, R4-009, R4-010, R4-013 | Preserves backend-neutral 2D contract, qualified audio and text/locale split; Qualification B permits modern logical capabilities beyond original hardware with explicit capability negotiation/fallback/refusal and no backend or format choice |
| Security/trust (ADR-R5-007, ADR-R5-009) | R4-001, R4-004, R4-013, R4-014 | Applies untrusted-content boundary to packages and Luau; distinguishes engine protections from platform policy |
| Verification (ADR-R5-016) | R4-014 | Extends deterministic headless verification with content, mod, composition, migration and capability validation; keeps blocked runtime evidence blocked |

No accepted R4 decision is contradicted by R5. Where R4 explicitly deferred a
topic to R5 (mod surface, package/composition policy, editor, save extensions),
R5 proposes conceptual directions. Where R5 needs a capability not established
by R4 (for example campaign bootstrap/selection and rules-provider hooks), it
records the gap explicitly in §19 and proposes it for owner decision rather
than silently expanding R4. Owner qualifications A and B do not materially
conflict with accepted R4 decisions: A reinforces ADR-R4-008/011/013 provider
and content/profile boundaries; B reinforces ADR-R4-009/010 backend-neutral
presentation and qualified audio directions. Their stronger requirements
(author-level rules extensibility without C++ engine forks, dynamically
scalable capacities, non-lowest-common-denominator presentation capability
negotiation) are recorded as owner qualifications to R5, not silent revisions
of R4. No accepted R4 decision is reopened.

## 5. Domain A — Content identity and resource resolution

**Basis.** ADR-R4-003 (semantic state/identity), ADR-R4-011 (offline conversion,
scoped IDs, versioned native content sets), ADR-R4-013 (provider seams) and the
project goal of editable, composable content. Requirements: REQ-R5-001–004.
This domain is a derived extensibility design, not recovered original behavior.

**Questions addressed.** Stable scoped semantic identifiers; namespaces and
ownership; cross-set references; discovery and resolution; original identity
and conversion provenance; collision handling; reference validation; renaming,
migration and compatibility; separation of logical identity from physical
storage; references between independently authored content sets. Cartridge
addresses, numeric ROM indices and converter section names are not universal
content identifiers.

**Candidate approaches.**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| A1 Typed namespaced semantic IDs owned by content sets + resolver + provenance metadata (recommended) | Stable across storage/format changes; supports independent content sets; explicit ownership and dependency visibility; traceable provenance separately | Namespace/dependency discipline; alias and migration rules needed; resolver synchronization |
| A2 Use ROM addresses, section names, numeric indices or file paths as IDs | Familiar from legacy data; simple lookup | Ties authored content to original layout/storage; breaks on rename/reorder; collisions; prevents ROM-free authoring |
| A3 Opaque UUIDs only | Globally unique; rename-safe | Poor inspectability/diffs; noisy authoring; still needs namespaces and provenance; merge conflicts opaque |
| A4 Flat unqualified names | Easy for small projects | Collisions across mods/campaigns; implicit global namespace; ambiguous references; poor modularity |

**Provisional direction (ADR-R5-001, ADR-R5-002).** Use stable typed semantic
identifiers scoped by an owning content set and a declared namespace. The
identifier syntax is **not finalized**. A resource is addressed by identity,
not by storage path, archive member, converter section name or ROM index.
Kind/dispatch (for example map, event family, item, character, presentation
asset, localization key, save-state section) belongs to the reference type, so
misuse is detectable. Ownership is explicit: each definition has one owning
content set; other sets reference it only through declared dependency and
visibility. The resolver produces a deterministic resolved namespace map and
resolved content graph; collisions, ambiguous aliases and unresolved targets
are errors with source locations, not silent picks. Discovery is through
profiles and declared dependencies, not global scanning.

**Original identity and provenance.** Converted content retains a provenance
record linking semantic ID to original-profile source mapping (for example
source data identity, converter version and original lookup keys) as metadata
outside the semantic identity. Authored content has no required original
mapping; optional notes are allowed. Provenance is inspectable and can be
retained across edits, but it never constrains the author's identifier choices
and never makes a ROM address a public authored ID. Alias/supersession records
support rename/migration with deterministic priority and diagnostics. Physical
storage layout remains a packaging/serialization decision for later
implementation.

**Gaps, assumptions and deferred choices.** Exact ID syntax, namespace
registration and external-reference visibility, alias precedence, provenance
record schema, generated-ID policy and storage realization remain open.

## 6. Domain B — Mod packaging and dependency management

**Basis.** ADR-R4-011, ADR-R4-012 and ADR-R4-013; standing constraints; owner
R5 authorization explicitly requests comparison without selecting a final
archive or manifest format. Requirements: REQ-R5-005–008.

**Questions addressed.** Manifests; package identity/versioning; engine
compatibility declarations; required/optional/incompatible dependencies;
ordering/cycles/transitive closure; deterministic resolution; integrity and
provenance; missing-dependency diagnostics; local development packages;
distribution/install workflows; mod profiles and reproducible configurations;
upgrade/downgrade/removal/migration behavior. No centralized mod service is
assumed.

**Candidate approaches.**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| B1 One logical package model over local development directories or distributed bundles, with explicit manifest and optional integrity envelope (recommended) | Same resolution rules in development and play; source-control-friendly; no service dependency; supports reproducible profiles | Needs a clear manifest/identity contract and careful dev/distribution parity; format deferred |
| B2 Packaged archive/bundle only | Simple distribution story | Poor development/editing workflow; encourages opaque packages; harder source control and iterative authoring |
| B3 Central service/workshop required | Discovery and update convenience | Mandates infrastructure; conflicts with offline/local-first project; not required for runtime or authoring |
| B4 Loose directory overlay without manifest | Lowest initial effort | No identity/version/dependency/conflict contract; non-reproducible; unsafe defaults; fails multi-mod composition |

**Provisional direction (ADR-R5-005, ADR-R5-006).** Define one logical package
unit (content set/mod/campaign bundle) with a manifest declaring identity,
namespace(s), version, engine/capability compatibility, required/optional/
incompatible dependencies and declared conflicts. A local development directory
and a distributed bundle are two carriers of the same logical package; neither
is privileged by the runtime. The manifest format, archive layout, version
constraint language and hashing algorithm are deferred.

**Resolution and lifecycle.** The resolver is deterministic: it takes a profile
(ordered or constraint-declared list of content sets), checks engine
compatibility, expands transitive requirements, detects cycles and missing
requirements, selects exact versions, detects incompatible constraints, and
produces an immutable resolved-content profile. Ordering is derived from
declared dependencies, not filesystem listing or load timing; explicit order
is allowed only where declared. Optional dependencies activate only when
selected and declared present. Every resolved set has provenance/integrity
metadata; hash mismatch or missing package is a diagnostic, not a fallback to
unrelated content. Mod profiles pin the selected sets, versions, resolution
inputs and integrity so a launch is reproducible. Upgrade, downgrade and
removal are profile transitions with reported dependency/conflict and migration
consequences; installation is a content-store operation, never an implicit
runtime loader. Local development packages use the same manifest and resolver
rules, with optional integrity relaxation only when explicitly marked as a
development profile. Distribution workflows may be added by later tooling;
none requires a centralized service.

**Gaps, assumptions and deferred choices.** Manifest/version-constraint
syntax, archive/package format, hash/signature mechanisms, content-store layout,
update discovery, whether multiple versions coexist in a store, and how
optional dependencies are surfaced to users remain deferred.

## 7. Domain C — Content composition, replacement and conflict resolution

**Basis.** ADR-R4-004 (shared semantic execution foundation and editable
converted content), ADR-R4-011 (versioned native content sets, composition/
replacement readiness), ADR-R4-013 (provider seams), ADR-R4-014 (deterministic
traceability). Requirements: REQ-R5-009–012.

**Questions addressed.** Adding resources; replacing resources; extending
definitions; structured modifications; composing independently authored
content; explicit replacement precedence; conflict detection/reporting;
dependency-aware overlays; conditional modifications; removal/disabling;
compatibility patches; traceability of final resolved content. Arbitrary
last-loaded-wins is not assumed adequate.

**Candidate approaches.**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| C1 Explicit dependency-aware composition graph with typed operations and declared conflict policy (recommended) | Deterministic, inspectable, reproducible; supports patches/extensions; clear ownership and failure diagnosis | Requires operation/extension-point vocabulary; more design work than overlay stacking |
| C2 Whole-resource replacement only | Simple to implement | Cannot express small edits; duplicates whole resources; conflicts are coarse; poor inspectability of intent |
| C3 Last-loaded-wins overlay stack | Superficially simple; familiar from loose file overlays | Load-order dependence; silent conflicts; non-reproducible across tools; hard to diagnose; unfair to independent mods |
| C4 Unrestricted script/code replacement only | Maximum expressive power | Opaque intent; unsafe default; conflicts and validation hard; turns content mods into code execution |
| C5 Hybrid: explicit semantic operations plus declared sandboxed behavior hooks (recommended combination) | Covers data edits and composable behavior; preserves explicit precedence and traceability; fits R4 event/Luau direction | Must keep hooks scoped and validated; no universal hook language in R5 |

**Provisional direction (ADR-R5-003, ADR-R5-004).** A content set declares
typed operations against resolved targets: `add` a new resource, `replace` an
existing resource explicitly, `extend` an existing definition through declared
extension points, `patch` a structured semantic definition, `disable`/`remove`
a resource, and behavior hooks where a target declares a supported composition
point. Whole-resource replacement is allowed only as an explicit operation;
structured semantic modifications are preferred where the target defines a
supported patch surface. A compatibility patch is a normal content set with
an explicit target set/version range and explicit resolution declarations. A
mod cannot silently mutate another content set's private definition; it can
target only public/composable definitions declared by the owner or extension
points.

**Conflict resolution and conditions.** Resolution orders operations by the
dependency graph and target ownership, not by discovery order. If two sets
apply conflicting operations to the same target or an operation's precondition
is unmet, resolution fails with both contributors, source locations and
target identity reported. A conflict may be reconciled only by an explicit
compatibility patch or declared precedence rule in the profile; there is no
implicit universal last-wins. Conditionals are limited to declared predicates
over profile/content-set/version/capability facts or explicit variables, not
ambient filesystem inspection or nondeterministic runtime state. Disable and
remove operations remain visible as operations, not as absent content.
**Traceability.** The resolved content graph records every node's owner,
contributing sets/operations, effective version and provenance; the same
profile and inputs reproduce the same resolved graph and can explain "why is
this definition here?". Inspection and tracing are architectural
requirements, not implementation. **Gaps.** Operation vocabulary per resource
kind, extension-point catalogs, patch semantics, order policy details and
resolved-graph serialization remain deferred.

## 8. Domain D — Luau execution, capabilities and sandbox architecture

**Basis.** Accepted ADR-R4-004 (shared semantic execution foundation; family-aware
native executors; Luau composition), ADR-R4-006 (actor-scoped functions and
explicit host continuations), ADR-R4-002/003 (deterministic timing and state),
ADR-R4-013 (sandboxed Luau tier; R5 designs the mod surface) and ADR-R4-014
(verification hooks). Requirements: REQ-R5-013–016. Builds directly on accepted
ADR-R4-004 and ADR-R4-013; no final Luau API, IR or sandbox implementation.

**Questions addressed.** Host integration; capability-scoped engine access;
script ownership and execution contexts; actor-scoped functions and
continuations; scheduling/yielding/waiting/cancellation; event subscription and
dispatch; deterministic RNG; semantic state access/mutation; composition and
replacement; error isolation/diagnostics; resource and execution budgets;
memory limits; filesystem/network policy; cross-mod communication; permission
declaration/enforcement; debugging/source mapping; capability/API versioning;
trusted engine versus untrusted scripts.

**Candidate approaches.**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| D1 Host-owned capability-scoped Luau contexts per owning package/campaign, actor-bound execution, mediated state/events/RNG and explicit budgets (recommended) | Least-privilege access; deterministic and testable; isolates failures/composition; supports authored and mod scripts without ambient privileges | Requires capability/context design and host mediation work; API/versioning discipline; final design deferred |
| D2 Global Luau state with unrestricted engine API | Easiest to start; full expressive access | No isolation; capability escalation; name collisions; nondeterminism; failures cross mods; unacceptable as default untrusted model |
| D3 One full VM/environment per actor | Strong per-actor isolation in principle | High overhead; awkward shared content-set ownership and cross-actor event semantics; still needs capability mediation; actor lifetimes differ from mod ownership |
| D4 Directly translate all converted original events into Luau as the universal representation | One scripting language for authors | No evidence of semantic equivalence; risks altering recovered family/timing/continuation semantics; conflicts with accepted D2.1 option 2 (family-aware executors); rejected without equivalence evidence |

**Provisional direction (ADR-R5-008, ADR-R5-009).** Luau is hosted by trusted
engine services. Trusted engine functionality is native engine code and
provider implementations. Authored/mod scripts are untrusted content executed
in host-owned, capability-scoped contexts. A context is owned by a declared
content set/mod identity and scoped to a campaign or session; scripts cannot
obtain engine-internal pointers, OS handles, or ambient filesystem/network
access. A shared host VM/pool is an implementation option, but logical
environments, globals and ownership remain isolated per package/context.
Capabilities are declared, granted by the host from manifest/user policy, and
enforced at mediated interfaces (typed handles/tokens); no ambient reflection
into engine state.

**Execution and continuation semantics.** Actor-scoped functions attach to
engine actors/events through declared host services. Host-owned continuations
carry scheduling, yield, wait, preemption, cancellation and invalidation. A
Luau coroutine is a script-scheduling mechanism only: **a Luau coroutine must
not be assumed equivalent to a recovered original interpreter continuation**
(ADR-R4-006's host continuation model governs original family execution).
Script-driven actors interact with waits/handovers through host services; the
host remains responsible for deterministic ordering and invalidation when
actors leave play. Event subscription declares event kinds and ordering within
the deterministic simulation phases. RNG access uses stream handles owned by
the host with deterministic per-script/actor stream state as applicable. State
access and mutation go through capability-mediated semantic views owned by the
domain, not raw memory or private fields of other content sets. Scripts may
compose or replace declared behavior hooks of their own content or public
exports of declared dependencies; replacement follows composition rules.

**Isolation, budgets and diagnostics.** Script errors are isolated at the
script/context boundary, reported with deterministic diagnostics (package,
source map, event/actor and operation when available) and cannot corrupt
unrelated content or engine state. The host enforces declared budgets:
instruction/step accounting or equivalent execution quota, memory and object
limits, event/message quotas and wakeup limits, with deterministic failure
semantics. Filesystem/network are denied by default; any host-provided mediated
service must be explicitly granted and documented. Cross-mod communication
occurs only through declared public interfaces/events/messages, never shared
mutable globals. Capability and script-API versions are declared for
compatibility. Debugging supports source maps and inspection without bypassing
capabilities. **Single content class.** Converted original semantic content and
Luau-authored behavior share the execution foundation and validation path;
Luau does not get privileged access over native family content, and native
converted content is not a second, uninspectable class. **Gaps/deferred.**
Final script representation/IR, public Luau API, sandbox implementation,
capability names, budget quantities, debugger protocol and serialization are
deferred. No implementation is authorized.

## 9. Domain E — Editable converted content and shared authoring semantics

**Basis.** ADR-R4-004 (D2.1 option 2: editable semantic converted content,
family-aware executors, Luau composition), ADR-R4-011 (offline converter to
editable semantic content), ADR-R4-014 (deterministic validation/traces) and
the project rule that converted and authored content remain first-class,
editable, inspectable and composable. Requirements: REQ-R5-017–020.

**Questions addressed.** Inspecting converted events; editing them; replacing
or extending original scripts; creating new events; composing converted and
authored behavior; preserving family semantics; mapping semantic operations to
original evidence; stable identities across edits; source/conversion
provenance; validation/diagnostics; round-trip editing of native semantic
content; human-readable and graphical editing possibilities. Converted events
must not remain opaque bytecode; direct Luau translation is not assumed
semantically equivalent; the requirement is editable native content, not ROM
reconstruction after editing.

**Candidate approaches.**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| E1 Family-aware editable native semantic content (typed operations/definitions) with human-readable projection and structured editing; Luau composition only at declared hooks (recommended) | Preserves family execution semantics; directly inspectable/editable; evidence mapping retained; supports shared validation; no ROM reconstruction | Requires semantic schemas/operation models per family; tooling work deferred; some low-level details may be awkward to edit textually |
| E2 Keep converted events as opaque bytecode; allow replacement only by new scripts | Cheap converter path; original payload untouched | Violates editable/inspectable first-class direction; cannot edit original events natively; opaque content; poor diagnostics/provenance |
| E3 Translate all converted events directly to Luau | Single familiar authoring language; compact toolchain | No evidence of semantic equivalence; hides family-specific semantics and continuation/scheduling differences; incompatible with accepted D2.1 option 2; rejected |
| E4 One generic neutral IR/script for every family | Potential common editor model | Loses meaningful family distinctions unless very expressive; risks imposing wrong universal semantics; IR design premature |

**Provisional direction (ADR-R5-010).** Converted original programs are
represented as editable native semantic content, organized by interpreter/
content family and operation semantics, with stable semantic IDs and explicit
provenance. Each semantic operation/definition maps to original-profile
evidence or recovered semantics where known; unknown details stay explicitly
marked rather than guessed. Inspection shows human-readable semantic views
(textual or structured) plus provenance and validation status. Editing operates
on native semantic content and validates against family semantics; it does not
promise to reproduce an original ROM after editing. Round-trip means
load → edit → save → load of native semantic content preserving meaning and
unsupported constructs as explicit diagnostics/opaque-but-valid only where
policy allows, not binary ROM round-trip. Family-aware native executors remain
authoritative for original-profile semantics; Luau can compose/replace through
declared hooks but is not a blanket translation target. Authored events can use
the same semantic content models or Luau composition where appropriate, giving
converted and authored content one validation/provenance/authoring ecosystem
without requiring identical representations. Textual projections and
structured editors are views over the same content model; no final textual
format, IR or serialization is chosen now. **Gaps/deferred.** Family content
schemas/operation catalogs, unknown-construct policy, canonical textual/
serialization form, round-trip normalization rules, source-map depth,
structured editor model and edit validation rules remain open.

## 10. Domain F — Gameplay rules and profile extensibility

**Basis.** ADR-R4-008 (battle simulation/rules core, event interface to
presentation and content/profile data), ADR-R4-011 (content/profile boundaries),
ADR-R4-013 (capability/content-provider seams) and ADR-R4-002/003 (deterministic
clock/state). Requirements: REQ-R5-021–024. This domain is new project-level
extensibility design; no claim is made that Chrono Trigger originally supported
replaceable rules or dynamically scalable capacities. Owner qualification A
(2026-12-31) governs this domain: Chrono Trigger establishes the fidelity
baseline, not the capability ceiling, and historical hardware limits are not
universal engine constraints.

**Five-way distinction (retained conceptual separation).**

| Layer | Role | Examples (conceptual) |
|---|---|---|
| 1 Fundamental engine services | Trusted host capabilities with deterministic semantics | Simulation clock/scheduler phases, domain state ownership, identity, event/continuation execution, content resolution, persistence, validation, presentation/audio event transport |
| 2 Replaceable gameplay rules | Profile/provider-defined policies and calculations using engine services; delivered as native reusable providers, declarative definitions, sandboxed Luau-authored rules or combinations | Attributes, progression/experience, equipment/inventory, abilities/statuses, damage/healing/combat calculations, target selection, party/participants, encounter construction, action scheduling/turn policies, enemy decision-making, movement/traversal, victory/defeat/rewards, campaign mechanics |
| 3 Content-defined behavior | Authored data, semantic events/scripts and encounter/map definitions | Characters, stats, items, techniques, enemies, maps, dialogs, battles, campaign flow |
| 4 Original-profile compatibility policies | Profile-scoped rules/data preserving original observable behavior, including original limits/quirks where observable; distinct from engine capacity/resource-budget policy | Chrono Trigger profile values, formulas, caps, event semantics, timing compatibility |
| 5 Future engine extensions | New trusted capabilities not expressible in layers 1–4, requiring explicit design/authorization | New simulation primitive or subsystem exposed through a declared extension point |

**Candidate approaches.**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| F1 Engine services + replaceable gameplay providers (native reusable providers, declarative definitions, sandboxed Luau rules and combinations) + content-defined behavior + declared extension hooks; original profile is one rules/content profile (recommended) | Supports CT fidelity and very different authored games; avoids universal schema; keeps deterministic core trusted; ordinary extensions need no C++ fork; scalable capacities | More upfront separation/hook design; provider interfaces, capacity budgets and native-versus-Luau boundary deferred; validation of custom rules needed |
| F2 One universal flexible combat/rules schema for all games | Common tooling and editor model | Over-general schema leaks CT assumptions or becomes a programming language; hard validation; limits novel mechanics |
| F3 Fixed CT battle engine with tunable parameter tables only | Direct for CT fidelity; simpler | Authored games cannot change fundamental rules; violates general engine goal; original limits leak |
| F4 Content scripts own the entire battle loop/scheduling | Maximum flexibility | Moves deterministic clock/scheduling/state ownership into untrusted content; harder verification/security; duplicates engine services; risks unequal content classes |

**Capacity and scaling policy (Qualification A.1).** Engine capacity and
resource-budget policy is distinct from original-profile compatibility policy.
Authored content does not inherit original limits on playable characters,
active party members, battle participants, enemy types, items and equipment,
abilities and techniques, status effects, maps and world regions, event
objects, script instances, campaign progression, or presentation and audio
resources. Capacities are dynamically scalable subject to justified modern
engineering, safety, performance and resource constraints. Any necessary
engine-wide limit must have an independent modern justification, not historical
SNES precedent. Original-profile caps remain profile-scoped compatibility
policies where observable. No arbitrary replacement capacity limits or budget
numbers are selected in R5.

**Meaningful rules extensibility (Qualification A.2).** Ordinary gameplay
innovation within the engine's declared JRPG capability scope must not require
modification or recompilation of the C++ engine. The architecture must support
meaningful authored variation in character attribute systems; progression and
experience systems; equipment and inventory rules; ability and status-effect
mechanics; damage, healing and other combat calculations; target selection;
party composition and participant management; encounter construction; action
scheduling and turn policies; enemy decision-making; movement and traversal
rules; victory, defeat and reward conditions; and campaign-specific mechanics.
Extensibility is not reduced to configuring predefined Chrono Trigger formulas
or replacing values in a fixed Chrono Trigger combat schema. The conceptual
forms are: native engine primitives and services; native reusable gameplay
providers; declarative gameplay definitions; sandboxed Luau-authored rules and
behavior; combinations of native services and authored rules; and genuinely new
engine primitives requiring future native development. The boundary between
native and Luau rules remains an explicit deferred architectural decision, but
its eventual resolution must preserve meaningful author-level gameplay
extensibility. The project does not promise that every conceivable mechanic is
expressible without new native capability; ordinary extensions within the
declared JRPG capability scope should not require an engine fork.

**Determinism and security retained (Qualification A.3).** The strengthened
extensibility direction retains deterministic simulation, domain-owned semantic
state, host-mediated scheduling and continuations, capability-scoped script
access, explicit RNG ownership, resource and execution budgets, validation and
diagnostics, failure isolation, reproducible content resolution and mod-aware
persistence. Security or determinism is not weakened to increase scripting
flexibility. No final rules-provider API, combat schema, Luau interface or
implementation is authorized.

**Provisional direction (ADR-R5-012).** Retain the five-way separation. Engine
services own deterministic timing, scheduling phases, identity/state,
event/continuation execution, content resolution, validation, persistence and
presentation/audio event transport. Replaceable gameplay rules are
profile/provider definitions layered on those services and may use native
reusable providers, declarative definitions, sandboxed Luau-authored rules or
combinations; the Chrono Trigger profile is one rules/content package, not
engine hardcoding. Content definitions and semantic scripts express specific
characters, items, techniques, enemies, encounters, maps and campaign behavior.
Original compatibility behaviors (including caps, ordering quirks and observable
numeric limits) belong to the original content/rules profile, never to
engine-wide capacity. Authored content uses dynamically scalable capacities
subject to justified modern constraints and can exceed original counts without
inheriting original limits. No single universal combat schema is required:
profiles can define their own participant model, scheduling policy,
calculations and data within a common host/rules contract. **Validation and
extension.** Rules profiles validate against declared capability/version
contracts and deterministic constraints. If a desired mechanic needs a new
engine service (layer 5), it is recorded as a future engine-extension
capability and presented for authorization, not smuggled into a profile or
content. Generic hook surfaces are preferred over CT-specific patch points;
exact rule interfaces, capacity limits and budgets remain deferred. **Gaps.**
Boundary between engine scheduling services and replaceable scheduling policies,
provider interfaces, the native-versus-Luau rules boundary, data/extension
schemas, capacity/resource-budget policy and validation contracts remain open.

## 11. Domain G — Original campaigns and total conversions

**Basis.** Project goal (general-purpose engine; Chrono Trigger as one content
set); ADR-R4-001, R4-004, R4-005, R4-007–011 and R4-013; ADR-R4-012 persistence.
Requirements: REQ-R5-025–028. Authored-campaign capabilities are new R5
derived requirements, not recovered CT behavior.

**Questions addressed.** Campaign identity and initialization; starting
characters/initial state; world/map definitions; story and event progression;
custom scenes/endings; campaign-specific gameplay profiles; custom
localization; independent presentation/audio resources; campaign selection and
launch; save isolation/compatibility; standalone distribution. An authored
campaign must require no Chrono Trigger ROM, assets, character definitions,
maps, encounters, story progression, numeric resource IDs, or cartridge/memory
limits. Determine whether accepted R4 seams suffice; identify gaps explicitly.

**Candidate approaches.**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| G1 Campaign is a first-class content set/profile/bundle with own namespace, bootstrap state, rules profile, resources, saves and launch entry; CT content is one optional campaign/content set under the original profile (recommended) | True ROM-independent authoring; clean isolation and distribution; uniform content ecosystem; CT is a peer content set | Requires campaign bootstrap/selection/profile contracts not finalized in R4; packaging/launch gaps must be proposed |
| G2 Total conversion is a mod layered over a required CT base | Reuses base definitions; simple for CT-adjacent mods | Violates no-ROM/no-original-dependency requirement for original campaigns; inherits IDs/limits; fragile removal |
| G3 Fork engine or campaign-specific build | Maximum short-term freedom | Fragmentation; maintenance burden; contradicts general-purpose engine goal |
| G4 Single global default campaign namespace | Simple startup | Collisions; cannot cleanly isolate campaigns/mods/saves or distribute standalone games |

**Provisional direction (ADR-R5-013).** A campaign is a first-class content
set/profile with its own namespace, identity/version, initialization record
(starting characters/party/state/flags), rules/gameplay profile, world/maps,
story/event graph, scenes/endings, localization bundles, presentation/audio
resources and launch metadata. It declares its dependencies. A standalone
campaign has no dependency on Chrono Trigger content, identifiers, assets or
profile; converted CT content is a peer content set/campaign option that uses
the original profile. Campaign selection/launch resolves an explicit campaign
profile and creates campaign-scoped state; it does not scan for a single global
content root or require a default CT namespace. Save identity includes campaign
and content profile so saves are isolated by campaign; cross-campaign use is
invalid unless an explicit supported migration exists. Localization, scenes,
endings, UI/presentation and audio are campaign/content resources, not engine
constants. Campaigns may mix converted and authored content when declared.
Distribution follows the same logical package/profile model as Domain B; local
development and standalone bundles need no service.

**Sufficiency and explicit gaps in R4.** Accepted R4 provides conceptual seams
for content sets, scenes, text/localization, battle/rules split, presentation
events, audio cues, semantic saves and capability providers. R4 does **not**
finalize: campaign identity/bootstrap/selection and launch entry; a
campaign-scoped rules/profile registry; how a game starts without an original
profile; campaign-wide story/progression state ownership and transition
policies; or standalone campaign packaging. R5 proposes these as new
conceptual directions (ADR-R5-013), not as silently expanded R4 decisions; any
new engine capability they imply remains for owner authorization and later
design. **Gaps/deferred.** Campaign launch UI/workflow, profile registry,
bootstrap data model, campaign compatibility/migration across campaign versions,
ending/credits conventions, distribution format and default-profile behavior
remain open.

## 12. Domain H — Editor architecture and authoring workflows

**Basis.** ADR-R4-001 (headless simulation/responsibility boundaries), R4-003
(domain-owned semantic state), R4-004 (editable semantic content),
R4-011 (content boundary) and R4-014 (deterministic validation/trace); project
goal of an integrated authoring environment. Requirements: REQ-R5-029–032.
Editor development is not authorized in R5.

**Questions addressed.** Projects/content-set management; maps/tilesets/
collision; traversal; characters/animation; items/equipment/abilities;
encounters/enemy behavior; events/scripts; dialogue/localization;
scenes/cinematics; audio resources/cues; gameplay profiles; dependencies and
overlays; validation/diagnostics; debugging/simulation inspection. Alternatives
such as separate desktop editor, integrated development tools, shared authoring
libraries and hybrid arrangements; undo/redo; transactional editing; autosave/
recovery; import/export; preview; headless validation; source-control-friendly
content; external editing/interoperability; extensible tooling; accessibility
and keyboard/mouse usability. No UI framework, layout, implementation language
or file format commitment.

**Candidate approaches.**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| H1 Hybrid: shared authoring core/libraries + headless tools/validation + replaceable editor front end (recommended) | One content model for editor/tools/engine; testable headless; UI can evolve independently; supports external tools and automation | Requires a clean authoring-core boundary and stable internal model (not final public format); UI work deferred |
| H2 Monolithic separate desktop editor owning all logic | Clear product surface | Duplicates content/validation/simulation logic; hard automation/headless checks; risk of divergence from runtime semantics |
| H3 Integrated in-engine editor only | Reuses running engine and preview directly | Couples editor UI to runtime; weaker batch/source-control workflows; harder external tooling; platform/UI constraints |
| H4 Plain-text files + external tools only, no authoring architecture | Minimal upfront work | No coherent validation/undo/migration/inspection model; poor accessibility for complex maps/events; duplicates logic across tools |

**Provisional direction (ADR-R5-011).** Treat authoring as a separate concern
using shared authoring libraries/services over the same content model,
resolver, validation and deterministic simulation as runtime. A future editor
is a replaceable front end; headless command-line validation/import/export and
preview are first-class authoring workflows. The editor should support the
listed domains through one project/content-set model, dependency/overlay
inspection, diagnostics, and simulation inspection/debugging. Preview runs
the deterministic simulation headlessly and may attach a presentation
provider; no privileged editor-only content path. Edit operations use a
transactional command model supporting undo/redo, dirty tracking, crash-safe
autosave/recovery and explicit validation before save/export. Human-readable,
inspectable, source-control-friendly content is required; if a canonical
machine format is needed, deterministic stable ordering/line endings should
make diffs reviewable (format deferred). Import/export and external editing
are supported through clear boundaries and stable IDs/interoperability, not
a closed proprietary store. Editor tooling should be extensible, and workflows
should remain usable with keyboard/mouse and accessibility needs in mind
without selecting a UI framework, layout, implementation language or final
content format. Converted events are inspectable/editable through the same
semantic authoring model (Domain E). **Gaps/deferred.** Editor UI framework,
implementation language, process/plugin architecture, preview protocol,
canonical text format, undo granularity, asset import pipelines, debugger
protocol, accessibility specifics and extension API remain deferred. Editor
development is not authorized in R5.

## 13. Domain I — Mod-aware persistence and migration

**Basis.** ADR-R4-003 (domain-owned semantic state, explicit handovers),
ADR-R4-012 (versioned semantic snapshot, validation, migrations, content and
mod references, atomic slots) and ADR-R4-013 (provider seams); extends with
mod-owned state. Requirements: REQ-R5-033–036. Original-save import remains
deferred.

**Questions addressed.** Mod-owned persistent state; namespaced ownership;
versioned state definitions; save references to content sets/dependencies;
replacement and save compatibility; mod install/removal during a campaign;
state migrations; missing/incompatible content; renamed/removed identifiers;
save validation; atomic persistence; diagnostic/recovery workflows; campaign
isolation; deterministic restoration. No silent state loss or corruption as a
default.

**Candidate approaches.**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| I1 Strict validation + explicit ordered migrations + declared compatibility ranges + namespaced extension state; refusal/diagnostics when unresolved (recommended) | Protects user state; deterministic and auditable; supports mod versions/removal with explicit policy; matches R4-012 | Requires migration discipline and authoring of migrations; not transparent when content changes incompatibly |
| I2 Best-effort load, drop unknown/missing state | Never blocks loading | Silent state loss/corruption risk; hides incompatibility; violates project requirement |
| I3 Single un-namespaced extension blob for all mods | Simple save extension | Collisions/ownership ambiguity; independent mods interfere; migration/versioning hard |
| I4 Restart campaign or re-save on any content change | Simple invariant | Unacceptable loss of progress; does not support mod updates/removal; poor user experience |

**Provisional direction (ADR-R5-014).** Build on ADR-R4-012: a save is a
versioned semantic snapshot with campaign identity, rules/content profile,
resolved content-set references (identities, versions, integrity/dependency
profile), engine/save schema version and ordered state sections. Each content
set/mod owns its persistent state in a namespaced section with a declared
section schema version and validation; absent sections mean no state declared,
not permission to drop present state silently. The host records references to
content sets/dependencies required for restore and validates them before
commit/load. Campaign isolation is mandatory: a save belongs to one campaign
identity/profile; loading elsewhere is rejected unless an explicit supported
migration/copy policy says otherwise.

**Migration and compatibility.** Compatibility is handled through a combination
of strict schema/version validation, declared compatibility ranges and
explicit per-namespace ordered migrations supplied by content sets or trusted
migration definitions. Before applying migrations, the host validates
preconditions and available chain; failures are reported with missing/incompatible/
renamed/removed content identities and recovery choices. Migrations are
deterministic transformations; the host validates results before atomic commit.
Renamed identifiers resolve through declared aliases (Domain A); removed
content requires an explicit migration/disposition or the load is refused with
diagnostics, never silent deletion. Mod installation/removal/update during a
campaign is an explicit profile change: the user sees dependencies,
incompatibilities, migration availability and consequences; a live campaign
cannot silently adopt a different resolved profile. Saves remain atomic (write
validated snapshot to new slot/version then atomically switch), retain
recoverable prior state where policy allows, and support deterministic
restoration of declared RNG/state plus host reconstruction of transient state
per ADR-R4-003. Diagnostic and recovery workflows are architectural needs;
formats and tools are deferred. **Gaps/deferred.** Migration definition
language/ownership, compatibility-range syntax, removal policy, alias/migration
interaction, save schema/format, rollback/backups, diagnostics UI/protocol and
original-save import (deferred unless separately authorized) remain open.

## 14. Domain J — Presentation, audio and localization extensibility

**Basis.** ADR-R4-007 (distinct menu/world/help text semantics over shared
formatting/glyph/locale services), ADR-R4-009 (backend-neutral logical 2D
presentation contract; backend deferred), ADR-R4-010 (audio cue/policy/backend/
resource separation; sequence-capable; fidelity conditional), ADR-R4-013
(provider seams). Requirements: REQ-R5-037–040. Owner qualification B
(2026-12-31) governs this domain: retain the backend-neutral rendering and
qualified audio directions, but backend neutrality must not become a
lowest-common-denominator capability restriction. No premature backend, shader,
effects-architecture, audio-engine or original-music representation choice is
made.

**Questions addressed.** Visual resources; animation definitions; presentation
effects; UI resources/layouts; fonts/glyphs; dialogue/localization; music/SFX;
audio cues/synchronization metadata; campaign-specific presentation policies.
Authored content must not be limited to original presentation/audio hardware
capabilities. Modern logical presentation capabilities must be expressible
without exposing backend handles or state. Capability negotiation must separate
core, standardized, optional, content-required and fallback/refusal behavior.

**Candidate approaches.**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| J1 Logical presentation/audio/resource definitions + provider-neutral contracts + declared capability negotiation permitting modern capabilities beyond SNES (recommended) | Backend-independent authored content; can exceed original capabilities; supports mods/campaigns/localization; matches R4-009/010; explicit validation/fallback/refusal | Needs capability vocabulary, declaration syntax and fallback policy; backend feasibility still unproven without prototypes |
| J2 Fixed engine resource types and layouts approximating original hardware | Straightforward CT path | Limits authored content/UI/effects; leaks old constraints; poor extensibility |
| J3 Content directly references/loads backend assets and APIs | Few abstractions | Couples content to backend; breaks portability/modularity; unsafe and unverifiable |
| J4 One global visual/audio/localization policy | Simple | Campaigns/mods cannot vary presentation policies safely; conflicts with mod composition and campaign identity |
| J5 Backend-neutral contract restricted to the lowest common capability subset every backend can implement | Simple uniform contract; broad backend support | Prohibits advanced capabilities merely because a simpler backend lacks them; blocks modern authored presentation; turns neutrality into a capability ceiling |

**Provisional direction (ADR-R5-015).** Retain ADR-R4-009's backend-neutral
logical presentation direction and ADR-R4-010's qualified audio direction.
Content declares logical presentation resources (images/sprites/tiles/fonts/
glyphs/UI definitions/effects/animations), localization resources and audio
resources/cues/policies with semantic metadata; backend-neutral providers
realize them. Resource identity, content references and validation are
storage-independent (Domain A). **Modern logical capabilities (Qualification
B.1).** The logical model must permit authored content to express modern
presentation capabilities beyond those available on the SNES. Conceptual
examples, which are not a finalized feature list or implementation
authorization, include high-resolution rendering; widescreen and configurable
aspect ratios; full-color resources; resolution-independent UI and text;
additional visual layers; flexible animation systems; advanced blending and
masking; programmable visual effects; dynamic lighting where appropriate to a
2D engine; particle effects; richer scene transitions; modern camera behavior;
higher-resolution assets; independently paced presentation; and modern audio
resources and playback capabilities. Original palette behavior, screen effects,
layering semantics and other observable presentation characteristics remain
supported where required by the original content profile; they do not define
the engine's maximum expressive capabilities. **Capability negotiation
(Qualification B.2).** Distinguish (1) core logical presentation capabilities
required by the engine; (2) additional standardized logical capabilities;
(3) optional advanced capabilities supported by particular providers;
(4) required capabilities declared by authored content; (5) explicitly
permitted fallback behavior; and (6) unsupported capabilities requiring
diagnostics or refusal to load the affected content. Do not require every
backend to implement every advanced capability identically. Do not prohibit
advanced capabilities merely because a simpler backend cannot provide them.
Authored campaigns and mods can declare modern presentation requirements.
Capability negotiation provides predictable validation and diagnostics.
Fallback behavior must be explicit and permitted by the applicable content or
presentation policy; silent degradation is not an acceptable universal
default. Backend-specific handles, APIs and hardware state are not exposed as
the ordinary content-authoring interface. **Other directions retained.** UI
resources and layouts are content-driven and composable; fonts/glyph resources
and layout policies are declarative, with coverage/fallback validation.
Localization stays separable from content logic: semantic message keys,
bundles and locale selection are content/provider resources; distinct menu,
world and help text semantics remain available where a profile needs them,
over shared formatting/glyph/locale services. Audio keeps
cue/policy/backend/content resource separation; audio cues carry synchronization
metadata for logical presentation timing while realization stays
backend-specific. Campaign/mod presentation policies are content/profile-scoped
and composable, not engine-global. **Deferred (Qualification B.3).** R5 does
not select SDL_Renderer versus SDL_GPU, a final rendering backend, a shader
language or shader interface, a final effects architecture, an audio engine, an
original-music playback representation, final visual or audio resource formats,
a capability declaration syntax or a final fallback policy. Capability
vocabulary, effect/layout contract, font/glyph pipeline, cue metadata schema,
localization format and original-music fidelity remain deferred/blocked. No
rendering, audio or runtime prototype is authorized.

## 15. Domain K — Security, trust and failure isolation

**Basis.** ADR-R4-004 (shared execution; untrusted authoring/script tier),
ADR-R4-013 (sandboxed Luau tier), ADR-R4-014 (deterministic verification and
content validation); project constraint: no unrestricted native-code mods by
default. Requirements: REQ-R5-041–044. No security subsystem is implemented in
R5, and package signing is not assumed to establish trust or safety.

**Questions addressed.** Untrusted package ingestion; malformed resources; path
traversal/unsafe archive extraction; excessive resource consumption; dependency
impersonation/identity conflicts; capability escalation; unauthorized
filesystem/network access; unsafe cross-mod interaction; script failure
isolation; deterministic execution failures; content validation boundaries;
package provenance/integrity; diagnostics/safe recovery. Separate mandatory
engine protections from optional distribution-platform policies.

**Candidate approaches.**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| K1 Layered untrusted-by-default model: safe ingestion + capability least privilege + budgets + mediated interfaces + validation/integrity; optional signing/platform policy (recommended) | Defense in depth independent of distribution channel; deterministic failure boundaries; supports arbitrary user content safely | Design/validation effort; budget/capability policy tuning; cannot eliminate all content-quality or social-engineering risk |
| K2 Treat signed packages as trusted/safe | Simple trust signal; distribution convenience | Signing proves key possession/artifact integrity, not benign behavior; compromised/malicious signed mods still dangerous; excludes unsigned local content |
| K3 Prompt user for blanket trust on first use with full access | Minimal sandbox work | Users cannot assess capabilities; mods get ambient access; identity/capability escalation easy; unacceptable default |
| K4 No sandbox; rely on curated repositories/moderators | Less engine work | Excludes local/independent content; curation does not protect against accidental/deterministic faults or supply-chain compromise; violates constraint |

**Provisional direction (ADR-R5-007, ADR-R5-009).** Treat all user-supplied
content/scripts as untrusted by default. **Mandatory engine protections**
(independent of distribution service): package ingestion validates structure,
member paths, link targets and sizes before extraction; reject absolute paths,
path traversal, unsafe links/devices, oversized members/counts/decompression
bombs and malformed manifests/resources; resource parsers validate types,
ranges, references, limits and syntax before use; identity resolution prevents
dependency impersonation and namespace takeover (owned namespaces, declared
dependencies, collision errors, no implicit shadowing of another set's private
IDs); capabilities are declared and granted least-privilege, with no ambient
filesystem/network/engine handles; Luau execution has deterministic instruction,
memory, object, message and wakeup budgets and isolated failure boundaries;
cross-mod interaction only through declared public interfaces/events/messages;
state/save content is validated and migrated safely; package/integrity metadata
(hashes/provenance) is checked for the selected profile; failures produce
deterministic diagnostics and safe recovery (refuse/quarantine/rollback),
never partial unvalidated application to live state. Trusted engine code and
untrusted content remain a clear boundary; engine/provider code is not supplied
by ordinary mods. **Optional distribution-platform policies** (signing,
reputation, curation, update channels, permission prompts, sandboxing at OS
level) may layer on top but are not mandatory engine trust assumptions. Signing
is an authenticity/integrity aid, not a safety proof. User-mediated granted
capabilities and transparent declaration are preferred to binary trust.
**Gaps/deferred.** Detailed threat model, capability catalog and grant UX,
budget calibration/accounting algorithms, archive/extraction implementation,
platform policy interfaces, cryptographic algorithms and incident/recovery
tooling remain deferred; no security code is authorized.

## 16. Domain L — Modding verification and compatibility testing

**Basis.** ADR-R4-014 (deterministic headless simulation, trace/snapshot/replay
hooks, content validation, provenance-tagged golden fixtures, synthetic
authored-content tests) and requirements tracing to R4-002, R4-003, R4-011–013.
Requirements: REQ-R5-045–048. No production test harness or runtime prototype is
authorized in R5.

**Questions addressed.** Synthetic authored campaigns; original-content
modifications; dependency resolution; overlay composition; conflict detection;
deterministic mod execution; capability enforcement; sandbox isolation; state
migration; missing dependencies; invalid content; cross-version compatibility;
mod interaction; total conversions; provenance/traceability. Distinguish
structural validation, semantic validation, synthetic execution,
recovered-behavior expectations and independently observed runtime evidence.
No original-game equivalence claim from synthetic fixtures or static analysis.

**Candidate approaches.**

| Candidate | Advantages | Disadvantages |
|---|---|---|
| L1 Layered verification: structural validation → semantic validation → deterministic synthetic execution → compatibility/security suites → future independently observed runtime/differential evidence (recommended) | Matches R4-014; catches defects at cheapest layer; works under current authorization; separates evidence classes; supports mods/campaigns | Cannot prove unobserved original behavior; needs fixture/provenance discipline and future runtime authorization for fidelity evidence |
| L2 Only structural schema validation | Cheap; catches malformed data | Misses semantic conflicts, dependency/override bugs, capability escapes, migration errors, runtime scheduling interactions |
| L3 Only end-to-end synthetic game runs | High-level confidence | Slow/fragile diagnosis; weak coverage of malformed inputs/security negative cases; still not original-runtime evidence |
| L4 Infer compatibility/equivalence from static analysis or provenance | No execution needed | Unsupported claim; misses dynamic composition/migration/script failures; violates evidence discipline |

**Provisional direction (ADR-R5-016).** Build on ADR-R4-014 with a layered,
provenance-tagged verification architecture: (1) **Structural validation** —
package/manifest parsing, identity/reference resolution, collisions, dependency
constraints/cycles, resource schema/size/path safety, save/section schema,
provenance presence; (2) **Semantic validation** — family/operation validity,
extension-point and patch applicability, overlay conflict preconditions,
capability declarations against granted/available capabilities, rules-profile
contract, migration chains, resolution/trace invariants; (3) **Synthetic
execution** — deterministic headless campaigns/mods under profiles, tracing
resolved content, dependency selection, overlay results, script dispatch/waits/
RNG/state access, budgets and failure isolation, save/migration/restore,
checking expected effects from synthetic or recovered-semantics model fixtures
with provenance labels; (4) **Compatibility/security suites** — cross-version
profiles, mod interactions, missing/incompatible content, capability negative
tests, malformed/traversal/oversized/impersonation inputs, deterministic
failure/recovery; (5) **Future independently observed runtime/differential
evidence** — seams defined but blocked under current authorization. Tests must
distinguish structural/semantic/synthetic/recovered-expectation/runtime
classes in fixture metadata. Synthetic fixtures and static analysis never
establish original-game equivalence. Total conversions and mixed campaigns run
through the same resolved-content/synthetic pipeline with no CT dependency;
original-content mods check regression against modeled semantics only. Future
harness/implementation remains deferred; R5 defines conceptual architecture
and validation requirements only. **Gaps/deferred.** Validation rule catalogs,
fixture provenance format, test harness design, capability negative-test
suite, cross-version matrix policy, migration fixture rules and future runtime
capture authorization remain open.

## 17. Cross-domain capability scenarios

The following hypothetical authoring scenarios evaluate the proposed set of
solutions together. They are conceptual evaluations, not implementation
assignments. Each row names required capabilities/requirements, relevant
accepted R4 ADRs, proposed R5 ADRs, extension mechanisms, ownership and
dependency boundaries, validation needs, compatibility/security implications,
and remaining gaps or owner decisions. No scenario authorizes implementation.

| # | Scenario | Required capabilities and REQ-R5 | Accepted R4 ADRs | Proposed R5 ADRs | Extension mechanisms | Ownership and dependency boundaries | Validation requirements | Compatibility and security implications | Remaining gaps and owner decisions |
|---|---|---|---|---|---|---|---|---|---|
| S1 | Localization-only mod | Text/localization resources and content composition (REQ-R5-009, REQ-R5-010, REQ-R5-037, REQ-R5-040) | ADR-R4-007, ADR-R4-011, ADR-R4-013 | ADR-R5-003, ADR-R5-015 | Localization bundle content set with explicit `replace`/`extend` operations on declared message keys; no script required; profile selects sets | Mod owns its locale bundle and namespace; references original message IDs only through public content keys and declared dependency; no ownership of engine text semantics | Structural key/reference validation, locale/format validation, overlay conflict detection, synthetic rendered-text checks | Low script risk; untrusted text parsing limits; locale fallback/format policy; no silent override of another mod unless explicit operation | Message-key namespace and alias policy, locale/format schema and glyph/font fallback remain deferred; owner decision on composition rules (D1/D2) |
| S2 | Visual resource replacement mod | Visual resource identity, replacement, backend-neutral presentation declarations, modern logical capabilities and capability negotiation/fallback (REQ-R5-001, REQ-R5-009, REQ-R5-010, REQ-R5-037–039) | ADR-R4-009, ADR-R4-011, ADR-R4-013 | ADR-R5-001, ADR-R5-003, ADR-R5-015 | Content set replaces a declared visual/animation resource, declares modern logical capabilities (for example higher resolution or additional layers) and content-required/fallback policy; presentation provider realizes it | Mod owns replacement resource; targets public resource ID by explicit `replace`; no backend handles; profile resolves version; capability requirements validated against provider | Structural image/animation/capability validation, provenance check, conflict detection, capability-negotiation diagnostics and synthetic presentation-contract check | Untrusted resource parsing/size limits; no backend selection; unsupported requirements diagnose or refuse; fallback must be explicit, never silent degradation or lowest-common-denominator restriction | Capability vocabulary, animation/effects schema, capability declaration syntax, fallback policy and backend feasibility prototypes remain deferred; owner decision on presentation extension direction (D4.4) |
| S3 | Mod edits an original dialogue or field event | Editable native semantic content, stable IDs, provenance retention, structured patch, family semantics, validation (REQ-R5-017–020, REQ-R5-009–012) | ADR-R4-004, ADR-R4-005, ADR-R4-006, ADR-R4-007, ADR-R4-011 | ADR-R5-003, ADR-R5-004, ADR-R5-010 | Converted event loaded as editable family-aware semantic content; mod uses semantic `patch`/`extend` at declared operation points; original provenance retained | Original converted set owns base event; mod targets public/composable semantic operations; no opaque bytecode mutation; profile reproducibility | Structural family-schema validation, semantic precondition checks, conflict detection, synthetic event execution/trace against modeled expectations | Mod content untrusted; script hooks capability-scoped; no original-runtime equivalence claim; original behavior quirk retained in profile | Per-family operation schemas, patch granularity, unknown-construct policy and textual/IR form are deferred; owner decision on editable-content representation (D3) |
| S4 | Mod adds a new playable character | New content definitions, identity/ownership, composition, characters/animation, abilities/inventory integration, scalable party/participant capacity, save compatibility (REQ-R5-001–004, REQ-R5-009, REQ-R5-021–024, REQ-R5-033) | ADR-R4-003, ADR-R4-008, ADR-R4-011, ADR-R4-012, ADR-R4-013 | ADR-R5-001, ADR-R5-003, ADR-R5-012, ADR-R5-014 | Mod content set adds scoped character definition, visuals, animation, stats, starting/joining data and declared rule/content references; rules provider supports party/progression semantics; campaign/profile references it | Mod owns new character namespace; depends on declared rule/content contracts; cannot redefine private base definitions; save section namespaced | Structural/semantic validation, reference resolution, profile compatibility, capacity-policy distinction checks, synthetic recruitment/save-restore checks | Untrusted definitions/scripts; dynamically scalable character/party capacity without original limit, any engine limit independently justified; save migration when mod added; capability-scoped event hooks | Campaign/party integration hooks and rules-provider contract for progression/party composition are open; native-versus-Luau rules boundary deferred; owner decision on rules/profile model (D4.1) |
| S5 | Mod adds new techniques, equipment and enemy encounters | Content additions plus replaceable rules/definitions, encounter composition, scalable counts, references, validation (REQ-R5-005–012, REQ-R5-021–024) | ADR-R4-008, ADR-R4-011, ADR-R4-013 | ADR-R5-003, ADR-R5-005, ADR-R5-006, ADR-R5-012 | Mod content set adds items/techniques/enemies/encounters, uses declared rules-profile calculations and encounter composition mechanism; ordinary rules variation via native providers, declarative definitions or sandboxed Luau; dependencies declared in manifest | Mod owns new definitions; rules profile owns formulas/policies; references to public base types through declared dependencies | Structural definitions, semantic rule/type validation, reference/conflict checks, capacity-policy checks, synthetic battle/encounter simulation and deterministic outcomes | Untrusted data/scripts; no universal combat schema; dynamically scalable item/technique/status/enemy/battle capacities without original limits, any engine limit independently justified; capability/budget isolation for behavior hooks | Rules-provider interfaces, encounter composition contract, native-versus-Luau boundary and technique/status application hooks not finalized; owner decision on gameplay policy model (D4.1) |
| S6 | Mod extends an existing map and story sequence | Map/world resources, extension points, events/progression, composition, dependency-aware overlays, save refs (REQ-R5-009–012, REQ-R5-026–027, REQ-R5-029–031, REQ-R5-033) | ADR-R4-001, ADR-R4-003, ADR-R4-004, ADR-R4-011, ADR-R4-012 | ADR-R5-003, ADR-R5-004, ADR-R5-013, ADR-R5-014 | Mod extends declared map/collision/traversal and story/event extension points; explicit operations and declared dependencies; additions namespaced; resolved trace shows contributors | Map/story owner exposes public extension points; mod cannot silently alter private definitions; campaign/profile pins dependency order; save records resolved refs | Structural map/collision/reference validation, semantic extension-point compatibility, overlay conflict detection, synthetic traversal/story path and save migration checks | Untrusted map/event content; no traversal/event runtime privileges beyond capabilities; missing dependency blocks with diagnostics; save needs migration | Extension-point catalog, story progression model, map/traversal rule contract and campaign bootstrap gaps remain; owner decision on total-conversion/campaign seams (D4) |
| S7 | Mod introduces substantially different battle rules | Replaceable gameplay rules/profile, engine services, content-defined behavior, meaningful author-level variation without C++ forks, validation, separation from CT profile (REQ-R5-021–024) | ADR-R4-002, ADR-R4-003, ADR-R4-008, ADR-R4-011, ADR-R4-013 | ADR-R5-006, ADR-R5-008, ADR-R5-012 | Rules profile/provider replaces declared rules hooks (attributes, progression, equipment, abilities/statuses, damage/healing, targeting, party, encounters, scheduling/turn policy, enemy decisions, movement, victory/rewards) using native reusable providers, declarative definitions, sandboxed Luau or combinations; CT profile untouched | Rules provider owns rules behavior; engine owns clock/state/execution; mod cannot replace engine services or gain host privileges; declared dependency on rules contract version | Semantic rules-contract validation, capability declaration, capacity-policy distinction checks, synthetic battle tests for scheduling/determinism, comparison against profile expectations only | Untrusted provider/script bounded by capabilities/budgets; deterministic simulation, host scheduling/continuations, RNG ownership and mod-aware persistence retained; no CT equivalence claim; no universal schema | Rules-provider interface boundary, native-versus-Luau rules boundary (explicit deferred decision), capacity/resource-budget policy, engine-extension escalation path and validation contract remain open; owner decision on rules architecture (D4.1) |
| S8 | Two independent mods modify the same original resource | Identity/conflict detection, explicit composition, ownership, traceability, diagnostics (REQ-R5-002, REQ-R5-009–012) | ADR-R4-011, ADR-R4-013, ADR-R4-014 | ADR-R5-001, ADR-R5-003, ADR-R5-004, ADR-R5-006 | Both mods declare operations against the same public resource; resolver detects conflict and reports both contributors; profile may select explicit compatibility patch or precedence | Each mod owns its operations; neither owns the original target; dependencies/versions explicit; no implicit last-loaded-wins | Conflict reporting accuracy, deterministic resolution/precedence, resolved-content trace, synthetic check that no ambiguous result loads | Untrusted mods cannot impersonate owner namespace; conflicting ops fail safely; resolution reproducible; no silent data loss | Conflict-resolution policy per operation type, precedence declaration syntax and diagnostics format remain open; owner decision on composition/conflict model (D1/D2) |
| S9 | Compatibility patch reconciles conflicting mods | Explicit composition, dependency resolution, version constraints, provenance/traceability (REQ-R5-005–012) | ADR-R4-011, ADR-R4-013 | ADR-R5-003, ADR-R5-004, ADR-R5-005, ADR-R5-006 | Separate patch content set declares target mod/version range and explicit resolution operations; profile loads both mods plus patch as an ordered dependency-aware unit | Patch owns only its declared reconciliation operations; target identities/versions declared; no private access; profile trace explains final result | Structural manifest/constraint validation, semantic precondition/conflict resolution, synthetic resolved-graph and behavior checks | Patch is still untrusted content; capabilities bounded; version mismatch fails with diagnostics; reproducible resolution | Patch/operation language, dependency conflict semantics and version-range syntax deferred; owner decision on patch model (D1/D2) |
| S10 | Mod update requires persistent-state migration | Namespaced versioned mod state, save references, explicit migration chain, compatibility ranges, atomic update, recovery (REQ-R5-033–036) | ADR-R4-003, ADR-R4-012, ADR-R4-014 | ADR-R5-006, ADR-R5-014, ADR-R5-016 | Updated mod declares state schema version and ordered migration; host validates current save refs/version and migration chain, applies deterministic transform, validates result, commits atomically | Mod owns its state namespace/migration; host owns save envelope/atomicity; other mod state unaffected; campaign isolation enforced | Pre/post migration validation, missing/incompatible content diagnostics, synthetic save fixture with provenance, deterministic restore check | Untrusted migration runs bounded/validated; failure leaves prior save intact; no silent state loss; dependency/version mismatch blocks safely | Migration definition model/ownership, compatibility ranges, rollback policy and save format deferred; owner decision on persistence/migration approach (D4) |
| S11 | Campaign mixes converted and newly authored content | Content identity/resolution, composition, editable converted semantic content, campaign profile, rule/presentation/audio/localization mix, modern presentation capability negotiation, save isolation (REQ-R5-001–004, REQ-R5-017–020, REQ-R5-025–027, REQ-R5-037–040) | ADR-R4-004, ADR-R4-007, ADR-R4-008, ADR-R4-009, ADR-R4-010, ADR-R4-011, ADR-R4-012, ADR-R4-013 | ADR-R5-001, ADR-R5-003, ADR-R5-010, ADR-R5-013, ADR-R5-014, ADR-R5-015 | Campaign manifest declares converted content set plus authored content set; shared resolver/composition and semantic authoring model; profile selects rules/presentation; authored modern capabilities negotiated with explicit fallback/refusal; original profile retains original presentation policies; all sets namespaced | Campaign owns campaign identity/state; converted set retains original provenance and original-profile policies; authored set owns new content; cross-references only via declared public IDs/dependencies | Identity/reference validation, provenance label checks, composition validation, capability-negotiation/fallback diagnostics, synthetic play/save path mixing both sets; no ROM at runtime | Untrusted authored scripts isolated; converted content keeps profile semantics; missing declared set fails safely; unsupported presentation requirements diagnose or refuse, no silent degradation; no ROM asset/ID requirement for authored additions | Campaign bootstrap/selection, mixed-profile policy, capability declaration syntax/fallback policy and full authoring/editor representation remain gaps; owner decisions on content model/campaigns/presentation (D1/D3/D4.2/D4.4) |
| S12 | Entirely original campaign with no ROM-derived dependencies | Standalone campaign identity/init, world/maps/story/characters, replaceable rules without C++ forks, scalable capacities, modern presentation/audio/localization, packaging/profile, save isolation, launch (REQ-R5-025–028, REQ-R5-029–031, REQ-R5-021–024, REQ-R5-037–040) | ADR-R4-001, ADR-R4-005, ADR-R4-007, ADR-R4-008, ADR-R4-009, ADR-R4-010, ADR-R4-011, ADR-R4-012, ADR-R4-013 | ADR-R5-001, ADR-R5-005, ADR-R5-006, ADR-R5-011, ADR-R5-012, ADR-R5-013, ADR-R5-014, ADR-R5-015 | Campaign content set with own namespace/bootstrap/rules profile/resources/base; resolved by profile and launched as campaign; CT content absent; rules variation via declared providers/declarative/Luau combinations; modern presentation requirements negotiated with explicit fallback/refusal; same authoring/validation pipelines | Campaign owns all identities/content/state; rules profile owns gameplay policies; engine provides services; dynamically scalable capacities without CT IDs/limits; saves campaign-isolated | Structural/semantic validation, reference closure with zero CT content, capacity-policy checks, capability-negotiation diagnostics, synthetic launch/progression/save checks, standalone profile resolution | Untrusted campaign content sandboxed; missing/bad resources diagnosed; unsupported capability requirements diagnose or refuse rather than silently degrade; no hidden dependency on original profile, ROM or original limits; deterministic execution | Campaign bootstrap/selection/profile registry, campaign-specific mechanics hooks, native-versus-Luau boundary, capacity/resource-budget policy, presentation capability/fallback policy and standalone distribution format not finalized; owner decisions on rules/campaign/presentation (D4) |
| S13 | Malicious or defective package attempts unauthorized access or excessive consumption | Untrusted ingestion, safe extraction, capability least privilege, budgets/isolation, identity/impersonation detection, deterministic failure/recovery, integrity (REQ-R5-013, REQ-R5-015, REQ-R5-041–044, REQ-R5-045–046) | ADR-R4-004, ADR-R4-013, ADR-R4-014 | ADR-R5-005, ADR-R5-007, ADR-R5-008, ADR-R5-009, ADR-R5-016 | Host validates package/structure before extraction, rejects unsafe paths/sizes, grants declared capabilities conservatively, enforces instruction/memory/object budgets, blocks ambient FS/network and private cross-mod access, isolates failures, offers safe recovery | Package owns only its namespace/declared capabilities; host owns ingestion/capability enforcement/budgets/trust boundary; other mods/campaign state protected | Negative structural/semantic tests (traversal, oversized/malformed, impersonation), capability-escalation tests, budget-exhaustion/sandbox-isolation tests, deterministic failure and recovery checks | Core engine security: untrusted default, signing not sufficient, deterministic bounded failure, no silent partial application; platform curation/signing optional layer | Threat model, capability catalog, budget calibration, extraction implementation and platform-policy interface deferred; owner decision on security/trust model (D2/D3) |
| S14 | Author inspects, edits and debugs a converted event in the authoring ecosystem | Editable native semantic content, provenance, human-readable/structured views, authoring validation, transactional editing, preview/debug and simulation inspection (REQ-R5-017–020, REQ-R5-029–032, REQ-R5-045–048) | ADR-R4-004, ADR-R4-006, ADR-R4-011, ADR-R4-014 | ADR-R5-004, ADR-R5-010, ADR-R5-011, ADR-R5-016 | Authoring core loads converted semantic event with provenance; human-readable/structured view exposes operations; edits are transactional native semantic operations; headless validation/preview traces the event; no ROM reconstruction | Converted content owner owns base semantics/provenance; author edits native semantic content under family validation; editor front end has no privileged runtime path; preview uses resolved content/profile | Family schema/semantic validation, edit preconditions, round-trip native content check, provenance retention, deterministic preview/trace and diagnostics | Editor/authoring tools operate on untrusted content safely; no bypass of validation/capabilities; no claim edited content matches original ROM; preview evidence labeled synthetic | Family semantic schemas, canonical human-readable/IR representation, debugger/source-map protocol, undo granularity and UI framework deferred; owner decision on editable-content and editor architecture (D3) |

Scenario coverage confirms no accepted R4 decision is revised silently. The largest
new seams are campaign bootstrap/selection (S11–S12), replaceable rules-provider
boundaries (S4–S7, S12), editable family semantic operation models (S3, S14),
composition/patch vocabulary (S1–S9) and authoring-core/preview boundaries
(S14). Owner qualifications A and B (2026-12-31) strengthen rules capacity and
extensibility (S4, S5, S7, S12) and modern presentation capability negotiation
(S2, S11, S12) within the same ADRs; no new requirement or ADR identifier was
manufactured. Each is assigned to a proposed R5 ADR and owner decision group.

## 18. Security, compatibility and evidence synthesis

**Trust boundary (derived from Domains D and K).** Trusted engine code and
provider implementations are native code reviewed as part of the engine.
Packages, mods, campaigns, converted content, authored data and Luau scripts
are untrusted content. Mandatory engine protections apply independently of how
content was obtained. Signing/curation/reputation are optional platform layers,
never proof of safety. Capabilities are declared, least-privilege and enforced
by the host; filesystem/network are denied unless a mediated capability is
granted. Failure is deterministic and isolated.

**Compatibility layers.** (1) Content identity uses stable semantic IDs and
aliases, not storage/ROM addresses; (2) package profiles pin resolved sets,
versions, dependencies and integrity; (3) composition uses explicit operations,
conflict detection and traceability, not last-wins; (4) rules/profile and
campaign identity isolate original compatibility policies from authored rules,
and original-profile compatibility policies remain distinct from engine
capacity/resource-budget policies; (5) saves record/migrate namespaced content
state with explicit compatibility ranges and migrations, never silent loss;
(6) presentation/audio use provider-neutral logical definitions with declared
capabilities, permit modern logical capabilities beyond original hardware,
require explicit permitted fallback or diagnostics/refusal and preserve
R4-009/010 deferred backend and audio-fidelity choices; (7) original-save import
stays deferred.

**Determinism.** Deterministic dependency resolution, composition order,
resolved-content trace, script scheduling/waits/RNG/state mediation, migration
transforms, validation and failure handling extend ADR-R4-002/003/014. Owner
qualification A retains deterministic simulation, domain-owned semantic state,
host-mediated scheduling and continuations, capability-scoped script access,
explicit RNG ownership, resource and execution budgets, validation and
diagnostics, failure isolation, reproducible content resolution and mod-aware
persistence. Presentation capability negotiation, permitted fallback and
unsupported-capability refusal are explicit and deterministic, never affect
simulation outcomes and never silently degrade. Any profile that introduces
nondeterminism must declare it explicitly and cannot be used for reproducible
profiles. No implementation of these mechanisms is authorized.

**Evidence boundaries.** R5 requirements are project-level derivations, not
recovered CT facts. Verification can establish internal consistency, validation
behavior and synthetic execution expectations; it cannot establish original
runtime/visual/audio/JP equivalence. Original-game execution, upstream converter
execution, JP ROM use and captures remain blocked; future differential evidence
must come from separately authorized activity.

## 19. Unresolved questions, assumptions and deferred decisions

**Material assumptions.**

| ID | Assumption | Why it matters if false |
|---|---|---|
| A-R5-01 | A profile/resolver can produce a complete, immutable resolved-content graph before simulation starts. | Runtime/editor validation, reproducibility and traceability depend on deterministic pre-resolution; hot-reload would need separate policy. |
| A-R5-02 | Semantic content can be described in family-aware editable models without preserving machine encodings. | Accepted ADR-R4-004 direction; if some family semantics require opaque payloads, the editable-content design needs an explicit opaque-construct exception. |
| A-R5-03 | Engine services can separate deterministic scheduling/state/execution from replaceable gameplay rules, and meaningful author-level rules variation (native providers, declarative definitions, sandboxed Luau or combinations) can be supported without modifying or recompiling the C++ engine. | Rules-profile extensibility and total conversions depend on this boundary; if ordinary extensions require engine forks or the native-versus-Luau boundary cannot preserve extensibility, R4-008/profile design needs owner review. |
| A-R5-04 | Namespaced content-set ownership plus declared dependencies is sufficient to prevent identity ambiguity. | Composition, save references and cross-mod security depend on unambiguous ownership; namespace squatting or renames may need extra policy. |
| A-R5-05 | Per-package/per-session Luau contexts with host-mediated capabilities can isolate untrusted scripts adequately without one VM per actor. | Determines feasibility of sandbox/application architecture; needs later security review and implementation evidence. |
| A-R5-06 | Campaigns can be first-class profiles/content sets without requiring a CT base or hidden original-profile default. | Total conversions and standalone authored games depend on it; requires new campaign bootstrap/selection contracts beyond R4. |
| A-R5-07 | Save compatibility can combine declared ranges and explicit migrations without silent loss. | Mod updates/removal and campaign evolution depend on it; migration authoring burden may be high. |
| A-R5-08 | Authored presentation/audio/localization can be expressed as logical resources with modern capabilities beyond original hardware, and providers can negotiate capability requirements with explicit permitted fallback or diagnostics/refusal. | General-purpose presentation depends on it; backend feasibility, capability vocabulary and audio fidelity remain unproven until authorized prototypes/evidence. |

**Unresolved questions.**

| ID | Open question | Disposition |
|---|---|---|
| Q-R5-01 | Exact identifier/namespace syntax, visibility rules and alias precedence. | Deferred to later design; ADR-R5-001/002 propose concepts only. |
| Q-R5-02 | Manifest, package/archive, version-constraint and integrity formats. | Deferred; ADR-R5-005/006 select only a logical model. |
| Q-R5-03 | Composition operation vocabulary, extension points, patch semantics and conflict precedence. | Deferred; ADR-R5-003/004 set explicit/non-last-wins principles. |
| Q-R5-04 | Final Luau API/IR, capability catalog, sandbox implementation, budgets and debugger protocol. | Deferred; ADR-R5-008/009 set boundaries only. |
| Q-R5-05 | Family-aware editable content schemas, canonical text/IR and round-trip normalization. | Deferred; ADR-R5-010 sets editable-native-content direction. |
| Q-R5-06 | Rules-provider interfaces; the native-versus-Luau rules boundary; script/native rule split and combinations; boundary with engine scheduling; capacity and resource-budget policy and justification. | Explicitly deferred; ADR-R5-012 separates layers conceptually. The native-versus-Luau boundary must remain an explicit deferred decision and its eventual resolution must preserve meaningful author-level gameplay extensibility. No arbitrary capacity limits or final API/schema/Luau interface selected in R5. |
| Q-R5-07 | Campaign bootstrap/selection/profile registry and standalone distribution format. | New R5 gap; ADR-R5-013 proposes campaign model; owner decision needed. |
| Q-R5-08 | Editor framework/language/layout, preview/debug protocol, authoring-core boundary and extension API. | Deferred; ADR-R5-011 proposes hybrid shared-core architecture; editor development unauthorized. |
| Q-R5-09 | Migration definition model/ownership, compatibility ranges, rollback and save schema. | Deferred; ADR-R5-014 builds on R4-012 without final format. |
| Q-R5-10 | Presentation capability vocabulary, capability declaration syntax, final fallback policy, layout/effect/font/cue schemas, SDL_Renderer versus SDL_GPU, final rendering backend, shader language/interface, final effects architecture, audio engine, original-music playback representation and final visual/audio resource formats. | Deferred; ADR-R5-015 preserves R4-009/010 boundaries, permits modern logical capabilities with explicit capability negotiation and selects no backend/shader/effects/audio/format option. |
| Q-R5-11 | Threat model specifics, capability grant UX, extraction implementation, budget calibration and platform-policy interface. | Deferred; ADR-R5-007/009 set mandatory protections conceptually. |
| Q-R5-12 | Validation rule catalogs, fixture provenance format, cross-version matrix and harness design. | Deferred; ADR-R5-016 sets layered strategy only; no harness authorized. |
| Q-R5-13 | Whether accepted R4 seams suffice for campaign bootstrap, rules providers and authoring core, or need explicit owner-approved extensions. | Recorded as gaps in Domains G/F/H and §4; presented in ADR-R5-011/012/013; no silent R4 expansion. |
| Q-R5-14 | Future independently observed original-runtime/differential evidence for mods/campaigns. | Blocked: original execution, converter execution, JP ROM and captures are unauthorized. |
| Q-R5-15 | Concrete engine capacity limits, resource budgets and their independent modern justification. | Deferred; dynamically scalable capacities replace unlimited-capacity claims; no arbitrary replacement limits or budget numbers selected in R5 (Qualification A.1). |

**Deferred implementation decisions.** No production implementation, engine
scaffolding, converter construction, editor development, backend/runtime
prototype, public API, content/save/package/manifest schema, serialization
format, mod package format, security subsystem, test harness or R6 work is
authorized. No final rules-provider API, combat schema, Luau rules interface,
engine capacity limit or resource-budget number, rendering/audio backend,
shader language/interface, final effects architecture, audio engine,
original-music playback representation, final visual/audio resource format,
capability declaration syntax or fallback policy is selected. All such
decisions remain deferred to later explicit owner authorization.

**Carry-forward records.** R5 creates no new ROM/behavior carry-forward rows
and changes no R3 or R4 carry-forward disposition. Previously blocked items
(JP ROM, original-game execution, upstream converter/corpus execution, audio
fidelity evidence, rendering backend prototypes, original visual/audio
captures) remain blocked exactly as recorded in the R3/R4 registers and
[VERIFICATION-REGISTER.md](VERIFICATION-REGISTER.md). R5 open questions are
tracked in this section and are not silently promoted to requirements.

## 20. R5 coverage and handoff summary

| Domain | Requirements | ADR(s) | Disposition |
|---|---|---|---|
| A Content identity and resource resolution | REQ-R5-001, REQ-R5-002, REQ-R5-003, REQ-R5-004 | ADR-R5-001, ADR-R5-002 | Covered; namespaced semantic IDs, resolver, provenance and aliases proposed; syntax/deferred items open |
| B Mod packaging and dependency management | REQ-R5-005, REQ-R5-006, REQ-R5-007, REQ-R5-008 | ADR-R5-005, ADR-R5-006 | Covered; logical package model, deterministic resolution and profiles proposed; formats deferred |
| C Composition, replacement and conflict resolution | REQ-R5-009, REQ-R5-010, REQ-R5-011, REQ-R5-012 | ADR-R5-003, ADR-R5-004 | Covered; explicit dependency-aware operations, conflict policy and trace proposed; vocabulary deferred |
| D Luau execution, capabilities and sandbox | REQ-R5-013, REQ-R5-014, REQ-R5-015, REQ-R5-016 | ADR-R5-008, ADR-R5-009 | Covered; host-owned capability contexts, continuations, budgets and isolation proposed; API/sandbox deferred |
| E Editable converted content and authoring semantics | REQ-R5-017, REQ-R5-018, REQ-R5-019, REQ-R5-020 | ADR-R5-010 | Covered; family-aware editable native semantics + provenance proposed; schemas/IR deferred |
| F Gameplay rules and profile extensibility | REQ-R5-021, REQ-R5-022, REQ-R5-023, REQ-R5-024 | ADR-R5-012 | Covered; five-layer separation retained; dynamically scalable capacities and meaningful author-level rules extensibility (native reusable providers, declarative definitions, sandboxed Luau, combinations) proposed; native-versus-Luau boundary, provider interfaces and capacity policy deferred |
| G Original campaigns and total conversions | REQ-R5-025, REQ-R5-026, REQ-R5-027, REQ-R5-028 | ADR-R5-013 | Covered; first-class campaign model proposed; bootstrap/selection gaps flagged explicitly |
| H Editor architecture and authoring workflows | REQ-R5-029, REQ-R5-030, REQ-R5-031, REQ-R5-032 | ADR-R5-011 | Covered; shared authoring core/headless tools/front-end alternatives compared; UI/format deferred and editor unauthorized |
| I Mod-aware persistence and migration | REQ-R5-033, REQ-R5-034, REQ-R5-035, REQ-R5-036 | ADR-R5-014 | Covered; namespaced state, explicit migrations/ranges and recovery proposed; save format deferred |
| J Presentation, audio and localization extensibility | REQ-R5-037, REQ-R5-038, REQ-R5-039, REQ-R5-040 | ADR-R5-015 | Covered; logical resources with modern capabilities beyond original hardware and capability negotiation (core/standardized/optional/content-required/fallback/refusal) proposed; R4-009/010 retained; backend/shader/effects/audio/format/fallback choices deferred |
| K Security, trust and failure isolation | REQ-R5-041, REQ-R5-042, REQ-R5-043, REQ-R5-044 | ADR-R5-007, ADR-R5-009 | Covered; mandatory engine protections vs platform policy and untrusted boundary proposed; subsystem deferred |
| L Modding verification and compatibility testing | REQ-R5-045, REQ-R5-046, REQ-R5-047, REQ-R5-048 | ADR-R5-016 | Covered; layered structural/semantic/synthetic/security/future-runtime strategy proposed; harness deferred |

**Handoff.** R5 derives 48 requirements, compares candidate approaches in all 12
domains (A–L), evaluates 14 cross-domain scenarios and prepares 16 ADRs
(ADR-R5-001–016) in five owner decision groups (D1–D5). The owner provisionally
accepted R5 as CONDITIONAL PASS and authorized the R5 owner decision process on
2026-12-31; qualifications A and B are reconciled here. Decision Group D1 was
decided on 2026-12-31 (D1.1–D1.4 option 1), Decision Group D2 was decided on
2026-12-31 (D2.1–D2.3 option 1) and Decision Group D3 was decided on
2026-12-31 (D3.1–D3.4 option 1); ADR-R5-001–011 are accepted as conceptual
directions only. Decision Group D4 was presented on 2026-12-31 and awaits the
owner response; D5 remains prepared and not presented. The other 5 ADRs
(ADR-R5-012–016) remain **proposed — pending owner authorization**.
Acceptance does not authorize implementation, final formats/APIs, converter or
editor construction, prototypes, captures or R6. See
[R5-ADR-register.md](R5-ADR-register.md), [R5-owner-decisions.md](R5-owner-decisions.md)
and [R5-closure-audit.md](R5-closure-audit.md).
