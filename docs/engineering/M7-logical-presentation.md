# M7 — Logical Presentation, Text, UI and Audio Service Integration Report

**Status:** Implementation and local verification complete. **Accepted by the owner on
2027-01-01 at `6c98e7665a4aca4da1b55e0c2e981294c4badae3`**, including its documented
logical/synthetic scope and limitations; M8 implementation authorized; M9–M13 and R7
remain unauthorized.
**Authorization:** Owner M7 implementation authorization (2027-01-01), recorded after
formal acceptance of M6 at `888385342b8cec7bdd52289292ee2077afdfeaeb`.
**Accepted baseline:** `GR-REQ-BASELINE-01` — ACCEPTED — FROZEN.
**Scope:** Backend-neutral logical presentation, text/localization, UI and audio service
contracts, deterministic capability negotiation, a replaceable headless provider seam, an
independently authored ROM-free demonstration campaign and focused verification only. No
final rendering or audio backend, shader/effects architecture, original assets, original
music playback, emulation, battle, persistence, converter, editor UI or future placeholder
is implemented.

This report records M7-local resolutions, requirements/ADR traceability, architecture,
ownership, verification evidence and limitations. The preceding deferred-decision record
is [M7-deferred-decisions.md](M7-deferred-decisions.md).

## 1. Formal M6 acceptance

M6 — Native Field, World, Actor and Interaction Systems, including its preimplementation
source-tree and C++23 engineering refinement, was formally accepted by the owner on
2027-01-01 at commit `888385342b8cec7bdd52289292ee2077afdfeaeb` for its documented and
verified scope. Acceptance included the documented limitations: Apple Silicon macOS
verification only, third-party sanitizer coverage limitations, disabled leak detection in
the reported macOS sanitizer run, existing M5 scripting and shared-VM resource
limitations, the preliminary field-world spatial representation and deferred
original-game compatibility and fidelity verification. Acceptance and the M7-only
authorization were recorded in the authoritative owner decision and baseline status
documents by local commit `57fde63`. M1–M6 were not reopened; no demonstrated defect
required changing their behavior or reference outputs. M8–M13 and R7 remain unauthorized.

## 2. Starting and final revisions

- Starting accepted baseline: `888385342b8cec7bdd52289292ee2077afdfeaeb` (M6 accepted).
- Formal M6 acceptance and M7 authorization record: `57fde63`.
- M7 deferred-decision resolutions (`R6-DEC-012/013/014`): `1ed5a8b`.
- M7 presentation module build/ownership wiring: `af2a247`.
- M7 content families and logical presentation implementation: `aa5fe78`.
- M7 scripting/campaign/headless integration and demonstration campaign: `c49a5b0`.
- M7 focused tests and reference-output check (final implementation/verification revision
  before this report): `38e9c2b`.
- Final documentation/evidence revision: this commit (parent `38e9c2b`); working tree is
  clean after the commit. No amend, history rewrite or push occurred.

## 3. M7 acceptance criteria and results

| Criterion | Result | Evidence |
|---|---|---|
| Logical visual resources, scene/layer composition, camera/viewport, animation, effects, palette, clipping, parallax and transitions | PASS (logical contracts) | Nine authored content families, deterministic display list with 16 items in the demo scene; `ct_m7_presentation` |
| Logical text, localization, font/glyph resources and family semantics | PASS (logical contracts) | Locale message resolution, explicit fallback, font fallback, glyph checks, family metadata; demo `en`/`fr`/`de` and negative tests |
| Logical UI contracts without universal fixed menu architecture | PASS | Authored UI layout with elements, placement, visibility, ordering, focus/selection state, explicit actions; demo focus persistence |
| Logical audio resources, sequence-capable model, cues and policy | PASS (logical contracts) | Sequence/sample descriptor resources, deterministic cue timeline, state machine; 7 demo cues |
| Capability categories, declarations, negotiation, explicit fallback and refusal | PASS | 22 built-in capability descriptors plus content-required tokens; 30 demo requirements; supported/fallback/version/refusal tests |
| Replaceable provider seam and headless/synthetic provider | PASS | `PresentationProvider` abstract boundary and `HeadlessRecordingProvider`; no final backend selected |
| Simulation/presentation separation and provider invariance | PASS | Simulation, campaign and presentation fingerprints equal across compatible providers and trace-on/off; no provider mutates simulation |
| Content architecture reuse, composition and authored edits without recompilation | PASS | Content families integrate with identities, typed refs, replacement/composition, canonical serialization, validation; authored edit changes output |
| Scripting integration through versioned capability-mediated host API | PASS | Host API v3 adds `capability presentation.emit` and `presentation.emit(key)`; v1/v2 compatibility preserved |
| Independently authored modern-capability demonstration | PASS | `campaigns/presentation_slice` exercises layers, parallax, effects, text/localization, UI, audio cues, fallbacks and refusal |
| Deterministic display-list, event and audio-cue ordering; repeated execution | PASS | Canonical ordering and fingerprints; identical repeated runs and reference hash in four configurations |
| Verification matrix, documentation and clean scope | PASS | 34/34 tests in Debug, Release, ASan+UBSan, clean pinned offline Release; report and commit records |

Results are logical/synthetic. No pixel-identical rendering, sample-identical audio,
original visual/audio fidelity or cross-platform claim is made.

## 4. Requirements and ADR traceability

| Requirement | M7 coverage |
|---|---|
| REQ-GR-019 | Distinct text families (dialogue/help/menu) preserve execution-role metadata through logical text/localization services; resource keys and locale entries replace hard-coded strings; no universal text interpreter is introduced. |
| REQ-GR-020 | Layering, palette-related capability metadata, blending, clipping, camera, parallax, logical effects and transitions are represented as backend-neutral logical descriptions; resolution is profile/provider policy. |
| REQ-GR-021 | Logical audio cue, music-state, loop, gain/fade and transition policy is separated from backend execution without an emulator; fidelity remains deferred. |
| REQ-GR-040 | Backend-neutral content-scoped logical resources and replaceable provider seam cover visuals, animation, effects, UI, fonts, localization, audio cues and music policy; no backend handles appear in content. |
| REQ-GR-041 | Modern capabilities beyond original console constraints are declared, negotiated and explicitly supported, fall back or refuse; content is not restricted to the lowest common provider subset. |
| REQ-GR-042 | Explicit `core`, `standardized`, `optional` and `content_required` categories, deterministic negotiation, explicit permitted fallback only, refusal otherwise, and unchanged simulation outcomes. |
| REQ-GR-043 | Audio policy and cue/music state remain separate from resource strategy and playback backend; no final audio engine/format or original-music representation is selected. |
| REQ-GR-044 | Message-key text, locale selection/fallback, font/glyph coverage, logical layout metadata and moddable authored resources are supported without baked-in strings or fixed layout. |

| Accepted ADR | M7 disposition |
|---|---|
| ADR-R4-007 | Text, menu/world/help family metadata and localization are logical services; glyph/formatting services are shared without conflating execution families into one universal interpreter. |
| ADR-R4-009 | Backend-neutral logical presentation model and replaceable provider seam; no final renderer, shader or effects architecture selected. |
| ADR-R4-010 | Audio policy, logical cue timeline and logical resource model separated from playback backend and final formats. |
| ADR-R5-015 | Modern logical capabilities with explicit capability negotiation, declared fallback/refusal and no silent degradation; Qualification B upheld without claiming backend feasibility proof. |

No frozen requirement, accepted ADR or historical research record was amended. M7-local
resolutions for `R6-DEC-012`, `R6-DEC-013` and `R6-DEC-014` are recorded in
[M7-deferred-decisions.md](M7-deferred-decisions.md).

## 5. R6-DEC-012 resolution

The capability vocabulary, logical schemas, declaration syntax and fallback policy are
resolved within M7:

- Capability categories are explicit: `core`, `standardized`, `optional` and
  `content_required`. Tokens are lowercase dot-separated identifiers with a positive
  version; invalid tokens, versions, duplicates and empty provider names are rejected.
- `ct::presentation` publishes a built-in catalog of 22 capability descriptors spanning
  color, layers, text, UI, audio cues, true color, UTF-8/proportional text, clipping,
  camera, transitions, sequence audio, high resolution (version 2), widescreen, additional
  layers, parallax, palette animation, particles, dynamic lighting, programmable effects,
  multi-locale and high-gain mixing. Unrecognized tokens categorize as
  `content_required`, so providers and content can expose richer capabilities without
  engine changes.
- Resource definitions declare `requirement <token> <min-version> [<fallback-token>
  <fallback-version>]`. Fallback applies only when explicitly declared by content; a
  provider must support the fallback capability and version. Otherwise negotiation fails
  with structured `presentation.capability_unsupported` or
  `presentation.capability_version_unsupported`.
- Negotiation sorts requirements canonically, validates declarations, resolves each
  requirement deterministically and produces ordered entries, diagnostic text and a
  stable fingerprint. Identical inputs produce identical results.
- Logical schemas are nine authored content families: `presentation.visual`,
  `.animation`, `.scene`, `.font`, `.text`, `.ui`, `.audio`, `.cue` and `.show`. They use
  scoped identities, typed references, immutability, composition/replacement, provenance,
  canonical serialization and validated modern limits.

## 6. R6-DEC-013 resolution

No final rendering backend is selected. SDL_Renderer, SDL_GPU and any other concrete
renderer or shader/effects architecture remain deferred. M7 implements the
backend-neutral logical presentation model:

- `PresentationObservation` is the semantic input (logical tick, scene key, focused
  element, ordered presentable entities, presentation-only signals).
- Evaluation produces a deterministic `PresentationFrame` with a canonical display list,
  resolved texts, UI state, audio timeline/state, transition progress, scene epoch and
  signals.
- Logical effects are parametric semantic descriptors (`palette_cycle`, `particles`,
  `dynamic_lighting`, `programmable` with two bounded integer parameters), not shaders or
  original hardware mechanisms.
- `PresentationProvider` is the replaceable seam. `HeadlessRecordingProvider` validates,
  records bounded frames, rejects stale scene epochs and exposed frames, and maintains a
  deterministic digest. Tests substitute providers with different capability sets.

## 7. R6-DEC-014 resolution

No final audio engine, binary audio format or original-music encoding is selected:

- `presentation.audio` resources carry a sequence or sample-descriptor logical model
  (`sequence`/`sample` kind, loop points, sample frame count, gain, requirements) without
  choosing a playback engine or encoding. A sequence-capable resource model is preserved
  rather than restricting to prerendered stems or sample-only playback.
- `presentation.cue` resources declare ordered timeline entries (tick, action, audio
  resource reference, gain, duration ticks, loop) and capability requirements.
- Supported logical actions are `play_music`, `play_sfx`, `stop_music`, `stop_sfx`,
  `set_gain` and `fade_music`. Evaluation exposes the ordered timeline with bounded
  applied flags and deterministic active music/SFX state, including gains and loop flags.
- Audio backend execution is deferred; no original music playback, channel-count
  restriction, DSP behavior or fidelity claim exists.

## 8. Architectural module and dependency boundaries

- `ct_content_model` gains `presentation_definition.cpp`; public content declarations are
  `include/ct/content/presentation_definition.hpp`.
- New target `ct::presentation` (`include/ct/presentation/capability.hpp`,
  `presentation.hpp`; `src/presentation/capability.cpp`, `presentation.cpp`) links only
  `ct::content_model`. It includes only `ct/core`, `ct/content` and `ct/presentation`
  headers; it does not include platform, third-party, filesystem, content construction,
  campaign, scripting or field headers.
- `ct::campaign` links `ct::presentation` in addition to `ct::sim`, `ct::scripting` and
  `ct::field`; its allowlist in `CMakeLists.txt` is updated accordingly, and the campaign
  public/include boundary permits `ct/presentation/`.
- `ct::content_io` gains private authored parse/serialization support for the nine
  families; existing public content_io boundary is unchanged.
- `ct_headless` and tests include `ct/presentation/`; boundary scans cover the new module,
  public headers, demo campaigns and build verification scripts.

No new third-party dependency or foundational library was introduced.

## 9. Logical presentation architecture

`PresentationSession` owns immutable resolved content, the selected show identity, a
non-owning provider pointer, options, negotiation result and per-session state. Creation
validates resolved content, show identity and provider declaration; loads resolved fonts,
visuals, animations, scenes, texts, UI layouts, audio resources and cues referenced by the
show; negotiates assembled requirements; and initializes locale/layout defaults.

Evaluation is explicit and logical-tick driven: the caller passes a semantic observation
and logical presentation tick. The session resolves locale text, fonts and glyphs, builds
scene layers and entity display items with camera/parallax transforms, clips and effect
parameters, computes animations and transition progress from logical elapsed ticks, updates
UI focus/selection, evaluates the ordered audio timeline and records provider presentation.

The logical display item carries kind, canonical order, source, logical resource
reference, logical position/size, opacity, parallax, blend, effect/parameters, optional
clip rectangle, visibility, focusability/focus, explicit action token, state token,
animation identity and frame. Logical coordinates are distinct from field traversal
policy: the campaign maps field snapshots to semantic observations (cell × 16 boundary
conversion) outside `ct::presentation`, which knows nothing about grid cells or cardinal
movement.

## 10. Simulation/presentation separation

Simulation remains authoritative for gameplay state, logical time, RNG, scheduling, actor
lifecycle and semantic outcomes. Presentation consumes observations and produces frames;
the provider interface exposes validation/presentation/retirement/clear/digest queries and
cannot mutate simulation. No presentation code calls simulation RNG or scheduling APIs.

- Field observation is built from a bounded field snapshot on refresh, not from
  unconditional whole-world copies or per-tick snapshots.
- Presentation does not advance logical ticks; the logical tick is passed in.
- Script presentation signals are presentation-only tokens; they do not mutate campaign
  or field state.
- Presentation activation/refusal happens after campaign/field state validation or is
  reported before activation per the documented contract; refusal never silently degrades
  and does not change simulation semantics.
- Campaign `terminate()` retires the owned presentation session; snapshot/restore is
  refused with `campaign.execution_state_unsupported` while a presentation session exists.

## 11. Compatibility with alternative spatial representations

M7 introduces no presentation contract that assumes one-tile actors, discrete/cardinal
movement, rectangular tile grids, collision-boundary alignment, one-to-one visual/collision
objects or tile-aligned cameras:

- Observation positions are arbitrary logical coordinates with optional anchor/camera and
  parallax transforms.
- Scene layers are explicitly positioned and ordered independently of traversal grids.
- Field mapping to observations is isolated in `ct::campaign`, which consumes the
  existing accepted M6 snapshot only as one supported producer.
- `ct::presentation` has no include dependency on `ct::field` or `ct::campaign`.

M6 was not reopened or generalized. Future continuous movement, diagonal/sub-cell motion,
independent collision geometry, non-rectangular maps and richer cameras can produce
semantic observations without changing presentation contracts.

## 12. Visual resource contracts

`presentation.visual` defines logical visual resources with validated modern bounds:

- Identity, label, optional description.
- Kind: `sprite`, `backdrop`, `effect` or `shape`.
- Logical width/height (positive bounded integers, independent of original console
  resolution).
- Color mode: `indexed`, `true_color` or `rgba`.
- Palette entries (`rrggbb`) required for indexed visuals and validated for all modes;
  true-color/RGBA visuals may omit palette but may still carry entries.
- Requirements and optional declared fallback.
- Visuals contain no native handle, file path, texture identifier or backend ownership.

The demo uses visual resources for backdrops, hills, a sprite, a beacon and a procedural
effect visual. Content validation rejects zero/invalid dimensions, malformed colors,
invalid kinds/color modes, empty palettes where required and invalid requirements.

## 13. Logical scene and layer composition

`presentation.scene` defines backdrop color, camera state, transition, requirements and
ordered layers. A layer binds exactly one visual or animation reference, logical
position, order, opacity, parallax factor, visibility, blend mode (`alpha`, `add`,
`multiply`), optional logical effect with two integer parameters and optional clip
rectangle. Layer names must be unique and references typed.

The demo scene has eight authored layers across orders 0–70: sky backdrop (parallax 0),
far hills (order 10, parallax 50, opacity 240, palette-cycle effect), aura (order 20,
additive, particles, clipped), lantern (order 30, dynamic lighting), leader (order 40,
animation-bound), muse (order 50), beacon (order 60) and foreground effect (order 70,
multiply, programmable effect). Scene composition yields layers plus UI elements and
resolved texts in one canonical display list.

## 14. Camera and viewport contracts

A logical camera carries center x/y, viewport width/height and offset; `presentation.show`
also declares logical resolution and viewport. Evaluation transforms layer and entity
coordinates relative to camera and parallax:

`screen = layer_position + entity_position - viewport_center + parallax-adjusted camera offset`.

Parallax 0 fixes a backdrop relative to the camera; parallax 100 moves fully with the
camera; intermediate values interpolate deterministically with integer arithmetic (for
example far hills at parallax 50 move half the camera delta). Clip rectangles are logical
rectangles independent of pixel tiles. Camera/viewport are logical presentation data; no
render target, scissor API, physical scaling mode or tile-aligned camera concept is
exposed.

## 15. Animation and effect contracts

`presentation.animation` defines identity, frame references (typed visual references in
canonical order), positive frame duration in logical ticks, loop behavior and requirements.
Evaluation computes the frame from logical elapsed ticks since scene entry (non-looping
animations clamp at the final frame; looping animations wrap), preserving separation from
gameplay timing.

The demo hero animation has two visual frames with duration 2 ticks: tick 0 yields
`hero` frame 0 and tick 4 yields `hero_alt` frame 1. Logical effects are explicit
parametric descriptors on layers/items; palette-cycle, particles, dynamic lighting and
generic programmable effect parameters are carried for providers without selecting shader
or hardware mechanisms. No animation editor, shader compiler or authoring tool is
implemented.

## 16. Logical display-list representation

Display items have canonical kinds `scene_layer`, `ui_element`, `text` and observed-entity
fallback. Ordering is deterministic by explicit order then kind, source, resource and state
(and stable insertion for repeated frames). Scene and UI elements appear at their authored
orders; resolved texts follow at deterministic high orders; unmatched observed entities are
placed at deterministic fallback orders/sources.

The demo frame contains 16 items: 8 scene layers, 5 UI elements (panel, title, menu, help
and dialogue) and 3 resolved text items. Each item exposes
logical position, size, opacity, parallax, blend, effect/parameters, optional clip,
visibility, focus flags, action/state tokens and animation/frame. `frame_text` is a
canonical versioned serialization and `frame_fingerprint` is its 64-bit FNV-1a digest.

## 17. Text resource contracts

`presentation.text` defines a stable scoped text resource with key, family, default
locale, default text, optional fallback locale, optional font reference, alignment,
maximum width/lines, requirements and localized UTF-8 entries. Default text and entries
are UTF-8 validated with bounded lengths and codepoints; duplicate locales are rejected;
locale tags are validated; alignment is `left`, `center` or `right`.

Text resolves to logical content with locale, fallback flag, font reference/font fallback
flag, codepoint count, bounded logical line wrapping and line count. Glyph availability is
validated against the resolved font's declared Unicode ranges before presentation;
missing glyphs fail explicitly rather than silently substituting. Font references remain
logical content identities; no native font handles or files are exposed.

## 18. Distinct text-family semantics

The recovered dialogue, menu and help execution roles are retained as explicit family
metadata (`dialogue`, `menu`, `help`) on text resources and resolved text. Shared glyph,
formatting, localization and layout services are reused, but M7 does not conflate those
families into one universal script/text interpreter and does not introduce a final
text-execution system. UI elements and show bindings reference text resources
explicitly; presentation observations are semantic inputs and providers receive metadata
without authority over gameplay text execution.

## 19. Localization

Locale selection resolves each text independently in deterministic canonical show order:
requested locale entry, then text default locale, then resource fallback locale, then show
fallback locale, with explicit fallback reporting; absent candidate entries continue only
through declared fallbacks. Missing localized resources that cannot resolve produce
`presentation.locale_unavailable` before presentation.

The demo provides English defaults and French entries for all three texts; requesting
`fr` resolves French with `fallback=0`; requesting `de` (not authored) falls back to
English through the declared fallback locale with `fallback=1`. Missing locale fixtures
produce the structured unavailable diagnostic. No full Unicode shaping, bidirectional
layout or comprehensive internationalization is claimed; only UTF-8 validation, logical
codepoint/glyph coverage, locale fallback, line wrapping from declared glyph advances and
deterministic layout metadata are implemented.

## 20. Font and glyph-resource contracts

`presentation.font` defines family/style tokens, proportional flag, ascent/descent, one or
more inclusive glyph Unicode ranges, optional fallback font reference and capability
requirements. Font references are typed, cycles are rejected at validation/load,
fallback-chain depth is bounded (`max_font_fallback_depth`, default 8), and fallback is
used only when the primary font does not cover all required codepoints.

The demo primary font `small_latin` is proportional and covers 32–126; its declared
fallback `display_fallback` covers 32–126 and 160–383. English layouts use the primary
font; French `Scène Étoilée` (É U+00C9) triggers explicit fallback to
`display_fallback`, reported per text (`font_fallback=1`). A text containing a codepoint
outside all declared ranges fails with `presentation.glyph_unavailable`. No new font,
shaping or localization dependency was added.

## 21. Logical UI contracts

`presentation.ui` defines identity, layout dimensions, ordered elements and requirements.
Elements bind an optional visual and/or text reference, logical position and size, order,
opacity, visibility, focusability, explicit action token and state token. Validation
requires unique element names, typed references, valid sizes and at least one visual or
text target.

Evaluation emits ordered UI display items, the ordered focusable element list, current
focus and selected element. Observations may request focus; unknown focus fails with
`presentation.unknown_focus`, non-focusable focus fails with `presentation.invalid_focus`,
and campaign script focus signals persist across frames. Interaction boundaries are
explicit action tokens (`menu_browse`, `help_open`); semantic gameplay actions remain
separate from input handling. The demo UI has a panel, title text, focusable menu with
cursor visual and focusable help text; script signals move focus from `menu` to `help` and
keep it after refresh. No final widget toolkit, GUI framework, menu editor or complete
game interface is implemented.

## 22. Logical audio resource model

`presentation.audio` defines scoped audio resources with kind (`sequence` or `sample`),
gain (0–255), loop flag, optional loop start/end ticks for sequences, sample frame count
for sample descriptors, requirements and fallback. References and kinds are validated;
references are logical identities without encoding, file paths, device buffers or backend
handles. The sequence-capable kind preserves future sequence playback; sample descriptors
do not force a single encoding or prerendered-only restriction. No final sequence engine,
mixer, original channel model or playback backend is selected.

## 23. Sequence-capable audio representation

Sequence audio resources carry logical loop bounds and timeline policy; sample-descriptor
audio resources carry logical frame counts. Cues reference either kind and operate on
logical music/SFX slots through logical policy. The model is independent of any specific
sequence format, sample encoding, channel count or hardware command set. Original music
representation, conversion formats and perceptual fidelity remain deferred.

## 24. Audio cue and timeline contracts

`presentation.cue` defines ordered entries at nonnegative logical ticks with action, audio
reference, gain, duration ticks and loop flag, plus capability requirements. Normalization
sorts entries by tick while preserving declared order for equal ticks; evaluation emits
the canonical timeline with `applied = tick <= presentation_tick` and updates active
music/SFX state deterministically.

The demo cue timeline has seven entries: play music theme at tick 0 (gain 220, loop),
play SFX chime at tick 4 (gain 240), set gain at tick 8, fade music to 120 at tick 12,
stop music at tick 16, play SFX rumble at tick 18 and stop SFX at tick 20. Tests verify
applied flags and active state at ticks 0, 4, 12 and 18. No audio device or mixer is
involved; cue policy is fully logical.

## 25. Capability categories and declarations

Provider declarations are named and normalized/validated: non-empty name, valid tokens,
positive versions, no duplicates, sorted canonical capability order. Categories are
derived from the built-in catalog or token namespace: `core`, `standardized`, `optional`
and `content_required` (unknown tokens). Content requirements carry capability, minimum
version, optional fallback capability and fallback version; fallback must differ from the
required capability and must name a valid token. The built-in catalog has 22 descriptors;
the demo full provider adds `studio.parallax_boost` as a content-required capability and
declares `modern.high_resolution` version 2. Invalid declarations fail with
`presentation.invalid_provider` or validation diagnostics.

## 26. Capability negotiation

`negotiate_capabilities` iterates requirements in canonical order, validates them, and
resolves each entry as supported, explicit fallback or unsupported. A requirement is
supported when the provider declares the token with version at least the required version;
otherwise declared fallback is checked for provider support and minimum version; otherwise
the result is refused with structured reason and diagnostic code. Negotiation returns
canonical text and a deterministic 64-bit fingerprint; development and fallback providers
produce different resolution entries when fallback is exercised. No iteration depends on
unordered containers, filesystem order or pointer values.

## 27. Explicit fallback and refusal policies

Fallback is never implicit: content must declare a fallback capability/version and the
provider must support it. Tests verify that a provider missing modern particles and
dynamic lighting still accepts the demo show using declared fallbacks (4 fallback entries:
two particle requirements to `standard.true_color@1`, dynamic lighting from the scene to
`modern.palette_animation@1` and from the lantern visual to `standard.true_color@1`), while
a minimal core/standard provider is refused with `presentation.capability_unsupported` and
a provider with only `modern.high_resolution@1` is refused with
`presentation.capability_version_unsupported`. Refusal occurs before presentation and
never silently degrades. Fallback resolution changes no simulation outcome.

## 28. Replaceable provider boundary

`PresentationProvider` is an abstract logical contract with provider name/declaration
queries, `present(ref mount)`, `retire(scene_epoch)`, `clear()`, frame access where
provided and digest. `HeadlessRecordingProvider` implements the contract with validated
provider declaration, bounded retained frames (`max_frames`, default 1024; zero refuses
all), stale-scene rejection, retirement history, deterministic frame digest and bounded
error diagnostics. `PresentationSession` accepts the provider by reference and never
owns or leaks backend handles. Different provider capability sets are substituted in
tests and the demo CLI without simulation changes. No SDL_Renderer, SDL_GPU or audio
implementation is selected.

## 29. Content resolution and composition integration

Presentation families use the existing `ContentId`, `ContentReference`, `ContentFamily`,
`ContentPackage`, profile/resolution, composition replacement and contributor provenance
mechanisms; no parallel resource registry exists. Added identity families cover all nine
presentation families and bootstrap gains an optional `presentation <show-ref>` field.
Resolver validation checks reference existence/family, required targets, duplicate
definitions, replacement structs, bootstrap show family and `campaign.bootstrap`
validation. Authored `ct-authored-content-v1` parsing, canonical serialization, replace
operations and normalization cover all nine families.

`ct_m7_presentation` verifies canonical serialization round-trips deterministically,
requirements serialize canonically, and an authored override package with explicit
dependency `presentation_slice =1.0.0` and a replace operation on the title text resolves
to the replacement text with contributor provenance. Malformed authored fields and broken
block termination fail with structured `content_io` diagnostics; missing and wrong-family
references fail resolution.

## 30. Scripting integration and capability changes

Host API version 3 adds `Capability::presentation_emit` (bit 9; all capability bits total
1023) and `HostCallbacks::presentation_emit(void*, std::string_view)`, installed only for
host API >= 3 when the callback is non-null. Scripts request capability
`presentation.emit` and call `host.presentation.emit(key)`. A script whose content
requests `presentation.emit` under host API 1 or 2 is rejected at content validation with
`script.invalid_content`; a missing callback or missing grant causes capability denial
(`capability.denied`). Existing v1/v2 APIs and tests remain compatible (updated expected
bit count and version assertions only). Scripts obtain no native handles, unrestricted
ECS access, filesystem access or backend operations. Presentation signals are emitted into
the bounded observation (max 64) and consumed by evaluation; other presentation state
comes from declarative content and native services.

## 31. Campaign and field integration

`campaign.bootstrap` optionally binds a presentation show. `CampaignOptions` accepts a
non-owning `presentation_provider`, `presentation_locale` and `presentation_limits`; when
a show is bound and no provider is supplied, creation fails with
`presentation.provider_required`. The campaign builds a logical observation from the
field snapshot after campaign/field initialization and after create, advance and accepted
input using bounded entity/position/state extraction (engine cell positions mapped by ×16
at the campaign boundary, facing and object solidity mapped into semantic state tokens).
Script presentation signals emitted during event evaluation are attached to the next
observation; `focus.<element>` signals persist as the session focus across refreshes.
Each refresh evaluates and presents the frame; failures propagate structured diagnostics
without mutating simulation. Handover changes the scene key and retires the previous
presentation scene epoch; campaign completion terminates the session and retires its
scene. Non-presentation campaigns behave unchanged, including empty presentation output
when no show is bound and no dump flag is used. Snapshot capture/restore is refused with
`campaign.execution_state_unsupported` when a presentation session exists.

## 32. Scene handover and resource retirement

Scene identity/key changes create a new monotonically increasing scene epoch and retire
the prior epoch through the provider. `PresentationSession` records bounded scene history
(old scene/key/epoch/tick) and asks the provider to retire; the provider records retired
epochs and refuses stale frames (`presentation.stale_scene`). Re-evaluating the same scene
reuses its epoch; scene change resets transition and animation entry timing. Retiring a
session is idempotent, refuses later evaluation with `presentation.session_retired` and
retires the active scene. The demo handover retires epochs 1 and 2; tests verify two
retirements, stale refusal and that content/resources hold no backend-owned state. A new
scene evaluation does not leave stale display or resource references.

## 33. Ownership and lifetime contracts

- `PresentationSession` owns resolved content via `std::shared_ptr<const ResolvedContent>`
  (the same immutable content shared with `CampaignSession`), its negotiation result,
  scene history and current frame; provider is a non-owning reference that must outlive
  the session.
- `CampaignSession` owns its optional presentation session and builds observations
  transiently from the current field snapshot; no whole-world copies or per-tick
  snapshots are created for presentation.
- `HeadlessRecordingProvider` owns bounded recorded frame copies and retired epoch
  records; callers own their provider instances.
- Resolved logical resources are immutable and value-owned in resolved content; frames
  contain logical values only, never backend handles.
- Text/font/glyph resolution happens during evaluation with bounded fallback depth;
  resource references are validated before activation.
- Sessions are single-owner, non-thread-safe values; no global mutable presentation state
  exists.

## 34. Resource limits and security boundaries

Authored content is treated as untrusted input and validated against bounded modern
limits (independently justified evaluation bounds, not original-console capacities):
invalid colors/locales/kinds/tokens, duplicate element/locale/layer/frame names, zero or
out-of-range dimensions, invalid ranges/loop bounds, empty visual/animation/cue targets,
invalid requirement fallback and oversized collections are rejected with structured
diagnostics before presentation. Runtime evaluation enforces bounded
`PresentationLimits`: display items (512), text bytes (65536), timeline events (512),
observation entities (256), signals (64) and font fallback depth (8); providers bound
retained frames (default 1024). Numeric conversions and locale/layout computations are
checked for overflow or bounded before multiplication/addition; diagnostics and canonical
output are bounded. No unbounded queue, speculative cache or shared-ownership framework
was added. This is defensive content/runtime engineering, not production security
certification.

## 35. Failure and diagnostic contracts

Failures return structured `Status` diagnostics with categories and stable codes,
including `presentation.invalid_capability_token`, `presentation.invalid_provider`,
`presentation.capability_unsupported`, `presentation.capability_version_unsupported`,
`presentation.limit_exceeded`, `presentation.locale_unavailable`,
`presentation.glyph_unavailable`, `presentation.font_fallback_cycle`,
`presentation.audio_kind_mismatch`, `presentation.text_overflow`,
`presentation.unknown_focus`, `presentation.invalid_focus`, `presentation.stale_scene`,
`presentation.session_retired`, `presentation.provider_required`,
`presentation.invalid_reference`, `presentation.missing_reference`,
`presentation.invalid_show`, `presentation.missing_show`, `presentation.unavailable`,
`content.invalid_presentation_definition`, `content_io.invalid_field`,
`content_io.missing_field` and `script.invalid_content`/`capability.denied` where
applicable. Failed evaluation does not present a partial frame or
mutate simulation; failed negotiation/creation leaves no session; provider failures are
surfaced explicitly. Diagnostics are bounded and deterministic.

## 36. Independently authored modern-capability demonstration

`campaigns/presentation_slice/` is a ROM-free, independently authored campaign
(`presentation.slice:campaign.definition/night_show`, show
`presentation.slice:presentation.show/starlight`) with a two-place field world, a host
API v3 script (`scripts/present_scene.luau` emitting `ui.flash` and `focus.help`) and 541
lines of editable `ct-authored-content-v1` declarations. It exercises:

- Logical visual composition: backdrops, sprite, effect and animation layers with
  opacity, additive/multiply blending, clipping, palette cycle, particles, dynamic
  lighting and generic programmable effect parameters.
- Multiple layers (8 scene layers, 5 UI elements and 3 text items; 16 display items) with
  canonical ordering.
- Animation progression (`hero_idle`, two visual frames) and fade transition progression
  (4-tick duration, 0→1000 permille).
- Camera/parallax behavior (640×360 logical viewport, 160×90 camera center, parallax 0/50/
  100 and negative logical layer offsets).
- Text and localization (dialogue/help/menu families, English/French entries, font
  fallback for accented UTF-8 text, declared locale fallback).
- Logical UI presentation (panel, title, cursor menu, help; focusable menu/help; action
  tokens; script-moved persistent focus).
- Music and sound-effect cue timelines (7 cues across music/SFX, gain/fade/stop).
- Explicit capability requirements (30 negotiated requirements across visual/scene/font/
  text/UI/audio/cue/show definitions), successful negotiation, declared fallback with
  reduced provider and refusal with minimal or version-mismatched providers.
- Modern capability use beyond original console limitations (high-resolution@2,
  widescreen, additional layers, parallax, palette animation, particles, dynamic lighting,
  programmable effects, multi-locale, high-gain mixing and a content-required studio
  capability) with genuine expressive value, not just larger numeric caps.

The demonstration is intentionally logical; display lists, observations, cue timelines
and headless verification are the evidence, not graphical pixels or audio samples.

## 37. Exact headless execution commands

Canonical full-provider command (records 361 lines, 60,887 bytes):

```sh
./build/dev-debug/bin/gorgon-ritcher-headless \
  --campaign-root campaigns/presentation_slice \
  --campaign-id 'presentation.slice:campaign.definition/night_show' \
  --seed 42 --presentation-locale en \
  --presentation-capability core.color@1 --presentation-capability core.layers@1 \
  --presentation-capability core.text@1 --presentation-capability core.ui@1 \
  --presentation-capability core.audio_cue@1 \
  --presentation-capability standard.true_color@1 --presentation-capability standard.utf8_text@1 \
  --presentation-capability standard.proportional_text@1 --presentation-capability standard.clip_region@1 \
  --presentation-capability standard.camera@1 --presentation-capability standard.transitions@1 \
  --presentation-capability standard.sequence_audio@1 \
  --presentation-capability modern.high_resolution@2 --presentation-capability modern.widescreen@1 \
  --presentation-capability modern.additional_layers@1 --presentation-capability modern.parallax@1 \
  --presentation-capability modern.palette_animation@1 --presentation-capability modern.particles@1 \
  --presentation-capability modern.dynamic_lighting@1 --presentation-capability modern.programmable_effects@1 \
  --presentation-capability modern.multi_locale@1 --presentation-capability modern.high_gain_mixing@1 \
  --presentation-capability studio.parallax_boost@1 \
  --grant 'presentation.slice:script.definition/presenter=presentation.emit,time.read' \
  --event present_scene --input begin_show \
  --field-move east --field-move east --field-move east --field-move east \
  --field-handover camp 1 1 --input finish_show --dump-presentation
```

Fallback command: same command with the capability list reduced to the 21 capabilities
above minus `modern.particles@1` and `modern.dynamic_lighting@1`. It negotiates
`accepted=1 fallbacks=4`, produces the same final frame fingerprint and provider digest,
and keeps the same simulation/campaign state.

Minimal refusal command: same campaign/seed with only the five `core.*@1` capabilities
(or a provider lacking `modern.additional_layers@1`); exits non-zero with
`presentation.capability_unsupported`. Version refusal: replace
`modern.high_resolution@2` with `modern.high_resolution@1`; exits non-zero with
`presentation.capability_version_unsupported`.

Locale commands: add `--presentation-locale fr` or `--presentation-locale de` (with the
event/input sequence) to observe French resolution with font fallback and German→English
locale fallback. Script denial command: replace the grant value with `time.read` only;
the run completes with `event_context ... state=failed diagnostic_code=capability.denied`,
final focus remains `menu` and no presentation signal is emitted. No custom
`--presentation-capability` options selects the default `headless_full` provider
(declaring all built-in capabilities plus `studio.parallax_boost`).

## 38. Authored edits without recompilation

`tests/m7_demo_check.cmake` copies `campaigns/presentation_slice` to a temporary build
directory, edits `presentation_slice.ctpkg` with no rebuild, changes the menu title
default text from `Starlight Stage` to `Midnight Stage` and the music gain cue from 220 to
140, and reruns the canonical command with the existing executable. The edited run
reports `Midnight Stage`, gain 140, unchanged campaign outcome
`presentation.slice:campaign.outcome/curtain`, and a different frame fingerprint.
`ct_m7_presentation` also verifies authored text/cue, glyph and locale edits, capability
requirement/provider mismatches in temporary copies (including glyph-unavailable and
locale-unavailable variants), and verifies that simulation outcome, stage, counters and
transition count stay unchanged when only presentation text/audio cues change. The authored demo package is parsed,
validated and resolved at runtime; no demonstration-specific behavior is compiled into
`ct::presentation`.

## 39. Negative and boundary tests

`tests/test_m7_presentation.cpp` (`ct_m7_presentation`, 240 test assertion macros across
seven test groups) covers:

- Capability catalog/category classification, token/provider validation, duplicate and
  empty-provider rejection, negotiation support/fallback/version/refusal, canonical
  negotiation text and fingerprint determinism.
- Presentation content validation (`validate_new_presentation_definition` for dimensions,
  requirements, fallback rules), missing/wrong-family references, malformed authored
  fields and broken block termination diagnostics.
- Canonical package serialization round-trip and explicit authored replace/composition.
- Logical scene/layer/display-list composition, camera/parallax transforms, animation and
  transition progression, UI focus state, audio cue ordering/application/state and
  observation entity state.
- Locale resolution/fallback, font fallback for non-ASCII glyphs, missing glyph and
  unavailable locale diagnostics.
- Provider capability differences and invariance of logical frames, runtime limits
  (display items, provider retained frames, observation entities), invalid focus, scene
  handover/retirement, stale frame rejection, retired-session refusal, idempotent
  retirement and independent session/provider isolation.
- Campaign integration: script grant/denial, host API 2 rejection of v3 capability,
  trace-on/off simulation equality, full vs fallback provider simulation/frame/provider
  digest equality, authored text/cue edit without recompilation, unchanged campaign
  outcome/state, repeated-run determinism and persistent focus.

`tests/m7_demo_check.cmake` (`ct_m7_headless_reproducibility`) verifies two identical full
runs, the exact M7 reference SHA-256, key negotiation/frame/text/audio/UI/scene/event/
outcome markers, fallback provider equivalence, minimal and version refusal, script denial,
French font-fallback and German locale-fallback output, and the authored edit behavior.
Boundary checks scan the new module, public headers, tests, build scripts and demo
campaigns for forbidden tokens/includes/retired naming.

## 40. Independent session isolation

`ct_m7_presentation` creates multiple `PresentationSession` and provider instances over
the same immutable resolved content: each owns its own negotiation, frames, scene epoch
counter, history, focus and evaluation count; retiring, refusing or evaluating one does
not alter another; stale frames from one provider/session are rejected only by the
relevant provider. Campaign sessions similarly keep separate presentation providers and
state, while full and fallback provider runs remain semantically equal. A frame produced
by one session cannot be presented by another provider after epoch retirement. No global
mutable presentation state exists.

## 41. Deterministic logical timelines

Repeated evaluation with identical content, observation, tick and provider yields
identical `frame_text` and `frame_fingerprint`; canonical display ordering is explicit,
cues sort by tick with stable tie order, text/locale resolution iterates canonical show
order, requirement negotiation iterates canonical requirement order, provider frame digest
is FNV-1a over canonical frames, and canonical content serialization is byte-identical on
reparse. Provider digest, retirement fingerprint and negotiation fingerprint are stable.
Tests compare fresh identical runs (including repeated provider digests) and the reference
output check compares two full headless runs byte-for-byte. Logical presentation timing is
derived from explicit logical/presentation tick values, not wall clock or render cadence.

## 42. Simulation invariance across providers

The full-provider, explicit-fallback-provider and trace-enabled campaign runs produce equal
campaign semantic fingerprints, simulation state fingerprints, campaign fingerprint
`2701812EDF9D1DA1`, simulation fingerprint `59CF2519AB73AF03`, final presentation frame
fingerprint and provider digest. The fallback provider resolves four declared fallback
requirements while producing the same logical frames. Refusal prevents activation where
required capabilities are missing. Presentation provider capability differences therefore
do not change authoritative gameplay outcomes, scheduling, RNG or simulation digests.

## 43. Trace-on/off semantic equivalence

`ct_m7_presentation` runs identical campaign sequences with tracing disabled and enabled
and asserts equal campaign semantic fingerprints, simulation state fingerprints and
presentation frame fingerprints, while only the traced session records trace events.
Trace enabling adds no presentation behavior and does not alter logical frames; the
headless canonical M7 command runs with tracing off (`trace_events=0`) and the M6/M5
reference commands retain their exact trace-enabled outputs.

## 44. Existing reference-output hash comparison

All six pre-existing M2–M6 reference outputs were recomputed in Debug, Release, ASan+UBSan
and clean pinned offline Release via their CTest reproducibility checks and matched
byte-for-byte:

| Reference output | SHA-256 (all four configurations) |
|---|---|
| M2 deterministic headless runner | `737d63265ddbf8d49a7cf0c75e9534868696eb0074155f00bea198763e624d1d` |
| M3 content demo | `5e25e07896ca57ffc4c49fc17df40e09fe23a45e6f0401343d90f7c7d64b34bb` |
| M4 base campaign | `4f9c4b56b47e90981126966e14cfd67cbb2166d9cb55012bfc93c2e9337039ea` |
| M4 Storm Watch variant (`--dump-trace`) | `81427c0ee9810c76666fecb6472931749f3f84a20444ac1a8c1a09e566341f53` |
| M5 scripted demo with trace | `51b9107f39790bfdfa55a05492db30d24960615ce4abcafb18175405d8b8bb31` |
| M6 canonical field/world demo | `abb4eb7b4972b02b322d2061ce6348f3172c8b904492436ffc8da19b73671c8e` |

No M2–M6 behavior or reference output was modified.

## 45. M7 reference-output hash

The canonical M7 command in §37 with `--dump-presentation` produces **361 lines,
60,887 bytes** and SHA-256:

`9f5e1e548ba4ed76549d8e40ecc16d7b72e88fb59ddcc1dd0ff61cd14a6d2376`

Observed canonical values: negotiation fingerprint `4CBC235BCCD367FF` (30 requirements,
0 fallbacks), final frame fingerprint `5538BE399F94E5FF` (tick 7, epoch 3, 16 items,
3 texts, focus `help`, music theme, SFX chime, signals 0), retirement fingerprint
`8A44B0D46A052B38` (2 retirements), provider frames 8 digest `DD5795A25C818876`,
campaign fingerprint `2701812EDF9D1DA1`, simulation fingerprint `59CF2519AB73AF03`.
The hash is identical in Debug, Release, ASan+UBSan and clean pinned offline Release.
`tests/m7_demo_check.cmake` computes the SHA-256 of two identical runs and requires this
exact value.

## 46. Debug, Release and sanitizer results

All checks passed on Apple Silicon macOS arm64 (`Darwin 27.3`) with Apple Clang
21.0.0.21000503, CMake 4.5.2, Ninja 1.13.2, Doxygen 1.19.0 and clang-format 23.1.8:

- Debug build and CTest: **34/34 passed**.
- Release build and CTest: **34/34 passed**.
- ASan+UBSan build and CTest (`ASAN_OPTIONS=detect_leaks=0` on macOS): **34/34 passed**,
  no sanitizer diagnostic observed. Leak detection is disabled by that environment
  setting; ASan/UBSan instrumentation passed on all first-party tests.
- Clean pinned offline Release build and CTest: **34/34 passed** (see §48).
- Doxygen (`ct_docs`): completed with zero warnings (two undocumented internal `Plan`
  members were excluded with Doxygen's internal conditional before the final check).
- clang-format (`ct_format_check`): **87/87 first-party C++ files conform**.
- Architectural dependency/boundary checks: passed (CTest `ct_m1_boundary_checks`).
- Whitespace checks: `git diff --check` and trailing-whitespace scan of new/changed
  first-party text files clean.

## 47. Actual sanitizer coverage and disabled checks

From `build/dev-asan/compile_commands.json`: **50/50 first-party translation units
instrumented** (tests 21, `src/content` 10, `src/presentation` 2, `src/simulation` 7,
`src/core` 1, `src/platform` 1, `src/app` 1, `src/content_io` 1, `src/scripting` 1,
`src/field` 1, `src/campaign` 1, `tools/headless` 1, `tools/perf` 1, `tools` 1).
**0/187 third-party translation units in the compilation database instrumented**; Luau
(including VM, compiler and support libraries) is not sanitizer-instrumented, and SDL3/
header-only EnTT remain outside first-party sanitizer instrumentation. No claim of
third-party sanitizer coverage is made. `ASAN_OPTIONS=detect_leaks=0` was used on macOS
as in prior milestones; leak sanitizer detection was not enabled or verified.

## 48. Clean pinned offline verification

A fresh build directory `/tmp/ct-m7-pinned-offline` was configured with `-G Ninja
-DCMAKE_BUILD_TYPE=Release -DCT_DEPENDENCY_MODE=PINNED -DCT_ALLOW_DEPENDENCY_DOWNLOAD=OFF
-DCT_DEPS_DIR=$PWD/.deps` and built/tested from scratch. Configure logs report all three
dependencies acquired as `method=cached-source`, `provenance=pinned`, exact-pin SHA-256
verified: SDL3 3.4.22 (`60311d7e…`), EnTT 4.0.0 (header-only pinned source, `1160aaa5…`),
Luau 0.751 (`0a57088d…`); no download occurred. CTest passed **34/34** and all six
existing hashes plus the M7 reference hash matched the other configurations.

## 49. Dependency provenance and compatibility

No new third-party dependency, pin change, license change or vendored code was added. The
approved foundational dependencies remain SDL3 3.4.22, EnTT 4.0.0 and Luau 0.751 under the
system-first/cached-source/pinned-fallback policy and pinned-offline reproducibility.
Presentation content and runtime use only the C++23 standard library and existing
first-party modules; EnTT remains private to `ct::field`/simulation infrastructure and is
not required for logical presentation resources. C++23 remains the first-party language
contract; no C++26 facility or compatibility shim was introduced. Dependency provenance
and notices in `third_party/README.md` and `third_party/licenses/` are unchanged.

## 50. C++23 engineering compliance

M7 follows the standing conventions: centralized `include/ct/` public headers and
`src/` private implementation; standard-library-first C++23 with explicit fixed-width
arithmetic, deterministic ASCII classification, checked conversions and tested
constant-evaluation helpers where applicable; DRY reuse of existing core/content/resolver/
composition/serialization/scripting/campaign utilities rather than parallel registries;
native EnTT retained in field/simulation domains without forcing logical resources into
ECS components; explicit typed ownership/lifetime comments; structured diagnostics;
canonical deterministic ordering and fingerprints; and Doxygen-commented public APIs
without milestone/research/requirement/ADR metadata. Zero third-party additions were made.

## 51. Doxygen and clang-format compliance

- New/modified public headers (`include/ct/presentation/capability.hpp`,
  `include/ct/presentation/presentation.hpp`,
  `include/ct/content/presentation_definition.hpp`, identity/definition/composition/
  campaign/bootstrap/script/event-runtime/campaign-session additions) document ownership,
  lifetime, mutation, ordering, timing, determinism, capability negotiation, fallback/
  refusal, provider responsibilities, error behavior and limitations. Implementation-only
  nested plan state uses Doxygen `@cond INTERNAL` as in existing modules.
- No milestone identifiers, research phases, requirement/ADR identifiers or acceptance
  history were added to first-party C++ API documentation.
- All 87 first-party C++ files conform to the repository `.clang-format`;
  `ct_format_check` passes and the formatting configuration was not changed.

## 52. Research-integrity and ROM synthetic results

- Research-integrity validator: **605 checks executed, 605 passed, 0 failed**
  (`python3 verification/research-integrity/validate_research.py`).
- Research-integrity regression suite: **121 tests OK**
  (`python3 -m unittest discover -s verification/research-integrity -p 'test_*.py'`).
- ROM synthetic regression suite: **34 tests OK**
  (`python3 -m unittest discover -s verification/rom -p 'test_romlib.py'`).
- Historical research records and accepted ADR/baseline content were not rewritten.

## 53. Platform verification status

Verified only on Apple Silicon macOS arm64 (Darwin 27.3, Apple Clang 21.0.0.21000503).
Windows x86-64 and Linux x86-64 are planned reference platforms but remain unconfigured,
unbuilt and unverified. No cross-platform claim is made.

## 54. Outstanding limitations and risks

- Only a headless/synthetic logical provider exists; no rendering or audio backend has
  been implemented or verified. Logical display lists, cue timelines and fingerprints do
  not establish pixel-identical rendering, sample-identical audio or perceptual/original
  fidelity.
- Text layout is deterministic logical wrapping from declared glyph advance metadata and
  resource max width/lines, not a full typesetting engine. Unicode shaping, bidirectional
  layout, combining-mark clusters, comprehensive internationalization, font rasterization
  and native font loading are not implemented; no such claim is made.
- Logical coordinates use bounded integer arithmetic and a single normalized provider
  projection; future richer cameras, continuous transforms, alternative projections and
  providers may require explicit new logical capabilities rather than changes to M6 field
  representation.
- Fallback resolution selects logical alternatives declared by content; there is no
  automatic visual approximation, downgrade heuristic or implicit capability substitution.
- Presentation session state (scene history, focus, frames) is not persisted; campaign
  snapshot/restore is refused while a presentation session exists. Script-originated
  presentation signals are presentation-only and not persisted gameplay events.
- Presentation evaluation is single-session, non-thread-safe and bounded by fixed default
  limits; resource limits are engineering bounds, not measured performance profiles.
  Headless provider recording holds up to `max_frames` frames by value.
- Initial campaign field observation uses a simple cell×16 coordinate convention at the
  campaign boundary; M7 does not generalize M6 traversal or implement continuous movement,
  diagonal movement, sub-cell positioning or independent collision geometry.
- Third-party sanitizer coverage limitations and disabled macOS leak detection apply;
  Windows/Linux remain unverified. `ct-authored-content-v1` remains a development format,
  not a final production packaging/authoring format.
- M7 owner acceptance is pending; M8–M13 and R7 remain unauthorized.

## 55. Deferred backend and fidelity responsibilities

Deferred beyond M7: final rendering backend selection (including SDL_Renderer vs SDL_GPU
evaluation), shader language/effects architecture, animation/visual authoring tools, final
audio engine, final sequence engine/mixer, binary audio/resource formats, original
visual/audio captures and original-game music/asset playback, perceptual and timing
fidelity verification, original Chrono Trigger profile fidelity evidence (M11), battle
simulation (M8), production persistence/migrations (M9), offline ROM conversion (M10),
shared authoring services/editor UI (M12) and expanded modding/security/release
verification (M13). Runtime layout/fidelity equivalence, full Unicode shaping/bidirectional
layout and cross-platform provider verification remain future authorized work. No deferred
item is represented as implemented or proven by M7's synthetic logical evidence.

## 56. Scope compliance

M7 implements only the authorized logical presentation foundation: nine typed presentation
content families integrated with existing content resolution/composition, backend-neutral
logical capability catalog/negotiation, scene/layer/camera/animation/effect/text/font/UI/
audio/cue/show evaluation, deterministic display lists/text/UI state/audio timelines and
fingerprints, a replaceable headless recording provider, host API v3 capability-mediated
presentation signals, campaign/field observation and handover retirement integration,
headless options, and the independently authored ROM-free `presentation_slice`
demonstration with focused tests and reports. Simulation remains authoritative and
provider/trace invariant. No final rendering/audio backend, shader/effects architecture,
final GUI/widget toolkit, final font shaping/localization engine, original assets/captures/
music playback, emulator, battle, persistence, converter, editor UI, future milestone
placeholder or new dependency was implemented. No accepted requirement, ADR or historical
research record was changed; M6 was not reopened and all M2–M6 reference hashes were
preserved.

## 57. Local commits and clean working-tree status

| Purpose | Commit |
|---|---|
| Formal M6 acceptance and M7 authorization | `57fde63` |
| M7 deferred-decision resolutions | `1ed5a8b` |
| M7 presentation module build wiring | `af2a247` |
| M7 logical presentation content and services | `aa5fe78` |
| M7 provider/scripting/campaign/headless integration and demo | `c49a5b0` |
| M7 focused verification tests and reference-output check | `38e9c2b` |
| Completion documentation and README update | this commit (parent `38e9c2b`) |

No commit was amended, no history was rewritten and nothing was pushed. Working tree is
clean after this commit. M7 owner acceptance and M8–M13/R7 authorization remain pending.
