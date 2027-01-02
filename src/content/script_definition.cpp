#include "content_text.hpp"

#include <ct/content/definition.hpp>
#include <ct/content/script_definition.hpp>
#include <ct/core/ascii.hpp>

#include <algorithm>
#include <string>
#include <string_view>

namespace CT::Content
{

namespace
{

Core::Status CheckIdentityFamily(const ContentID& id, std::string_view family)
{
  if (!id.Valid() || id.Family().Value() != family)
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.definition_family_mismatch",
                               "Definition '" + id.Canonical() + "' must use family '" + std::string(family) + "'");
  return Core::Status::Ok();
}

std::string TokenExcerpt(std::string_view token)
{
  std::string result;
  const std::size_t limit = std::min(token.size(), Detail::DiagnosticExcerptLimit);
  for (std::size_t index = 0; index < limit; ++index)
  {
    const unsigned char value = static_cast<unsigned char>(token[index]);
    if (Core::IsAsciiPrintable(value))
      result.push_back(static_cast<char>(value));
    else
      result.push_back('?');
  }
  if (token.size() > limit)
    result += "...";
  return result;
}

} // namespace

const char* ToString(EventContextKind kind) noexcept
{
  switch (kind)
  {
    case EventContextKind::Campaign:
      return "campaign";
    case EventContextKind::Actor:
      return "actor";
  }
  return "campaign";
}

Core::Status ValidateScriptSourcePath(std::string_view source, const ContentLimits& limits)
{
  if (source.empty() || source.size() > limits.maxScriptSourcePathLength)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_script_source",
                               "Script source path '" + TokenExcerpt(source) + "' must be non-empty and within " +
                                 std::to_string(limits.maxScriptSourcePathLength) + " bytes");
  }
  if (source.size() <= 5u || source.substr(source.size() - 5u) != ".luau")
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_script_source",
                               "Script source path '" + TokenExcerpt(source) + "' must end in '.luau'");
  }
  std::size_t start = 0;
  while (start <= source.size())
  {
    const std::size_t slash = source.find('/', start);
    const std::size_t end = slash == std::string_view::npos ? source.size() : slash;
    const std::string_view component = source.substr(start, end - start);
    if (component.empty() || component == "." || component == "..")
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_script_source",
                                 "Script source path '" + TokenExcerpt(source) + "' contains an unsafe component");
    }
    for (const char character : component)
    {
      if (!Detail::IsPathSegmentChar(character))
      {
        return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_script_source",
                                   "Script source path '" + TokenExcerpt(source) + "' contains a disallowed character");
      }
    }
    if (slash == std::string_view::npos)
      break;
    start = slash + 1u;
  }
  return Core::Status::Ok();
}

Core::Status ValidateScriptEntry(std::string_view entry, const ContentLimits& limits)
{
  if (entry.empty() || entry.size() > limits.maxScriptEntryLength)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_script_entry",
                               "Script entry '" + TokenExcerpt(entry) + "' must be non-empty and within " +
                                 std::to_string(limits.maxScriptEntryLength) + " bytes");
  }
  std::size_t start = 0;
  while (start <= entry.size())
  {
    const std::size_t dot = entry.find('.', start);
    const std::size_t end = dot == std::string_view::npos ? entry.size() : dot;
    const std::string_view component = entry.substr(start, end - start);
    if (component.empty())
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_script_entry",
                                 "Script entry '" + TokenExcerpt(entry) + "' is not a valid identifier path");
    }
    for (std::size_t index = 0; index < component.size(); ++index)
    {
      const char character = component[index];
      const bool letter = Core::IsAsciiAlpha(character) || character == '_';
      const bool digit = Core::IsAsciiDigit(character);
      if (index == 0u ? !letter : !(letter || digit))
      {
        return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_script_entry",
                                   "Script entry '" + TokenExcerpt(entry) + "' is not a valid identifier path");
      }
    }
    if (dot == std::string_view::npos)
      break;
    start = dot + 1u;
  }
  return Core::Status::Ok();
}

Core::Status ValidateCapabilityToken(std::string_view token, const ContentLimits& limits)
{
  if (token.empty() || token.size() > limits.maxCapabilityTokenLength)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_capability_token",
                               "Capability token '" + TokenExcerpt(token) + "' must be non-empty and within " +
                                 std::to_string(limits.maxCapabilityTokenLength) + " bytes");
  }
  std::size_t start = 0;
  while (start <= token.size())
  {
    const std::size_t dot = token.find('.', start);
    const std::size_t end = dot == std::string_view::npos ? token.size() : dot;
    if (!Detail::ValidLowerToken(token.substr(start, end - start), false))
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_capability_token",
                                 "Invalid capability token '" + TokenExcerpt(token) + "'");
    }
    if (dot == std::string_view::npos)
      break;
    start = dot + 1u;
  }
  return Core::Status::Ok();
}

Core::Status ValidateEventTrigger(std::string_view trigger, const ContentLimits& limits)
{
  if (trigger.empty() || trigger.size() > limits.maxEventTriggerLength)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_event_trigger",
                               "Event trigger '" + TokenExcerpt(trigger) + "' must be non-empty and within " +
                                 std::to_string(limits.maxEventTriggerLength) + " bytes");
  }
  if (!Core::IsAsciiLower(trigger.front()))
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_event_trigger",
                               "Event trigger '" + TokenExcerpt(trigger) +
                                 "' must start with a lowercase ASCII letter");
  }
  if (!Detail::ValidLowerToken(trigger, false))
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_event_trigger",
                               "Event trigger '" + TokenExcerpt(trigger) + "' contains a disallowed character");
  }
  return Core::Status::Ok();
}

Core::Status ValidateScriptDefinitionPayload(std::string_view label, std::string_view description,
                                             std::string_view source, std::string_view entry,
                                             std::uint32_t hostAPIVersion, const std::vector<std::string>& capabilities,
                                             const ContentLimits& limits)
{
  Core::Status status = ValidateContentLabel(label, limits);
  if (!status)
    return status;
  status = ValidateContentDescription(description, limits);
  if (!status)
    return status;
  status = ValidateScriptSourcePath(source, limits);
  if (!status)
    return status;
  status = ValidateScriptEntry(entry, limits);
  if (!status)
    return status;
  if (hostAPIVersion < MinScriptHostAPIVersion || hostAPIVersion > ScriptHostAPIVersion)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.unsupported_script_host_api",
                               "Script requests unsupported host API version " + std::to_string(hostAPIVersion) +
                                 "; supported versions are " + std::to_string(MinScriptHostAPIVersion) + " through " +
                                 std::to_string(ScriptHostAPIVersion));
  }
  if (capabilities.size() > limits.maxScriptCapabilities)
  {
    return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "content.limit_exceeded",
                               "Script requests " + std::to_string(capabilities.size()) + " capabilities; limit is " +
                                 std::to_string(limits.maxScriptCapabilities));
  }
  for (std::size_t index = 0; index < capabilities.size(); ++index)
  {
    status = ValidateCapabilityToken(capabilities[index], limits);
    if (!status)
      return status;
    for (std::size_t prior = 0; prior < index; ++prior)
    {
      if (capabilities[prior] == capabilities[index])
      {
        return Core::Status::Error(Core::ErrorCategory::Validation, "content.duplicate_capability",
                                   "Script requests capability '" + capabilities[index] + "' more than once");
      }
    }
  }
  return Core::Status::Ok();
}

Core::Status ValidateEventDefinitionPayload(std::string_view label, std::string_view description,
                                            std::string_view trigger, EventContextKind context,
                                            const ContentReference& script, const ContentLimits& limits)
{
  Core::Status status = ValidateContentLabel(label, limits);
  if (!status)
    return status;
  status = ValidateContentDescription(description, limits);
  if (!status)
    return status;
  status = ValidateEventTrigger(trigger, limits);
  if (!status)
    return status;
  if (context != EventContextKind::Campaign && context != EventContextKind::Actor)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_event_context",
                               "Event definition has an invalid context kind");
  }
  if (!script.StructurallyValid() || script.expectedFamily.Value() != ScriptDefinitionFamily ||
      script.target.Family().Value() != ScriptDefinitionFamily)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_reference",
                               "Event definition script reference must target family 'script.definition'");
  }
  return Core::Status::Ok();
}

Core::Status ValidateNewScriptDefinition(const ScriptDefinition& definition, const ContentLimits& limits)
{
  Core::Status status = CheckIdentityFamily(definition.id, ScriptDefinitionFamily);
  if (!status)
    return status;
  return ValidateScriptDefinitionPayload(definition.label, definition.description, definition.source, definition.entry,
                                         definition.hostAPIVersion, definition.requestedCapabilities, limits);
}

Core::Status ValidateNewEventDefinition(const EventDefinition& definition, const ContentLimits& limits)
{
  Core::Status status = CheckIdentityFamily(definition.id, EventDefinitionFamily);
  if (!status)
    return status;
  return ValidateEventDefinitionPayload(definition.label, definition.description, definition.trigger,
                                        definition.context, definition.script, limits);
}

} // namespace CT::Content
