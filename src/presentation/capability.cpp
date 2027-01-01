#include <ct/core/hash.hpp>
#include <ct/presentation/capability.hpp>

#include <algorithm>
#include <string>
#include <tuple>
#include <utility>

namespace ct::presentation
{
namespace
{

constexpr std::size_t kMaxCapabilityTokenLength = 64;
constexpr std::size_t kMaxProviderNameLength = 64;
constexpr std::size_t kMaxProviderCapabilities = 256;

core::Status invalid_capability(std::string code, std::string message)
{
  return core::Status::error(core::ErrorCategory::validation, std::move(code), std::move(message));
}

bool valid_token_syntax(std::string_view token) noexcept
{
  if (token.empty() || token.size() > kMaxCapabilityTokenLength || token.front() == '.' || token.back() == '.')
    return false;
  bool segment_has_char = false;
  for (const char character : token)
  {
    if (character == '.')
    {
      if (!segment_has_char)
        return false;
      segment_has_char = false;
      continue;
    }
    if (character == '_' || (character >= 'a' && character <= 'z') || (character >= '0' && character <= '9'))
    {
      segment_has_char = true;
      continue;
    }
    return false;
  }
  return segment_has_char;
}

bool requirement_less(const content::PresentationCapabilityRequirement& first,
                      const content::PresentationCapabilityRequirement& second)
{
  return std::tie(first.capability, first.min_version, first.fallback_capability, first.fallback_version) <
         std::tie(second.capability, second.min_version, second.fallback_capability, second.fallback_version);
}

const ProviderCapability* find_provider_capability(const ProviderDeclaration& provider, std::string_view token)
{
  for (const ProviderCapability& capability : provider.capabilities)
    if (capability.token == token)
      return &capability;
  return nullptr;
}

bool supports(const ProviderDeclaration& provider, std::string_view token, std::uint32_t version, std::uint32_t& out)
{
  const ProviderCapability* capability = find_provider_capability(provider, token);
  if (capability == nullptr || capability->version < version)
    return false;
  out = capability->version;
  return true;
}

} // namespace

const char* to_string(CapabilityCategory category) noexcept
{
  switch (category)
  {
    case CapabilityCategory::core:
      return "core";
    case CapabilityCategory::standardized:
      return "standardized";
    case CapabilityCategory::optional:
      return "optional";
    case CapabilityCategory::content_required:
      return "content_required";
  }
  return "core";
}

const std::vector<CapabilityDescriptor>& builtin_capabilities()
{
  static const std::vector<CapabilityDescriptor> kCatalog = {
    {"core.audio_cue", 1, CapabilityCategory::core},
    {"core.color", 1, CapabilityCategory::core},
    {"core.layers", 1, CapabilityCategory::core},
    {"core.text", 1, CapabilityCategory::core},
    {"core.ui", 1, CapabilityCategory::core},
    {"modern.additional_layers", 1, CapabilityCategory::optional},
    {"modern.dynamic_lighting", 1, CapabilityCategory::optional},
    {"modern.high_gain_mixing", 1, CapabilityCategory::optional},
    {"modern.high_resolution", 1, CapabilityCategory::optional},
    {"modern.multi_locale", 1, CapabilityCategory::optional},
    {"modern.palette_animation", 1, CapabilityCategory::optional},
    {"modern.parallax", 1, CapabilityCategory::optional},
    {"modern.particles", 1, CapabilityCategory::optional},
    {"modern.programmable_effects", 1, CapabilityCategory::optional},
    {"modern.widescreen", 1, CapabilityCategory::optional},
    {"standard.camera", 1, CapabilityCategory::standardized},
    {"standard.clip_region", 1, CapabilityCategory::standardized},
    {"standard.proportional_text", 1, CapabilityCategory::standardized},
    {"standard.sequence_audio", 1, CapabilityCategory::standardized},
    {"standard.transitions", 1, CapabilityCategory::standardized},
    {"standard.true_color", 1, CapabilityCategory::standardized},
    {"standard.utf8_text", 1, CapabilityCategory::standardized},
  };
  return kCatalog;
}

std::optional<CapabilityDescriptor> find_builtin_capability(std::string_view token)
{
  for (const CapabilityDescriptor& descriptor : builtin_capabilities())
    if (descriptor.token == token)
      return descriptor;
  return std::nullopt;
}

CapabilityCategory categorize_capability(std::string_view token) noexcept
{
  const std::optional<CapabilityDescriptor> descriptor = find_builtin_capability(token);
  return descriptor.has_value() ? descriptor->category : CapabilityCategory::content_required;
}

core::Status validate_capability_token(std::string_view token)
{
  if (!valid_token_syntax(token))
    return invalid_capability("presentation.invalid_capability_token",
                              "Capability token must be a bounded lowercase dot-separated token");
  return core::Status::ok();
}

core::Status normalize_and_validate_provider(ProviderDeclaration& declaration)
{
  if (declaration.name.empty() || declaration.name.size() > kMaxProviderNameLength)
    return invalid_capability("presentation.invalid_provider", "Provider name must be non-empty and bounded");
  for (const char character : declaration.name)
  {
    const unsigned char value = static_cast<unsigned char>(character);
    if (value < 0x20u || value == 0x7Fu)
      return invalid_capability("presentation.invalid_provider", "Provider name contains a control byte");
  }
  if (declaration.capabilities.size() > kMaxProviderCapabilities)
    return core::Status::error(core::ErrorCategory::resource_exhausted, "presentation.limit_exceeded",
                               "Provider declares too many capabilities");
  for (const ProviderCapability& capability : declaration.capabilities)
  {
    if (!valid_token_syntax(capability.token))
      return invalid_capability("presentation.invalid_capability_token",
                                "Provider declares a malformed capability token");
    if (capability.version == 0)
      return invalid_capability("presentation.invalid_provider", "Provider capability version must be positive");
  }
  std::sort(declaration.capabilities.begin(), declaration.capabilities.end(),
            [](const ProviderCapability& first, const ProviderCapability& second)
            { return first.token < second.token; });
  for (std::size_t index = 1; index < declaration.capabilities.size(); ++index)
    if (declaration.capabilities[index - 1].token == declaration.capabilities[index].token)
      return invalid_capability("presentation.invalid_provider", "Provider declares duplicate capability '" +
                                                                   declaration.capabilities[index].token + "'");
  return core::Status::ok();
}

const char* to_string(NegotiationStatus status) noexcept
{
  switch (status)
  {
    case NegotiationStatus::supported:
      return "supported";
    case NegotiationStatus::fallback:
      return "fallback";
    case NegotiationStatus::refused_missing:
      return "refused_missing";
    case NegotiationStatus::refused_version:
      return "refused_version";
    case NegotiationStatus::invalid:
      return "invalid";
  }
  return "invalid";
}

NegotiationResult negotiate_capabilities(std::vector<content::PresentationCapabilityRequirement> requirements,
                                         const ProviderDeclaration& provider)
{
  NegotiationResult result;
  std::sort(requirements.begin(), requirements.end(), requirement_less);
  result.accepted = true;
  for (const content::PresentationCapabilityRequirement& requirement : requirements)
  {
    NegotiationEntry entry;
    entry.requirement = requirement;
    std::uint32_t resolved_version = 0;
    const bool requirement_valid =
      valid_token_syntax(requirement.capability) && requirement.min_version > 0 &&
      (requirement.fallback_capability.empty() ||
       (valid_token_syntax(requirement.fallback_capability) && requirement.fallback_version > 0));
    if (!requirement_valid)
    {
      entry.status = NegotiationStatus::invalid;
      result.accepted = false;
      result.entries.push_back(std::move(entry));
      continue;
    }
    if (supports(provider, requirement.capability, requirement.min_version, resolved_version))
    {
      entry.status = NegotiationStatus::supported;
      entry.resolved_token = requirement.capability;
      entry.resolved_version = resolved_version;
    }
    else
    {
      const ProviderCapability* declared = find_provider_capability(provider, requirement.capability);
      const bool missing = declared == nullptr;
      std::uint32_t fallback_version = 0;
      if (!requirement.fallback_capability.empty() &&
          supports(provider, requirement.fallback_capability, requirement.fallback_version, fallback_version))
      {
        entry.status = NegotiationStatus::fallback;
        entry.resolved_token = requirement.fallback_capability;
        entry.resolved_version = fallback_version;
      }
      else
      {
        entry.status = missing ? NegotiationStatus::refused_missing : NegotiationStatus::refused_version;
        result.accepted = false;
      }
    }
    result.entries.push_back(std::move(entry));
  }
  return result;
}

std::string negotiation_text(const NegotiationResult& result)
{
  std::string out = "ct-presentation-capabilities-v1";
  out += result.accepted ? " accepted=1\n" : " accepted=0\n";
  for (const NegotiationEntry& entry : result.entries)
  {
    out += "entry capability=" + entry.requirement.capability + " min=" + std::to_string(entry.requirement.min_version);
    if (!entry.requirement.fallback_capability.empty())
      out += " fallback=" + entry.requirement.fallback_capability +
             " fallback_min=" + std::to_string(entry.requirement.fallback_version);
    out += " status=" + std::string(to_string(entry.status));
    if (!entry.resolved_token.empty())
      out += " resolved=" + entry.resolved_token + " resolved_version=" + std::to_string(entry.resolved_version);
    out.push_back('\n');
  }
  return out;
}

std::uint64_t negotiation_fingerprint(const NegotiationResult& result)
{
  return core::fnv1a64(negotiation_text(result));
}

core::Status negotiation_status(const NegotiationResult& result)
{
  if (result.accepted)
    return core::Status::ok();
  for (const NegotiationEntry& entry : result.entries)
  {
    if (entry.status == NegotiationStatus::invalid)
    {
      return core::Status::error(core::ErrorCategory::validation, "presentation.invalid_capability_token",
                                 "Capability requirement for '" + entry.requirement.capability +
                                   "' is structurally invalid");
    }
    if (entry.status == NegotiationStatus::refused_missing)
    {
      return core::Status::error(core::ErrorCategory::unsupported, "presentation.capability_unsupported",
                                 "Provider does not support required capability '" + entry.requirement.capability +
                                   "' version " + std::to_string(entry.requirement.min_version) +
                                   " and no permitted fallback is available");
    }
  }
  for (const NegotiationEntry& entry : result.entries)
  {
    if (entry.status == NegotiationStatus::refused_version)
    {
      return core::Status::error(core::ErrorCategory::unsupported, "presentation.capability_version_unsupported",
                                 "Provider capability '" + entry.requirement.capability +
                                   "' does not satisfy required version " +
                                   std::to_string(entry.requirement.min_version));
    }
  }
  return core::Status::error(core::ErrorCategory::unsupported, "presentation.capability_unsupported",
                             "Capability negotiation was refused");
}

} // namespace ct::presentation
