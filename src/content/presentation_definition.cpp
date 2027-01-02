#include "content_text.hpp"

#include <ct/content/campaign_definition.hpp>
#include <ct/content/definition.hpp>
#include <ct/content/presentation_definition.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace CT::Content
{

namespace
{

Core::Status PresentationError(std::string message)
{
  return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_presentation_definition",
                             std::move(message));
}

Core::Status LimitError(std::string_view what, std::size_t count, std::size_t limit)
{
  return ContentLimitError("Presentation", what, count, limit);
}

bool ValidLocalToken(std::string_view text, const ContentLimits& limits) noexcept
{
  return IsValidLocalToken(text, limits);
}

bool ValidDotted(std::string_view text, const ContentLimits& limits) noexcept
{
  return ValidDottedTokens(text) && text.size() <= limits.maxFamilyLength * 2u;
}

bool ValidLocaleShape(std::string_view locale) noexcept
{
  if (locale.empty() || !Core::IsAsciiLower(locale.front()))
    return false;
  if (!(Core::IsAsciiLower(locale.back()) || Core::IsAsciiDigit(locale.back())))
    return false;
  for (const char character : locale)
    if (!(Core::IsAsciiLower(character) || Core::IsAsciiDigit(character) || character == '-' || character == '_'))
      return false;
  return true;
}

bool ValidColorShape(std::string_view color) noexcept
{
  if (color.size() != 6u)
    return false;
  for (const char character : color)
  {
    const bool digit = character >= '0' && character <= '9';
    const bool lower = character >= 'a' && character <= 'f';
    if (!digit && !lower)
      return false;
  }
  return true;
}

Core::Status ValidateCapabilityRequirement(const PresentationCapabilityRequirement& requirement,
                                           const ContentLimits& limits)
{
  if (!ValidDotted(requirement.capability, limits))
    return PresentationError("Presentation capability token is not a valid dotted lowercase token");
  if (requirement.minVersion == 0u)
    return PresentationError("Presentation capability requirement version must be positive");
  if (!requirement.fallbackCapability.empty())
  {
    if (!ValidDotted(requirement.fallbackCapability, limits))
      return PresentationError("Presentation fallback capability token is not a valid dotted lowercase token");
    if (requirement.fallbackVersion == 0u)
      return PresentationError("Presentation fallback capability version must be positive");
    if (requirement.fallbackCapability == requirement.capability)
      return PresentationError("Presentation fallback capability must differ from the required capability");
  }
  return Core::Status::Ok();
}

Core::Status ValidateRequirements(const std::vector<PresentationCapabilityRequirement>& requirements,
                                  const ContentLimits& limits)
{
  if (requirements.size() > limits.maxPresentationRequirements)
    return LimitError("presentation capability requirements", requirements.size(), limits.maxPresentationRequirements);
  for (const PresentationCapabilityRequirement& requirement : requirements)
  {
    Core::Status status = ValidateCapabilityRequirement(requirement, limits);
    if (!status)
      return status;
  }
  return Core::Status::Ok();
}

bool RequirementLess(const PresentationCapabilityRequirement& first,
                     const PresentationCapabilityRequirement& second) noexcept
{
  if (first.capability != second.capability)
    return first.capability < second.capability;
  if (first.minVersion != second.minVersion)
    return first.minVersion < second.minVersion;
  if (first.fallbackCapability != second.fallbackCapability)
    return first.fallbackCapability < second.fallbackCapability;
  return first.fallbackVersion < second.fallbackVersion;
}

void NormalizeRequirements(std::vector<PresentationCapabilityRequirement>& requirements)
{
  std::sort(requirements.begin(), requirements.end(), RequirementLess);
}

Core::Status CheckReference(const ContentReference& reference, std::string_view expectedFamily,
                            std::string_view fieldName, const ContentLimits& limits)
{
  if (!ReferenceShapeValid(reference, limits) || reference.expectedFamily.Value() != expectedFamily ||
      reference.target.Family().Value() != expectedFamily)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_reference",
                               "Field '" + std::string(fieldName) + "' must reference family '" +
                                 std::string(expectedFamily) + "'");
  }
  return Core::Status::Ok();
}

Core::Status ValidateBoundedText(std::string_view text, std::string_view what, const ContentLimits& limits,
                                 bool allowEmpty, bool allowLineBreaks = false)
{
  if (!allowEmpty && text.empty())
    return PresentationError(std::string(what) + " must not be empty");
  if (text.size() > limits.maxPresentationTextLength)
    return LimitError(what, text.size(), limits.maxPresentationTextLength);
  if (HasAsciiControl(text))
  {
    if (!allowLineBreaks || text.find_first_not_of('\n') == std::string_view::npos)
      return PresentationError(std::string(what) + " must not contain ASCII control bytes");
    for (const char character : text)
      if (character != '\n' && Core::IsAsciiControl(static_cast<unsigned char>(character)))
        return PresentationError(std::string(what) + " must not contain ASCII control bytes");
  }
  return Core::Status::Ok();
}

void NormalizeVisual(PresentationVisualDefinition& definition)
{
  NormalizeRequirements(definition.requirements);
  for (std::string& color : definition.palette)
    std::transform(
      color.begin(), color.end(), color.begin(), [](char character)
      { return character >= 'A' && character <= 'F' ? static_cast<char>(character - 'A' + 'a') : character; });
}

Core::Status ValidateVisual(const PresentationVisualDefinition& definition, const ContentLimits& limits)
{
  Core::Status status = ValidateContentLabel(definition.label, limits);
  if (!status)
    return status;
  status = ValidateContentDescription(definition.description, limits);
  if (!status)
    return status;
  if (definition.width <= 0 || definition.height <= 0)
    return PresentationError("Presentation visual dimensions must be positive");
  if (definition.palette.size() > limits.maxPresentationPalette)
    return LimitError("presentation palette entries", definition.palette.size(), limits.maxPresentationPalette);
  if (definition.colorMode == PresentationColorMode::Indexed && definition.palette.empty())
    return PresentationError("Indexed presentation visual requires at least one palette entry");
  if (definition.colorMode == PresentationColorMode::TrueColor && !definition.palette.empty())
    return PresentationError("True-color presentation visual must not declare palette entries");
  for (const std::string& color : definition.palette)
    if (!ValidColorShape(color))
      return PresentationError("Presentation palette entry must be a lowercase rrggbb color token");
  return ValidateRequirements(definition.requirements, limits);
}

Core::Status ValidateAnimation(const PresentationAnimationDefinition& definition, const ContentLimits& limits)
{
  Core::Status status = ValidateContentLabel(definition.label, limits);
  if (!status)
    return status;
  status = ValidateContentDescription(definition.description, limits);
  if (!status)
    return status;
  if (definition.frames.empty())
    return PresentationError("Presentation animation requires at least one frame");
  if (definition.frames.size() > limits.maxPresentationAnimationFrames)
    return LimitError("presentation animation frames", definition.frames.size(), limits.maxPresentationAnimationFrames);
  for (const PresentationAnimationFrame& frame : definition.frames)
  {
    status = CheckReference(frame.visual, PresentationVisualFamily, "visual", limits);
    if (!status)
      return status;
    if (frame.holdTicks <= 0)
      return PresentationError("Presentation animation frame hold_ticks must be positive");
  }
  for (std::size_t index = 1; index < definition.frames.size(); ++index)
    if (definition.frames[index - 1] == definition.frames[index])
      return PresentationError("Presentation animation must not declare consecutive identical frames");
  return ValidateRequirements(definition.requirements, limits);
}

Core::Status ValidateScene(const PresentationSceneDefinition& definition, const ContentLimits& limits)
{
  Core::Status status = ValidateContentLabel(definition.label, limits);
  if (!status)
    return status;
  status = ValidateContentDescription(definition.description, limits);
  if (!status)
    return status;
  if (definition.layers.empty())
    return PresentationError("Presentation scene requires at least one layer");
  if (definition.layers.size() > limits.maxPresentationSceneLayers)
    return LimitError("presentation scene layers", definition.layers.size(), limits.maxPresentationSceneLayers);
  std::set<std::string> layerNames;
  for (const PresentationLayerDefinition& layer : definition.layers)
  {
    if (!ValidLocalToken(layer.name, limits))
      return PresentationError("Presentation layer name is not a valid local token");
    if (!layerNames.insert(layer.name).second)
      return PresentationError("Presentation layer '" + layer.name + "' is declared more than once");
    if (layer.visual.has_value() == layer.animation.has_value())
      return PresentationError("Presentation layer '" + layer.name +
                               "' must reference exactly one visual or animation");
    if (layer.visual.has_value())
    {
      status = CheckReference(*layer.visual, PresentationVisualFamily, "visual", limits);
      if (!status)
        return status;
    }
    if (layer.animation.has_value())
    {
      status = CheckReference(*layer.animation, PresentationAnimationFamily, "animation", limits);
      if (!status)
        return status;
    }
    if (layer.opacity < 0 || layer.opacity > 255)
      return PresentationError("Presentation layer opacity must be within 0..255");
    if (layer.parallax < 0 || layer.parallax > 1000)
      return PresentationError("Presentation layer parallax must be within 0..1000 percent");
    if (layer.hasClip && (layer.clipWidth <= 0 || layer.clipHeight <= 0))
      return PresentationError("Presentation layer clip rectangle must have positive width and height");
  }
  if (definition.camera.zoom <= 0)
    return PresentationError("Presentation camera zoom must be positive");
  if (definition.camera.viewportWidth <= 0 || definition.camera.viewportHeight <= 0)
    return PresentationError("Presentation viewport dimensions must be positive");
  if (definition.transition.ticks < 0)
    return PresentationError("Presentation transition ticks must be non-negative");
  if (!ValidColorShape(definition.backdropColor))
    return PresentationError("Presentation scene backdrop color must be a lowercase rrggbb token");
  return ValidateRequirements(definition.requirements, limits);
}

Core::Status ValidateFont(const PresentationFontDefinition& definition, const ContentLimits& limits)
{
  Core::Status status = ValidateContentLabel(definition.label, limits);
  if (!status)
    return status;
  status = ValidateContentDescription(definition.description, limits);
  if (!status)
    return status;
  if (!ValidLocalToken(definition.family, limits))
    return PresentationError("Presentation font family is not a valid local token");
  if (!ValidLocalToken(definition.style, limits))
    return PresentationError("Presentation font style is not a valid local token");
  if (definition.ascent < 0 || definition.descent < 0)
    return PresentationError("Presentation font metrics must be non-negative");
  if (definition.glyphRanges.size() > limits.maxPresentationGlyphRanges)
    return LimitError("presentation glyph ranges", definition.glyphRanges.size(), limits.maxPresentationGlyphRanges);
  for (const PresentationGlyphRange& range : definition.glyphRanges)
    if (range.first > range.last || range.last > 0x10FFFFu)
      return PresentationError("Presentation glyph range must be ordered within Unicode code point bounds");
  if (definition.fallback.has_value())
  {
    status = CheckReference(*definition.fallback, PresentationFontFamily, "fallback", limits);
    if (!status)
      return status;
    if (definition.fallback->target == definition.id)
      return PresentationError("Presentation font fallback must not reference itself");
  }
  return ValidateRequirements(definition.requirements, limits);
}

Core::Status ValidateText(const PresentationTextDefinition& definition, const ContentLimits& limits)
{
  Core::Status status = ValidateContentLabel(definition.label, limits);
  if (!status)
    return status;
  status = ValidateContentDescription(definition.description, limits);
  if (!status)
    return status;
  if (!ValidLocalToken(definition.key, limits))
    return PresentationError("Presentation text key is not a valid local token");
  status = ValidatePresentationLocale(definition.defaultLocale, limits);
  if (!status)
    return status;
  if (!definition.fallbackLocale.empty())
  {
    status = ValidatePresentationLocale(definition.fallbackLocale, limits);
    if (!status)
      return status;
  }
  status = ValidateBoundedText(definition.defaultText, "presentation default text", limits, false, true);
  if (!status)
    return status;
  if (definition.entries.size() > limits.maxPresentationTextEntries)
    return LimitError("presentation localized entries", definition.entries.size(), limits.maxPresentationTextEntries);
  std::set<std::string> locales;
  for (const PresentationTextEntry& entry : definition.entries)
  {
    status = ValidatePresentationLocale(entry.locale, limits);
    if (!status)
      return status;
    if (entry.locale == definition.defaultLocale)
      return PresentationError("Presentation text must not duplicate its default locale in localized entries");
    if (!locales.insert(entry.locale).second)
      return PresentationError("Presentation text locale '" + entry.locale + "' is declared more than once");
    status = ValidateBoundedText(entry.text, "presentation localized text", limits, false, true);
    if (!status)
      return status;
  }
  if (definition.font.has_value())
  {
    status = CheckReference(*definition.font, PresentationFontFamily, "font", limits);
    if (!status)
      return status;
  }
  if (definition.alignment != "left" && definition.alignment != "center" && definition.alignment != "right")
    return PresentationError("Presentation text alignment must be left, center or right");
  if (definition.maxWidth <= 0 || definition.maxLines <= 0)
    return PresentationError("Presentation text layout limits must be positive");
  return ValidateRequirements(definition.requirements, limits);
}

Core::Status ValidateUI(const PresentationUIDefinition& definition, const ContentLimits& limits)
{
  Core::Status status = ValidateContentLabel(definition.label, limits);
  if (!status)
    return status;
  status = ValidateContentDescription(definition.description, limits);
  if (!status)
    return status;
  if (definition.elements.empty())
    return PresentationError("Presentation UI requires at least one element");
  if (definition.elements.size() > limits.maxPresentationUIElements)
    return LimitError("presentation UI elements", definition.elements.size(), limits.maxPresentationUIElements);
  std::set<std::string> names;
  bool initialFocusFound = definition.initialFocus.empty();
  for (const PresentationUIElementDefinition& element : definition.elements)
  {
    if (!ValidLocalToken(element.name, limits))
      return PresentationError("Presentation UI element name is not a valid local token");
    if (!names.insert(element.name).second)
      return PresentationError("Presentation UI element '" + element.name + "' is declared more than once");
    if (!ValidLocalToken(element.kind, limits))
      return PresentationError("Presentation UI element kind is not a valid local token");
    if (element.width <= 0 || element.height <= 0)
      return PresentationError("Presentation UI element dimensions must be positive");
    if (!element.action.empty() && !ValidLocalToken(element.action, limits))
      return PresentationError("Presentation UI element action is not a valid local token");
    if (element.text.has_value())
    {
      status = CheckReference(*element.text, PresentationTextFamily, "text", limits);
      if (!status)
        return status;
    }
    if (element.visual.has_value())
    {
      status = CheckReference(*element.visual, PresentationVisualFamily, "visual", limits);
      if (!status)
        return status;
    }
    if (!definition.initialFocus.empty() && element.name == definition.initialFocus)
    {
      if (!element.focusable)
        return PresentationError("Presentation UI initial focus must name a focusable element");
      initialFocusFound = true;
    }
  }
  if (!initialFocusFound)
    return PresentationError("Presentation UI initial focus '" + definition.initialFocus +
                             "' does not name a declared element");
  return ValidateRequirements(definition.requirements, limits);
}

Core::Status ValidateAudio(const PresentationAudioDefinition& definition, const ContentLimits& limits)
{
  Core::Status status = ValidateContentLabel(definition.label, limits);
  if (!status)
    return status;
  status = ValidateContentDescription(definition.description, limits);
  if (!status)
    return status;
  if (definition.tempo <= 0)
    return PresentationError("Presentation audio tempo must be positive");
  if (definition.steps.size() > limits.maxPresentationAudioSteps)
    return LimitError("presentation audio steps", definition.steps.size(), limits.maxPresentationAudioSteps);
  if (definition.representation == PresentationAudioRepresentation::Sequence)
  {
    if (definition.steps.empty())
      return PresentationError("Sequence presentation audio requires at least one step");
    if (definition.sampleFrames != 0)
      return PresentationError("Sequence presentation audio must not declare sample_frames");
    for (const PresentationAudioStep& step : definition.steps)
    {
      if (step.tick < 0)
        return PresentationError("Presentation audio step tick must be non-negative");
      if (step.tone < 0 || step.tone > 127)
        return PresentationError("Presentation audio tone must be within 0..127");
      if (step.durationTicks <= 0)
        return PresentationError("Presentation audio step duration must be positive");
      if (step.gain < 0 || step.gain > 255)
        return PresentationError("Presentation audio step gain must be within 0..255");
    }
    if (definition.loopStart < 0 || definition.loopEnd < definition.loopStart ||
        definition.loopEnd > static_cast<std::int32_t>(definition.steps.size()))
      return PresentationError("Presentation audio loop region is outside the sequence step range");
    if (definition.loop && definition.loopEnd <= definition.loopStart)
      return PresentationError("Looping presentation audio requires a non-empty loop region");
  }
  else if (definition.representation == PresentationAudioRepresentation::Sample)
  {
    if (!definition.steps.empty())
      return PresentationError("Sample presentation audio must not declare sequence steps");
    if (definition.sampleFrames <= 0)
      return PresentationError("Sample presentation audio requires positive sample_frames");
    if (definition.loop || definition.loopStart != 0 || definition.loopEnd != 0)
      return PresentationError("Sample presentation audio must not declare sequence loop region fields");
  }
  else
  {
    if (!definition.steps.empty())
      return PresentationError("Metadata presentation audio must not declare sequence steps");
    if (definition.sampleFrames != 0)
      return PresentationError("Metadata presentation audio must not declare sample_frames");
    if (definition.loop || definition.loopStart != 0 || definition.loopEnd != 0)
      return PresentationError("Metadata presentation audio must not declare playback loop fields");
  }
  return ValidateRequirements(definition.requirements, limits);
}

Core::Status ValidateCue(const PresentationCueDefinition& definition, const ContentLimits& limits)
{
  Core::Status status = ValidateContentLabel(definition.label, limits);
  if (!status)
    return status;
  status = ValidateContentDescription(definition.description, limits);
  if (!status)
    return status;
  if (definition.entries.empty())
    return PresentationError("Presentation cue timeline requires at least one entry");
  if (definition.entries.size() > limits.maxPresentationCueEntries)
    return LimitError("presentation cue entries", definition.entries.size(), limits.maxPresentationCueEntries);
  for (const PresentationCueEntry& entry : definition.entries)
  {
    if (entry.tick < 0)
      return PresentationError("Presentation cue tick must be non-negative");
    if (entry.gain < 0 || entry.gain > 255)
      return PresentationError("Presentation cue gain must be within 0..255");
    if (entry.durationTicks < 0)
      return PresentationError("Presentation cue duration must be non-negative");
    if (entry.audio.has_value())
    {
      status = CheckReference(*entry.audio, PresentationAudioFamily, "audio", limits);
      if (!status)
        return status;
    }
    const bool requiresAudio =
      entry.action == PresentationCueAction::PlayMusic || entry.action == PresentationCueAction::PlaySfx;
    if (requiresAudio && !entry.audio.has_value())
      return PresentationError("Presentation cue play action requires an audio reference");
    if (!requiresAudio && entry.audio.has_value())
      return PresentationError("Presentation cue action does not accept an audio reference");
    if (entry.loop && entry.action != PresentationCueAction::PlayMusic)
      return PresentationError("Presentation cue loop is only valid for music play actions");
    if (entry.action == PresentationCueAction::FadeMusic && entry.durationTicks == 0)
      return PresentationError("Presentation cue fade action requires positive duration");
  }
  return ValidateRequirements(definition.requirements, limits);
}

Core::Status ValidateShow(const PresentationShowDefinition& definition, const ContentLimits& limits)
{
  Core::Status status = ValidateContentLabel(definition.label, limits);
  if (!status)
    return status;
  status = ValidateContentDescription(definition.description, limits);
  if (!status)
    return status;
  status = CheckReference(definition.scene, PresentationSceneFamily, "scene", limits);
  if (!status)
    return status;
  status = CheckReference(definition.ui, PresentationUIFamily, "ui", limits);
  if (!status)
    return status;
  status = CheckReference(definition.cue, PresentationCueFamily, "cue", limits);
  if (!status)
    return status;
  if (definition.texts.size() > limits.maxPresentationShowTexts)
    return LimitError("presentation show text references", definition.texts.size(), limits.maxPresentationShowTexts);
  for (const ContentReference& text : definition.texts)
  {
    status = CheckReference(text, PresentationTextFamily, "text", limits);
    if (!status)
      return status;
  }
  if (definition.font.has_value())
  {
    status = CheckReference(*definition.font, PresentationFontFamily, "font", limits);
    if (!status)
      return status;
  }
  status = ValidatePresentationLocale(definition.defaultLocale, limits);
  if (!status)
    return status;
  status = ValidatePresentationLocale(definition.fallbackLocale, limits);
  if (!status)
    return status;
  return ValidateRequirements(definition.requirements, limits);
}

} // namespace

const char* ToString(PresentationVisualKind kind) noexcept
{
  switch (kind)
  {
    case PresentationVisualKind::Sprite:
      return "sprite";
    case PresentationVisualKind::Layer:
      return "layer";
    case PresentationVisualKind::Backdrop:
      return "backdrop";
    case PresentationVisualKind::EffectSource:
      return "effect_source";
  }
  return "sprite";
}

std::optional<PresentationVisualKind> PresentationVisualKindFromToken(std::string_view token) noexcept
{
  if (token == "sprite")
    return PresentationVisualKind::Sprite;
  if (token == "layer")
    return PresentationVisualKind::Layer;
  if (token == "backdrop")
    return PresentationVisualKind::Backdrop;
  if (token == "effect_source")
    return PresentationVisualKind::EffectSource;
  return std::nullopt;
}

const char* ToString(PresentationColorMode mode) noexcept
{
  switch (mode)
  {
    case PresentationColorMode::Indexed:
      return "indexed";
    case PresentationColorMode::TrueColor:
      return "true_color";
  }
  return "indexed";
}

std::optional<PresentationColorMode> PresentationColorModeFromToken(std::string_view token) noexcept
{
  if (token == "indexed")
    return PresentationColorMode::Indexed;
  if (token == "true_color")
    return PresentationColorMode::TrueColor;
  return std::nullopt;
}

const char* ToString(PresentationEffectKind kind) noexcept
{
  switch (kind)
  {
    case PresentationEffectKind::None:
      return "none";
    case PresentationEffectKind::PaletteCycle:
      return "palette_cycle";
    case PresentationEffectKind::Scroll:
      return "scroll";
    case PresentationEffectKind::BlendAdd:
      return "blend_add";
    case PresentationEffectKind::Mask:
      return "mask";
    case PresentationEffectKind::Particles:
      return "particles";
    case PresentationEffectKind::DynamicLighting:
      return "dynamic_lighting";
    case PresentationEffectKind::Programmable:
      return "programmable";
  }
  return "none";
}

std::optional<PresentationEffectKind> PresentationEffectKindFromToken(std::string_view token) noexcept
{
  for (const PresentationEffectKind kind :
       {PresentationEffectKind::None, PresentationEffectKind::PaletteCycle, PresentationEffectKind::Scroll,
        PresentationEffectKind::BlendAdd, PresentationEffectKind::Mask, PresentationEffectKind::Particles,
        PresentationEffectKind::DynamicLighting, PresentationEffectKind::Programmable})
  {
    if (token == ToString(kind))
      return kind;
  }
  return std::nullopt;
}

const char* ToString(PresentationBlendMode mode) noexcept
{
  switch (mode)
  {
    case PresentationBlendMode::Alpha:
      return "alpha";
    case PresentationBlendMode::Add:
      return "add";
    case PresentationBlendMode::Multiply:
      return "multiply";
  }
  return "alpha";
}

std::optional<PresentationBlendMode> PresentationBlendModeFromToken(std::string_view token) noexcept
{
  if (token == "alpha")
    return PresentationBlendMode::Alpha;
  if (token == "add")
    return PresentationBlendMode::Add;
  if (token == "multiply")
    return PresentationBlendMode::Multiply;
  return std::nullopt;
}

const char* ToString(PresentationTransitionKind kind) noexcept
{
  switch (kind)
  {
    case PresentationTransitionKind::Cut:
      return "cut";
    case PresentationTransitionKind::Fade:
      return "fade";
    case PresentationTransitionKind::Slide:
      return "slide";
    case PresentationTransitionKind::Wipe:
      return "wipe";
    case PresentationTransitionKind::Dissolve:
      return "dissolve";
  }
  return "cut";
}

std::optional<PresentationTransitionKind> PresentationTransitionKindFromToken(std::string_view token) noexcept
{
  if (token == "cut")
    return PresentationTransitionKind::Cut;
  if (token == "fade")
    return PresentationTransitionKind::Fade;
  if (token == "slide")
    return PresentationTransitionKind::Slide;
  if (token == "wipe")
    return PresentationTransitionKind::Wipe;
  if (token == "dissolve")
    return PresentationTransitionKind::Dissolve;
  return std::nullopt;
}

const char* ToString(TextExecutionFamily family) noexcept
{
  switch (family)
  {
    case TextExecutionFamily::Menu:
      return "menu";
    case TextExecutionFamily::Dialogue:
      return "dialogue";
    case TextExecutionFamily::Help:
      return "help";
  }
  return "dialogue";
}

std::optional<TextExecutionFamily> TextExecutionFamilyFromToken(std::string_view token) noexcept
{
  if (token == "menu")
    return TextExecutionFamily::Menu;
  if (token == "dialogue")
    return TextExecutionFamily::Dialogue;
  if (token == "help")
    return TextExecutionFamily::Help;
  return std::nullopt;
}

const char* ToString(PresentationAudioKind kind) noexcept
{
  switch (kind)
  {
    case PresentationAudioKind::Music:
      return "music";
    case PresentationAudioKind::SoundEffect:
      return "sound_effect";
  }
  return "music";
}

std::optional<PresentationAudioKind> PresentationAudioKindFromToken(std::string_view token) noexcept
{
  if (token == "music")
    return PresentationAudioKind::Music;
  if (token == "sound_effect")
    return PresentationAudioKind::SoundEffect;
  return std::nullopt;
}

const char* ToString(PresentationAudioRepresentation representation) noexcept
{
  switch (representation)
  {
    case PresentationAudioRepresentation::Sequence:
      return "sequence";
    case PresentationAudioRepresentation::Sample:
      return "sample";
    case PresentationAudioRepresentation::Metadata:
      return "metadata";
  }
  return "sequence";
}

std::optional<PresentationAudioRepresentation> PresentationAudioRepresentationFromToken(std::string_view token) noexcept
{
  if (token == "sequence")
    return PresentationAudioRepresentation::Sequence;
  if (token == "sample")
    return PresentationAudioRepresentation::Sample;
  if (token == "metadata")
    return PresentationAudioRepresentation::Metadata;
  return std::nullopt;
}

const char* ToString(PresentationCueAction action) noexcept
{
  switch (action)
  {
    case PresentationCueAction::PlayMusic:
      return "play_music";
    case PresentationCueAction::StopMusic:
      return "stop_music";
    case PresentationCueAction::FadeMusic:
      return "fade_music";
    case PresentationCueAction::PlaySfx:
      return "play_sfx";
    case PresentationCueAction::StopSfx:
      return "stop_sfx";
    case PresentationCueAction::SetGain:
      return "set_gain";
  }
  return "play_music";
}

std::optional<PresentationCueAction> PresentationCueActionFromToken(std::string_view token) noexcept
{
  for (const PresentationCueAction action :
       {PresentationCueAction::PlayMusic, PresentationCueAction::StopMusic, PresentationCueAction::FadeMusic,
        PresentationCueAction::PlaySfx, PresentationCueAction::StopSfx, PresentationCueAction::SetGain})
  {
    if (token == ToString(action))
      return action;
  }
  return std::nullopt;
}

Core::Status ValidatePresentationLocale(std::string_view locale, const ContentLimits& limits)
{
  if (locale.empty() || locale.size() > limits.maxFamilyLength || !ValidLocaleShape(locale))
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_presentation_locale",
                               "Invalid presentation locale token '" + DiagnosticExcerpt(locale) +
                                 "': expected a lowercase locale token such as 'en' or 'fr-ca'");
  }
  return Core::Status::Ok();
}

Core::Status ValidatePresentationColor(std::string_view color, const ContentLimits& limits)
{
  if (color.size() > limits.maxFamilyLength || !ValidColorShape(color))
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_presentation_color",
                               "Invalid presentation color token '" + DiagnosticExcerpt(color) + "': expected rrggbb");
  }
  return Core::Status::Ok();
}

void NormalizePresentationDefinition(PresentationVisualDefinition& definition)
{
  NormalizeVisual(definition);
}

void NormalizePresentationDefinition(PresentationAnimationDefinition& definition)
{
  NormalizeRequirements(definition.requirements);
}

void NormalizePresentationDefinition(PresentationSceneDefinition& definition)
{
  std::sort(definition.layers.begin(), definition.layers.end(),
            [](const PresentationLayerDefinition& first, const PresentationLayerDefinition& second)
            {
              if (first.order != second.order)
                return first.order < second.order;
              return first.name < second.name;
            });
  NormalizeRequirements(definition.requirements);
}

void NormalizePresentationDefinition(PresentationFontDefinition& definition)
{
  std::sort(definition.glyphRanges.begin(), definition.glyphRanges.end(),
            [](const PresentationGlyphRange& first, const PresentationGlyphRange& second)
            {
              if (first.first != second.first)
                return first.first < second.first;
              return first.last < second.last;
            });
  NormalizeRequirements(definition.requirements);
}

void NormalizePresentationDefinition(PresentationTextDefinition& definition)
{
  std::sort(definition.entries.begin(), definition.entries.end(),
            [](const PresentationTextEntry& first, const PresentationTextEntry& second)
            { return first.locale < second.locale; });
  NormalizeRequirements(definition.requirements);
}

void NormalizePresentationDefinition(PresentationUIDefinition& definition)
{
  std::sort(definition.elements.begin(), definition.elements.end(),
            [](const PresentationUIElementDefinition& first, const PresentationUIElementDefinition& second)
            {
              if (first.order != second.order)
                return first.order < second.order;
              return first.name < second.name;
            });
  NormalizeRequirements(definition.requirements);
}

void NormalizePresentationDefinition(PresentationAudioDefinition& definition)
{
  std::sort(definition.steps.begin(), definition.steps.end(),
            [](const PresentationAudioStep& first, const PresentationAudioStep& second)
            {
              if (first.tick != second.tick)
                return first.tick < second.tick;
              if (first.tone != second.tone)
                return first.tone < second.tone;
              if (first.durationTicks != second.durationTicks)
                return first.durationTicks < second.durationTicks;
              return first.gain < second.gain;
            });
  NormalizeRequirements(definition.requirements);
}

void NormalizePresentationDefinition(PresentationCueDefinition& definition)
{
  std::sort(definition.entries.begin(), definition.entries.end(),
            [](const PresentationCueEntry& first, const PresentationCueEntry& second)
            {
              if (first.tick != second.tick)
                return first.tick < second.tick;
              const std::string_view firstAction = ToString(first.action);
              const std::string_view secondAction = ToString(second.action);
              if (firstAction != secondAction)
                return firstAction < secondAction;
              const std::string firstAudio = first.audio.has_value() ? first.audio->target.Canonical() : std::string();
              const std::string secondAudio =
                second.audio.has_value() ? second.audio->target.Canonical() : std::string();
              if (firstAudio != secondAudio)
                return firstAudio < secondAudio;
              if (first.gain != second.gain)
                return first.gain < second.gain;
              if (first.durationTicks != second.durationTicks)
                return first.durationTicks < second.durationTicks;
              return first.loop < second.loop;
            });
  NormalizeRequirements(definition.requirements);
}

void NormalizePresentationDefinition(PresentationShowDefinition& definition)
{
  std::sort(definition.texts.begin(), definition.texts.end(),
            [](const ContentReference& first, const ContentReference& second) { return first.target < second.target; });
  NormalizeRequirements(definition.requirements);
}

Core::Status ValidatePresentationVisualPayload(const PresentationVisualDefinition& payload, const ContentLimits& limits)
{
  PresentationVisualDefinition normalized = payload;
  NormalizePresentationDefinition(normalized);
  return ValidateVisual(normalized, limits);
}

Core::Status ValidatePresentationAnimationPayload(const PresentationAnimationDefinition& payload,
                                                  const ContentLimits& limits)
{
  return ValidateAnimation(payload, limits);
}

Core::Status ValidatePresentationScenePayload(const PresentationSceneDefinition& payload, const ContentLimits& limits)
{
  return ValidateScene(payload, limits);
}

Core::Status ValidatePresentationFontPayload(const PresentationFontDefinition& payload, const ContentLimits& limits)
{
  return ValidateFont(payload, limits);
}

Core::Status ValidatePresentationTextPayload(const PresentationTextDefinition& payload, const ContentLimits& limits)
{
  return ValidateText(payload, limits);
}

Core::Status ValidatePresentationUIPayload(const PresentationUIDefinition& payload, const ContentLimits& limits)
{
  return ValidateUI(payload, limits);
}

Core::Status ValidatePresentationAudioPayload(const PresentationAudioDefinition& payload, const ContentLimits& limits)
{
  return ValidateAudio(payload, limits);
}

Core::Status ValidatePresentationCuePayload(const PresentationCueDefinition& payload, const ContentLimits& limits)
{
  return ValidateCue(payload, limits);
}

Core::Status ValidatePresentationShowPayload(const PresentationShowDefinition& payload, const ContentLimits& limits)
{
  return ValidateShow(payload, limits);
}

Core::Status ValidateNewPresentationDefinition(const PresentationVisualDefinition& definition,
                                               const ContentLimits& limits)
{
  const Core::Status identityStatus = CheckDefinitionFamily(definition.id, PresentationVisualFamily);
  if (!identityStatus)
    return identityStatus;
  return ValidateVisual(definition, limits);
}

Core::Status ValidateNewPresentationDefinition(const PresentationAnimationDefinition& definition,
                                               const ContentLimits& limits)
{
  const Core::Status identityStatus = CheckDefinitionFamily(definition.id, PresentationAnimationFamily);
  if (!identityStatus)
    return identityStatus;
  return ValidateAnimation(definition, limits);
}

Core::Status ValidateNewPresentationDefinition(const PresentationSceneDefinition& definition,
                                               const ContentLimits& limits)
{
  const Core::Status identityStatus = CheckDefinitionFamily(definition.id, PresentationSceneFamily);
  if (!identityStatus)
    return identityStatus;
  return ValidateScene(definition, limits);
}

Core::Status ValidateNewPresentationDefinition(const PresentationFontDefinition& definition,
                                               const ContentLimits& limits)
{
  const Core::Status identityStatus = CheckDefinitionFamily(definition.id, PresentationFontFamily);
  if (!identityStatus)
    return identityStatus;
  return ValidateFont(definition, limits);
}

Core::Status ValidateNewPresentationDefinition(const PresentationTextDefinition& definition,
                                               const ContentLimits& limits)
{
  const Core::Status identityStatus = CheckDefinitionFamily(definition.id, PresentationTextFamily);
  if (!identityStatus)
    return identityStatus;
  return ValidateText(definition, limits);
}

Core::Status ValidateNewPresentationDefinition(const PresentationUIDefinition& definition, const ContentLimits& limits)
{
  const Core::Status identityStatus = CheckDefinitionFamily(definition.id, PresentationUIFamily);
  if (!identityStatus)
    return identityStatus;
  return ValidateUI(definition, limits);
}

Core::Status ValidateNewPresentationDefinition(const PresentationAudioDefinition& definition,
                                               const ContentLimits& limits)
{
  const Core::Status identityStatus = CheckDefinitionFamily(definition.id, PresentationAudioFamily);
  if (!identityStatus)
    return identityStatus;
  return ValidateAudio(definition, limits);
}

Core::Status ValidateNewPresentationDefinition(const PresentationCueDefinition& definition, const ContentLimits& limits)
{
  const Core::Status identityStatus = CheckDefinitionFamily(definition.id, PresentationCueFamily);
  if (!identityStatus)
    return identityStatus;
  return ValidateCue(definition, limits);
}

Core::Status ValidateNewPresentationDefinition(const PresentationShowDefinition& definition,
                                               const ContentLimits& limits)
{
  const Core::Status identityStatus = CheckDefinitionFamily(definition.id, PresentationShowFamily);
  if (!identityStatus)
    return identityStatus;
  return ValidateShow(definition, limits);
}

} // namespace CT::Content
