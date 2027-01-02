#include <ct/core/hash.hpp>
#include <ct/presentation/capability.hpp>

#include <algorithm>
#include <string>
#include <tuple>
#include <utility>

namespace CT::Presentation
{
namespace
{

constexpr std::size_t MaxCapabilityTokenLength = 64;
constexpr std::size_t MaxProviderNameLength = 64;
constexpr std::size_t MaxProviderCapabilities = 256;

Core::Status InvalidCapability(std::string code, std::string message)
{
  return Core::Status::Error(Core::ErrorCategory::Validation, std::move(code), std::move(message));
}

bool ValidTokenSyntax(std::string_view token) noexcept
{
  if (token.empty() || token.size() > MaxCapabilityTokenLength || token.front() == '.' || token.back() == '.')
    return false;
  bool segmentHasChar = false;
  for (const char character : token)
  {
    if (character == '.')
    {
      if (!segmentHasChar)
        return false;
      segmentHasChar = false;
      continue;
    }
    if (character == '_' || (character >= 'a' && character <= 'z') || (character >= '0' && character <= '9'))
    {
      segmentHasChar = true;
      continue;
    }
    return false;
  }
  return segmentHasChar;
}

bool RequirementLess(const Content::PresentationCapabilityRequirement& first,
                     const Content::PresentationCapabilityRequirement& second)
{
  return std::tie(first.capability, first.minVersion, first.fallbackCapability, first.fallbackVersion) <
         std::tie(second.capability, second.minVersion, second.fallbackCapability, second.fallbackVersion);
}

const ProviderCapability* FindProviderCapability(const ProviderDeclaration& provider, std::string_view token)
{
  for (const ProviderCapability& capability : provider.capabilities)
    if (capability.token == token)
      return &capability;
  return nullptr;
}

bool Supports(const ProviderDeclaration& provider, std::string_view token, std::uint32_t version, std::uint32_t& out)
{
  const ProviderCapability* capability = FindProviderCapability(provider, token);
  if (capability == nullptr || capability->version < version)
    return false;
  out = capability->version;
  return true;
}

} // namespace

const char* ToString(CapabilityCategory category) noexcept
{
  switch (category)
  {
    case CapabilityCategory::Core:
      return "core";
    case CapabilityCategory::Standardized:
      return "standardized";
    case CapabilityCategory::Optional:
      return "optional";
    case CapabilityCategory::ContentRequired:
      return "content_required";
  }
  return "core";
}

const std::vector<CapabilityDescriptor>& BuiltinCapabilities()
{
  static const std::vector<CapabilityDescriptor> Catalog = {
    {"core.audio_cue", 1, CapabilityCategory::Core},
    {"core.color", 1, CapabilityCategory::Core},
    {"core.layers", 1, CapabilityCategory::Core},
    {"core.text", 1, CapabilityCategory::Core},
    {"core.ui", 1, CapabilityCategory::Core},
    {"modern.additional_layers", 1, CapabilityCategory::Optional},
    {"modern.dynamic_lighting", 1, CapabilityCategory::Optional},
    {"modern.high_gain_mixing", 1, CapabilityCategory::Optional},
    {"modern.high_resolution", 1, CapabilityCategory::Optional},
    {"modern.multi_locale", 1, CapabilityCategory::Optional},
    {"modern.palette_animation", 1, CapabilityCategory::Optional},
    {"modern.parallax", 1, CapabilityCategory::Optional},
    {"modern.particles", 1, CapabilityCategory::Optional},
    {"modern.programmable_effects", 1, CapabilityCategory::Optional},
    {"modern.widescreen", 1, CapabilityCategory::Optional},
    {"standard.camera", 1, CapabilityCategory::Standardized},
    {"standard.clip_region", 1, CapabilityCategory::Standardized},
    {"standard.proportional_text", 1, CapabilityCategory::Standardized},
    {"standard.sequence_audio", 1, CapabilityCategory::Standardized},
    {"standard.transitions", 1, CapabilityCategory::Standardized},
    {"standard.true_color", 1, CapabilityCategory::Standardized},
    {"standard.utf8_text", 1, CapabilityCategory::Standardized},
  };
  return Catalog;
}

std::optional<CapabilityDescriptor> FindBuiltinCapability(std::string_view token)
{
  for (const CapabilityDescriptor& descriptor : BuiltinCapabilities())
    if (descriptor.token == token)
      return descriptor;
  return std::nullopt;
}

CapabilityCategory CategorizeCapability(std::string_view token) noexcept
{
  const std::optional<CapabilityDescriptor> descriptor = FindBuiltinCapability(token);
  return descriptor.has_value() ? descriptor->category : CapabilityCategory::ContentRequired;
}

Core::Status ValidateCapabilityToken(std::string_view token)
{
  if (!ValidTokenSyntax(token))
    return InvalidCapability("presentation.invalid_capability_token",
                             "Capability token must be a bounded lowercase dot-separated token");
  return Core::Status::Ok();
}

Core::Status NormalizeAndValidateProvider(ProviderDeclaration& declaration)
{
  if (declaration.name.empty() || declaration.name.size() > MaxProviderNameLength)
    return InvalidCapability("presentation.invalid_provider", "Provider name must be non-empty and bounded");
  for (const char character : declaration.name)
  {
    const unsigned char value = static_cast<unsigned char>(character);
    if (value < 0x20u || value == 0x7Fu)
      return InvalidCapability("presentation.invalid_provider", "Provider name contains a control byte");
  }
  if (declaration.capabilities.size() > MaxProviderCapabilities)
    return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "presentation.limit_exceeded",
                               "Provider declares too many capabilities");
  for (const ProviderCapability& capability : declaration.capabilities)
  {
    if (!ValidTokenSyntax(capability.token))
      return InvalidCapability("presentation.invalid_capability_token",
                               "Provider declares a malformed capability token");
    if (capability.version == 0)
      return InvalidCapability("presentation.invalid_provider", "Provider capability version must be positive");
  }
  std::sort(declaration.capabilities.begin(), declaration.capabilities.end(),
            [](const ProviderCapability& first, const ProviderCapability& second)
            { return first.token < second.token; });
  for (std::size_t index = 1; index < declaration.capabilities.size(); ++index)
    if (declaration.capabilities[index - 1].token == declaration.capabilities[index].token)
      return InvalidCapability("presentation.invalid_provider", "Provider declares duplicate capability '" +
                                                                  declaration.capabilities[index].token + "'");
  return Core::Status::Ok();
}

const char* ToString(NegotiationStatus status) noexcept
{
  switch (status)
  {
    case NegotiationStatus::Supported:
      return "supported";
    case NegotiationStatus::Fallback:
      return "fallback";
    case NegotiationStatus::RefusedMissing:
      return "refused_missing";
    case NegotiationStatus::RefusedVersion:
      return "refused_version";
    case NegotiationStatus::Invalid:
      return "invalid";
  }
  return "invalid";
}

NegotiationResult NegotiateCapabilities(std::vector<Content::PresentationCapabilityRequirement> requirements,
                                        const ProviderDeclaration& provider)
{
  NegotiationResult result;
  std::sort(requirements.begin(), requirements.end(), RequirementLess);
  result.accepted = true;
  for (const Content::PresentationCapabilityRequirement& requirement : requirements)
  {
    NegotiationEntry entry;
    entry.requirement = requirement;
    std::uint32_t resolvedVersion = 0;
    const bool requirementValid =
      ValidTokenSyntax(requirement.capability) && requirement.minVersion > 0 &&
      (requirement.fallbackCapability.empty() ||
       (ValidTokenSyntax(requirement.fallbackCapability) && requirement.fallbackVersion > 0));
    if (!requirementValid)
    {
      entry.status = NegotiationStatus::Invalid;
      result.accepted = false;
      result.entries.push_back(std::move(entry));
      continue;
    }
    if (Supports(provider, requirement.capability, requirement.minVersion, resolvedVersion))
    {
      entry.status = NegotiationStatus::Supported;
      entry.resolvedToken = requirement.capability;
      entry.resolvedVersion = resolvedVersion;
    }
    else
    {
      const ProviderCapability* declared = FindProviderCapability(provider, requirement.capability);
      const bool missing = declared == nullptr;
      std::uint32_t fallbackVersion = 0;
      if (!requirement.fallbackCapability.empty() &&
          Supports(provider, requirement.fallbackCapability, requirement.fallbackVersion, fallbackVersion))
      {
        entry.status = NegotiationStatus::Fallback;
        entry.resolvedToken = requirement.fallbackCapability;
        entry.resolvedVersion = fallbackVersion;
      }
      else
      {
        entry.status = missing ? NegotiationStatus::RefusedMissing : NegotiationStatus::RefusedVersion;
        result.accepted = false;
      }
    }
    result.entries.push_back(std::move(entry));
  }
  return result;
}

std::string NegotiationText(const NegotiationResult& result)
{
  std::string out = "ct-presentation-capabilities-v1";
  out += result.accepted ? " accepted=1\n" : " accepted=0\n";
  for (const NegotiationEntry& entry : result.entries)
  {
    out += "entry capability=" + entry.requirement.capability + " min=" + std::to_string(entry.requirement.minVersion);
    if (!entry.requirement.fallbackCapability.empty())
      out += " fallback=" + entry.requirement.fallbackCapability +
             " fallback_min=" + std::to_string(entry.requirement.fallbackVersion);
    out += " status=" + std::string(ToString(entry.status));
    if (!entry.resolvedToken.empty())
      out += " resolved=" + entry.resolvedToken + " resolved_version=" + std::to_string(entry.resolvedVersion);
    out.push_back('\n');
  }
  return out;
}

std::uint64_t NegotiationFingerprint(const NegotiationResult& result)
{
  return Core::FNV1a64(NegotiationText(result));
}

Core::Status ValidateNegotiationStatus(const NegotiationResult& result)
{
  if (result.accepted)
    return Core::Status::Ok();
  for (const NegotiationEntry& entry : result.entries)
  {
    if (entry.status == NegotiationStatus::Invalid)
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "presentation.invalid_capability_token",
                                 "Capability requirement for '" + entry.requirement.capability +
                                   "' is structurally invalid");
    }
    if (entry.status == NegotiationStatus::RefusedMissing)
    {
      return Core::Status::Error(Core::ErrorCategory::Unsupported, "presentation.capability_unsupported",
                                 "Provider does not support required capability '" + entry.requirement.capability +
                                   "' version " + std::to_string(entry.requirement.minVersion) +
                                   " and no permitted fallback is available");
    }
  }
  for (const NegotiationEntry& entry : result.entries)
  {
    if (entry.status == NegotiationStatus::RefusedVersion)
    {
      return Core::Status::Error(Core::ErrorCategory::Unsupported, "presentation.capability_version_unsupported",
                                 "Provider capability '" + entry.requirement.capability +
                                   "' does not satisfy required version " +
                                   std::to_string(entry.requirement.minVersion));
    }
  }
  return Core::Status::Error(Core::ErrorCategory::Unsupported, "presentation.capability_unsupported",
                             "Capability negotiation was refused");
}

} // namespace CT::Presentation
