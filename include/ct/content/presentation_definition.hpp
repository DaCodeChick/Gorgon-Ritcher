#pragma once

#include <ct/content/identity.hpp>
#include <ct/core/status.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/// @brief Authored backend-neutral logical presentation, text, UI and audio definitions.
namespace ct::content
{

/// @brief Canonical family name for logical visual resource definitions.
inline constexpr std::string_view kPresentationVisualFamily = "presentation.visual";
/// @brief Canonical family name for logical animation definitions.
inline constexpr std::string_view kPresentationAnimationFamily = "presentation.animation";
/// @brief Canonical family name for logical scene and layer composition definitions.
inline constexpr std::string_view kPresentationSceneFamily = "presentation.scene";
/// @brief Canonical family name for font and glyph coverage definitions.
inline constexpr std::string_view kPresentationFontFamily = "presentation.font";
/// @brief Canonical family name for localized keyed text definitions.
inline constexpr std::string_view kPresentationTextFamily = "presentation.text";
/// @brief Canonical family name for logical UI layout definitions.
inline constexpr std::string_view kPresentationUiFamily = "presentation.ui";
/// @brief Canonical family name for logical audio resource definitions.
inline constexpr std::string_view kPresentationAudioFamily = "presentation.audio";
/// @brief Canonical family name for ordered audio cue timeline definitions.
inline constexpr std::string_view kPresentationCueFamily = "presentation.cue";
/// @brief Canonical family name for top-level presentation show bindings.
inline constexpr std::string_view kPresentationShowFamily = "presentation.show";

/// @brief Explicit logical capability requirement with optional permitted fallback.
///
/// A requirement names a lowercase dot-separated capability token, the minimum capability
/// version required and an optional fallback capability/version. Fallback is permitted
/// only when `fallback_capability` is non-empty; an unsupported requirement without a
/// permitted fallback must be refused rather than silently degraded.
struct PresentationCapabilityRequirement final
{
  /// Capability token such as `modern.high_resolution`.
  std::string capability{};
  /// Minimum required capability version; must be positive.
  std::uint32_t min_version{1};
  /// Optional fallback capability token; empty means fallback is not permitted.
  std::string fallback_capability{};
  /// Fallback capability version; ignored when `fallback_capability` is empty.
  std::uint32_t fallback_version{1};

  friend bool operator==(const PresentationCapabilityRequirement&, const PresentationCapabilityRequirement&) = default;
};

/// @brief Logical kind of an authored visual resource.
enum class PresentationVisualKind : std::uint8_t
{
  /// Rectangular drawable sprite resource.
  sprite,
  /// Tileable map or layer surface resource.
  layer,
  /// Full-scene backdrop resource.
  backdrop,
  /// Effect source surface resource.
  effect_source,
};

/// @brief Returns the canonical lowercase visual kind token.
[[nodiscard]] const char* to_string(PresentationVisualKind kind) noexcept;
/// @brief Parses a visual kind token.
[[nodiscard]] std::optional<PresentationVisualKind>
presentation_visual_kind_from_token(std::string_view token) noexcept;

/// @brief Logical color representation of a visual resource.
enum class PresentationColorMode : std::uint8_t
{
  /// Logical indexed palette colors with authored palette order.
  indexed,
  /// Direct logical color values without an index palette.
  true_color,
};

/// @brief Returns the canonical lowercase color mode token.
[[nodiscard]] const char* to_string(PresentationColorMode mode) noexcept;
/// @brief Parses a color mode token.
[[nodiscard]] std::optional<PresentationColorMode> presentation_color_mode_from_token(std::string_view token) noexcept;

/// @brief Backend-neutral visual resource descriptor.
///
/// The identity must use family `presentation.visual`. Dimensions are logical units,
/// not a hardware resolution limit. Indexed resources carry ordered `rrggbb` palette
/// entries; true-color resources carry no palette entries. No image payload or backend
/// handle is stored in authored content.
struct PresentationVisualDefinition final
{
  /// Semantic identity of this definition.
  ContentId id{};
  /// Non-empty bounded display label.
  std::string label{};
  /// Optional bounded description.
  std::string description{};
  /// Logical visual resource kind.
  PresentationVisualKind kind{PresentationVisualKind::sprite};
  /// Logical width in presentation units; positive.
  std::int32_t width{1};
  /// Logical height in presentation units; positive.
  std::int32_t height{1};
  /// Logical color mode.
  PresentationColorMode color_mode{PresentationColorMode::indexed};
  /// Ordered palette entries (`rrggbb`) for indexed resources.
  std::vector<std::string> palette{};
  /// Explicit capability requirements.
  std::vector<PresentationCapabilityRequirement> requirements{};

  friend bool operator==(const PresentationVisualDefinition&, const PresentationVisualDefinition&) = default;
};

/// @brief One animation frame referencing a visual resource.
struct PresentationAnimationFrame final
{
  /// Typed reference to a `presentation.visual` definition.
  ContentReference visual{};
  /// Positive logical hold duration in presentation ticks.
  std::int32_t hold_ticks{1};

  friend bool operator==(const PresentationAnimationFrame&, const PresentationAnimationFrame&) = default;
};

/// @brief Logical animation progression descriptor.
///
/// The identity must use family `presentation.animation`. Frame order is semantic and
/// retained. Presentation timing is derived from explicit logical presentation time, not
/// gameplay-authoritative simulation timing.
struct PresentationAnimationDefinition final
{
  /// Semantic identity of this definition.
  ContentId id{};
  /// Non-empty bounded display label.
  std::string label{};
  /// Optional bounded description.
  std::string description{};
  /// Ordered frames; at least one frame.
  std::vector<PresentationAnimationFrame> frames{};
  /// Whether progression wraps to the first frame after the last frame.
  bool loop{false};
  /// Explicit capability requirements.
  std::vector<PresentationCapabilityRequirement> requirements{};

  friend bool operator==(const PresentationAnimationDefinition&, const PresentationAnimationDefinition&) = default;
};

/// @brief Logical effect descriptor kinds for scene layers.
enum class PresentationEffectKind : std::uint8_t
{
  /// No layer effect.
  none,
  /// Palette index cycle effect.
  palette_cycle,
  /// Scrolling offset effect.
  scroll,
  /// Additive blend marker.
  blend_add,
  /// Mask or clip marker.
  mask,
  /// Particle effect marker.
  particles,
  /// Dynamic lighting effect marker.
  dynamic_lighting,
  /// Programmable visual effect marker.
  programmable,
};

/// @brief Returns the canonical lowercase effect kind token.
[[nodiscard]] const char* to_string(PresentationEffectKind kind) noexcept;
/// @brief Parses a layer effect kind token.
[[nodiscard]] std::optional<PresentationEffectKind>
presentation_effect_kind_from_token(std::string_view token) noexcept;

/// @brief Logical blend mode for a scene layer.
enum class PresentationBlendMode : std::uint8_t
{
  /// Standard source-over alpha blending.
  alpha,
  /// Additive blending.
  add,
  /// Multiplicative blending.
  multiply,
};

/// @brief Returns the canonical lowercase blend mode token.
[[nodiscard]] const char* to_string(PresentationBlendMode mode) noexcept;
/// @brief Parses a blend mode token.
[[nodiscard]] std::optional<PresentationBlendMode> presentation_blend_mode_from_token(std::string_view token) noexcept;

/// @brief Logical scene transition kinds.
enum class PresentationTransitionKind : std::uint8_t
{
  /// Immediate cut.
  cut,
  /// Fade transition.
  fade,
  /// Slide transition.
  slide,
  /// Wipe transition.
  wipe,
  /// Dissolve transition.
  dissolve,
};

/// @brief Returns the canonical lowercase transition kind token.
[[nodiscard]] const char* to_string(PresentationTransitionKind kind) noexcept;
/// @brief Parses a transition kind token.
[[nodiscard]] std::optional<PresentationTransitionKind>
presentation_transition_kind_from_token(std::string_view token) noexcept;

/// @brief One ordered layer in a logical scene composition.
///
/// A layer references exactly one visual resource or one animation definition. Layer
/// positions are logical presentation units independent of field traversal cells. Order,
/// opacity, parallax, visibility, blend mode, effect descriptor parameters and optional
/// clip rectangle are explicit logical state.
struct PresentationLayerDefinition final
{
  /// Local layer name unique within the scene.
  std::string name{};
  /// Optional typed reference to a `presentation.visual` definition.
  std::optional<ContentReference> visual{};
  /// Optional typed reference to a `presentation.animation` definition.
  std::optional<ContentReference> animation{};
  /// Logical x offset.
  std::int32_t x{0};
  /// Logical y offset.
  std::int32_t y{0};
  /// Ordering key; lower values draw earlier.
  std::int32_t order{0};
  /// Logical opacity in 0..255.
  std::int32_t opacity{255};
  /// Parallax factor in percent; 100 is no parallax, 0 is screen-fixed.
  std::int32_t parallax{100};
  /// Logical visibility.
  bool visible{true};
  /// Blend mode applied to the layer.
  PresentationBlendMode blend{PresentationBlendMode::alpha};
  /// Effect descriptor kind.
  PresentationEffectKind effect{PresentationEffectKind::none};
  /// Explicit effect parameter one.
  std::int32_t effect_param1{0};
  /// Explicit effect parameter two.
  std::int32_t effect_param2{0};
  /// Whether an explicit clip rectangle is present.
  bool has_clip{false};
  /// Clip rectangle x coordinate when `has_clip` is true.
  std::int32_t clip_x{0};
  /// Clip rectangle y coordinate when `has_clip` is true.
  std::int32_t clip_y{0};
  /// Clip rectangle width when `has_clip` is true.
  std::int32_t clip_width{0};
  /// Clip rectangle height when `has_clip` is true.
  std::int32_t clip_height{0};

  friend bool operator==(const PresentationLayerDefinition&, const PresentationLayerDefinition&) = default;
};

/// @brief Logical camera state for a scene.
struct PresentationCameraDefinition final
{
  /// Logical camera x offset.
  std::int32_t x{0};
  /// Logical camera y offset.
  std::int32_t y{0};
  /// Zoom percent; positive, 100 is native logical scale.
  std::int32_t zoom{100};
  /// Viewport x in logical units.
  std::int32_t viewport_x{0};
  /// Viewport y in logical units.
  std::int32_t viewport_y{0};
  /// Viewport width in logical units; positive.
  std::int32_t viewport_width{320};
  /// Viewport height in logical units; positive.
  std::int32_t viewport_height{180};

  friend bool operator==(const PresentationCameraDefinition&, const PresentationCameraDefinition&) = default;
};

/// @brief Logical scene transition declaration.
struct PresentationTransitionDefinition final
{
  /// Transition kind.
  PresentationTransitionKind kind{PresentationTransitionKind::cut};
  /// Non-negative transition duration in presentation ticks.
  std::int32_t ticks{0};

  friend bool operator==(const PresentationTransitionDefinition&, const PresentationTransitionDefinition&) = default;
};

/// @brief Logical scene and layer composition descriptor.
///
/// The identity must use family `presentation.scene`. Layers reference visual resources or
/// animations through typed references. Camera, viewport, backdrop color, transition and
/// capability requirements are logical descriptions with no backend-specific state.
struct PresentationSceneDefinition final
{
  /// Semantic identity of this definition.
  ContentId id{};
  /// Non-empty bounded display label.
  std::string label{};
  /// Optional bounded description.
  std::string description{};
  /// Ordered scene layers; at least one layer.
  std::vector<PresentationLayerDefinition> layers{};
  /// Initial logical camera and viewport state.
  PresentationCameraDefinition camera{};
  /// Scene transition description.
  PresentationTransitionDefinition transition{};
  /// Logical backdrop color as `rrggbb`.
  std::string backdrop_color{"000000"};
  /// Explicit capability requirements.
  std::vector<PresentationCapabilityRequirement> requirements{};

  friend bool operator==(const PresentationSceneDefinition&, const PresentationSceneDefinition&) = default;
};

/// @brief Inclusive Unicode code point coverage range for a font resource.
struct PresentationGlyphRange final
{
  /// First covered code point (inclusive).
  std::uint32_t first{0};
  /// Last covered code point (inclusive); must be at least `first`.
  std::uint32_t last{0};

  friend bool operator==(const PresentationGlyphRange&, const PresentationGlyphRange&) = default;
};

/// @brief Logical font and glyph coverage descriptor.
///
/// The identity must use family `presentation.font`. Coverage ranges describe logical
/// glyph availability only; shaping, script-specific layout and backend font handles are
/// outside this contract.
struct PresentationFontDefinition final
{
  /// Semantic identity of this definition.
  ContentId id{};
  /// Non-empty bounded display label.
  std::string label{};
  /// Optional bounded description.
  std::string description{};
  /// Logical font family token.
  std::string family{};
  /// Logical font style token.
  std::string style{};
  /// Whether glyph advance may be proportional.
  bool proportional{false};
  /// Logical ascent metric in presentation units; non-negative.
  std::int32_t ascent{0};
  /// Logical descent metric in presentation units; non-negative.
  std::int32_t descent{0};
  /// Covered Unicode code point ranges in canonical order.
  std::vector<PresentationGlyphRange> glyph_ranges{};
  /// Optional typed reference to a fallback `presentation.font` definition.
  std::optional<ContentReference> fallback{};
  /// Explicit capability requirements.
  std::vector<PresentationCapabilityRequirement> requirements{};

  friend bool operator==(const PresentationFontDefinition&, const PresentationFontDefinition&) = default;
};

/// @brief Distinct execution semantics of a logical text resource.
///
/// Menu, world dialogue and help text retain distinct execution semantics over shared
/// formatting, glyph and localization services. The logical presentation layer does not
/// merge these into one universal interpreter.
enum class TextExecutionFamily : std::uint8_t
{
  /// Menu text with immediate/selection semantics.
  menu,
  /// World dialogue text with progression/waits semantics.
  dialogue,
  /// Help text with reference/documentation semantics.
  help,
};

/// @brief Returns the canonical lowercase text execution family token.
[[nodiscard]] const char* to_string(TextExecutionFamily family) noexcept;
/// @brief Parses a text execution family token.
[[nodiscard]] std::optional<TextExecutionFamily> text_execution_family_from_token(std::string_view token) noexcept;

/// @brief One localized text variant.
struct PresentationTextEntry final
{
  /// Locale token such as `en`, `fr-ca` or `ja`.
  std::string locale{};
  /// Non-empty bounded UTF-8 text for this locale.
  std::string text{};

  friend bool operator==(const PresentationTextEntry&, const PresentationTextEntry&) = default;
};

/// @brief Keyed localized text resource and layout metadata.
///
/// The identity must use family `presentation.text`. Each definition declares one stable
/// message key, its execution family, default locale/text, optional additional locale
/// entries, optional font and fallback locale, and logical layout constraints. Text is
/// UTF-8 data without a universal character encoding or fixed-width assumption.
struct PresentationTextDefinition final
{
  /// Semantic identity of this definition.
  ContentId id{};
  /// Non-empty bounded display label.
  std::string label{};
  /// Optional bounded description.
  std::string description{};
  /// Stable lowercase message key unique across resolved presentation text definitions.
  std::string key{};
  /// Distinct text execution family.
  TextExecutionFamily execution_family{TextExecutionFamily::dialogue};
  /// Default locale token.
  std::string default_locale{"en"};
  /// Non-empty bounded default text for `default_locale`.
  std::string default_text{};
  /// Additional localized variants in canonical locale order.
  std::vector<PresentationTextEntry> entries{};
  /// Optional typed reference to a `presentation.font` definition.
  std::optional<ContentReference> font{};
  /// Optional fallback locale token; empty means no text-level fallback.
  std::string fallback_locale{};
  /// Logical alignment token: `left`, `center` or `right`.
  std::string alignment{"left"};
  /// Logical layout maximum width in text columns; positive.
  std::int32_t max_width{256};
  /// Logical layout maximum lines; positive.
  std::int32_t max_lines{4};
  /// Explicit capability requirements.
  std::vector<PresentationCapabilityRequirement> requirements{};

  friend bool operator==(const PresentationTextDefinition&, const PresentationTextDefinition&) = default;
};

/// @brief One logical UI element definition.
struct PresentationUiElementDefinition final
{
  /// Local element name unique within the UI layout.
  std::string name{};
  /// Logical element kind token such as `panel`, `label`, `list`, `cursor`, `bar` or `image`.
  std::string kind{"panel"};
  /// Logical x placement.
  std::int32_t x{0};
  /// Logical y placement.
  std::int32_t y{0};
  /// Logical width; positive.
  std::int32_t width{1};
  /// Logical height; positive.
  std::int32_t height{1};
  /// Ordering key; lower values draw earlier.
  std::int32_t order{0};
  /// Logical visibility.
  bool visible{true};
  /// Whether the element can receive logical focus.
  bool focusable{false};
  /// Optional semantic action boundary token; empty means presentation-only.
  std::string action{};
  /// Optional typed reference to a `presentation.text` definition.
  std::optional<ContentReference> text{};
  /// Optional typed reference to a `presentation.visual` definition.
  std::optional<ContentReference> visual{};

  friend bool operator==(const PresentationUiElementDefinition&, const PresentationUiElementDefinition&) = default;
};

/// @brief Logical UI layout descriptor.
///
/// The identity must use family `presentation.ui`. Elements declare placement,
/// visibility, ordering, optional text/visual references, focusability and an optional
/// semantic action boundary. Focus and selection state are presentation state; gameplay
/// actions remain distinct and require authoritative host handling.
struct PresentationUiDefinition final
{
  /// Semantic identity of this definition.
  ContentId id{};
  /// Non-empty bounded display label.
  std::string label{};
  /// Optional bounded description.
  std::string description{};
  /// UI elements in canonical order.
  std::vector<PresentationUiElementDefinition> elements{};
  /// Optional initial focused element name; empty means no initial focus.
  std::string initial_focus{};
  /// Explicit capability requirements.
  std::vector<PresentationCapabilityRequirement> requirements{};

  friend bool operator==(const PresentationUiDefinition&, const PresentationUiDefinition&) = default;
};

/// @brief Logical audio resource kind.
enum class PresentationAudioKind : std::uint8_t
{
  /// Music resource.
  music,
  /// Sound-effect resource.
  sound_effect,
};

/// @brief Returns the canonical lowercase audio kind token.
[[nodiscard]] const char* to_string(PresentationAudioKind kind) noexcept;
/// @brief Parses an audio kind token.
[[nodiscard]] std::optional<PresentationAudioKind> presentation_audio_kind_from_token(std::string_view token) noexcept;

/// @brief Logical audio resource representation.
enum class PresentationAudioRepresentation : std::uint8_t
{
  /// Sequence-capable representation with ordered timed steps.
  sequence,
  /// Sample descriptor with a logical frame count and no payload.
  sample,
};

/// @brief Returns the canonical lowercase audio representation token.
[[nodiscard]] const char* to_string(PresentationAudioRepresentation representation) noexcept;
/// @brief Parses an audio representation token.
[[nodiscard]] std::optional<PresentationAudioRepresentation>
presentation_audio_representation_from_token(std::string_view token) noexcept;

/// @brief One timed step of a sequence-capable logical audio resource.
struct PresentationAudioStep final
{
  /// Step tick on the logical audio timeline; non-negative.
  std::int32_t tick{0};
  /// Logical tone value in 0..127.
  std::int32_t tone{60};
  /// Positive logical duration in ticks.
  std::int32_t duration_ticks{1};
  /// Logical gain in 0..255.
  std::int32_t gain{255};

  friend bool operator==(const PresentationAudioStep&, const PresentationAudioStep&) = default;
};

/// @brief Logical audio resource descriptor.
///
/// The identity must use family `presentation.audio`. Sequence resources carry a positive
/// tempo, optional loop region and ordered steps. Sample resources carry only a positive
/// logical frame count. No binary payload, encoding, channel count or backend handle is
/// part of this contract.
struct PresentationAudioDefinition final
{
  /// Semantic identity of this definition.
  ContentId id{};
  /// Non-empty bounded display label.
  std::string label{};
  /// Optional bounded description.
  std::string description{};
  /// Music or sound-effect kind.
  PresentationAudioKind kind{PresentationAudioKind::music};
  /// Sequence or sample representation.
  PresentationAudioRepresentation representation{PresentationAudioRepresentation::sequence};
  /// Tempo in beats per minute for sequence resources; positive.
  std::int32_t tempo{120};
  /// Whether sequence playback loops.
  bool loop{false};
  /// Loop start step index for sequence resources; non-negative and below loop end when looping.
  std::int32_t loop_start{0};
  /// Loop end step index for sequence resources; non-negative and at most step count.
  std::int32_t loop_end{0};
  /// Timed sequence steps in canonical order.
  std::vector<PresentationAudioStep> steps{};
  /// Logical frame count for sample resources; positive.
  std::int32_t sample_frames{0};
  /// Explicit capability requirements.
  std::vector<PresentationCapabilityRequirement> requirements{};

  friend bool operator==(const PresentationAudioDefinition&, const PresentationAudioDefinition&) = default;
};

/// @brief Logical audio cue action kind.
enum class PresentationCueAction : std::uint8_t
{
  /// Start a music resource.
  play_music,
  /// Stop the active music resource.
  stop_music,
  /// Fade the active music resource.
  fade_music,
  /// Play a sound-effect resource.
  play_sfx,
  /// Stop active sound-effect playback.
  stop_sfx,
  /// Set logical playback gain.
  set_gain,
};

/// @brief Returns the canonical lowercase cue action token.
[[nodiscard]] const char* to_string(PresentationCueAction action) noexcept;
/// @brief Parses a cue action token.
[[nodiscard]] std::optional<PresentationCueAction> presentation_cue_action_from_token(std::string_view token) noexcept;

/// @brief One ordered audio cue event.
struct PresentationCueEntry final
{
  /// Logical cue tick; non-negative.
  std::int32_t tick{0};
  /// Cue action kind.
  PresentationCueAction action{PresentationCueAction::play_music};
  /// Optional typed reference to a `presentation.audio` definition.
  std::optional<ContentReference> audio{};
  /// Logical gain in 0..255.
  std::int32_t gain{255};
  /// Non-negative fade/transition duration in ticks.
  std::int32_t duration_ticks{0};
  /// Whether playback loops (music play entries).
  bool loop{false};

  friend bool operator==(const PresentationCueEntry&, const PresentationCueEntry&) = default;
};

/// @brief Ordered logical audio cue timeline descriptor.
///
/// The identity must use family `presentation.cue`. Entries are canonicalized by tick and
/// then action, target, gain, duration and loop. Cue order is deterministic and evaluated
/// on explicit logical presentation time without device access.
struct PresentationCueDefinition final
{
  /// Semantic identity of this definition.
  ContentId id{};
  /// Non-empty bounded display label.
  std::string label{};
  /// Optional bounded description.
  std::string description{};
  /// Ordered cue entries.
  std::vector<PresentationCueEntry> entries{};
  /// Explicit capability requirements.
  std::vector<PresentationCapabilityRequirement> requirements{};

  friend bool operator==(const PresentationCueDefinition&, const PresentationCueDefinition&) = default;
};

/// @brief Top-level authored presentation binding for a campaign.
///
/// The identity must use family `presentation.show`. It binds one scene, one UI layout,
/// one audio cue timeline, a set of text resources, optional font, default and fallback
/// locales, and capability requirements. No backend handle or demonstration resource is
/// embedded in the engine; the show is authored content.
struct PresentationShowDefinition final
{
  /// Semantic identity of this definition.
  ContentId id{};
  /// Non-empty bounded display label.
  std::string label{};
  /// Optional bounded description.
  std::string description{};
  /// Typed reference to a `presentation.scene` definition.
  ContentReference scene{};
  /// Typed reference to a `presentation.ui` definition.
  ContentReference ui{};
  /// Typed reference to a `presentation.cue` definition.
  ContentReference cue{};
  /// Typed references to `presentation.text` definitions in canonical order.
  std::vector<ContentReference> texts{};
  /// Optional typed reference to a `presentation.font` definition.
  std::optional<ContentReference> font{};
  /// Default locale token.
  std::string default_locale{"en"};
  /// Fallback locale token used when a text has no entry for the requested locale.
  std::string fallback_locale{"en"};
  /// Explicit capability requirements.
  std::vector<PresentationCapabilityRequirement> requirements{};

  friend bool operator==(const PresentationShowDefinition&, const PresentationShowDefinition&) = default;
};

/// @brief Validates a locale token (`en`, `fr-ca`, `ja` style lowercase token).
[[nodiscard]] core::Status validate_presentation_locale(std::string_view locale, const ContentLimits& limits = {});

/// @brief Validates a logical `rrggbb` color token.
[[nodiscard]] core::Status validate_presentation_color(std::string_view color, const ContentLimits& limits = {});

/// @brief Canonicalizes unordered presentation definition collections in place.
/// @param definition Definition to normalize.
void normalize_presentation_definition(PresentationVisualDefinition& definition);
/// @brief Canonicalizes animation frame requirements (frame order preserved).
void normalize_presentation_definition(PresentationAnimationDefinition& definition);
/// @brief Canonicalizes scene layers and requirements.
void normalize_presentation_definition(PresentationSceneDefinition& definition);
/// @brief Canonicalizes font glyph ranges and requirements.
void normalize_presentation_definition(PresentationFontDefinition& definition);
/// @brief Canonicalizes localized text entries and requirements.
void normalize_presentation_definition(PresentationTextDefinition& definition);
/// @brief Canonicalizes UI elements and requirements.
void normalize_presentation_definition(PresentationUiDefinition& definition);
/// @brief Canonicalizes audio steps, loop fields and requirements.
void normalize_presentation_definition(PresentationAudioDefinition& definition);
/// @brief Canonicalizes cue entries and requirements.
void normalize_presentation_definition(PresentationCueDefinition& definition);
/// @brief Canonicalizes show text references and requirements.
void normalize_presentation_definition(PresentationShowDefinition& definition);

/// @brief Validates visual payload fields independent of identity/family.
[[nodiscard]] core::Status validate_presentation_visual_payload(const PresentationVisualDefinition& payload,
                                                                const ContentLimits& limits = {});
/// @brief Validates animation payload fields independent of identity/family.
[[nodiscard]] core::Status validate_presentation_animation_payload(const PresentationAnimationDefinition& payload,
                                                                   const ContentLimits& limits = {});
/// @brief Validates scene payload fields independent of identity/family.
[[nodiscard]] core::Status validate_presentation_scene_payload(const PresentationSceneDefinition& payload,
                                                               const ContentLimits& limits = {});
/// @brief Validates font payload fields independent of identity/family.
[[nodiscard]] core::Status validate_presentation_font_payload(const PresentationFontDefinition& payload,
                                                              const ContentLimits& limits = {});
/// @brief Validates text payload fields independent of identity/family.
[[nodiscard]] core::Status validate_presentation_text_payload(const PresentationTextDefinition& payload,
                                                              const ContentLimits& limits = {});
/// @brief Validates UI payload fields independent of identity/family.
[[nodiscard]] core::Status validate_presentation_ui_payload(const PresentationUiDefinition& payload,
                                                            const ContentLimits& limits = {});
/// @brief Validates audio payload fields independent of identity/family.
[[nodiscard]] core::Status validate_presentation_audio_payload(const PresentationAudioDefinition& payload,
                                                               const ContentLimits& limits = {});
/// @brief Validates cue payload fields independent of identity/family.
[[nodiscard]] core::Status validate_presentation_cue_payload(const PresentationCueDefinition& payload,
                                                             const ContentLimits& limits = {});
/// @brief Validates show payload fields independent of identity/family.
[[nodiscard]] core::Status validate_presentation_show_payload(const PresentationShowDefinition& payload,
                                                              const ContentLimits& limits = {});

/// @brief Validates a brand-new visual definition including identity/family.
[[nodiscard]] core::Status validate_new_presentation_definition(const PresentationVisualDefinition& definition,
                                                                const ContentLimits& limits = {});
/// @brief Validates a brand-new animation definition including identity/family.
[[nodiscard]] core::Status validate_new_presentation_definition(const PresentationAnimationDefinition& definition,
                                                                const ContentLimits& limits = {});
/// @brief Validates a brand-new scene definition including identity/family.
[[nodiscard]] core::Status validate_new_presentation_definition(const PresentationSceneDefinition& definition,
                                                                const ContentLimits& limits = {});
/// @brief Validates a brand-new font definition including identity/family.
[[nodiscard]] core::Status validate_new_presentation_definition(const PresentationFontDefinition& definition,
                                                                const ContentLimits& limits = {});
/// @brief Validates a brand-new text definition including identity/family.
[[nodiscard]] core::Status validate_new_presentation_definition(const PresentationTextDefinition& definition,
                                                                const ContentLimits& limits = {});
/// @brief Validates a brand-new UI definition including identity/family.
[[nodiscard]] core::Status validate_new_presentation_definition(const PresentationUiDefinition& definition,
                                                                const ContentLimits& limits = {});
/// @brief Validates a brand-new audio definition including identity/family.
[[nodiscard]] core::Status validate_new_presentation_definition(const PresentationAudioDefinition& definition,
                                                                const ContentLimits& limits = {});
/// @brief Validates a brand-new cue definition including identity/family.
[[nodiscard]] core::Status validate_new_presentation_definition(const PresentationCueDefinition& definition,
                                                                const ContentLimits& limits = {});
/// @brief Validates a brand-new show definition including identity/family.
[[nodiscard]] core::Status validate_new_presentation_definition(const PresentationShowDefinition& definition,
                                                                const ContentLimits& limits = {});

} // namespace ct::content
