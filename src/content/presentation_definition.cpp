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

namespace ct::content
{

namespace
{

core::Status presentation_error(std::string message)
{
  return core::Status::error(core::ErrorCategory::validation, "content.invalid_presentation_definition",
                             std::move(message));
}

core::Status limit_error(std::string_view what, std::size_t count, std::size_t limit)
{
  return core::Status::error(core::ErrorCategory::resource_exhausted, "content.limit_exceeded",
                             "Presentation content exceeds " + std::string(what) + ": " + std::to_string(count) +
                               " declared, limit " + std::to_string(limit));
}

core::Status check_identity_family(const ContentId& id, std::string_view expected_family)
{
  if (!id.valid())
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_identity",
                               "Content definition has an invalid identity");
  if (id.family().value() != expected_family)
  {
    return core::Status::error(core::ErrorCategory::validation, "content.definition_family_mismatch",
                               "Definition '" + id.canonical() + "' must use family '" + std::string(expected_family) +
                                 "'");
  }
  return core::Status::ok();
}

bool valid_local_token(std::string_view text, const ContentLimits& limits) noexcept
{
  return detail::valid_lower_token(text, false) && text.size() <= limits.max_local_name_length;
}

bool valid_dotted(std::string_view text, const ContentLimits& limits) noexcept
{
  return detail::valid_dotted_tokens(text) && text.size() <= limits.max_family_length * 2u;
}

bool valid_locale_shape(std::string_view locale) noexcept
{
  if (locale.empty() || !core::is_ascii_lower(locale.front()))
    return false;
  if (!(core::is_ascii_lower(locale.back()) || core::is_ascii_digit(locale.back())))
    return false;
  for (const char character : locale)
    if (!(core::is_ascii_lower(character) || core::is_ascii_digit(character) || character == '-' || character == '_'))
      return false;
  return true;
}

bool valid_color_shape(std::string_view color) noexcept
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

core::Status validate_capability_requirement(const PresentationCapabilityRequirement& requirement,
                                             const ContentLimits& limits)
{
  if (!valid_dotted(requirement.capability, limits))
    return presentation_error("Presentation capability token is not a valid dotted lowercase token");
  if (requirement.min_version == 0u)
    return presentation_error("Presentation capability requirement version must be positive");
  if (!requirement.fallback_capability.empty())
  {
    if (!valid_dotted(requirement.fallback_capability, limits))
      return presentation_error("Presentation fallback capability token is not a valid dotted lowercase token");
    if (requirement.fallback_version == 0u)
      return presentation_error("Presentation fallback capability version must be positive");
    if (requirement.fallback_capability == requirement.capability)
      return presentation_error("Presentation fallback capability must differ from the required capability");
  }
  return core::Status::ok();
}

core::Status validate_requirements(const std::vector<PresentationCapabilityRequirement>& requirements,
                                   const ContentLimits& limits)
{
  if (requirements.size() > limits.max_presentation_requirements)
    return limit_error("presentation capability requirements", requirements.size(),
                       limits.max_presentation_requirements);
  for (const PresentationCapabilityRequirement& requirement : requirements)
  {
    core::Status status = validate_capability_requirement(requirement, limits);
    if (!status)
      return status;
  }
  return core::Status::ok();
}

bool requirement_less(const PresentationCapabilityRequirement& first,
                      const PresentationCapabilityRequirement& second) noexcept
{
  if (first.capability != second.capability)
    return first.capability < second.capability;
  if (first.min_version != second.min_version)
    return first.min_version < second.min_version;
  if (first.fallback_capability != second.fallback_capability)
    return first.fallback_capability < second.fallback_capability;
  return first.fallback_version < second.fallback_version;
}

void normalize_requirements(std::vector<PresentationCapabilityRequirement>& requirements)
{
  std::sort(requirements.begin(), requirements.end(), requirement_less);
}

core::Status check_reference(const ContentReference& reference, std::string_view expected_family,
                             std::string_view field_name, const ContentLimits& limits)
{
  if (!detail::reference_shape_valid(reference, limits) || reference.expected_family.value() != expected_family ||
      reference.target.family().value() != expected_family)
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_reference",
                               "Field '" + std::string(field_name) + "' must reference family '" +
                                 std::string(expected_family) + "'");
  }
  return core::Status::ok();
}

core::Status validate_bounded_text(std::string_view text, std::string_view what, const ContentLimits& limits,
                                   bool allow_empty)
{
  if (!allow_empty && text.empty())
    return presentation_error(std::string(what) + " must not be empty");
  if (text.size() > limits.max_presentation_text_length)
    return limit_error(what, text.size(), limits.max_presentation_text_length);
  if (detail::has_ascii_control(text))
    return presentation_error(std::string(what) + " must not contain ASCII control bytes");
  return core::Status::ok();
}

void normalize_visual(PresentationVisualDefinition& definition)
{
  normalize_requirements(definition.requirements);
  for (std::string& color : definition.palette)
    std::transform(
      color.begin(), color.end(), color.begin(), [](char character)
      { return character >= 'A' && character <= 'F' ? static_cast<char>(character - 'A' + 'a') : character; });
}

core::Status validate_visual(const PresentationVisualDefinition& definition, const ContentLimits& limits)
{
  core::Status status = validate_content_label(definition.label, limits);
  if (!status)
    return status;
  status = validate_content_description(definition.description, limits);
  if (!status)
    return status;
  if (definition.width <= 0 || definition.height <= 0)
    return presentation_error("Presentation visual dimensions must be positive");
  if (definition.palette.size() > limits.max_presentation_palette)
    return limit_error("presentation palette entries", definition.palette.size(), limits.max_presentation_palette);
  if (definition.color_mode == PresentationColorMode::indexed && definition.palette.empty())
    return presentation_error("Indexed presentation visual requires at least one palette entry");
  if (definition.color_mode == PresentationColorMode::true_color && !definition.palette.empty())
    return presentation_error("True-color presentation visual must not declare palette entries");
  for (const std::string& color : definition.palette)
    if (!valid_color_shape(color))
      return presentation_error("Presentation palette entry must be a lowercase rrggbb color token");
  return validate_requirements(definition.requirements, limits);
}

core::Status validate_animation(const PresentationAnimationDefinition& definition, const ContentLimits& limits)
{
  core::Status status = validate_content_label(definition.label, limits);
  if (!status)
    return status;
  status = validate_content_description(definition.description, limits);
  if (!status)
    return status;
  if (definition.frames.empty())
    return presentation_error("Presentation animation requires at least one frame");
  if (definition.frames.size() > limits.max_presentation_animation_frames)
    return limit_error("presentation animation frames", definition.frames.size(),
                       limits.max_presentation_animation_frames);
  for (const PresentationAnimationFrame& frame : definition.frames)
  {
    status = check_reference(frame.visual, kPresentationVisualFamily, "visual", limits);
    if (!status)
      return status;
    if (frame.hold_ticks <= 0)
      return presentation_error("Presentation animation frame hold_ticks must be positive");
  }
  for (std::size_t index = 1; index < definition.frames.size(); ++index)
    if (definition.frames[index - 1] == definition.frames[index])
      return presentation_error("Presentation animation must not declare consecutive identical frames");
  return validate_requirements(definition.requirements, limits);
}

core::Status validate_scene(const PresentationSceneDefinition& definition, const ContentLimits& limits)
{
  core::Status status = validate_content_label(definition.label, limits);
  if (!status)
    return status;
  status = validate_content_description(definition.description, limits);
  if (!status)
    return status;
  if (definition.layers.empty())
    return presentation_error("Presentation scene requires at least one layer");
  if (definition.layers.size() > limits.max_presentation_scene_layers)
    return limit_error("presentation scene layers", definition.layers.size(), limits.max_presentation_scene_layers);
  std::set<std::string> layer_names;
  for (const PresentationLayerDefinition& layer : definition.layers)
  {
    if (!valid_local_token(layer.name, limits))
      return presentation_error("Presentation layer name is not a valid local token");
    if (!layer_names.insert(layer.name).second)
      return presentation_error("Presentation layer '" + layer.name + "' is declared more than once");
    if (layer.visual.has_value() == layer.animation.has_value())
      return presentation_error("Presentation layer '" + layer.name +
                                "' must reference exactly one visual or animation");
    if (layer.visual.has_value())
    {
      status = check_reference(*layer.visual, kPresentationVisualFamily, "visual", limits);
      if (!status)
        return status;
    }
    if (layer.animation.has_value())
    {
      status = check_reference(*layer.animation, kPresentationAnimationFamily, "animation", limits);
      if (!status)
        return status;
    }
    if (layer.opacity < 0 || layer.opacity > 255)
      return presentation_error("Presentation layer opacity must be within 0..255");
    if (layer.parallax < 0 || layer.parallax > 1000)
      return presentation_error("Presentation layer parallax must be within 0..1000 percent");
    if (layer.has_clip && (layer.clip_width <= 0 || layer.clip_height <= 0))
      return presentation_error("Presentation layer clip rectangle must have positive width and height");
  }
  if (definition.camera.zoom <= 0)
    return presentation_error("Presentation camera zoom must be positive");
  if (definition.camera.viewport_width <= 0 || definition.camera.viewport_height <= 0)
    return presentation_error("Presentation viewport dimensions must be positive");
  if (definition.transition.ticks < 0)
    return presentation_error("Presentation transition ticks must be non-negative");
  if (!valid_color_shape(definition.backdrop_color))
    return presentation_error("Presentation scene backdrop color must be a lowercase rrggbb token");
  return validate_requirements(definition.requirements, limits);
}

core::Status validate_font(const PresentationFontDefinition& definition, const ContentLimits& limits)
{
  core::Status status = validate_content_label(definition.label, limits);
  if (!status)
    return status;
  status = validate_content_description(definition.description, limits);
  if (!status)
    return status;
  if (!valid_local_token(definition.family, limits))
    return presentation_error("Presentation font family is not a valid local token");
  if (!valid_local_token(definition.style, limits))
    return presentation_error("Presentation font style is not a valid local token");
  if (definition.ascent < 0 || definition.descent < 0)
    return presentation_error("Presentation font metrics must be non-negative");
  if (definition.glyph_ranges.size() > limits.max_presentation_glyph_ranges)
    return limit_error("presentation glyph ranges", definition.glyph_ranges.size(),
                       limits.max_presentation_glyph_ranges);
  for (const PresentationGlyphRange& range : definition.glyph_ranges)
    if (range.first > range.last || range.last > 0x10FFFFu)
      return presentation_error("Presentation glyph range must be ordered within Unicode code point bounds");
  if (definition.fallback.has_value())
  {
    status = check_reference(*definition.fallback, kPresentationFontFamily, "fallback", limits);
    if (!status)
      return status;
    if (definition.fallback->target == definition.id)
      return presentation_error("Presentation font fallback must not reference itself");
  }
  return validate_requirements(definition.requirements, limits);
}

core::Status validate_text(const PresentationTextDefinition& definition, const ContentLimits& limits)
{
  core::Status status = validate_content_label(definition.label, limits);
  if (!status)
    return status;
  status = validate_content_description(definition.description, limits);
  if (!status)
    return status;
  if (!valid_local_token(definition.key, limits))
    return presentation_error("Presentation text key is not a valid local token");
  status = validate_presentation_locale(definition.default_locale, limits);
  if (!status)
    return status;
  if (!definition.fallback_locale.empty())
  {
    status = validate_presentation_locale(definition.fallback_locale, limits);
    if (!status)
      return status;
  }
  status = validate_bounded_text(definition.default_text, "presentation default text", limits, false);
  if (!status)
    return status;
  if (definition.entries.size() > limits.max_presentation_text_entries)
    return limit_error("presentation localized entries", definition.entries.size(),
                       limits.max_presentation_text_entries);
  std::set<std::string> locales;
  for (const PresentationTextEntry& entry : definition.entries)
  {
    status = validate_presentation_locale(entry.locale, limits);
    if (!status)
      return status;
    if (entry.locale == definition.default_locale)
      return presentation_error("Presentation text must not duplicate its default locale in localized entries");
    if (!locales.insert(entry.locale).second)
      return presentation_error("Presentation text locale '" + entry.locale + "' is declared more than once");
    status = validate_bounded_text(entry.text, "presentation localized text", limits, false);
    if (!status)
      return status;
  }
  if (definition.font.has_value())
  {
    status = check_reference(*definition.font, kPresentationFontFamily, "font", limits);
    if (!status)
      return status;
  }
  if (definition.alignment != "left" && definition.alignment != "center" && definition.alignment != "right")
    return presentation_error("Presentation text alignment must be left, center or right");
  if (definition.max_width <= 0 || definition.max_lines <= 0)
    return presentation_error("Presentation text layout limits must be positive");
  return validate_requirements(definition.requirements, limits);
}

core::Status validate_ui(const PresentationUiDefinition& definition, const ContentLimits& limits)
{
  core::Status status = validate_content_label(definition.label, limits);
  if (!status)
    return status;
  status = validate_content_description(definition.description, limits);
  if (!status)
    return status;
  if (definition.elements.empty())
    return presentation_error("Presentation UI requires at least one element");
  if (definition.elements.size() > limits.max_presentation_ui_elements)
    return limit_error("presentation UI elements", definition.elements.size(), limits.max_presentation_ui_elements);
  std::set<std::string> names;
  bool initial_focus_found = definition.initial_focus.empty();
  for (const PresentationUiElementDefinition& element : definition.elements)
  {
    if (!valid_local_token(element.name, limits))
      return presentation_error("Presentation UI element name is not a valid local token");
    if (!names.insert(element.name).second)
      return presentation_error("Presentation UI element '" + element.name + "' is declared more than once");
    if (!valid_local_token(element.kind, limits))
      return presentation_error("Presentation UI element kind is not a valid local token");
    if (element.width <= 0 || element.height <= 0)
      return presentation_error("Presentation UI element dimensions must be positive");
    if (!element.action.empty() && !valid_local_token(element.action, limits))
      return presentation_error("Presentation UI element action is not a valid local token");
    if (element.text.has_value())
    {
      status = check_reference(*element.text, kPresentationTextFamily, "text", limits);
      if (!status)
        return status;
    }
    if (element.visual.has_value())
    {
      status = check_reference(*element.visual, kPresentationVisualFamily, "visual", limits);
      if (!status)
        return status;
    }
    if (!definition.initial_focus.empty() && element.name == definition.initial_focus)
    {
      if (!element.focusable)
        return presentation_error("Presentation UI initial focus must name a focusable element");
      initial_focus_found = true;
    }
  }
  if (!initial_focus_found)
    return presentation_error("Presentation UI initial focus '" + definition.initial_focus +
                              "' does not name a declared element");
  return validate_requirements(definition.requirements, limits);
}

core::Status validate_audio(const PresentationAudioDefinition& definition, const ContentLimits& limits)
{
  core::Status status = validate_content_label(definition.label, limits);
  if (!status)
    return status;
  status = validate_content_description(definition.description, limits);
  if (!status)
    return status;
  if (definition.tempo <= 0)
    return presentation_error("Presentation audio tempo must be positive");
  if (definition.steps.size() > limits.max_presentation_audio_steps)
    return limit_error("presentation audio steps", definition.steps.size(), limits.max_presentation_audio_steps);
  if (definition.representation == PresentationAudioRepresentation::sequence)
  {
    if (definition.steps.empty())
      return presentation_error("Sequence presentation audio requires at least one step");
    if (definition.sample_frames != 0)
      return presentation_error("Sequence presentation audio must not declare sample_frames");
    for (const PresentationAudioStep& step : definition.steps)
    {
      if (step.tick < 0)
        return presentation_error("Presentation audio step tick must be non-negative");
      if (step.tone < 0 || step.tone > 127)
        return presentation_error("Presentation audio tone must be within 0..127");
      if (step.duration_ticks <= 0)
        return presentation_error("Presentation audio step duration must be positive");
      if (step.gain < 0 || step.gain > 255)
        return presentation_error("Presentation audio step gain must be within 0..255");
    }
    if (definition.loop_start < 0 || definition.loop_end < definition.loop_start ||
        definition.loop_end > static_cast<std::int32_t>(definition.steps.size()))
      return presentation_error("Presentation audio loop region is outside the sequence step range");
    if (definition.loop && definition.loop_end <= definition.loop_start)
      return presentation_error("Looping presentation audio requires a non-empty loop region");
  }
  else
  {
    if (!definition.steps.empty())
      return presentation_error("Sample presentation audio must not declare sequence steps");
    if (definition.sample_frames <= 0)
      return presentation_error("Sample presentation audio requires positive sample_frames");
    if (definition.loop || definition.loop_start != 0 || definition.loop_end != 0)
      return presentation_error("Sample presentation audio must not declare sequence loop region fields");
  }
  return validate_requirements(definition.requirements, limits);
}

core::Status validate_cue(const PresentationCueDefinition& definition, const ContentLimits& limits)
{
  core::Status status = validate_content_label(definition.label, limits);
  if (!status)
    return status;
  status = validate_content_description(definition.description, limits);
  if (!status)
    return status;
  if (definition.entries.empty())
    return presentation_error("Presentation cue timeline requires at least one entry");
  if (definition.entries.size() > limits.max_presentation_cue_entries)
    return limit_error("presentation cue entries", definition.entries.size(), limits.max_presentation_cue_entries);
  for (const PresentationCueEntry& entry : definition.entries)
  {
    if (entry.tick < 0)
      return presentation_error("Presentation cue tick must be non-negative");
    if (entry.gain < 0 || entry.gain > 255)
      return presentation_error("Presentation cue gain must be within 0..255");
    if (entry.duration_ticks < 0)
      return presentation_error("Presentation cue duration must be non-negative");
    if (entry.audio.has_value())
    {
      status = check_reference(*entry.audio, kPresentationAudioFamily, "audio", limits);
      if (!status)
        return status;
    }
    const bool requires_audio =
      entry.action == PresentationCueAction::play_music || entry.action == PresentationCueAction::play_sfx;
    if (requires_audio && !entry.audio.has_value())
      return presentation_error("Presentation cue play action requires an audio reference");
    if (!requires_audio && entry.audio.has_value())
      return presentation_error("Presentation cue action does not accept an audio reference");
    if (entry.loop && entry.action != PresentationCueAction::play_music)
      return presentation_error("Presentation cue loop is only valid for music play actions");
    if (entry.action == PresentationCueAction::fade_music && entry.duration_ticks == 0)
      return presentation_error("Presentation cue fade action requires positive duration");
  }
  return validate_requirements(definition.requirements, limits);
}

core::Status validate_show(const PresentationShowDefinition& definition, const ContentLimits& limits)
{
  core::Status status = validate_content_label(definition.label, limits);
  if (!status)
    return status;
  status = validate_content_description(definition.description, limits);
  if (!status)
    return status;
  status = check_reference(definition.scene, kPresentationSceneFamily, "scene", limits);
  if (!status)
    return status;
  status = check_reference(definition.ui, kPresentationUiFamily, "ui", limits);
  if (!status)
    return status;
  status = check_reference(definition.cue, kPresentationCueFamily, "cue", limits);
  if (!status)
    return status;
  if (definition.texts.size() > limits.max_presentation_show_texts)
    return limit_error("presentation show text references", definition.texts.size(),
                       limits.max_presentation_show_texts);
  for (const ContentReference& text : definition.texts)
  {
    status = check_reference(text, kPresentationTextFamily, "text", limits);
    if (!status)
      return status;
  }
  if (definition.font.has_value())
  {
    status = check_reference(*definition.font, kPresentationFontFamily, "font", limits);
    if (!status)
      return status;
  }
  status = validate_presentation_locale(definition.default_locale, limits);
  if (!status)
    return status;
  status = validate_presentation_locale(definition.fallback_locale, limits);
  if (!status)
    return status;
  return validate_requirements(definition.requirements, limits);
}

} // namespace

const char* to_string(PresentationVisualKind kind) noexcept
{
  switch (kind)
  {
    case PresentationVisualKind::sprite:
      return "sprite";
    case PresentationVisualKind::layer:
      return "layer";
    case PresentationVisualKind::backdrop:
      return "backdrop";
    case PresentationVisualKind::effect_source:
      return "effect_source";
  }
  return "sprite";
}

std::optional<PresentationVisualKind> presentation_visual_kind_from_token(std::string_view token) noexcept
{
  if (token == "sprite")
    return PresentationVisualKind::sprite;
  if (token == "layer")
    return PresentationVisualKind::layer;
  if (token == "backdrop")
    return PresentationVisualKind::backdrop;
  if (token == "effect_source")
    return PresentationVisualKind::effect_source;
  return std::nullopt;
}

const char* to_string(PresentationColorMode mode) noexcept
{
  switch (mode)
  {
    case PresentationColorMode::indexed:
      return "indexed";
    case PresentationColorMode::true_color:
      return "true_color";
  }
  return "indexed";
}

std::optional<PresentationColorMode> presentation_color_mode_from_token(std::string_view token) noexcept
{
  if (token == "indexed")
    return PresentationColorMode::indexed;
  if (token == "true_color")
    return PresentationColorMode::true_color;
  return std::nullopt;
}

const char* to_string(PresentationEffectKind kind) noexcept
{
  switch (kind)
  {
    case PresentationEffectKind::none:
      return "none";
    case PresentationEffectKind::palette_cycle:
      return "palette_cycle";
    case PresentationEffectKind::scroll:
      return "scroll";
    case PresentationEffectKind::blend_add:
      return "blend_add";
    case PresentationEffectKind::mask:
      return "mask";
    case PresentationEffectKind::particles:
      return "particles";
    case PresentationEffectKind::dynamic_lighting:
      return "dynamic_lighting";
    case PresentationEffectKind::programmable:
      return "programmable";
  }
  return "none";
}

std::optional<PresentationEffectKind> presentation_effect_kind_from_token(std::string_view token) noexcept
{
  for (const PresentationEffectKind kind :
       {PresentationEffectKind::none, PresentationEffectKind::palette_cycle, PresentationEffectKind::scroll,
        PresentationEffectKind::blend_add, PresentationEffectKind::mask, PresentationEffectKind::particles,
        PresentationEffectKind::dynamic_lighting, PresentationEffectKind::programmable})
  {
    if (token == to_string(kind))
      return kind;
  }
  return std::nullopt;
}

const char* to_string(PresentationBlendMode mode) noexcept
{
  switch (mode)
  {
    case PresentationBlendMode::alpha:
      return "alpha";
    case PresentationBlendMode::add:
      return "add";
    case PresentationBlendMode::multiply:
      return "multiply";
  }
  return "alpha";
}

std::optional<PresentationBlendMode> presentation_blend_mode_from_token(std::string_view token) noexcept
{
  if (token == "alpha")
    return PresentationBlendMode::alpha;
  if (token == "add")
    return PresentationBlendMode::add;
  if (token == "multiply")
    return PresentationBlendMode::multiply;
  return std::nullopt;
}

const char* to_string(PresentationTransitionKind kind) noexcept
{
  switch (kind)
  {
    case PresentationTransitionKind::cut:
      return "cut";
    case PresentationTransitionKind::fade:
      return "fade";
    case PresentationTransitionKind::slide:
      return "slide";
    case PresentationTransitionKind::wipe:
      return "wipe";
    case PresentationTransitionKind::dissolve:
      return "dissolve";
  }
  return "cut";
}

std::optional<PresentationTransitionKind> presentation_transition_kind_from_token(std::string_view token) noexcept
{
  if (token == "cut")
    return PresentationTransitionKind::cut;
  if (token == "fade")
    return PresentationTransitionKind::fade;
  if (token == "slide")
    return PresentationTransitionKind::slide;
  if (token == "wipe")
    return PresentationTransitionKind::wipe;
  if (token == "dissolve")
    return PresentationTransitionKind::dissolve;
  return std::nullopt;
}

const char* to_string(TextExecutionFamily family) noexcept
{
  switch (family)
  {
    case TextExecutionFamily::menu:
      return "menu";
    case TextExecutionFamily::dialogue:
      return "dialogue";
    case TextExecutionFamily::help:
      return "help";
  }
  return "dialogue";
}

std::optional<TextExecutionFamily> text_execution_family_from_token(std::string_view token) noexcept
{
  if (token == "menu")
    return TextExecutionFamily::menu;
  if (token == "dialogue")
    return TextExecutionFamily::dialogue;
  if (token == "help")
    return TextExecutionFamily::help;
  return std::nullopt;
}

const char* to_string(PresentationAudioKind kind) noexcept
{
  switch (kind)
  {
    case PresentationAudioKind::music:
      return "music";
    case PresentationAudioKind::sound_effect:
      return "sound_effect";
  }
  return "music";
}

std::optional<PresentationAudioKind> presentation_audio_kind_from_token(std::string_view token) noexcept
{
  if (token == "music")
    return PresentationAudioKind::music;
  if (token == "sound_effect")
    return PresentationAudioKind::sound_effect;
  return std::nullopt;
}

const char* to_string(PresentationAudioRepresentation representation) noexcept
{
  switch (representation)
  {
    case PresentationAudioRepresentation::sequence:
      return "sequence";
    case PresentationAudioRepresentation::sample:
      return "sample";
  }
  return "sequence";
}

std::optional<PresentationAudioRepresentation>
presentation_audio_representation_from_token(std::string_view token) noexcept
{
  if (token == "sequence")
    return PresentationAudioRepresentation::sequence;
  if (token == "sample")
    return PresentationAudioRepresentation::sample;
  return std::nullopt;
}

const char* to_string(PresentationCueAction action) noexcept
{
  switch (action)
  {
    case PresentationCueAction::play_music:
      return "play_music";
    case PresentationCueAction::stop_music:
      return "stop_music";
    case PresentationCueAction::fade_music:
      return "fade_music";
    case PresentationCueAction::play_sfx:
      return "play_sfx";
    case PresentationCueAction::stop_sfx:
      return "stop_sfx";
    case PresentationCueAction::set_gain:
      return "set_gain";
  }
  return "play_music";
}

std::optional<PresentationCueAction> presentation_cue_action_from_token(std::string_view token) noexcept
{
  for (const PresentationCueAction action :
       {PresentationCueAction::play_music, PresentationCueAction::stop_music, PresentationCueAction::fade_music,
        PresentationCueAction::play_sfx, PresentationCueAction::stop_sfx, PresentationCueAction::set_gain})
  {
    if (token == to_string(action))
      return action;
  }
  return std::nullopt;
}

core::Status validate_presentation_locale(std::string_view locale, const ContentLimits& limits)
{
  if (locale.empty() || locale.size() > limits.max_family_length || !valid_locale_shape(locale))
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_presentation_locale",
                               "Invalid presentation locale token '" + detail::diagnostic_excerpt(locale) +
                                 "': expected a lowercase locale token such as 'en' or 'fr-ca'");
  }
  return core::Status::ok();
}

core::Status validate_presentation_color(std::string_view color, const ContentLimits& limits)
{
  if (color.size() > limits.max_family_length || !valid_color_shape(color))
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_presentation_color",
                               "Invalid presentation color token '" + detail::diagnostic_excerpt(color) +
                                 "': expected rrggbb");
  }
  return core::Status::ok();
}

void normalize_presentation_definition(PresentationVisualDefinition& definition)
{
  normalize_visual(definition);
}

void normalize_presentation_definition(PresentationAnimationDefinition& definition)
{
  normalize_requirements(definition.requirements);
}

void normalize_presentation_definition(PresentationSceneDefinition& definition)
{
  std::sort(definition.layers.begin(), definition.layers.end(),
            [](const PresentationLayerDefinition& first, const PresentationLayerDefinition& second)
            {
              if (first.order != second.order)
                return first.order < second.order;
              return first.name < second.name;
            });
  normalize_requirements(definition.requirements);
}

void normalize_presentation_definition(PresentationFontDefinition& definition)
{
  std::sort(definition.glyph_ranges.begin(), definition.glyph_ranges.end(),
            [](const PresentationGlyphRange& first, const PresentationGlyphRange& second)
            {
              if (first.first != second.first)
                return first.first < second.first;
              return first.last < second.last;
            });
  normalize_requirements(definition.requirements);
}

void normalize_presentation_definition(PresentationTextDefinition& definition)
{
  std::sort(definition.entries.begin(), definition.entries.end(),
            [](const PresentationTextEntry& first, const PresentationTextEntry& second)
            { return first.locale < second.locale; });
  normalize_requirements(definition.requirements);
}

void normalize_presentation_definition(PresentationUiDefinition& definition)
{
  std::sort(definition.elements.begin(), definition.elements.end(),
            [](const PresentationUiElementDefinition& first, const PresentationUiElementDefinition& second)
            {
              if (first.order != second.order)
                return first.order < second.order;
              return first.name < second.name;
            });
  normalize_requirements(definition.requirements);
}

void normalize_presentation_definition(PresentationAudioDefinition& definition)
{
  std::sort(definition.steps.begin(), definition.steps.end(),
            [](const PresentationAudioStep& first, const PresentationAudioStep& second)
            {
              if (first.tick != second.tick)
                return first.tick < second.tick;
              if (first.tone != second.tone)
                return first.tone < second.tone;
              if (first.duration_ticks != second.duration_ticks)
                return first.duration_ticks < second.duration_ticks;
              return first.gain < second.gain;
            });
  normalize_requirements(definition.requirements);
}

void normalize_presentation_definition(PresentationCueDefinition& definition)
{
  std::sort(definition.entries.begin(), definition.entries.end(),
            [](const PresentationCueEntry& first, const PresentationCueEntry& second)
            {
              if (first.tick != second.tick)
                return first.tick < second.tick;
              const std::string_view first_action = to_string(first.action);
              const std::string_view second_action = to_string(second.action);
              if (first_action != second_action)
                return first_action < second_action;
              const std::string first_audio = first.audio.has_value() ? first.audio->target.canonical() : std::string();
              const std::string second_audio =
                second.audio.has_value() ? second.audio->target.canonical() : std::string();
              if (first_audio != second_audio)
                return first_audio < second_audio;
              if (first.gain != second.gain)
                return first.gain < second.gain;
              if (first.duration_ticks != second.duration_ticks)
                return first.duration_ticks < second.duration_ticks;
              return first.loop < second.loop;
            });
  normalize_requirements(definition.requirements);
}

void normalize_presentation_definition(PresentationShowDefinition& definition)
{
  std::sort(definition.texts.begin(), definition.texts.end(),
            [](const ContentReference& first, const ContentReference& second) { return first.target < second.target; });
  normalize_requirements(definition.requirements);
}

core::Status validate_presentation_visual_payload(const PresentationVisualDefinition& payload,
                                                  const ContentLimits& limits)
{
  PresentationVisualDefinition normalized = payload;
  normalize_presentation_definition(normalized);
  return validate_visual(normalized, limits);
}

core::Status validate_presentation_animation_payload(const PresentationAnimationDefinition& payload,
                                                     const ContentLimits& limits)
{
  return validate_animation(payload, limits);
}

core::Status validate_presentation_scene_payload(const PresentationSceneDefinition& payload,
                                                 const ContentLimits& limits)
{
  return validate_scene(payload, limits);
}

core::Status validate_presentation_font_payload(const PresentationFontDefinition& payload, const ContentLimits& limits)
{
  return validate_font(payload, limits);
}

core::Status validate_presentation_text_payload(const PresentationTextDefinition& payload, const ContentLimits& limits)
{
  return validate_text(payload, limits);
}

core::Status validate_presentation_ui_payload(const PresentationUiDefinition& payload, const ContentLimits& limits)
{
  return validate_ui(payload, limits);
}

core::Status validate_presentation_audio_payload(const PresentationAudioDefinition& payload,
                                                 const ContentLimits& limits)
{
  return validate_audio(payload, limits);
}

core::Status validate_presentation_cue_payload(const PresentationCueDefinition& payload, const ContentLimits& limits)
{
  return validate_cue(payload, limits);
}

core::Status validate_presentation_show_payload(const PresentationShowDefinition& payload, const ContentLimits& limits)
{
  return validate_show(payload, limits);
}

core::Status validate_new_presentation_definition(const PresentationVisualDefinition& definition,
                                                  const ContentLimits& limits)
{
  const core::Status identity_status = check_identity_family(definition.id, kPresentationVisualFamily);
  if (!identity_status)
    return identity_status;
  return validate_visual(definition, limits);
}

core::Status validate_new_presentation_definition(const PresentationAnimationDefinition& definition,
                                                  const ContentLimits& limits)
{
  const core::Status identity_status = check_identity_family(definition.id, kPresentationAnimationFamily);
  if (!identity_status)
    return identity_status;
  return validate_animation(definition, limits);
}

core::Status validate_new_presentation_definition(const PresentationSceneDefinition& definition,
                                                  const ContentLimits& limits)
{
  const core::Status identity_status = check_identity_family(definition.id, kPresentationSceneFamily);
  if (!identity_status)
    return identity_status;
  return validate_scene(definition, limits);
}

core::Status validate_new_presentation_definition(const PresentationFontDefinition& definition,
                                                  const ContentLimits& limits)
{
  const core::Status identity_status = check_identity_family(definition.id, kPresentationFontFamily);
  if (!identity_status)
    return identity_status;
  return validate_font(definition, limits);
}

core::Status validate_new_presentation_definition(const PresentationTextDefinition& definition,
                                                  const ContentLimits& limits)
{
  const core::Status identity_status = check_identity_family(definition.id, kPresentationTextFamily);
  if (!identity_status)
    return identity_status;
  return validate_text(definition, limits);
}

core::Status validate_new_presentation_definition(const PresentationUiDefinition& definition,
                                                  const ContentLimits& limits)
{
  const core::Status identity_status = check_identity_family(definition.id, kPresentationUiFamily);
  if (!identity_status)
    return identity_status;
  return validate_ui(definition, limits);
}

core::Status validate_new_presentation_definition(const PresentationAudioDefinition& definition,
                                                  const ContentLimits& limits)
{
  const core::Status identity_status = check_identity_family(definition.id, kPresentationAudioFamily);
  if (!identity_status)
    return identity_status;
  return validate_audio(definition, limits);
}

core::Status validate_new_presentation_definition(const PresentationCueDefinition& definition,
                                                  const ContentLimits& limits)
{
  const core::Status identity_status = check_identity_family(definition.id, kPresentationCueFamily);
  if (!identity_status)
    return identity_status;
  return validate_cue(definition, limits);
}

core::Status validate_new_presentation_definition(const PresentationShowDefinition& definition,
                                                  const ContentLimits& limits)
{
  const core::Status identity_status = check_identity_family(definition.id, kPresentationShowFamily);
  if (!identity_status)
    return identity_status;
  return validate_show(definition, limits);
}

} // namespace ct::content
