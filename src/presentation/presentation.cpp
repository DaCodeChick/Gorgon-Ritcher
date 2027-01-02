#include <ct/core/hash.hpp>
#include <ct/presentation/presentation.hpp>

#include <algorithm>
#include <limits>
#include <set>
#include <tuple>

namespace CT::Presentation
{
namespace
{

constexpr std::size_t MaxNegotiatedRequirements = 512;

Core::Status PresentationError(Core::ErrorCategory category, std::string code, std::string message)
{
  return Core::Status::Error(category, std::move(code), std::move(message));
}

Core::Status LimitError(std::string message)
{
  return PresentationError(Core::ErrorCategory::ResourceExhausted, "presentation.limit_exceeded", std::move(message));
}

std::int32_t ClampI32(std::int64_t value) noexcept
{
  if (value < std::numeric_limits<std::int32_t>::min())
    return std::numeric_limits<std::int32_t>::min();
  if (value > std::numeric_limits<std::int32_t>::max())
    return std::numeric_limits<std::int32_t>::max();
  return static_cast<std::int32_t>(value);
}

std::string EscapeField(std::string_view text)
{
  static constexpr char Digits[] = "0123456789ABCDEF";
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
      out.push_back(Digits[(value >> 4u) & 0x0Fu]);
      out.push_back(Digits[value & 0x0Fu]);
    }
  }
  return out;
}

bool DecodeUTF8(std::string_view text, std::vector<std::uint32_t>& out)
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
    std::uint32_t codePoint = 0;
    std::size_t continuation = 0;
    if (lead >= 0xC2u && lead <= 0xDFu)
    {
      continuation = 1;
      codePoint = lead & 0x1Fu;
    }
    else if (lead >= 0xE0u && lead <= 0xEFu)
    {
      continuation = 2;
      codePoint = lead & 0x0Fu;
    }
    else if (lead >= 0xF0u && lead <= 0xF4u)
    {
      continuation = 3;
      codePoint = lead & 0x07u;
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
      codePoint = (codePoint << 6u) | (byte & 0x3Fu);
    }
    if ((continuation == 2 && (codePoint < 0x800u || (codePoint >= 0xD800u && codePoint <= 0xDFFFu))) ||
        (continuation == 3 && (codePoint < 0x10000u || codePoint > 0x10FFFFu)))
      return false;
    out.push_back(codePoint);
    index += continuation + 1u;
  }
  return true;
}

std::string EncodeUTF8(const std::vector<std::uint32_t>& codePoints, std::size_t begin, std::size_t end)
{
  std::string out;
  for (std::size_t index = begin; index < end; ++index)
  {
    const std::uint32_t codePoint = codePoints[index];
    if (codePoint < 0x80u)
    {
      out.push_back(static_cast<char>(codePoint));
    }
    else if (codePoint < 0x800u)
    {
      out.push_back(static_cast<char>(0xC0u | (codePoint >> 6u)));
      out.push_back(static_cast<char>(0x80u | (codePoint & 0x3Fu)));
    }
    else if (codePoint < 0x10000u)
    {
      out.push_back(static_cast<char>(0xE0u | (codePoint >> 12u)));
      out.push_back(static_cast<char>(0x80u | ((codePoint >> 6u) & 0x3Fu)));
      out.push_back(static_cast<char>(0x80u | (codePoint & 0x3Fu)));
    }
    else
    {
      out.push_back(static_cast<char>(0xF0u | (codePoint >> 18u)));
      out.push_back(static_cast<char>(0x80u | ((codePoint >> 12u) & 0x3Fu)));
      out.push_back(static_cast<char>(0x80u | ((codePoint >> 6u) & 0x3Fu)));
      out.push_back(static_cast<char>(0x80u | (codePoint & 0x3Fu)));
    }
  }
  return out;
}

const Content::PresentationSceneDefinition* FindScene(const Content::ResolvedContent& resolved,
                                                      const Content::ContentID& id)
{
  const Content::ContentDefinition* definition = resolved.Find(id);
  return definition == nullptr ? nullptr : std::get_if<Content::PresentationSceneDefinition>(definition);
}

const Content::PresentationUIDefinition* FindUI(const Content::ResolvedContent& resolved, const Content::ContentID& id)
{
  const Content::ContentDefinition* definition = resolved.Find(id);
  return definition == nullptr ? nullptr : std::get_if<Content::PresentationUIDefinition>(definition);
}

const Content::PresentationCueDefinition* FindCue(const Content::ResolvedContent& resolved,
                                                  const Content::ContentID& id)
{
  const Content::ContentDefinition* definition = resolved.Find(id);
  return definition == nullptr ? nullptr : std::get_if<Content::PresentationCueDefinition>(definition);
}

const Content::PresentationTextDefinition* FindText(const Content::ResolvedContent& resolved,
                                                    const Content::ContentID& id)
{
  const Content::ContentDefinition* definition = resolved.Find(id);
  return definition == nullptr ? nullptr : std::get_if<Content::PresentationTextDefinition>(definition);
}

const Content::PresentationFontDefinition* FindFont(const Content::ResolvedContent& resolved,
                                                    const Content::ContentID& id)
{
  const Content::ContentDefinition* definition = resolved.Find(id);
  return definition == nullptr ? nullptr : std::get_if<Content::PresentationFontDefinition>(definition);
}

const Content::PresentationVisualDefinition* FindVisual(const Content::ResolvedContent& resolved,
                                                        const Content::ContentID& id)
{
  const Content::ContentDefinition* definition = resolved.Find(id);
  return definition == nullptr ? nullptr : std::get_if<Content::PresentationVisualDefinition>(definition);
}

const Content::PresentationAnimationDefinition* FindAnimation(const Content::ResolvedContent& resolved,
                                                              const Content::ContentID& id)
{
  const Content::ContentDefinition* definition = resolved.Find(id);
  return definition == nullptr ? nullptr : std::get_if<Content::PresentationAnimationDefinition>(definition);
}

const Content::PresentationAudioDefinition* FindAudio(const Content::ResolvedContent& resolved,
                                                      const Content::ContentID& id)
{
  const Content::ContentDefinition* definition = resolved.Find(id);
  return definition == nullptr ? nullptr : std::get_if<Content::PresentationAudioDefinition>(definition);
}

Core::Status RequireReferenced(const Content::ResolvedContent& resolved, const Content::ContentReference& reference,
                               std::string_view family, std::string_view label)
{
  if (!reference.StructurallyValid() || reference.expectedFamily.Value() != family ||
      reference.target.Family().Value() != family)
    return PresentationError(Core::ErrorCategory::Validation, "presentation.invalid_reference",
                             std::string(label) + " reference does not use family '" + std::string(family) + "'");
  if (resolved.Find(reference.target) == nullptr)
    return PresentationError(Core::ErrorCategory::Validation, "presentation.missing_reference",
                             std::string(label) + " references unavailable identity '" + reference.target.Canonical() +
                               "'");
  return Core::Status::Ok();
}

void AppendAllRequirements(const std::vector<Content::PresentationCapabilityRequirement>& requirements,
                           std::vector<Content::PresentationCapabilityRequirement>& out)
{
  for (const Content::PresentationCapabilityRequirement& requirement : requirements)
    out.push_back(requirement);
}

Core::Status ValidateContentReachable(const Content::ResolvedContent& resolved,
                                      const Content::PresentationShowDefinition& show,
                                      std::vector<Content::PresentationCapabilityRequirement>& requirements)
{
  AppendAllRequirements(show.requirements, requirements);
  Core::Status status = RequireReferenced(resolved, show.scene, Content::PresentationSceneFamily, "scene");
  if (!status)
    return status;
  status = RequireReferenced(resolved, show.ui, Content::PresentationUIFamily, "ui");
  if (!status)
    return status;
  status = RequireReferenced(resolved, show.cue, Content::PresentationCueFamily, "cue");
  if (!status)
    return status;
  const Content::PresentationSceneDefinition* scene = FindScene(resolved, show.scene.target);
  status = Content::ValidatePresentationScenePayload(*scene);
  if (!status)
    return status;
  AppendAllRequirements(scene->requirements, requirements);
  std::set<std::string> visitedFonts;
  std::set<std::string> visitedVisuals;
  std::set<std::string> visitedAnimations;
  std::set<std::string> visitedAudio;
  for (const Content::PresentationLayerDefinition& layer : scene->layers)
  {
    if (layer.visual.has_value())
    {
      status = RequireReferenced(resolved, *layer.visual, Content::PresentationVisualFamily, "layer visual");
      if (!status)
        return status;
      const Content::PresentationVisualDefinition* visual = FindVisual(resolved, layer.visual->target);
      status = Content::ValidatePresentationVisualPayload(*visual);
      if (!status)
        return status;
      if (visitedVisuals.insert(visual->id.Canonical()).second)
        AppendAllRequirements(visual->requirements, requirements);
    }
    if (layer.animation.has_value())
    {
      status = RequireReferenced(resolved, *layer.animation, Content::PresentationAnimationFamily, "layer animation");
      if (!status)
        return status;
      const Content::PresentationAnimationDefinition* animation = FindAnimation(resolved, layer.animation->target);
      status = Content::ValidatePresentationAnimationPayload(*animation);
      if (!status)
        return status;
      if (visitedAnimations.insert(animation->id.Canonical()).second)
        AppendAllRequirements(animation->requirements, requirements);
      for (const Content::PresentationAnimationFrame& frame : animation->frames)
      {
        status = RequireReferenced(resolved, frame.visual, Content::PresentationVisualFamily, "animation frame");
        if (!status)
          return status;
        const Content::PresentationVisualDefinition* visual = FindVisual(resolved, frame.visual.target);
        if (visitedVisuals.insert(visual->id.Canonical()).second)
          AppendAllRequirements(visual->requirements, requirements);
      }
    }
  }
  const Content::PresentationUIDefinition* ui = FindUI(resolved, show.ui.target);
  status = Content::ValidatePresentationUIPayload(*ui);
  if (!status)
    return status;
  AppendAllRequirements(ui->requirements, requirements);
  for (const Content::PresentationUIElementDefinition& element : ui->elements)
  {
    if (element.text.has_value())
    {
      status = RequireReferenced(resolved, *element.text, Content::PresentationTextFamily, "ui text");
      if (!status)
        return status;
    }
    if (element.visual.has_value())
    {
      status = RequireReferenced(resolved, *element.visual, Content::PresentationVisualFamily, "ui visual");
      if (!status)
        return status;
      const Content::PresentationVisualDefinition* visual = FindVisual(resolved, element.visual->target);
      status = Content::ValidatePresentationVisualPayload(*visual);
      if (!status)
        return status;
      if (visitedVisuals.insert(visual->id.Canonical()).second)
        AppendAllRequirements(visual->requirements, requirements);
    }
  }
  const Content::PresentationCueDefinition* cue = FindCue(resolved, show.cue.target);
  status = Content::ValidatePresentationCuePayload(*cue);
  if (!status)
    return status;
  AppendAllRequirements(cue->requirements, requirements);
  for (const Content::PresentationCueEntry& entry : cue->entries)
  {
    if (!entry.audio.has_value())
      continue;
    status = RequireReferenced(resolved, *entry.audio, Content::PresentationAudioFamily, "cue audio");
    if (!status)
      return status;
    const Content::PresentationAudioDefinition* audio = FindAudio(resolved, entry.audio->target);
    status = Content::ValidatePresentationAudioPayload(*audio);
    if (!status)
      return status;
    if (visitedAudio.insert(audio->id.Canonical()).second)
      AppendAllRequirements(audio->requirements, requirements);
  }
  for (const Content::ContentReference& textRef : show.texts)
  {
    status = RequireReferenced(resolved, textRef, Content::PresentationTextFamily, "show text");
    if (!status)
      return status;
    const Content::PresentationTextDefinition* text = FindText(resolved, textRef.target);
    status = Content::ValidatePresentationTextPayload(*text);
    if (!status)
      return status;
    AppendAllRequirements(text->requirements, requirements);
    if (text->font.has_value())
    {
      status = RequireReferenced(resolved, *text->font, Content::PresentationFontFamily, "text font");
      if (!status)
        return status;
    }
  }
  if (show.font.has_value())
  {
    status = RequireReferenced(resolved, *show.font, Content::PresentationFontFamily, "show font");
    if (!status)
      return status;
  }
  std::vector<const Content::PresentationFontDefinition*> fontQueue;
  if (show.font.has_value())
    fontQueue.push_back(FindFont(resolved, show.font->target));
  for (const Content::ContentReference& textRef : show.texts)
  {
    const Content::PresentationTextDefinition* text = FindText(resolved, textRef.target);
    if (text->font.has_value())
      fontQueue.push_back(FindFont(resolved, text->font->target));
  }
  while (!fontQueue.empty())
  {
    const Content::PresentationFontDefinition* font = fontQueue.back();
    fontQueue.pop_back();
    if (font == nullptr)
      return PresentationError(Core::ErrorCategory::Validation, "presentation.missing_reference",
                               "font definition is unavailable");
    if (!visitedFonts.insert(font->id.Canonical()).second)
      continue;
    status = Content::ValidatePresentationFontPayload(*font);
    if (!status)
      return status;
    AppendAllRequirements(font->requirements, requirements);
    if (font->fallback.has_value())
    {
      status = RequireReferenced(resolved, *font->fallback, Content::PresentationFontFamily, "font fallback");
      if (!status)
        return status;
      fontQueue.push_back(FindFont(resolved, font->fallback->target));
    }
  }
  if (requirements.size() > MaxNegotiatedRequirements)
    return LimitError("Presentation show declares too many capability requirements");
  return Core::Status::Ok();
}

std::vector<std::uint32_t> CollectAnimationHoldTotals(const Content::PresentationAnimationDefinition& animation,
                                                      std::size_t& activeIndex, std::uint64_t elapsed)
{
  std::vector<std::uint32_t> holds;
  holds.reserve(animation.frames.size());
  std::uint64_t total = 0;
  for (const Content::PresentationAnimationFrame& frame : animation.frames)
  {
    holds.push_back(static_cast<std::uint32_t>(frame.holdTicks));
    total += static_cast<std::uint64_t>(frame.holdTicks);
  }
  std::uint64_t cursor = animation.loop && total > 0 ? elapsed % total : elapsed;
  activeIndex = holds.empty() ? 0 : holds.size() - 1u;
  std::uint64_t accumulated = 0;
  for (std::size_t index = 0; index < holds.size(); ++index)
  {
    accumulated += holds[index];
    if (cursor < accumulated)
    {
      activeIndex = index;
      break;
    }
  }
  return holds;
}

std::vector<std::string> WrapText(const std::vector<std::uint32_t>& codePoints, std::int32_t maxWidth,
                                  std::int32_t maxLines, bool& overflow)
{
  std::vector<std::string> lines;
  overflow = false;
  const std::size_t widthLimit = maxWidth <= 0 ? 1u : static_cast<std::size_t>(maxWidth);
  std::size_t start = 0;
  while (true)
  {
    const std::size_t limit = std::min(codePoints.size(), start + widthLimit);
    std::size_t end = limit;
    bool explicitBreak = false;
    for (std::size_t index = start; index < limit; ++index)
    {
      if (codePoints[index] == '\n')
      {
        end = index;
        explicitBreak = true;
        break;
      }
    }
    lines.push_back(EncodeUTF8(codePoints, start, end));
    if (explicitBreak)
    {
      start = end + 1u;
      if (start == codePoints.size())
      {
        lines.push_back({});
        break;
      }
      continue;
    }
    if (end >= codePoints.size())
      break;
    start = end;
  }
  if (static_cast<std::int32_t>(lines.size()) > maxLines)
    overflow = true;
  return lines;
}

bool FontCovers(const Content::PresentationFontDefinition& font, const std::vector<std::uint32_t>& codePoints)
{
  for (const std::uint32_t codePoint : codePoints)
  {
    if (codePoint == '\n')
      continue;
    bool found = false;
    for (const Content::PresentationGlyphRange& range : font.glyphRanges)
      if (codePoint >= range.first && codePoint <= range.last)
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
  bool fallbackUsed{false};
};

Core::Status ResolveTextLocale(const Content::PresentationTextDefinition& definition,
                               const Content::PresentationShowDefinition& show, std::string_view requested,
                               TextResolution& out)
{
  auto entryFor = [&](std::string_view locale) -> const std::string*
  {
    for (const Content::PresentationTextEntry& entry : definition.entries)
      if (entry.locale == locale)
        return &entry.text;
    return nullptr;
  };
  auto candidate = [&](std::string_view locale, bool fallback) -> bool
  {
    if (locale.empty())
      return false;
    if (locale == definition.defaultLocale)
    {
      out.locale = definition.defaultLocale;
      out.text = &definition.defaultText;
      out.fallbackUsed = fallback;
      return true;
    }
    const std::string* text = entryFor(locale);
    if (text == nullptr)
      return false;
    out.locale = std::string(locale);
    out.text = text;
    out.fallbackUsed = fallback;
    return true;
  };
  if (requested.empty())
    requested = definition.defaultLocale;
  if (candidate(requested, false))
    return Core::Status::Ok();
  const std::vector<std::string> declaredFallbacks = {definition.fallbackLocale, show.fallbackLocale};
  for (const std::string& locale : declaredFallbacks)
    if (!locale.empty() && locale != requested && candidate(locale, true))
      return Core::Status::Ok();
  return PresentationError(Core::ErrorCategory::Validation, "presentation.locale_unavailable",
                           "Text '" + definition.key + "' has no entry for locale '" + std::string(requested) +
                             "' and no declared fallback satisfies it");
}

} // namespace

const char* ToString(DisplayItemKind kind) noexcept
{
  switch (kind)
  {
    case DisplayItemKind::SceneLayer:
      return "scene_layer";
    case DisplayItemKind::ObservationEntity:
      return "observation_entity";
    case DisplayItemKind::Text:
      return "text";
    case DisplayItemKind::UIElement:
      return "ui_element";
  }
  return "scene_layer";
}

HeadlessRecordingProvider::HeadlessRecordingProvider(ProviderDeclaration declaration, std::size_t maxFrames)
    : declaration_(std::move(declaration)), maxFrames_(maxFrames)
{
}

std::string_view HeadlessRecordingProvider::Name() const noexcept
{
  return declaration_.name;
}

const ProviderDeclaration& HeadlessRecordingProvider::Declaration() const noexcept
{
  return declaration_;
}

Core::Status HeadlessRecordingProvider::Present(const PresentationFrame& frame)
{
  for (const auto& retired : retiredScenes_)
  {
    if (retired.first.Canonical() == frame.scene && frame.sceneEpoch <= retired.second)
    {
      return PresentationError(Core::ErrorCategory::Refused, "presentation.stale_scene",
                               "Frame references retired presentation scene '" + frame.scene + "' epoch " +
                                 std::to_string(frame.sceneEpoch));
    }
  }
  if (frames_.size() >= maxFrames_)
    return LimitError("Presentation provider frame record limit reached");
  frames_.push_back(frame);
  const std::string chain = std::to_string(digest_) + ":" + std::to_string(frames_.size()) + "\n" + FrameText(frame);
  digest_ = Core::FNV1a64(chain);
  return Core::Status::Ok();
}

Core::Status HeadlessRecordingProvider::RetireScene(const Content::ContentID& scene, std::uint64_t retiredEpoch)
{
  retiredScenes_.emplace_back(scene, retiredEpoch);
  return Core::Status::Ok();
}

const std::vector<PresentationFrame>& HeadlessRecordingProvider::Frames() const noexcept
{
  return frames_;
}

const std::vector<std::pair<Content::ContentID, std::uint64_t>>&
HeadlessRecordingProvider::RetiredScenes() const noexcept
{
  return retiredScenes_;
}

void HeadlessRecordingProvider::Clear() noexcept
{
  frames_.clear();
  retiredScenes_.clear();
  digest_ = 0xcbf29ce484222325ULL;
}

std::uint64_t HeadlessRecordingProvider::Digest() const noexcept
{
  return digest_;
}

std::size_t HeadlessRecordingProvider::MaxFrames() const noexcept
{
  return maxFrames_;
}

/// @cond INTERNAL
struct PresentationSession::Plan final
{
  Content::PresentationShowDefinition show{};
};
/// @endcond

PresentationSession::PresentationSession(std::shared_ptr<const Content::ResolvedContent> resolvedContent,
                                         const Content::ContentID& showID, PresentationProvider* provider,
                                         PresentationOptions options, NegotiationResult negotiation)
    : content_(std::move(resolvedContent))
    , showID_(showID)
    , provider_(provider)
    , options_(std::move(options))
    , negotiation_(std::move(negotiation))
{
}

PresentationSession::~PresentationSession() = default;

Core::Status PresentationSession::Create(std::shared_ptr<const Content::ResolvedContent> resolvedContent,
                                         const Content::ContentID& showID, PresentationProvider& provider,
                                         PresentationOptions options, std::unique_ptr<PresentationSession>& out)
{
  if (resolvedContent == nullptr)
    return PresentationError(Core::ErrorCategory::Validation, "content.missing",
                             "Presentation session requires resolved content");
  if (resolvedContent->Revision().empty())
    return PresentationError(Core::ErrorCategory::Validation, "content.empty_revision",
                             "Resolved content has an empty semantic revision");
  if (!showID.Valid() || showID.Family().Value() != Content::PresentationShowFamily)
    return PresentationError(Core::ErrorCategory::Validation, "presentation.invalid_show",
                             "Presentation show identity must use family 'presentation.show'");
  const Content::ContentDefinition* definition = resolvedContent->Find(showID);
  const auto* show = definition == nullptr ? nullptr : std::get_if<Content::PresentationShowDefinition>(definition);
  if (show == nullptr)
    return PresentationError(Core::ErrorCategory::Validation, "presentation.missing_show",
                             "Presentation show '" + showID.Canonical() + "' is missing or unavailable");
  Core::Status status = Content::ValidatePresentationShowPayload(*show);
  if (!status)
    return status;
  std::vector<Content::PresentationCapabilityRequirement> requirements;
  status = ValidateContentReachable(*resolvedContent, *show, requirements);
  if (!status)
    return status;
  ProviderDeclaration declaration = provider.Declaration();
  status = NormalizeAndValidateProvider(declaration);
  if (!status)
    return status;
  if (options.locale.empty())
    options.locale = show->defaultLocale;
  status = Content::ValidatePresentationLocale(options.locale);
  if (!status)
    return status;
  if (!show->fallbackLocale.empty())
  {
    status = Content::ValidatePresentationLocale(show->fallbackLocale);
    if (!status)
      return status;
  }
  NegotiationResult negotiation = NegotiateCapabilities(std::move(requirements), declaration);
  if (!negotiation.accepted)
    return ValidateNegotiationStatus(negotiation);
  auto session = std::unique_ptr<PresentationSession>(
    new PresentationSession(std::move(resolvedContent), showID, &provider, std::move(options), std::move(negotiation)));
  session->providerName_ = declaration.name;
  session->plan_ = std::make_unique<Plan>();
  session->plan_->show = *show;
  out = std::move(session);
  return Core::Status::Ok();
}

const Content::ContentID& PresentationSession::ShowID() const noexcept
{
  return showID_;
}

const std::string& PresentationSession::Locale() const noexcept
{
  return options_.locale;
}

const NegotiationResult& PresentationSession::Negotiation() const noexcept
{
  return negotiation_;
}

std::string_view PresentationSession::ProviderName() const noexcept
{
  return providerName_;
}

std::uint64_t PresentationSession::EvaluationCount() const noexcept
{
  return evaluationCount_;
}

bool PresentationSession::Retired() const noexcept
{
  return retired_;
}

const std::vector<SceneRetirement>& PresentationSession::SceneHistory() const noexcept
{
  return sceneHistory_;
}

std::vector<NegotiationEntry> PresentationSession::FallbackEntries() const
{
  std::vector<NegotiationEntry> out;
  for (const NegotiationEntry& entry : negotiation_.entries)
    if (entry.status == NegotiationStatus::Fallback)
      out.push_back(entry);
  return out;
}

Core::Status PresentationSession::EvaluateTexts(const PresentationObservation& observation,
                                                PresentationFrame& frame) const
{
  (void)observation;
  const Content::PresentationShowDefinition& show = plan_->show;
  std::size_t totalBytes = 0;
  for (const Content::ContentReference& textRef : show.texts)
  {
    const Content::PresentationTextDefinition* definition = FindText(*content_, textRef.target);
    if (definition == nullptr)
      return PresentationError(Core::ErrorCategory::Validation, "presentation.missing_reference",
                               "Show references unavailable text '" + textRef.target.Canonical() + "'");
    TextResolution resolution;
    Core::Status status = ResolveTextLocale(*definition, show, options_.locale, resolution);
    if (!status)
      return status;
    const std::string& textValue = *resolution.text;
    totalBytes += textValue.size();
    if (totalBytes > options_.limits.maxTextBytes)
      return LimitError("Presentation frame resolved text exceeds configured byte limit");
    std::vector<std::uint32_t> codePoints;
    if (!DecodeUTF8(textValue, codePoints))
      return PresentationError(Core::ErrorCategory::Validation, "presentation.invalid_utf8",
                               "Text '" + definition->key + "' contains invalid UTF-8");
    ResolvedText resolved;
    resolved.id = definition->id;
    resolved.key = definition->key;
    resolved.family = Content::ToString(definition->executionFamily);
    resolved.locale = resolution.locale;
    resolved.fallbackUsed = resolution.fallbackUsed;
    resolved.text = textValue;
    resolved.codePoints = static_cast<std::uint32_t>(codePoints.size());
    const Content::ContentReference* fontReference = definition->font.has_value() ? &(*definition->font)
                                                     : show.font.has_value()      ? &(*show.font)
                                                                                  : nullptr;
    if (fontReference != nullptr)
    {
      const Content::PresentationFontDefinition* primary = FindFont(*content_, fontReference->target);
      if (primary == nullptr)
        return PresentationError(Core::ErrorCategory::Validation, "presentation.missing_reference",
                                 "Text font '" + fontReference->target.Canonical() + "' is unavailable");
      std::vector<const Content::PresentationFontDefinition*> chain;
      std::set<std::string> seen;
      const Content::PresentationFontDefinition* current = primary;
      while (true)
      {
        if (chain.size() >= options_.limits.maxFontFallbackDepth)
          return LimitError("Font fallback chain exceeds configured depth");
        if (!seen.insert(current->id.Canonical()).second)
          return PresentationError(Core::ErrorCategory::Validation, "presentation.font_fallback_cycle",
                                   "Font fallback chain contains a cycle at '" + current->id.Canonical() + "'");
        chain.push_back(current);
        if (!current->fallback.has_value())
          break;
        current = FindFont(*content_, current->fallback->target);
        if (current == nullptr)
          return PresentationError(Core::ErrorCategory::Validation, "presentation.missing_reference",
                                   "Font fallback '" + primary->id.Canonical() + "' is unavailable");
      };
      const Content::PresentationFontDefinition* selected = nullptr;
      for (const Content::PresentationFontDefinition* candidate : chain)
      {
        if (FontCovers(*candidate, codePoints))
        {
          selected = candidate;
          break;
        }
      }
      if (selected == nullptr)
      {
        std::string detail;
        for (const std::uint32_t codePoint : codePoints)
        {
          if (codePoint == '\n')
            continue;
          bool covered = false;
          for (const Content::PresentationFontDefinition* candidate : chain)
          {
            for (const Content::PresentationGlyphRange& range : candidate->glyphRanges)
              if (codePoint >= range.first && codePoint <= range.last)
              {
                covered = true;
                break;
              }
            if (covered)
              break;
          }
          if (!covered)
          {
            detail = " U+" + std::to_string(codePoint);
            break;
          }
        }
        return PresentationError(Core::ErrorCategory::Validation, "presentation.glyph_unavailable",
                                 "Text '" + definition->key + "' requires an uncovered glyph" + detail +
                                   " across its font fallback chain");
      }
      resolved.font = selected->id;
      resolved.fontFallbackUsed = selected->id != primary->id;
    }
    bool overflow = false;
    resolved.lines = WrapText(codePoints, definition->maxWidth, definition->maxLines, overflow);
    if (overflow)
      return PresentationError(Core::ErrorCategory::Validation, "presentation.text_overflow",
                               "Text '" + definition->key + "' exceeds its logical line limit");
    frame.texts.push_back(std::move(resolved));
  }
  return Core::Status::Ok();
}

Core::Status PresentationSession::EvaluateScene(const PresentationObservation& observation,
                                                std::uint64_t presentationTick, std::uint64_t sceneEnterTick,
                                                PresentationFrame& frame) const
{
  const Content::PresentationShowDefinition& show = plan_->show;
  const Content::PresentationSceneDefinition* scene = FindScene(*content_, show.scene.target);
  if (scene == nullptr)
    return PresentationError(Core::ErrorCategory::Validation, "presentation.missing_reference",
                             "Show scene '" + show.scene.target.Canonical() + "' is unavailable");
  frame.backdropColor = scene->backdropColor;
  const std::int32_t transitionTicks = scene->transition.ticks;
  std::int64_t elapsed =
    presentationTick >= sceneEnterTick ? static_cast<std::int64_t>(presentationTick - sceneEnterTick) : 0;
  if (transitionTicks > 0)
    elapsed = std::min<std::int64_t>(elapsed, transitionTicks);
  else
    elapsed = 0;
  frame.transition.kind = Content::ToString(scene->transition.kind);
  frame.transition.ticks = transitionTicks;
  frame.transition.elapsedTicks = static_cast<std::int32_t>(elapsed);
  frame.transition.progressPermille =
    transitionTicks <= 0 ? 1000 : static_cast<std::int32_t>(elapsed * 1000 / transitionTicks);
  auto findEntity = [&](std::string_view id) -> const PresentationEntityObservation*
  {
    for (const PresentationEntityObservation& entity : observation.entities)
      if (entity.id == id)
        return &entity;
    return nullptr;
  };
  std::size_t itemCount = 0;
  for (const Content::PresentationLayerDefinition& layer : scene->layers)
  {
    if (itemCount >= options_.limits.maxDisplayItems)
      return LimitError("Presentation display list exceeds configured item limit");
    DisplayItem item;
    item.kind = DisplayItemKind::SceneLayer;
    item.order = layer.order;
    item.source = layer.name;
    item.opacity = layer.opacity;
    item.parallax = layer.parallax;
    item.blend = Content::ToString(layer.blend);
    if (layer.effect != Content::PresentationEffectKind::None)
    {
      item.effect = Content::ToString(layer.effect);
      item.effectParam1 = layer.effectParam1;
      item.effectParam2 = layer.effectParam2;
    }
    item.clipped = layer.hasClip;
    item.clip = LogicalRect{layer.clipX, layer.clipY, layer.clipWidth, layer.clipHeight};
    item.visible = layer.visible;
    const Content::PresentationVisualDefinition* visual = nullptr;
    if (layer.animation.has_value())
    {
      const Content::PresentationAnimationDefinition* animation = FindAnimation(*content_, layer.animation->target);
      if (animation == nullptr)
        return PresentationError(Core::ErrorCategory::Validation, "presentation.missing_reference",
                                 "Layer animation '" + layer.animation->target.Canonical() + "' is unavailable");
      const std::uint64_t animationElapsed = presentationTick >= sceneEnterTick ? presentationTick - sceneEnterTick : 0;
      std::size_t activeIndex = 0;
      (void)CollectAnimationHoldTotals(*animation, activeIndex, animationElapsed);
      item.animation = animation->id.Canonical();
      item.animationFrame = static_cast<std::uint32_t>(activeIndex);
      const Content::ContentReference& visualRef = animation->frames[activeIndex].visual;
      item.resource = visualRef.target.Canonical();
      visual = FindVisual(*content_, visualRef.target);
    }
    else if (layer.visual.has_value())
    {
      item.resource = layer.visual->target.Canonical();
      visual = FindVisual(*content_, layer.visual->target);
    }
    if (visual != nullptr)
    {
      item.width = visual->width;
      item.height = visual->height;
    }
    const PresentationEntityObservation* entity = findEntity(layer.name);
    const std::int64_t baseX = static_cast<std::int64_t>(layer.x) + (entity != nullptr ? entity->position.x : 0);
    const std::int64_t baseY = static_cast<std::int64_t>(layer.y) + (entity != nullptr ? entity->position.y : 0);
    const std::int64_t cameraX = static_cast<std::int64_t>(scene->camera.x) * layer.parallax / 100;
    const std::int64_t cameraY = static_cast<std::int64_t>(scene->camera.y) * layer.parallax / 100;
    item.position = LogicalPosition{ClampI32(baseX - cameraX), ClampI32(baseY - cameraY)};
    if (entity != nullptr)
    {
      item.state = entity->state;
      item.visible = item.visible && entity->visible;
    }
    frame.displayList.push_back(std::move(item));
    ++itemCount;
  }
  for (const PresentationEntityObservation& entity : observation.entities)
  {
    bool bound = false;
    for (const Content::PresentationLayerDefinition& layer : scene->layers)
      if (layer.name == entity.id)
      {
        bound = true;
        break;
      }
    if (bound)
      continue;
    if (itemCount >= options_.limits.maxDisplayItems)
      return LimitError("Presentation display list exceeds configured item limit");
    DisplayItem item;
    item.kind = DisplayItemKind::ObservationEntity;
    item.order = 900;
    item.source = entity.id;
    const std::int64_t cameraX = static_cast<std::int64_t>(scene->camera.x);
    const std::int64_t cameraY = static_cast<std::int64_t>(scene->camera.y);
    item.position = LogicalPosition{ClampI32(static_cast<std::int64_t>(entity.position.x) - cameraX),
                                    ClampI32(static_cast<std::int64_t>(entity.position.y) - cameraY)};
    item.blend = "alpha";
    item.visible = entity.visible;
    item.state = entity.kind + ":" + entity.state;
    frame.displayList.push_back(std::move(item));
    ++itemCount;
  }
  const Content::PresentationUIDefinition* ui = FindUI(*content_, show.ui.target);
  if (ui == nullptr)
    return PresentationError(Core::ErrorCategory::Validation, "presentation.missing_reference",
                             "Show UI '" + show.ui.target.Canonical() + "' is unavailable");
  frame.ui.layout = ui->id.Canonical();
  std::string focus = ui->initialFocus;
  if (!observation.focusedElement.empty())
  {
    bool exists = false;
    bool focusable = false;
    for (const Content::PresentationUIElementDefinition& element : ui->elements)
      if (element.name == observation.focusedElement)
      {
        exists = true;
        focusable = element.focusable && element.visible;
        break;
      }
    if (!exists)
      return PresentationError(Core::ErrorCategory::Validation, "presentation.unknown_focus",
                               "Requested focus element '" + observation.focusedElement + "' does not exist");
    if (!focusable)
      return PresentationError(Core::ErrorCategory::Validation, "presentation.invalid_focus",
                               "Requested focus element '" + observation.focusedElement + "' is not focusable");
    focus = observation.focusedElement;
  }
  frame.ui.focus = focus;
  frame.ui.selected = focus;
  for (const Content::PresentationUIElementDefinition& element : ui->elements)
  {
    if (element.focusable && element.visible)
      frame.ui.focusable.push_back(element.name);
    if (itemCount >= options_.limits.maxDisplayItems)
      return LimitError("Presentation display list exceeds configured item limit");
    DisplayItem item;
    item.kind = DisplayItemKind::UIElement;
    item.order = element.order;
    item.source = element.name;
    item.resource = element.visual.has_value() ? element.visual->target.Canonical() : std::string{};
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
      item.state += (item.state.empty() ? "text=" : " text=") + element.text->target.Canonical();
    frame.displayList.push_back(std::move(item));
    ++itemCount;
  }
  for (std::size_t index = 0; index < frame.texts.size(); ++index)
  {
    if (itemCount >= options_.limits.maxDisplayItems)
      return LimitError("Presentation display list exceeds configured item limit");
    const ResolvedText& text = frame.texts[index];
    DisplayItem item;
    item.kind = DisplayItemKind::Text;
    item.order = 1000 + static_cast<std::int32_t>(index);
    item.source = text.key;
    item.resource = text.id.Canonical();
    item.width = text.lines.empty() ? 0 : static_cast<std::int32_t>(text.lines.front().size());
    item.height = static_cast<std::int32_t>(text.lines.size());
    item.blend = "alpha";
    item.state = text.family + ":" + text.locale;
    frame.displayList.push_back(std::move(item));
    ++itemCount;
  }
  std::sort(frame.displayList.begin(), frame.displayList.end(),
            [](const DisplayItem& first, const DisplayItem& second)
            {
              return std::tie(first.order, first.kind, first.source, first.resource, first.state, first.position.x,
                              first.position.y) < std::tie(second.order, second.kind, second.source, second.resource,
                                                           second.state, second.position.x, second.position.y);
            });
  if (frame.displayList.size() > options_.limits.maxDisplayItems)
    return LimitError("Presentation display list exceeds configured item limit");
  return Core::Status::Ok();
}

Core::Status PresentationSession::EvaluateAudio(const PresentationObservation& observation,
                                                std::uint64_t presentationTick, PresentationFrame& frame) const
{
  (void)observation;
  const Content::PresentationCueDefinition* cue = FindCue(*content_, plan_->show.cue.target);
  if (cue == nullptr)
    return PresentationError(Core::ErrorCategory::Validation, "presentation.missing_reference",
                             "Show cue timeline is unavailable");
  if (cue->entries.size() > options_.limits.maxTimelineEvents)
    return LimitError("Presentation audio timeline exceeds configured event limit");
  for (const Content::PresentationCueEntry& entry : cue->entries)
  {
    AudioTimelineEvent event;
    event.tick = static_cast<std::uint64_t>(entry.tick);
    event.action = Content::ToString(entry.action);
    if (entry.audio.has_value())
    {
      const Content::PresentationAudioDefinition* audio = FindAudio(*content_, entry.audio->target);
      if (audio == nullptr)
        return PresentationError(Core::ErrorCategory::Validation, "presentation.missing_reference",
                                 "Cue audio '" + entry.audio->target.Canonical() + "' is unavailable");
      event.audio = audio->id.Canonical();
      if ((entry.action == Content::PresentationCueAction::PlayMusic ||
           entry.action == Content::PresentationCueAction::FadeMusic ||
           entry.action == Content::PresentationCueAction::StopMusic) &&
          audio->kind != Content::PresentationAudioKind::Music)
        return PresentationError(Core::ErrorCategory::Validation, "presentation.audio_kind_mismatch",
                                 "Music cue references non-music resource '" + audio->id.Canonical() + "'");
      if ((entry.action == Content::PresentationCueAction::PlaySfx ||
           entry.action == Content::PresentationCueAction::StopSfx) &&
          audio->kind != Content::PresentationAudioKind::SoundEffect)
        return PresentationError(Core::ErrorCategory::Validation, "presentation.audio_kind_mismatch",
                                 "Sound cue references non-sound-effect resource '" + audio->id.Canonical() + "'");
    }
    event.gain = entry.gain;
    event.durationTicks = entry.durationTicks;
    event.loop = entry.loop;
    event.applied = event.tick <= presentationTick;
    frame.timeline.push_back(event);
  }
  for (const Content::PresentationCueEntry& entry : cue->entries)
  {
    if (static_cast<std::uint64_t>(entry.tick) > presentationTick)
      continue;
    const std::string target = entry.audio.has_value() ? entry.audio->target.Canonical() : std::string{};
    switch (entry.action)
    {
      case Content::PresentationCueAction::PlayMusic:
        frame.audio.activeMusic = target;
        frame.audio.musicGain = entry.gain;
        frame.audio.musicLoop = entry.loop;
        break;
      case Content::PresentationCueAction::StopMusic:
        frame.audio.activeMusic.clear();
        frame.audio.musicLoop = false;
        break;
      case Content::PresentationCueAction::FadeMusic:
        frame.audio.musicGain = entry.gain;
        break;
      case Content::PresentationCueAction::PlaySfx:
        frame.audio.activeSfx = target;
        frame.audio.sfxGain = entry.gain;
        frame.audio.sfxLoop = entry.loop;
        break;
      case Content::PresentationCueAction::StopSfx:
        frame.audio.activeSfx.clear();
        frame.audio.sfxLoop = false;
        break;
      case Content::PresentationCueAction::SetGain:
        if (!frame.audio.activeMusic.empty())
          frame.audio.musicGain = entry.gain;
        if (!frame.audio.activeSfx.empty())
          frame.audio.sfxGain = entry.gain;
        break;
    }
  }
  return Core::Status::Ok();
}

Core::Status PresentationSession::Evaluate(const PresentationObservation& observation, std::uint64_t presentationTick,
                                           PresentationFrame& out)
{
  if (retired_)
    return PresentationError(Core::ErrorCategory::Refused, "presentation.session_retired",
                             "Presentation session was retired");
  if (observation.entities.size() > options_.limits.maxObservationEntities)
    return LimitError("Presentation observation exceeds configured entity limit");
  if (observation.signals.size() > options_.limits.maxSignals)
    return LimitError("Presentation observation exceeds configured signal limit");
  for (const std::string& signal : observation.signals)
  {
    Core::Status status = ValidateCapabilityToken(signal);
    if (!status)
      return status;
  }
  const bool sceneChanges = !hasActiveScene_ || observation.sceneKey != activeSceneKey_;
  const std::uint64_t nextEpoch = sceneChanges ? sceneEpoch_ + 1u : sceneEpoch_;
  const std::uint64_t nextEnterTick = sceneChanges ? presentationTick : sceneEnterTick_;
  PresentationFrame frame;
  frame.presentationTick = presentationTick;
  frame.logicalTick = observation.logicalTick;
  frame.show = showID_.Canonical();
  frame.scene = plan_->show.scene.target.Canonical();
  frame.sceneKey = observation.sceneKey;
  frame.sceneEpoch = nextEpoch;
  frame.signals = observation.signals;
  Core::Status status = EvaluateTexts(observation, frame);
  if (status)
    status = EvaluateScene(observation, presentationTick, nextEnterTick, frame);
  if (status)
    status = EvaluateAudio(observation, presentationTick, frame);
  if (!status)
    return status;
  if (sceneChanges && hasActiveScene_)
  {
    status = provider_->RetireScene(activeScene_, sceneEpoch_);
    if (!status)
      return status;
    sceneHistory_.push_back(SceneRetirement{activeSceneKey_, activeScene_, sceneEpoch_, presentationTick});
  }
  status = provider_->Present(frame);
  if (!status)
    return status;
  if (sceneChanges)
  {
    activeSceneKey_ = observation.sceneKey;
    activeScene_ = plan_->show.scene.target;
    sceneEpoch_ = nextEpoch;
    sceneEnterTick_ = nextEnterTick;
    hasActiveScene_ = true;
  }
  lastTick_ = presentationTick;
  ++evaluationCount_;
  out = std::move(frame);
  return Core::Status::Ok();
}

Core::Status PresentationSession::Retire()
{
  if (retired_)
    return Core::Status::Ok();
  if (hasActiveScene_)
  {
    Core::Status status = provider_->RetireScene(activeScene_, sceneEpoch_);
    if (!status)
      return status;
    sceneHistory_.push_back(SceneRetirement{activeSceneKey_, activeScene_, sceneEpoch_, lastTick_});
    hasActiveScene_ = false;
  }
  retired_ = true;
  return Core::Status::Ok();
}

std::string FrameText(const PresentationFrame& frame)
{
  std::string out = "ct-presentation-frame-v1\n";
  out += "frame tick=" + std::to_string(frame.presentationTick) + " logical_tick=" + std::to_string(frame.logicalTick) +
         " show=" + frame.show + " scene=" + frame.scene + " scene_key=" + EscapeField(frame.sceneKey) +
         " epoch=" + std::to_string(frame.sceneEpoch) + "\n";
  out += "transition kind=" + frame.transition.kind + " ticks=" + std::to_string(frame.transition.ticks) +
         " elapsed=" + std::to_string(frame.transition.elapsedTicks) +
         " progress=" + std::to_string(frame.transition.progressPermille) + " backdrop=" + frame.backdropColor + "\n";
  for (const DisplayItem& item : frame.displayList)
  {
    out += "item kind=" + std::string(ToString(item.kind)) + " order=" + std::to_string(item.order) +
           " source=" + EscapeField(item.source) + " resource=" + item.resource +
           " pos=" + std::to_string(item.position.x) + "," + std::to_string(item.position.y) +
           " size=" + std::to_string(item.width) + "x" + std::to_string(item.height) +
           " opacity=" + std::to_string(item.opacity) + " parallax=" + std::to_string(item.parallax) +
           " blend=" + item.blend + " effect=" + (item.effect.empty() ? std::string("none") : item.effect) +
           " p1=" + std::to_string(item.effectParam1) + " p2=" + std::to_string(item.effectParam2);
    if (item.clipped)
      out += " clip=" + std::to_string(item.clip.x) + "," + std::to_string(item.clip.y) + "," +
             std::to_string(item.clip.width) + "," + std::to_string(item.clip.height);
    out += " visible=" + std::string(item.visible ? "1" : "0") + " focusable=" + (item.focusable ? "1" : "0") +
           " focused=" + (item.focused ? "1" : "0") +
           " action=" + (item.action.empty() ? std::string("none") : item.action) +
           " state=" + EscapeField(item.state) +
           " animation=" + (item.animation.empty() ? std::string("none") : item.animation) +
           " frame=" + std::to_string(item.animationFrame) + "\n";
  }
  for (const ResolvedText& text : frame.texts)
  {
    out += "text id=" + text.id.Canonical() + " key=" + EscapeField(text.key) + " family=" + text.family +
           " locale=" + text.locale + " fallback=" + (text.fallbackUsed ? "1" : "0") +
           " value=" + EscapeField(text.text) +
           " font=" + (text.font.Valid() ? text.font.Canonical() : std::string("none")) +
           " font_fallback=" + (text.fontFallbackUsed ? "1" : "0") + " codepoints=" + std::to_string(text.codePoints) +
           " lines=" + std::to_string(text.lines.size()) + "\n";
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
           " gain=" + std::to_string(event.gain) + " duration=" + std::to_string(event.durationTicks) +
           " loop=" + (event.loop ? "1" : "0") + " applied=" + (event.applied ? "1" : "0") + "\n";
  }
  out += "audio_state music=" + (frame.audio.activeMusic.empty() ? std::string("none") : frame.audio.activeMusic) +
         " music_gain=" + std::to_string(frame.audio.musicGain) + " music_loop=" + (frame.audio.musicLoop ? "1" : "0") +
         " sfx=" + (frame.audio.activeSfx.empty() ? std::string("none") : frame.audio.activeSfx) +
         " sfx_gain=" + std::to_string(frame.audio.sfxGain) + " sfx_loop=" + (frame.audio.sfxLoop ? "1" : "0") + "\n";
  for (const std::string& signal : frame.signals)
    out += "signal " + EscapeField(signal) + "\n";
  return out;
}

std::uint64_t FrameFingerprint(const PresentationFrame& frame)
{
  return Core::FNV1a64(FrameText(frame));
}

std::string RetirementText(const std::vector<SceneRetirement>& history)
{
  std::string out = "ct-presentation-retirements-v1\n";
  for (const SceneRetirement& record : history)
    out += "retired scene=" + record.scene.Canonical() + " key=" + EscapeField(record.sceneKey) +
           " epoch=" + std::to_string(record.epoch) + " tick=" + std::to_string(record.tick) + "\n";
  return out;
}

std::uint64_t RetirementFingerprint(const std::vector<SceneRetirement>& history)
{
  return Core::FNV1a64(RetirementText(history));
}

} // namespace CT::Presentation
