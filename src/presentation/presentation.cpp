#include <ct/core/hash.hpp>
#include <ct/presentation/presentation.hpp>

#include <algorithm>
#include <limits>
#include <set>
#include <tuple>

namespace ct::presentation
{
namespace
{

constexpr std::size_t kMaxNegotiatedRequirements = 512;

core::Status presentation_error(core::ErrorCategory category, std::string code, std::string message)
{
  return core::Status::error(category, std::move(code), std::move(message));
}

core::Status limit_error(std::string message)
{
  return presentation_error(core::ErrorCategory::resource_exhausted, "presentation.limit_exceeded", std::move(message));
}

std::int32_t clamp_i32(std::int64_t value) noexcept
{
  if (value < std::numeric_limits<std::int32_t>::min())
    return std::numeric_limits<std::int32_t>::min();
  if (value > std::numeric_limits<std::int32_t>::max())
    return std::numeric_limits<std::int32_t>::max();
  return static_cast<std::int32_t>(value);
}

std::string escape_field(std::string_view text)
{
  static constexpr char kDigits[] = "0123456789ABCDEF";
  std::string out;
  for (const char character : text)
  {
    const unsigned char value = static_cast<unsigned char>(character);
    if (value > 0x20u && value < 0x7Fu && character != '%' && character != '\\')
    {
      out.push_back(character);
    }
    else
    {
      out.push_back('%');
      out.push_back(kDigits[(value >> 4u) & 0x0Fu]);
      out.push_back(kDigits[value & 0x0Fu]);
    }
  }
  return out;
}

bool decode_utf8(std::string_view text, std::vector<std::uint32_t>& out)
{
  out.clear();
  out.reserve(text.size());
  std::size_t index = 0;
  while (index < text.size())
  {
    const unsigned char lead = static_cast<unsigned char>(text[index]);
    if (lead < 0x80u)
    {
      out.push_back(lead);
      ++index;
      continue;
    }
    std::uint32_t code_point = 0;
    std::size_t continuation = 0;
    if (lead >= 0xC2u && lead <= 0xDFu)
    {
      continuation = 1;
      code_point = lead & 0x1Fu;
    }
    else if (lead >= 0xE0u && lead <= 0xEFu)
    {
      continuation = 2;
      code_point = lead & 0x0Fu;
    }
    else if (lead >= 0xF0u && lead <= 0xF4u)
    {
      continuation = 3;
      code_point = lead & 0x07u;
    }
    else
    {
      return false;
    }
    if (index + continuation >= text.size())
      return false;
    for (std::size_t offset = 1; offset <= continuation; ++offset)
    {
      const unsigned char byte = static_cast<unsigned char>(text[index + offset]);
      if ((byte & 0xC0u) != 0x80u)
        return false;
      code_point = (code_point << 6u) | (byte & 0x3Fu);
    }
    if ((continuation == 2 && (code_point < 0x800u || (code_point >= 0xD800u && code_point <= 0xDFFFu))) ||
        (continuation == 3 && (code_point < 0x10000u || code_point > 0x10FFFFu)))
      return false;
    out.push_back(code_point);
    index += continuation + 1u;
  }
  return true;
}

std::string encode_utf8(const std::vector<std::uint32_t>& code_points, std::size_t begin, std::size_t end)
{
  std::string out;
  for (std::size_t index = begin; index < end; ++index)
  {
    const std::uint32_t code_point = code_points[index];
    if (code_point < 0x80u)
    {
      out.push_back(static_cast<char>(code_point));
    }
    else if (code_point < 0x800u)
    {
      out.push_back(static_cast<char>(0xC0u | (code_point >> 6u)));
      out.push_back(static_cast<char>(0x80u | (code_point & 0x3Fu)));
    }
    else if (code_point < 0x10000u)
    {
      out.push_back(static_cast<char>(0xE0u | (code_point >> 12u)));
      out.push_back(static_cast<char>(0x80u | ((code_point >> 6u) & 0x3Fu)));
      out.push_back(static_cast<char>(0x80u | (code_point & 0x3Fu)));
    }
    else
    {
      out.push_back(static_cast<char>(0xF0u | (code_point >> 18u)));
      out.push_back(static_cast<char>(0x80u | ((code_point >> 12u) & 0x3Fu)));
      out.push_back(static_cast<char>(0x80u | ((code_point >> 6u) & 0x3Fu)));
      out.push_back(static_cast<char>(0x80u | (code_point & 0x3Fu)));
    }
  }
  return out;
}

const content::PresentationSceneDefinition* find_scene(const content::ResolvedContent& resolved,
                                                       const content::ContentId& id)
{
  const content::ContentDefinition* definition = resolved.find(id);
  return definition == nullptr ? nullptr : std::get_if<content::PresentationSceneDefinition>(definition);
}

const content::PresentationUiDefinition* find_ui(const content::ResolvedContent& resolved, const content::ContentId& id)
{
  const content::ContentDefinition* definition = resolved.find(id);
  return definition == nullptr ? nullptr : std::get_if<content::PresentationUiDefinition>(definition);
}

const content::PresentationCueDefinition* find_cue(const content::ResolvedContent& resolved,
                                                   const content::ContentId& id)
{
  const content::ContentDefinition* definition = resolved.find(id);
  return definition == nullptr ? nullptr : std::get_if<content::PresentationCueDefinition>(definition);
}

const content::PresentationTextDefinition* find_text(const content::ResolvedContent& resolved,
                                                     const content::ContentId& id)
{
  const content::ContentDefinition* definition = resolved.find(id);
  return definition == nullptr ? nullptr : std::get_if<content::PresentationTextDefinition>(definition);
}

const content::PresentationFontDefinition* find_font(const content::ResolvedContent& resolved,
                                                     const content::ContentId& id)
{
  const content::ContentDefinition* definition = resolved.find(id);
  return definition == nullptr ? nullptr : std::get_if<content::PresentationFontDefinition>(definition);
}

const content::PresentationVisualDefinition* find_visual(const content::ResolvedContent& resolved,
                                                         const content::ContentId& id)
{
  const content::ContentDefinition* definition = resolved.find(id);
  return definition == nullptr ? nullptr : std::get_if<content::PresentationVisualDefinition>(definition);
}

const content::PresentationAnimationDefinition* find_animation(const content::ResolvedContent& resolved,
                                                               const content::ContentId& id)
{
  const content::ContentDefinition* definition = resolved.find(id);
  return definition == nullptr ? nullptr : std::get_if<content::PresentationAnimationDefinition>(definition);
}

const content::PresentationAudioDefinition* find_audio(const content::ResolvedContent& resolved,
                                                       const content::ContentId& id)
{
  const content::ContentDefinition* definition = resolved.find(id);
  return definition == nullptr ? nullptr : std::get_if<content::PresentationAudioDefinition>(definition);
}

core::Status require_referenced(const content::ResolvedContent& resolved, const content::ContentReference& reference,
                                std::string_view family, std::string_view label)
{
  if (!reference.structurally_valid() || reference.expected_family.value() != family ||
      reference.target.family().value() != family)
    return presentation_error(core::ErrorCategory::validation, "presentation.invalid_reference",
                              std::string(label) + " reference does not use family '" + std::string(family) + "'");
  if (resolved.find(reference.target) == nullptr)
    return presentation_error(core::ErrorCategory::validation, "presentation.missing_reference",
                              std::string(label) + " references unavailable identity '" + reference.target.canonical() +
                                "'");
  return core::Status::ok();
}

void append_all_requirements(const std::vector<content::PresentationCapabilityRequirement>& requirements,
                             std::vector<content::PresentationCapabilityRequirement>& out)
{
  for (const content::PresentationCapabilityRequirement& requirement : requirements)
    out.push_back(requirement);
}

core::Status validate_content_reachable(const content::ResolvedContent& resolved,
                                        const content::PresentationShowDefinition& show,
                                        std::vector<content::PresentationCapabilityRequirement>& requirements)
{
  append_all_requirements(show.requirements, requirements);
  core::Status status = require_referenced(resolved, show.scene, content::kPresentationSceneFamily, "scene");
  if (!status)
    return status;
  status = require_referenced(resolved, show.ui, content::kPresentationUiFamily, "ui");
  if (!status)
    return status;
  status = require_referenced(resolved, show.cue, content::kPresentationCueFamily, "cue");
  if (!status)
    return status;
  const content::PresentationSceneDefinition* scene = find_scene(resolved, show.scene.target);
  status = content::validate_presentation_scene_payload(*scene);
  if (!status)
    return status;
  append_all_requirements(scene->requirements, requirements);
  std::set<std::string> visited_fonts;
  std::set<std::string> visited_visuals;
  std::set<std::string> visited_animations;
  std::set<std::string> visited_audio;
  for (const content::PresentationLayerDefinition& layer : scene->layers)
  {
    if (layer.visual.has_value())
    {
      status = require_referenced(resolved, *layer.visual, content::kPresentationVisualFamily, "layer visual");
      if (!status)
        return status;
      const content::PresentationVisualDefinition* visual = find_visual(resolved, layer.visual->target);
      status = content::validate_presentation_visual_payload(*visual);
      if (!status)
        return status;
      if (visited_visuals.insert(visual->id.canonical()).second)
        append_all_requirements(visual->requirements, requirements);
    }
    if (layer.animation.has_value())
    {
      status = require_referenced(resolved, *layer.animation, content::kPresentationAnimationFamily, "layer animation");
      if (!status)
        return status;
      const content::PresentationAnimationDefinition* animation = find_animation(resolved, layer.animation->target);
      status = content::validate_presentation_animation_payload(*animation);
      if (!status)
        return status;
      if (visited_animations.insert(animation->id.canonical()).second)
        append_all_requirements(animation->requirements, requirements);
      for (const content::PresentationAnimationFrame& frame : animation->frames)
      {
        status = require_referenced(resolved, frame.visual, content::kPresentationVisualFamily, "animation frame");
        if (!status)
          return status;
        const content::PresentationVisualDefinition* visual = find_visual(resolved, frame.visual.target);
        if (visited_visuals.insert(visual->id.canonical()).second)
          append_all_requirements(visual->requirements, requirements);
      }
    }
  }
  const content::PresentationUiDefinition* ui = find_ui(resolved, show.ui.target);
  status = content::validate_presentation_ui_payload(*ui);
  if (!status)
    return status;
  append_all_requirements(ui->requirements, requirements);
  for (const content::PresentationUiElementDefinition& element : ui->elements)
  {
    if (element.text.has_value())
    {
      status = require_referenced(resolved, *element.text, content::kPresentationTextFamily, "ui text");
      if (!status)
        return status;
    }
    if (element.visual.has_value())
    {
      status = require_referenced(resolved, *element.visual, content::kPresentationVisualFamily, "ui visual");
      if (!status)
        return status;
      const content::PresentationVisualDefinition* visual = find_visual(resolved, element.visual->target);
      status = content::validate_presentation_visual_payload(*visual);
      if (!status)
        return status;
      if (visited_visuals.insert(visual->id.canonical()).second)
        append_all_requirements(visual->requirements, requirements);
    }
  }
  const content::PresentationCueDefinition* cue = find_cue(resolved, show.cue.target);
  status = content::validate_presentation_cue_payload(*cue);
  if (!status)
    return status;
  append_all_requirements(cue->requirements, requirements);
  for (const content::PresentationCueEntry& entry : cue->entries)
  {
    if (!entry.audio.has_value())
      continue;
    status = require_referenced(resolved, *entry.audio, content::kPresentationAudioFamily, "cue audio");
    if (!status)
      return status;
    const content::PresentationAudioDefinition* audio = find_audio(resolved, entry.audio->target);
    status = content::validate_presentation_audio_payload(*audio);
    if (!status)
      return status;
    if (visited_audio.insert(audio->id.canonical()).second)
      append_all_requirements(audio->requirements, requirements);
  }
  for (const content::ContentReference& text_ref : show.texts)
  {
    status = require_referenced(resolved, text_ref, content::kPresentationTextFamily, "show text");
    if (!status)
      return status;
    const content::PresentationTextDefinition* text = find_text(resolved, text_ref.target);
    status = content::validate_presentation_text_payload(*text);
    if (!status)
      return status;
    append_all_requirements(text->requirements, requirements);
    if (text->font.has_value())
    {
      status = require_referenced(resolved, *text->font, content::kPresentationFontFamily, "text font");
      if (!status)
        return status;
    }
  }
  if (show.font.has_value())
  {
    status = require_referenced(resolved, *show.font, content::kPresentationFontFamily, "show font");
    if (!status)
      return status;
  }
  std::vector<const content::PresentationFontDefinition*> font_queue;
  if (show.font.has_value())
    font_queue.push_back(find_font(resolved, show.font->target));
  for (const content::ContentReference& text_ref : show.texts)
  {
    const content::PresentationTextDefinition* text = find_text(resolved, text_ref.target);
    if (text->font.has_value())
      font_queue.push_back(find_font(resolved, text->font->target));
  }
  while (!font_queue.empty())
  {
    const content::PresentationFontDefinition* font = font_queue.back();
    font_queue.pop_back();
    if (font == nullptr)
      return presentation_error(core::ErrorCategory::validation, "presentation.missing_reference",
                                "font definition is unavailable");
    if (!visited_fonts.insert(font->id.canonical()).second)
      continue;
    status = content::validate_presentation_font_payload(*font);
    if (!status)
      return status;
    append_all_requirements(font->requirements, requirements);
    if (font->fallback.has_value())
    {
      status = require_referenced(resolved, *font->fallback, content::kPresentationFontFamily, "font fallback");
      if (!status)
        return status;
      font_queue.push_back(find_font(resolved, font->fallback->target));
    }
  }
  if (requirements.size() > kMaxNegotiatedRequirements)
    return limit_error("Presentation show declares too many capability requirements");
  return core::Status::ok();
}

std::vector<std::uint32_t> collect_animation_hold_totals(const content::PresentationAnimationDefinition& animation,
                                                         std::size_t& active_index, std::uint64_t elapsed)
{
  std::vector<std::uint32_t> holds;
  holds.reserve(animation.frames.size());
  std::uint64_t total = 0;
  for (const content::PresentationAnimationFrame& frame : animation.frames)
  {
    holds.push_back(static_cast<std::uint32_t>(frame.hold_ticks));
    total += static_cast<std::uint64_t>(frame.hold_ticks);
  }
  std::uint64_t cursor = animation.loop && total > 0 ? elapsed % total : elapsed;
  active_index = holds.empty() ? 0 : holds.size() - 1u;
  std::uint64_t accumulated = 0;
  for (std::size_t index = 0; index < holds.size(); ++index)
  {
    accumulated += holds[index];
    if (cursor < accumulated)
    {
      active_index = index;
      break;
    }
  }
  return holds;
}

std::vector<std::string> wrap_text(const std::vector<std::uint32_t>& code_points, std::int32_t max_width,
                                   std::int32_t max_lines, bool& overflow)
{
  std::vector<std::string> lines;
  overflow = false;
  const std::size_t width_limit = max_width <= 0 ? 1u : static_cast<std::size_t>(max_width);
  std::size_t start = 0;
  while (true)
  {
    const std::size_t limit = std::min(code_points.size(), start + width_limit);
    std::size_t end = limit;
    bool explicit_break = false;
    for (std::size_t index = start; index < limit; ++index)
    {
      if (code_points[index] == '\n')
      {
        end = index;
        explicit_break = true;
        break;
      }
    }
    lines.push_back(encode_utf8(code_points, start, end));
    if (explicit_break)
    {
      start = end + 1u;
      if (start == code_points.size())
      {
        lines.push_back({});
        break;
      }
      continue;
    }
    if (end >= code_points.size())
      break;
    start = end;
  }
  if (static_cast<std::int32_t>(lines.size()) > max_lines)
    overflow = true;
  return lines;
}

bool font_covers(const content::PresentationFontDefinition& font, const std::vector<std::uint32_t>& code_points)
{
  for (const std::uint32_t code_point : code_points)
  {
    if (code_point == '\n')
      continue;
    bool found = false;
    for (const content::PresentationGlyphRange& range : font.glyph_ranges)
      if (code_point >= range.first && code_point <= range.last)
      {
        found = true;
        break;
      }
    if (!found)
      return false;
  }
  return true;
}

struct TextResolution final
{
  std::string locale{};
  const std::string* text{nullptr};
  bool fallback_used{false};
};

core::Status resolve_text_locale(const content::PresentationTextDefinition& definition,
                                 const content::PresentationShowDefinition& show, std::string_view requested,
                                 TextResolution& out)
{
  auto entry_for = [&](std::string_view locale) -> const std::string*
  {
    for (const content::PresentationTextEntry& entry : definition.entries)
      if (entry.locale == locale)
        return &entry.text;
    return nullptr;
  };
  auto candidate = [&](std::string_view locale, bool fallback) -> bool
  {
    if (locale.empty())
      return false;
    if (locale == definition.default_locale)
    {
      out.locale = definition.default_locale;
      out.text = &definition.default_text;
      out.fallback_used = fallback;
      return true;
    }
    const std::string* text = entry_for(locale);
    if (text == nullptr)
      return false;
    out.locale = std::string(locale);
    out.text = text;
    out.fallback_used = fallback;
    return true;
  };
  if (requested.empty())
    requested = definition.default_locale;
  if (candidate(requested, false))
    return core::Status::ok();
  const std::vector<std::string> declared_fallbacks = {definition.fallback_locale, show.fallback_locale};
  for (const std::string& locale : declared_fallbacks)
    if (!locale.empty() && locale != requested && candidate(locale, true))
      return core::Status::ok();
  return presentation_error(core::ErrorCategory::validation, "presentation.locale_unavailable",
                            "Text '" + definition.key + "' has no entry for locale '" + std::string(requested) +
                              "' and no declared fallback satisfies it");
}

} // namespace

const char* to_string(DisplayItemKind kind) noexcept
{
  switch (kind)
  {
    case DisplayItemKind::scene_layer:
      return "scene_layer";
    case DisplayItemKind::observation_entity:
      return "observation_entity";
    case DisplayItemKind::text:
      return "text";
    case DisplayItemKind::ui_element:
      return "ui_element";
  }
  return "scene_layer";
}

HeadlessRecordingProvider::HeadlessRecordingProvider(ProviderDeclaration declaration, std::size_t max_frames)
    : declaration_(std::move(declaration)), max_frames_(max_frames)
{
}

std::string_view HeadlessRecordingProvider::name() const noexcept
{
  return declaration_.name;
}

const ProviderDeclaration& HeadlessRecordingProvider::declaration() const noexcept
{
  return declaration_;
}

core::Status HeadlessRecordingProvider::present(const PresentationFrame& frame)
{
  for (const auto& retired : retired_scenes_)
  {
    if (retired.first.canonical() == frame.scene && frame.scene_epoch <= retired.second)
    {
      return presentation_error(core::ErrorCategory::refused, "presentation.stale_scene",
                                "Frame references retired presentation scene '" + frame.scene + "' epoch " +
                                  std::to_string(frame.scene_epoch));
    }
  }
  if (frames_.size() >= max_frames_)
    return limit_error("Presentation provider frame record limit reached");
  frames_.push_back(frame);
  const std::string chain = std::to_string(digest_) + ":" + std::to_string(frames_.size()) + "\n" + frame_text(frame);
  digest_ = core::fnv1a64(chain);
  return core::Status::ok();
}

core::Status HeadlessRecordingProvider::retire_scene(const content::ContentId& scene, std::uint64_t retired_epoch)
{
  retired_scenes_.emplace_back(scene, retired_epoch);
  return core::Status::ok();
}

const std::vector<PresentationFrame>& HeadlessRecordingProvider::frames() const noexcept
{
  return frames_;
}

const std::vector<std::pair<content::ContentId, std::uint64_t>>&
HeadlessRecordingProvider::retired_scenes() const noexcept
{
  return retired_scenes_;
}

void HeadlessRecordingProvider::clear() noexcept
{
  frames_.clear();
  retired_scenes_.clear();
  digest_ = 0xcbf29ce484222325ULL;
}

std::uint64_t HeadlessRecordingProvider::digest() const noexcept
{
  return digest_;
}

std::size_t HeadlessRecordingProvider::max_frames() const noexcept
{
  return max_frames_;
}

/// @cond INTERNAL
struct PresentationSession::Plan final
{
  content::PresentationShowDefinition show{};
};
/// @endcond

PresentationSession::PresentationSession(std::shared_ptr<const content::ResolvedContent> resolved_content,
                                         const content::ContentId& show_id, PresentationProvider* provider,
                                         PresentationOptions options, NegotiationResult negotiation)
    : content_(std::move(resolved_content))
    , show_id_(show_id)
    , provider_(provider)
    , options_(std::move(options))
    , negotiation_(std::move(negotiation))
{
}

PresentationSession::~PresentationSession() = default;

core::Status PresentationSession::create(std::shared_ptr<const content::ResolvedContent> resolved_content,
                                         const content::ContentId& show_id, PresentationProvider& provider,
                                         PresentationOptions options, std::unique_ptr<PresentationSession>& out)
{
  if (resolved_content == nullptr)
    return presentation_error(core::ErrorCategory::validation, "content.missing",
                              "Presentation session requires resolved content");
  if (resolved_content->revision().empty())
    return presentation_error(core::ErrorCategory::validation, "content.empty_revision",
                              "Resolved content has an empty semantic revision");
  if (!show_id.valid() || show_id.family().value() != content::kPresentationShowFamily)
    return presentation_error(core::ErrorCategory::validation, "presentation.invalid_show",
                              "Presentation show identity must use family 'presentation.show'");
  const content::ContentDefinition* definition = resolved_content->find(show_id);
  const auto* show = definition == nullptr ? nullptr : std::get_if<content::PresentationShowDefinition>(definition);
  if (show == nullptr)
    return presentation_error(core::ErrorCategory::validation, "presentation.missing_show",
                              "Presentation show '" + show_id.canonical() + "' is missing or unavailable");
  core::Status status = content::validate_presentation_show_payload(*show);
  if (!status)
    return status;
  std::vector<content::PresentationCapabilityRequirement> requirements;
  status = validate_content_reachable(*resolved_content, *show, requirements);
  if (!status)
    return status;
  ProviderDeclaration declaration = provider.declaration();
  status = normalize_and_validate_provider(declaration);
  if (!status)
    return status;
  if (options.locale.empty())
    options.locale = show->default_locale;
  status = content::validate_presentation_locale(options.locale);
  if (!status)
    return status;
  if (!show->fallback_locale.empty())
  {
    status = content::validate_presentation_locale(show->fallback_locale);
    if (!status)
      return status;
  }
  NegotiationResult negotiation = negotiate_capabilities(std::move(requirements), declaration);
  if (!negotiation.accepted)
    return negotiation_status(negotiation);
  auto session = std::unique_ptr<PresentationSession>(new PresentationSession(
    std::move(resolved_content), show_id, &provider, std::move(options), std::move(negotiation)));
  session->provider_name_ = declaration.name;
  session->plan_ = std::make_unique<Plan>();
  session->plan_->show = *show;
  out = std::move(session);
  return core::Status::ok();
}

const content::ContentId& PresentationSession::show_id() const noexcept
{
  return show_id_;
}

const std::string& PresentationSession::locale() const noexcept
{
  return options_.locale;
}

const NegotiationResult& PresentationSession::negotiation() const noexcept
{
  return negotiation_;
}

std::string_view PresentationSession::provider_name() const noexcept
{
  return provider_name_;
}

std::uint64_t PresentationSession::evaluation_count() const noexcept
{
  return evaluation_count_;
}

bool PresentationSession::retired() const noexcept
{
  return retired_;
}

const std::vector<SceneRetirement>& PresentationSession::scene_history() const noexcept
{
  return scene_history_;
}

std::vector<NegotiationEntry> PresentationSession::fallback_entries() const
{
  std::vector<NegotiationEntry> out;
  for (const NegotiationEntry& entry : negotiation_.entries)
    if (entry.status == NegotiationStatus::fallback)
      out.push_back(entry);
  return out;
}

core::Status PresentationSession::evaluate_texts(const PresentationObservation& observation,
                                                 PresentationFrame& frame) const
{
  (void)observation;
  const content::PresentationShowDefinition& show = plan_->show;
  std::size_t total_bytes = 0;
  for (const content::ContentReference& text_ref : show.texts)
  {
    const content::PresentationTextDefinition* definition = find_text(*content_, text_ref.target);
    if (definition == nullptr)
      return presentation_error(core::ErrorCategory::validation, "presentation.missing_reference",
                                "Show references unavailable text '" + text_ref.target.canonical() + "'");
    TextResolution resolution;
    core::Status status = resolve_text_locale(*definition, show, options_.locale, resolution);
    if (!status)
      return status;
    const std::string& text_value = *resolution.text;
    total_bytes += text_value.size();
    if (total_bytes > options_.limits.max_text_bytes)
      return limit_error("Presentation frame resolved text exceeds configured byte limit");
    std::vector<std::uint32_t> code_points;
    if (!decode_utf8(text_value, code_points))
      return presentation_error(core::ErrorCategory::validation, "presentation.invalid_utf8",
                                "Text '" + definition->key + "' contains invalid UTF-8");
    ResolvedText resolved;
    resolved.id = definition->id;
    resolved.key = definition->key;
    resolved.family = content::to_string(definition->execution_family);
    resolved.locale = resolution.locale;
    resolved.fallback_used = resolution.fallback_used;
    resolved.text = text_value;
    resolved.code_points = static_cast<std::uint32_t>(code_points.size());
    const content::ContentReference* font_reference = definition->font.has_value() ? &(*definition->font)
                                                      : show.font.has_value()      ? &(*show.font)
                                                                                   : nullptr;
    if (font_reference != nullptr)
    {
      const content::PresentationFontDefinition* primary = find_font(*content_, font_reference->target);
      if (primary == nullptr)
        return presentation_error(core::ErrorCategory::validation, "presentation.missing_reference",
                                  "Text font '" + font_reference->target.canonical() + "' is unavailable");
      std::vector<const content::PresentationFontDefinition*> chain;
      std::set<std::string> seen;
      const content::PresentationFontDefinition* current = primary;
      while (true)
      {
        if (chain.size() >= options_.limits.max_font_fallback_depth)
          return limit_error("Font fallback chain exceeds configured depth");
        if (!seen.insert(current->id.canonical()).second)
          return presentation_error(core::ErrorCategory::validation, "presentation.font_fallback_cycle",
                                    "Font fallback chain contains a cycle at '" + current->id.canonical() + "'");
        chain.push_back(current);
        if (!current->fallback.has_value())
          break;
        current = find_font(*content_, current->fallback->target);
        if (current == nullptr)
          return presentation_error(core::ErrorCategory::validation, "presentation.missing_reference",
                                    "Font fallback '" + primary->id.canonical() + "' is unavailable");
      };
      const content::PresentationFontDefinition* selected = nullptr;
      for (const content::PresentationFontDefinition* candidate : chain)
      {
        if (font_covers(*candidate, code_points))
        {
          selected = candidate;
          break;
        }
      }
      if (selected == nullptr)
      {
        std::string detail;
        for (const std::uint32_t code_point : code_points)
        {
          if (code_point == '\n')
            continue;
          bool covered = false;
          for (const content::PresentationFontDefinition* candidate : chain)
          {
            for (const content::PresentationGlyphRange& range : candidate->glyph_ranges)
              if (code_point >= range.first && code_point <= range.last)
              {
                covered = true;
                break;
              }
            if (covered)
              break;
          }
          if (!covered)
          {
            detail = " U+" + std::to_string(code_point);
            break;
          }
        }
        return presentation_error(core::ErrorCategory::validation, "presentation.glyph_unavailable",
                                  "Text '" + definition->key + "' requires an uncovered glyph" + detail +
                                    " across its font fallback chain");
      }
      resolved.font = selected->id;
      resolved.font_fallback_used = selected->id != primary->id;
    }
    bool overflow = false;
    resolved.lines = wrap_text(code_points, definition->max_width, definition->max_lines, overflow);
    if (overflow)
      return presentation_error(core::ErrorCategory::validation, "presentation.text_overflow",
                                "Text '" + definition->key + "' exceeds its logical line limit");
    frame.texts.push_back(std::move(resolved));
  }
  return core::Status::ok();
}

core::Status PresentationSession::evaluate_scene(const PresentationObservation& observation,
                                                 std::uint64_t presentation_tick, std::uint64_t scene_enter_tick,
                                                 PresentationFrame& frame) const
{
  const content::PresentationShowDefinition& show = plan_->show;
  const content::PresentationSceneDefinition* scene = find_scene(*content_, show.scene.target);
  if (scene == nullptr)
    return presentation_error(core::ErrorCategory::validation, "presentation.missing_reference",
                              "Show scene '" + show.scene.target.canonical() + "' is unavailable");
  frame.backdrop_color = scene->backdrop_color;
  const std::int32_t transition_ticks = scene->transition.ticks;
  std::int64_t elapsed =
    presentation_tick >= scene_enter_tick ? static_cast<std::int64_t>(presentation_tick - scene_enter_tick) : 0;
  if (transition_ticks > 0)
    elapsed = std::min<std::int64_t>(elapsed, transition_ticks);
  else
    elapsed = 0;
  frame.transition.kind = content::to_string(scene->transition.kind);
  frame.transition.ticks = transition_ticks;
  frame.transition.elapsed_ticks = static_cast<std::int32_t>(elapsed);
  frame.transition.progress_permille =
    transition_ticks <= 0 ? 1000 : static_cast<std::int32_t>(elapsed * 1000 / transition_ticks);
  auto find_entity = [&](std::string_view id) -> const PresentationEntityObservation*
  {
    for (const PresentationEntityObservation& entity : observation.entities)
      if (entity.id == id)
        return &entity;
    return nullptr;
  };
  std::size_t item_count = 0;
  for (const content::PresentationLayerDefinition& layer : scene->layers)
  {
    if (item_count >= options_.limits.max_display_items)
      return limit_error("Presentation display list exceeds configured item limit");
    DisplayItem item;
    item.kind = DisplayItemKind::scene_layer;
    item.order = layer.order;
    item.source = layer.name;
    item.opacity = layer.opacity;
    item.parallax = layer.parallax;
    item.blend = content::to_string(layer.blend);
    if (layer.effect != content::PresentationEffectKind::none)
    {
      item.effect = content::to_string(layer.effect);
      item.effect_param1 = layer.effect_param1;
      item.effect_param2 = layer.effect_param2;
    }
    item.clipped = layer.has_clip;
    item.clip = LogicalRect{layer.clip_x, layer.clip_y, layer.clip_width, layer.clip_height};
    item.visible = layer.visible;
    const content::PresentationVisualDefinition* visual = nullptr;
    if (layer.animation.has_value())
    {
      const content::PresentationAnimationDefinition* animation = find_animation(*content_, layer.animation->target);
      if (animation == nullptr)
        return presentation_error(core::ErrorCategory::validation, "presentation.missing_reference",
                                  "Layer animation '" + layer.animation->target.canonical() + "' is unavailable");
      const std::uint64_t animation_elapsed =
        presentation_tick >= scene_enter_tick ? presentation_tick - scene_enter_tick : 0;
      std::size_t active_index = 0;
      (void)collect_animation_hold_totals(*animation, active_index, animation_elapsed);
      item.animation = animation->id.canonical();
      item.animation_frame = static_cast<std::uint32_t>(active_index);
      const content::ContentReference& visual_ref = animation->frames[active_index].visual;
      item.resource = visual_ref.target.canonical();
      visual = find_visual(*content_, visual_ref.target);
    }
    else if (layer.visual.has_value())
    {
      item.resource = layer.visual->target.canonical();
      visual = find_visual(*content_, layer.visual->target);
    }
    if (visual != nullptr)
    {
      item.width = visual->width;
      item.height = visual->height;
    }
    const PresentationEntityObservation* entity = find_entity(layer.name);
    const std::int64_t base_x = static_cast<std::int64_t>(layer.x) + (entity != nullptr ? entity->position.x : 0);
    const std::int64_t base_y = static_cast<std::int64_t>(layer.y) + (entity != nullptr ? entity->position.y : 0);
    const std::int64_t camera_x = static_cast<std::int64_t>(scene->camera.x) * layer.parallax / 100;
    const std::int64_t camera_y = static_cast<std::int64_t>(scene->camera.y) * layer.parallax / 100;
    item.position = LogicalPosition{clamp_i32(base_x - camera_x), clamp_i32(base_y - camera_y)};
    if (entity != nullptr)
    {
      item.state = entity->state;
      item.visible = item.visible && entity->visible;
    }
    frame.display_list.push_back(std::move(item));
    ++item_count;
  }
  for (const PresentationEntityObservation& entity : observation.entities)
  {
    bool bound = false;
    for (const content::PresentationLayerDefinition& layer : scene->layers)
      if (layer.name == entity.id)
      {
        bound = true;
        break;
      }
    if (bound)
      continue;
    if (item_count >= options_.limits.max_display_items)
      return limit_error("Presentation display list exceeds configured item limit");
    DisplayItem item;
    item.kind = DisplayItemKind::observation_entity;
    item.order = 900;
    item.source = entity.id;
    const std::int64_t camera_x = static_cast<std::int64_t>(scene->camera.x);
    const std::int64_t camera_y = static_cast<std::int64_t>(scene->camera.y);
    item.position = LogicalPosition{clamp_i32(static_cast<std::int64_t>(entity.position.x) - camera_x),
                                    clamp_i32(static_cast<std::int64_t>(entity.position.y) - camera_y)};
    item.blend = "alpha";
    item.visible = entity.visible;
    item.state = entity.kind + ":" + entity.state;
    frame.display_list.push_back(std::move(item));
    ++item_count;
  }
  const content::PresentationUiDefinition* ui = find_ui(*content_, show.ui.target);
  if (ui == nullptr)
    return presentation_error(core::ErrorCategory::validation, "presentation.missing_reference",
                              "Show UI '" + show.ui.target.canonical() + "' is unavailable");
  frame.ui.layout = ui->id.canonical();
  std::string focus = ui->initial_focus;
  if (!observation.focused_element.empty())
  {
    bool exists = false;
    bool focusable = false;
    for (const content::PresentationUiElementDefinition& element : ui->elements)
      if (element.name == observation.focused_element)
      {
        exists = true;
        focusable = element.focusable && element.visible;
        break;
      }
    if (!exists)
      return presentation_error(core::ErrorCategory::validation, "presentation.unknown_focus",
                                "Requested focus element '" + observation.focused_element + "' does not exist");
    if (!focusable)
      return presentation_error(core::ErrorCategory::validation, "presentation.invalid_focus",
                                "Requested focus element '" + observation.focused_element + "' is not focusable");
    focus = observation.focused_element;
  }
  frame.ui.focus = focus;
  frame.ui.selected = focus;
  for (const content::PresentationUiElementDefinition& element : ui->elements)
  {
    if (element.focusable && element.visible)
      frame.ui.focusable.push_back(element.name);
    if (item_count >= options_.limits.max_display_items)
      return limit_error("Presentation display list exceeds configured item limit");
    DisplayItem item;
    item.kind = DisplayItemKind::ui_element;
    item.order = element.order;
    item.source = element.name;
    item.resource = element.visual.has_value() ? element.visual->target.canonical() : std::string{};
    item.position = LogicalPosition{element.x, element.y};
    item.width = element.width;
    item.height = element.height;
    item.blend = "alpha";
    item.visible = element.visible;
    item.focusable = element.focusable;
    item.focused = !focus.empty() && focus == element.name;
    item.action = element.action;
    if (item.focused)
      item.state = "focused";
    if (element.text.has_value())
      item.state += (item.state.empty() ? "text=" : " text=") + element.text->target.canonical();
    frame.display_list.push_back(std::move(item));
    ++item_count;
  }
  for (std::size_t index = 0; index < frame.texts.size(); ++index)
  {
    if (item_count >= options_.limits.max_display_items)
      return limit_error("Presentation display list exceeds configured item limit");
    const ResolvedText& text = frame.texts[index];
    DisplayItem item;
    item.kind = DisplayItemKind::text;
    item.order = 1000 + static_cast<std::int32_t>(index);
    item.source = text.key;
    item.resource = text.id.canonical();
    item.width = text.lines.empty() ? 0 : static_cast<std::int32_t>(text.lines.front().size());
    item.height = static_cast<std::int32_t>(text.lines.size());
    item.blend = "alpha";
    item.state = text.family + ":" + text.locale;
    frame.display_list.push_back(std::move(item));
    ++item_count;
  }
  std::sort(frame.display_list.begin(), frame.display_list.end(),
            [](const DisplayItem& first, const DisplayItem& second)
            {
              return std::tie(first.order, first.kind, first.source, first.resource, first.state, first.position.x,
                              first.position.y) < std::tie(second.order, second.kind, second.source, second.resource,
                                                           second.state, second.position.x, second.position.y);
            });
  if (frame.display_list.size() > options_.limits.max_display_items)
    return limit_error("Presentation display list exceeds configured item limit");
  return core::Status::ok();
}

core::Status PresentationSession::evaluate_audio(const PresentationObservation& observation,
                                                 std::uint64_t presentation_tick, PresentationFrame& frame) const
{
  (void)observation;
  const content::PresentationCueDefinition* cue = find_cue(*content_, plan_->show.cue.target);
  if (cue == nullptr)
    return presentation_error(core::ErrorCategory::validation, "presentation.missing_reference",
                              "Show cue timeline is unavailable");
  if (cue->entries.size() > options_.limits.max_timeline_events)
    return limit_error("Presentation audio timeline exceeds configured event limit");
  for (const content::PresentationCueEntry& entry : cue->entries)
  {
    AudioTimelineEvent event;
    event.tick = static_cast<std::uint64_t>(entry.tick);
    event.action = content::to_string(entry.action);
    if (entry.audio.has_value())
    {
      const content::PresentationAudioDefinition* audio = find_audio(*content_, entry.audio->target);
      if (audio == nullptr)
        return presentation_error(core::ErrorCategory::validation, "presentation.missing_reference",
                                  "Cue audio '" + entry.audio->target.canonical() + "' is unavailable");
      event.audio = audio->id.canonical();
      if ((entry.action == content::PresentationCueAction::play_music ||
           entry.action == content::PresentationCueAction::fade_music ||
           entry.action == content::PresentationCueAction::stop_music) &&
          audio->kind != content::PresentationAudioKind::music)
        return presentation_error(core::ErrorCategory::validation, "presentation.audio_kind_mismatch",
                                  "Music cue references non-music resource '" + audio->id.canonical() + "'");
      if ((entry.action == content::PresentationCueAction::play_sfx ||
           entry.action == content::PresentationCueAction::stop_sfx) &&
          audio->kind != content::PresentationAudioKind::sound_effect)
        return presentation_error(core::ErrorCategory::validation, "presentation.audio_kind_mismatch",
                                  "Sound cue references non-sound-effect resource '" + audio->id.canonical() + "'");
    }
    event.gain = entry.gain;
    event.duration_ticks = entry.duration_ticks;
    event.loop = entry.loop;
    event.applied = event.tick <= presentation_tick;
    frame.timeline.push_back(event);
  }
  for (const content::PresentationCueEntry& entry : cue->entries)
  {
    if (static_cast<std::uint64_t>(entry.tick) > presentation_tick)
      continue;
    const std::string target = entry.audio.has_value() ? entry.audio->target.canonical() : std::string{};
    switch (entry.action)
    {
      case content::PresentationCueAction::play_music:
        frame.audio.active_music = target;
        frame.audio.music_gain = entry.gain;
        frame.audio.music_loop = entry.loop;
        break;
      case content::PresentationCueAction::stop_music:
        frame.audio.active_music.clear();
        frame.audio.music_loop = false;
        break;
      case content::PresentationCueAction::fade_music:
        frame.audio.music_gain = entry.gain;
        break;
      case content::PresentationCueAction::play_sfx:
        frame.audio.active_sfx = target;
        frame.audio.sfx_gain = entry.gain;
        frame.audio.sfx_loop = entry.loop;
        break;
      case content::PresentationCueAction::stop_sfx:
        frame.audio.active_sfx.clear();
        frame.audio.sfx_loop = false;
        break;
      case content::PresentationCueAction::set_gain:
        if (!frame.audio.active_music.empty())
          frame.audio.music_gain = entry.gain;
        if (!frame.audio.active_sfx.empty())
          frame.audio.sfx_gain = entry.gain;
        break;
    }
  }
  return core::Status::ok();
}

core::Status PresentationSession::evaluate(const PresentationObservation& observation, std::uint64_t presentation_tick,
                                           PresentationFrame& out)
{
  if (retired_)
    return presentation_error(core::ErrorCategory::refused, "presentation.session_retired",
                              "Presentation session was retired");
  if (observation.entities.size() > options_.limits.max_observation_entities)
    return limit_error("Presentation observation exceeds configured entity limit");
  if (observation.signals.size() > options_.limits.max_signals)
    return limit_error("Presentation observation exceeds configured signal limit");
  for (const std::string& signal : observation.signals)
  {
    core::Status status = validate_capability_token(signal);
    if (!status)
      return status;
  }
  const bool scene_changes = !has_active_scene_ || observation.scene_key != active_scene_key_;
  const std::uint64_t next_epoch = scene_changes ? scene_epoch_ + 1u : scene_epoch_;
  const std::uint64_t next_enter_tick = scene_changes ? presentation_tick : scene_enter_tick_;
  PresentationFrame frame;
  frame.presentation_tick = presentation_tick;
  frame.logical_tick = observation.logical_tick;
  frame.show = show_id_.canonical();
  frame.scene = plan_->show.scene.target.canonical();
  frame.scene_key = observation.scene_key;
  frame.scene_epoch = next_epoch;
  frame.signals = observation.signals;
  core::Status status = evaluate_texts(observation, frame);
  if (status)
    status = evaluate_scene(observation, presentation_tick, next_enter_tick, frame);
  if (status)
    status = evaluate_audio(observation, presentation_tick, frame);
  if (!status)
    return status;
  if (scene_changes && has_active_scene_)
  {
    status = provider_->retire_scene(active_scene_, scene_epoch_);
    if (!status)
      return status;
    scene_history_.push_back(SceneRetirement{active_scene_key_, active_scene_, scene_epoch_, presentation_tick});
  }
  status = provider_->present(frame);
  if (!status)
    return status;
  if (scene_changes)
  {
    active_scene_key_ = observation.scene_key;
    active_scene_ = plan_->show.scene.target;
    scene_epoch_ = next_epoch;
    scene_enter_tick_ = next_enter_tick;
    has_active_scene_ = true;
  }
  last_tick_ = presentation_tick;
  ++evaluation_count_;
  out = std::move(frame);
  return core::Status::ok();
}

core::Status PresentationSession::retire()
{
  if (retired_)
    return core::Status::ok();
  if (has_active_scene_)
  {
    core::Status status = provider_->retire_scene(active_scene_, scene_epoch_);
    if (!status)
      return status;
    scene_history_.push_back(SceneRetirement{active_scene_key_, active_scene_, scene_epoch_, last_tick_});
    has_active_scene_ = false;
  }
  retired_ = true;
  return core::Status::ok();
}

std::string frame_text(const PresentationFrame& frame)
{
  std::string out = "ct-presentation-frame-v1\n";
  out += "frame tick=" + std::to_string(frame.presentation_tick) +
         " logical_tick=" + std::to_string(frame.logical_tick) + " show=" + frame.show + " scene=" + frame.scene +
         " scene_key=" + escape_field(frame.scene_key) + " epoch=" + std::to_string(frame.scene_epoch) + "\n";
  out += "transition kind=" + frame.transition.kind + " ticks=" + std::to_string(frame.transition.ticks) +
         " elapsed=" + std::to_string(frame.transition.elapsed_ticks) +
         " progress=" + std::to_string(frame.transition.progress_permille) + " backdrop=" + frame.backdrop_color + "\n";
  for (const DisplayItem& item : frame.display_list)
  {
    out += "item kind=" + std::string(to_string(item.kind)) + " order=" + std::to_string(item.order) +
           " source=" + escape_field(item.source) + " resource=" + item.resource +
           " pos=" + std::to_string(item.position.x) + "," + std::to_string(item.position.y) +
           " size=" + std::to_string(item.width) + "x" + std::to_string(item.height) +
           " opacity=" + std::to_string(item.opacity) + " parallax=" + std::to_string(item.parallax) +
           " blend=" + item.blend + " effect=" + (item.effect.empty() ? std::string("none") : item.effect) +
           " p1=" + std::to_string(item.effect_param1) + " p2=" + std::to_string(item.effect_param2);
    if (item.clipped)
      out += " clip=" + std::to_string(item.clip.x) + "," + std::to_string(item.clip.y) + "," +
             std::to_string(item.clip.width) + "," + std::to_string(item.clip.height);
    out += " visible=" + std::string(item.visible ? "1" : "0") + " focusable=" + (item.focusable ? "1" : "0") +
           " focused=" + (item.focused ? "1" : "0") +
           " action=" + (item.action.empty() ? std::string("none") : item.action) +
           " state=" + escape_field(item.state) +
           " animation=" + (item.animation.empty() ? std::string("none") : item.animation) +
           " frame=" + std::to_string(item.animation_frame) + "\n";
  }
  for (const ResolvedText& text : frame.texts)
  {
    out += "text id=" + text.id.canonical() + " key=" + escape_field(text.key) + " family=" + text.family +
           " locale=" + text.locale + " fallback=" + (text.fallback_used ? "1" : "0") +
           " value=" + escape_field(text.text) +
           " font=" + (text.font.valid() ? text.font.canonical() : std::string("none")) +
           " font_fallback=" + (text.font_fallback_used ? "1" : "0") +
           " codepoints=" + std::to_string(text.code_points) + " lines=" + std::to_string(text.lines.size()) + "\n";
  }
  out += "ui layout=" + frame.ui.layout + " focus=" + (frame.ui.focus.empty() ? std::string("none") : frame.ui.focus) +
         " selected=" + (frame.ui.selected.empty() ? std::string("none") : frame.ui.selected) + " focusable=";
  for (std::size_t index = 0; index < frame.ui.focusable.size(); ++index)
  {
    if (index != 0)
      out += ',';
    out += frame.ui.focusable[index];
  }
  out.push_back('\n');
  for (const AudioTimelineEvent& event : frame.timeline)
  {
    out += "audio_cue tick=" + std::to_string(event.tick) + " action=" + event.action +
           " audio=" + (event.audio.empty() ? std::string("none") : event.audio) +
           " gain=" + std::to_string(event.gain) + " duration=" + std::to_string(event.duration_ticks) +
           " loop=" + (event.loop ? "1" : "0") + " applied=" + (event.applied ? "1" : "0") + "\n";
  }
  out += "audio_state music=" + (frame.audio.active_music.empty() ? std::string("none") : frame.audio.active_music) +
         " music_gain=" + std::to_string(frame.audio.music_gain) +
         " music_loop=" + (frame.audio.music_loop ? "1" : "0") +
         " sfx=" + (frame.audio.active_sfx.empty() ? std::string("none") : frame.audio.active_sfx) +
         " sfx_gain=" + std::to_string(frame.audio.sfx_gain) + " sfx_loop=" + (frame.audio.sfx_loop ? "1" : "0") + "\n";
  for (const std::string& signal : frame.signals)
    out += "signal " + escape_field(signal) + "\n";
  return out;
}

std::uint64_t frame_fingerprint(const PresentationFrame& frame)
{
  return core::fnv1a64(frame_text(frame));
}

std::string retirement_text(const std::vector<SceneRetirement>& history)
{
  std::string out = "ct-presentation-retirements-v1\n";
  for (const SceneRetirement& record : history)
    out += "retired scene=" + record.scene.canonical() + " key=" + escape_field(record.scene_key) +
           " epoch=" + std::to_string(record.epoch) + " tick=" + std::to_string(record.tick) + "\n";
  return out;
}

std::uint64_t retirement_fingerprint(const std::vector<SceneRetirement>& history)
{
  return core::fnv1a64(retirement_text(history));
}

} // namespace ct::presentation
