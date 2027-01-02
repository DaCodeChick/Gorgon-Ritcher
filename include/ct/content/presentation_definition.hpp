#pragma once

#include <ct/content/identity.hpp>
#include <ct/core/status.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/// @brief Authored backend-neutral logical presentation, text, UI and audio definitions.
namespace CT::Content
{

/// @brief Canonical family name for logical visual resource definitions.
inline constexpr std::string_view PresentationVisualFamily = "presentation.visual";
/// @brief Canonical family name for logical animation definitions.
inline constexpr std::string_view PresentationAnimationFamily = "presentation.animation";
/// @brief Canonical family name for logical scene and layer composition definitions.
inline constexpr std::string_view PresentationSceneFamily = "presentation.scene";
/// @brief Canonical family name for font and glyph coverage definitions.
inline constexpr std::string_view PresentationFontFamily = "presentation.font";
/// @brief Canonical family name for localized keyed text definitions.
inline constexpr std::string_view PresentationTextFamily = "presentation.text";
/// @brief Canonical family name for logical UI layout definitions.
inline constexpr std::string_view PresentationUIFamily = "presentation.ui";
/// @brief Canonical family name for logical audio resource definitions.
inline constexpr std::string_view PresentationAudioFamily = "presentation.audio";
/// @brief Canonical family name for ordered audio cue timeline definitions.
inline constexpr std::string_view PresentationCueFamily = "presentation.cue";
/// @brief Canonical family name for top-level presentation show bindings.
inline constexpr std::string_view PresentationShowFamily = "presentation.show";

/// @brief Explicit logical capability requirement with optional permitted fallback.
///
/// A requirement names a lowercase dot-separated capability token, the minimum capability
/// version required and an optional fallback capability/version. Fallback is permitted
/// only when `fallbackCapability` is non-empty; an unsupported requirement without a
/// permitted fallback must be refused rather than silently degraded.
struct PresentationCapabilityRequirement final
{
  /// Capability token such as `modern.high_resolution`.
  std::string capability{};
  /// Minimum required capability version; must be positive.
  std::uint32_t minVersion{1};
  /// Optional fallback capability token; empty means fallback is not permitted.
  std::string fallbackCapability{};
  /// Fallback capability version; ignored when `fallbackCapability` is empty.
  std::uint32_t fallbackVersion{1};

  friend bool operator==(const PresentationCapabilityRequirement&, const PresentationCapabilityRequirement&) = default;
};

/// @brief Logical kind of an authored visual resource.
enum class PresentationVisualKind : std::uint8_t
{
  /// Rectangular drawable sprite resource.
  Sprite,
  /// Tileable map or layer surface resource.
  Layer,
  /// Full-scene backdrop resource.
  Backdrop,
  /// Effect source surface resource.
  EffectSource,
};

/// @brief Returns the canonical lowercase visual kind token.
[[nodiscard]] const char* ToString(PresentationVisualKind kind) noexcept;
/// @brief Parses a visual kind token.
[[nodiscard]] std::optional<PresentationVisualKind> PresentationVisualKindFromToken(std::string_view token) noexcept;

/// @brief Logical color representation of a visual resource.
enum class PresentationColorMode : std::uint8_t
{
  /// Logical indexed palette colors with authored palette order.
  Indexed,
  /// Direct logical color values without an index palette.
  TrueColor,
};

/// @brief Returns the canonical lowercase color mode token.
[[nodiscard]] const char* ToString(PresentationColorMode mode) noexcept;
/// @brief Parses a color mode token.
[[nodiscard]] std::optional<PresentationColorMode> PresentationColorModeFromToken(std::string_view token) noexcept;

/// @brief Backend-neutral visual resource descriptor.
///
/// The identity must use family `presentation.visual`. Dimensions are logical units,
/// not a hardware resolution limit. Indexed resources carry ordered `rrggbb` palette
/// entries; true-color resources carry no palette entries. No image payload or backend
/// handle is stored in authored content.
struct PresentationVisualDefinition final
{
  /// Semantic identity of this definition.
  ContentID id{};
  /// Non-empty bounded display label.
  std::string label{};
  /// Optional bounded description.
  std::string description{};
  /// Logical visual resource kind.
  PresentationVisualKind kind{PresentationVisualKind::Sprite};
  /// Logical width in presentation units; positive.
  std::int32_t width{1};
  /// Logical height in presentation units; positive.
  std::int32_t height{1};
  /// Logical color mode.
  PresentationColorMode colorMode{PresentationColorMode::Indexed};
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
  std::int32_t holdTicks{1};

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
  ContentID id{};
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
  None,
  /// Palette index cycle effect.
  PaletteCycle,
  /// Scrolling offset effect.
  Scroll,
  /// Additive blend marker.
  BlendAdd,
  /// Mask or clip marker.
  Mask,
  /// Particle effect marker.
  Particles,
  /// Dynamic lighting effect marker.
  DynamicLighting,
  /// Programmable visual effect marker.
  Programmable,
};

/// @brief Returns the canonical lowercase effect kind token.
[[nodiscard]] const char* ToString(PresentationEffectKind kind) noexcept;
/// @brief Parses a layer effect kind token.
[[nodiscard]] std::optional<PresentationEffectKind> PresentationEffectKindFromToken(std::string_view token) noexcept;

/// @brief Logical blend mode for a scene layer.
enum class PresentationBlendMode : std::uint8_t
{
  /// Standard source-over alpha blending.
  Alpha,
  /// Additive blending.
  Add,
  /// Multiplicative blending.
  Multiply,
};

/// @brief Returns the canonical lowercase blend mode token.
[[nodiscard]] const char* ToString(PresentationBlendMode mode) noexcept;
/// @brief Parses a blend mode token.
[[nodiscard]] std::optional<PresentationBlendMode> PresentationBlendModeFromToken(std::string_view token) noexcept;

/// @brief Logical scene transition kinds.
enum class PresentationTransitionKind : std::uint8_t
{
  /// Immediate cut.
  Cut,
  /// Fade transition.
  Fade,
  /// Slide transition.
  Slide,
  /// Wipe transition.
  Wipe,
  /// Dissolve transition.
  Dissolve,
};

/// @brief Returns the canonical lowercase transition kind token.
[[nodiscard]] const char* ToString(PresentationTransitionKind kind) noexcept;
/// @brief Parses a transition kind token.
[[nodiscard]] std::optional<PresentationTransitionKind>
PresentationTransitionKindFromToken(std::string_view token) noexcept;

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
  PresentationBlendMode blend{PresentationBlendMode::Alpha};
  /// Effect descriptor kind.
  PresentationEffectKind effect{PresentationEffectKind::None};
  /// Explicit effect parameter one.
  std::int32_t effectParam1{0};
  /// Explicit effect parameter two.
  std::int32_t effectParam2{0};
  /// Whether an explicit clip rectangle is present.
  bool hasClip{false};
  /// Clip rectangle x coordinate when `hasClip` is true.
  std::int32_t clipX{0};
  /// Clip rectangle y coordinate when `hasClip` is true.
  std::int32_t clipY{0};
  /// Clip rectangle width when `hasClip` is true.
  std::int32_t clipWidth{0};
  /// Clip rectangle height when `hasClip` is true.
  std::int32_t clipHeight{0};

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
  std::int32_t viewportX{0};
  /// Viewport y in logical units.
  std::int32_t viewportY{0};
  /// Viewport width in logical units; positive.
  std::int32_t viewportWidth{320};
  /// Viewport height in logical units; positive.
  std::int32_t viewportHeight{180};

  friend bool operator==(const PresentationCameraDefinition&, const PresentationCameraDefinition&) = default;
};

/// @brief Logical scene transition declaration.
struct PresentationTransitionDefinition final
{
  /// Transition kind.
  PresentationTransitionKind kind{PresentationTransitionKind::Cut};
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
  ContentID id{};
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
  std::string backdropColor{"000000"};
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
  ContentID id{};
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
  std::vector<PresentationGlyphRange> glyphRanges{};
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
  Menu,
  /// World dialogue text with progression/waits semantics.
  Dialogue,
  /// Help text with reference/documentation semantics.
  Help,
};

/// @brief Returns the canonical lowercase text execution family token.
[[nodiscard]] const char* ToString(TextExecutionFamily family) noexcept;
/// @brief Parses a text execution family token.
[[nodiscard]] std::optional<TextExecutionFamily> TextExecutionFamilyFromToken(std::string_view token) noexcept;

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
  ContentID id{};
  /// Non-empty bounded display label.
  std::string label{};
  /// Optional bounded description.
  std::string description{};
  /// Stable lowercase message key unique across resolved presentation text definitions.
  std::string key{};
  /// Distinct text execution family.
  TextExecutionFamily executionFamily{TextExecutionFamily::Dialogue};
  /// Default locale token.
  std::string defaultLocale{"en"};
  /// Non-empty bounded default text for `defaultLocale`.
  std::string defaultText{};
  /// Additional localized variants in canonical locale order.
  std::vector<PresentationTextEntry> entries{};
  /// Optional typed reference to a `presentation.font` definition.
  std::optional<ContentReference> font{};
  /// Optional fallback locale token; empty means no text-level fallback.
  std::string fallbackLocale{};
  /// Logical alignment token: `left`, `center` or `right`.
  std::string alignment{"left"};
  /// Logical layout maximum width in text columns; positive.
  std::int32_t maxWidth{256};
  /// Logical layout maximum lines; positive.
  std::int32_t maxLines{4};
  /// Explicit capability requirements.
  std::vector<PresentationCapabilityRequirement> requirements{};

  friend bool operator==(const PresentationTextDefinition&, const PresentationTextDefinition&) = default;
};

/// @brief One logical UI element definition.
struct PresentationUIElementDefinition final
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

  friend bool operator==(const PresentationUIElementDefinition&, const PresentationUIElementDefinition&) = default;
};

/// @brief Logical UI layout descriptor.
///
/// The identity must use family `presentation.ui`. Elements declare placement,
/// visibility, ordering, optional text/visual references, focusability and an optional
/// semantic action boundary. Focus and selection state are presentation state; gameplay
/// actions remain distinct and require authoritative host handling.
struct PresentationUIDefinition final
{
  /// Semantic identity of this definition.
  ContentID id{};
  /// Non-empty bounded display label.
  std::string label{};
  /// Optional bounded description.
  std::string description{};
  /// UI elements in canonical order.
  std::vector<PresentationUIElementDefinition> elements{};
  /// Optional initial focused element name; empty means no initial focus.
  std::string initialFocus{};
  /// Explicit capability requirements.
  std::vector<PresentationCapabilityRequirement> requirements{};

  friend bool operator==(const PresentationUIDefinition&, const PresentationUIDefinition&) = default;
};

/// @brief Logical audio resource kind.
enum class PresentationAudioKind : std::uint8_t
{
  /// Music resource.
  Music,
  /// Sound-effect resource.
  SoundEffect,
};

/// @brief Returns the canonical lowercase audio kind token.
[[nodiscard]] const char* ToString(PresentationAudioKind kind) noexcept;
/// @brief Parses an audio kind token.
[[nodiscard]] std::optional<PresentationAudioKind> PresentationAudioKindFromToken(std::string_view token) noexcept;

/// @brief Logical audio resource representation.
enum class PresentationAudioRepresentation : std::uint8_t
{
  /// Sequence-capable representation with ordered timed steps.
  Sequence,
  /// Sample descriptor with a logical frame count and no payload.
  Sample,
  /// Non-playable resource metadata descriptor with no sequence or sample payload.
  Metadata,
};

/// @brief Returns the canonical lowercase audio representation token.
[[nodiscard]] const char* ToString(PresentationAudioRepresentation representation) noexcept;
/// @brief Parses an audio representation token.
[[nodiscard]] std::optional<PresentationAudioRepresentation>
PresentationAudioRepresentationFromToken(std::string_view token) noexcept;

/// @brief One timed step of a sequence-capable logical audio resource.
struct PresentationAudioStep final
{
  /// Step tick on the logical audio timeline; non-negative.
  std::int32_t tick{0};
  /// Logical tone value in 0..127.
  std::int32_t tone{60};
  /// Positive logical duration in ticks.
  std::int32_t durationTicks{1};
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
  ContentID id{};
  /// Non-empty bounded display label.
  std::string label{};
  /// Optional bounded description.
  std::string description{};
  /// Music or sound-effect kind.
  PresentationAudioKind kind{PresentationAudioKind::Music};
  /// Sequence or sample representation.
  PresentationAudioRepresentation representation{PresentationAudioRepresentation::Sequence};
  /// Tempo in beats per minute for sequence resources; positive.
  std::int32_t tempo{120};
  /// Whether sequence playback loops.
  bool loop{false};
  /// Loop start step index for sequence resources; non-negative and below loop end when looping.
  std::int32_t loopStart{0};
  /// Loop end step index for sequence resources; non-negative and at most step count.
  std::int32_t loopEnd{0};
  /// Timed sequence steps in canonical order.
  std::vector<PresentationAudioStep> steps{};
  /// Logical frame count for sample resources; positive.
  std::int32_t sampleFrames{0};
  /// Explicit capability requirements.
  std::vector<PresentationCapabilityRequirement> requirements{};

  friend bool operator==(const PresentationAudioDefinition&, const PresentationAudioDefinition&) = default;
};

/// @brief Logical audio cue action kind.
enum class PresentationCueAction : std::uint8_t
{
  /// Start a music resource.
  PlayMusic,
  /// Stop the active music resource.
  StopMusic,
  /// Fade the active music resource.
  FadeMusic,
  /// Play a sound-effect resource.
  PlaySfx,
  /// Stop active sound-effect playback.
  StopSfx,
  /// Set logical playback gain.
  SetGain,
};

/// @brief Returns the canonical lowercase cue action token.
[[nodiscard]] const char* ToString(PresentationCueAction action) noexcept;
/// @brief Parses a cue action token.
[[nodiscard]] std::optional<PresentationCueAction> PresentationCueActionFromToken(std::string_view token) noexcept;

/// @brief One ordered audio cue event.
struct PresentationCueEntry final
{
  /// Logical cue tick; non-negative.
  std::int32_t tick{0};
  /// Cue action kind.
  PresentationCueAction action{PresentationCueAction::PlayMusic};
  /// Optional typed reference to a `presentation.audio` definition.
  std::optional<ContentReference> audio{};
  /// Logical gain in 0..255.
  std::int32_t gain{255};
  /// Non-negative fade/transition duration in ticks.
  std::int32_t durationTicks{0};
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
  ContentID id{};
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
  ContentID id{};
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
  std::string defaultLocale{"en"};
  /// Fallback locale token used when a text has no entry for the requested locale.
  std::string fallbackLocale{"en"};
  /// Explicit capability requirements.
  std::vector<PresentationCapabilityRequirement> requirements{};

  friend bool operator==(const PresentationShowDefinition&, const PresentationShowDefinition&) = default;
};

/// @brief Validates a locale token (`en`, `fr-ca`, `ja` style lowercase token).
[[nodiscard]] Core::Status ValidatePresentationLocale(std::string_view locale, const ContentLimits& limits = {});

/// @brief Validates a logical `rrggbb` color token.
[[nodiscard]] Core::Status ValidatePresentationColor(std::string_view color, const ContentLimits& limits = {});

/// @brief Canonicalizes unordered presentation definition collections in place.
/// @param definition Definition to normalize.
void NormalizePresentationDefinition(PresentationVisualDefinition& definition);
/// @brief Canonicalizes animation frame requirements (frame order preserved).
void NormalizePresentationDefinition(PresentationAnimationDefinition& definition);
/// @brief Canonicalizes scene layers and requirements.
void NormalizePresentationDefinition(PresentationSceneDefinition& definition);
/// @brief Canonicalizes font glyph ranges and requirements.
void NormalizePresentationDefinition(PresentationFontDefinition& definition);
/// @brief Canonicalizes localized text entries and requirements.
void NormalizePresentationDefinition(PresentationTextDefinition& definition);
/// @brief Canonicalizes UI elements and requirements.
void NormalizePresentationDefinition(PresentationUIDefinition& definition);
/// @brief Canonicalizes audio steps, loop fields and requirements.
void NormalizePresentationDefinition(PresentationAudioDefinition& definition);
/// @brief Canonicalizes cue entries and requirements.
void NormalizePresentationDefinition(PresentationCueDefinition& definition);
/// @brief Canonicalizes show text references and requirements.
void NormalizePresentationDefinition(PresentationShowDefinition& definition);

/// @brief Validates visual payload fields independent of identity/family.
[[nodiscard]] Core::Status ValidatePresentationVisualPayload(const PresentationVisualDefinition& payload,
                                                             const ContentLimits& limits = {});
/// @brief Validates animation payload fields independent of identity/family.
[[nodiscard]] Core::Status ValidatePresentationAnimationPayload(const PresentationAnimationDefinition& payload,
                                                                const ContentLimits& limits = {});
/// @brief Validates scene payload fields independent of identity/family.
[[nodiscard]] Core::Status ValidatePresentationScenePayload(const PresentationSceneDefinition& payload,
                                                            const ContentLimits& limits = {});
/// @brief Validates font payload fields independent of identity/family.
[[nodiscard]] Core::Status ValidatePresentationFontPayload(const PresentationFontDefinition& payload,
                                                           const ContentLimits& limits = {});
/// @brief Validates text payload fields independent of identity/family.
[[nodiscard]] Core::Status ValidatePresentationTextPayload(const PresentationTextDefinition& payload,
                                                           const ContentLimits& limits = {});
/// @brief Validates UI payload fields independent of identity/family.
[[nodiscard]] Core::Status ValidatePresentationUIPayload(const PresentationUIDefinition& payload,
                                                         const ContentLimits& limits = {});
/// @brief Validates audio payload fields independent of identity/family.
[[nodiscard]] Core::Status ValidatePresentationAudioPayload(const PresentationAudioDefinition& payload,
                                                            const ContentLimits& limits = {});
/// @brief Validates cue payload fields independent of identity/family.
[[nodiscard]] Core::Status ValidatePresentationCuePayload(const PresentationCueDefinition& payload,
                                                          const ContentLimits& limits = {});
/// @brief Validates show payload fields independent of identity/family.
[[nodiscard]] Core::Status ValidatePresentationShowPayload(const PresentationShowDefinition& payload,
                                                           const ContentLimits& limits = {});

/// @brief Validates a brand-new visual definition including identity/family.
[[nodiscard]] Core::Status ValidateNewPresentationDefinition(const PresentationVisualDefinition& definition,
                                                             const ContentLimits& limits = {});
/// @brief Validates a brand-new animation definition including identity/family.
[[nodiscard]] Core::Status ValidateNewPresentationDefinition(const PresentationAnimationDefinition& definition,
                                                             const ContentLimits& limits = {});
/// @brief Validates a brand-new scene definition including identity/family.
[[nodiscard]] Core::Status ValidateNewPresentationDefinition(const PresentationSceneDefinition& definition,
                                                             const ContentLimits& limits = {});
/// @brief Validates a brand-new font definition including identity/family.
[[nodiscard]] Core::Status ValidateNewPresentationDefinition(const PresentationFontDefinition& definition,
                                                             const ContentLimits& limits = {});
/// @brief Validates a brand-new text definition including identity/family.
[[nodiscard]] Core::Status ValidateNewPresentationDefinition(const PresentationTextDefinition& definition,
                                                             const ContentLimits& limits = {});
/// @brief Validates a brand-new UI definition including identity/family.
[[nodiscard]] Core::Status ValidateNewPresentationDefinition(const PresentationUIDefinition& definition,
                                                             const ContentLimits& limits = {});
/// @brief Validates a brand-new audio definition including identity/family.
[[nodiscard]] Core::Status ValidateNewPresentationDefinition(const PresentationAudioDefinition& definition,
                                                             const ContentLimits& limits = {});
/// @brief Validates a brand-new cue definition including identity/family.
[[nodiscard]] Core::Status ValidateNewPresentationDefinition(const PresentationCueDefinition& definition,
                                                             const ContentLimits& limits = {});
/// @brief Validates a brand-new show definition including identity/family.
[[nodiscard]] Core::Status ValidateNewPresentationDefinition(const PresentationShowDefinition& definition,
                                                             const ContentLimits& limits = {});

} // namespace CT::Content
