# M7 — Deferred Decision Resolutions

**Status:** M7-local resolution record. Implemented and verified within authorized M7
scope; M7 accepted by the owner at `6c98e7665a4aca4da1b55e0c2e981294c4badae3` on
2027-01-01.
**Baseline:** `GR-REQ-BASELINE-01` — ACCEPTED — FROZEN.
**Authorization:** Owner M7 authorization (2027-01-01), recorded after formal acceptance
of M6 at `888385342b8cec7bdd52289292ee2077afdfeaeb`.

This record resolves the M7-scoped deferred decisions `R6-DEC-012`, `R6-DEC-013` and
`R6-DEC-014` within their accepted conceptual directions and Qualifications A and B. It
does not amend `GR-REQ-BASELINE-01`, any accepted ADR or any historical research record.
The completion evidence is in [M7-logical-presentation.md](M7-logical-presentation.md).

## R6-DEC-012 — Capability vocabulary, logical schemas, declaration syntax and fallback

**Decision (M7-local):**

- Capability categories are explicit: `core` (engine-required baseline presentation),
  `standardized` (standardized logical capabilities), `optional` (provider-supported
  modern capabilities) and `content_required` (requirements declared by content that are
  outside the built-in category catalog). Every capability has a stable lowercase
  dot-separated token and an explicit positive version.
- The built-in catalog in `ct::presentation` classifies presentational capabilities,
  including `core.color`, `core.layers`, `core.text`, `core.ui`, `core.audio_cue`,
  `standard.true_color`, `standard.utf8_text`, `standard.proportional_text`,
  `standard.clip_region`, `standard.camera`, `standard.transitions`,
  `standard.sequence_audio`, `modern.high_resolution`, `modern.widescreen`,
  `modern.additional_layers`, `modern.parallax`, `modern.palette_animation`,
  `modern.particles`, `modern.dynamic_lighting`, `modern.programmable_effects`,
  `modern.multi_locale` and `modern.high_gain_mixing`. The catalog is an engine contract
  vocabulary, not a universal ceiling: content may require unknown
  `content_required` capability tokens that a future provider can declare and support.
- Content declares requirements as `capability token`, minimum version and optional
  explicit fallback capability/version. The authored syntax uses a `requirement` line;
  canonical serialization sorts requirements deterministically. Fallback is never
  implicit: the default policy for an unsupported required capability is structured
  refusal (`presentation.capability_unsupported` or
  `presentation.capability_version_unsupported`). Fallback occurs only when the content
  requirement declares an explicit fallback capability and version that the provider
  supports.
- Logical schemas are typed content families in the existing content model:
  `presentation.visual` (visual resource), `presentation.animation` (frame/keyframe
  progression), `presentation.scene` (ordered layers, effects, clipping, camera,
  viewport and transition), `presentation.font` (glyph coverage and fallback),
  `presentation.text` (keyed localized text with distinct execution-family metadata),
  `presentation.ui` (logical UI elements, focus and interaction boundary),
  `presentation.audio` (sequence-capable or sample-descriptor audio resource),
  `presentation.cue` (ordered audio cue timeline) and `presentation.show` (top-level
  binding of scene, UI, cue, text and font resources).
- Negotiation is deterministic: requirements are canonicalized and sorted by capability,
  version and fallback; entries are evaluated against provider declarations and produce
  supported, explicit-fallback or refused outcomes with stable structured diagnostics.
  Negotiation never changes authoritative simulation state, scheduling or RNG.

## R6-DEC-013 — Final rendering backend, shader language and effects architecture

**Decision (M7-local):** no final rendering backend is selected in M7. SDL_Renderer and
SDL_GPU are not evaluated or selected, and no shader language, shader interface or final
effects architecture is introduced. M7 implements the backend-neutral logical
presentation contract, the deterministic display-list representation, a replaceable
provider seam and a headless recording provider sufficient to verify capability
negotiation, display lists, resource retirement and simulation invariance. Logical
effects are explicit parametric descriptors (for example palette cycle, scroll, blend,
clip, parallax, particles, dynamic lighting and programmable-effect markers); they are
capability-gated descriptions, not a shader or effects implementation. Final backend
selection, backend feasibility prototypes, shaders and final resource formats remain
deferred to separately authorized work.

## R6-DEC-014 — Final audio engine, playback representation and resource formats

**Decision (M7-local):** no final audio engine or binary audio format is selected, and no
original-music encoding or original-game music playback is implemented. M7 defines a
logical audio resource contract that is sequence-capable: an audio definition declares
music or sound-effect kind and either a bounded ordered sequence descriptor (tempo, loop
region and timed tone/duration/gain steps) or a sample descriptor (logical frame count
only, no audio payload or encoding). Logical audio cues form a deterministic ordered
timeline with play, stop, fade, loop, gain and duration parameters, evaluated on explicit
logical presentation time. Playback policy, cue timing and resource declarations stay
separate from any future playback backend. Perceptual audio fidelity, original-driver
behaviour and original-music representation remain deferred and unclaimed.
