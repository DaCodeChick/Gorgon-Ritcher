#include <ct/content/script_definition.hpp>

#include <ct/content/definition.hpp>

#include <algorithm>
#include <string>
#include <string_view>

namespace ct::content
{

namespace
{

bool valid_dot_token(std::string_view token) noexcept
{
  if (token.empty() || token.front() < 'a' || token.front() > 'z')
    return false;
  for (std::size_t index = 1; index < token.size(); ++index)
  {
    const char character = token[index];
    if (!((character >= 'a' && character <= 'z') || (character >= '0' && character <= '9') || character == '_'))
      return false;
  }
  return true;
}

std::string token_excerpt(std::string_view token)
{
  std::string result;
  const std::size_t limit = token.size() < 48u ? token.size() : 48u;
  for (std::size_t index = 0; index < limit; ++index)
  {
    const unsigned char value = static_cast<unsigned char>(token[index]);
    if (value >= 0x20u && value <= 0x7Eu)
      result.push_back(static_cast<char>(value));
    else
      result.push_back('?');
  }
  if (token.size() > limit)
    result += "...";
  return result;
}

core::Status check_identity_family(const ContentId& id, std::string_view family)
{
  if (!id.valid() || id.family().value() != family)
  {
    return core::Status::error(core::ErrorCategory::validation, "content.definition_family_mismatch",
                               "Definition '" + id.canonical() + "' must use family '" + std::string(family) + "'");
  }
  return core::Status::ok();
}

} // namespace

const char* to_string(EventContextKind kind) noexcept
{
  switch (kind)
  {
    case EventContextKind::campaign:
      return "campaign";
    case EventContextKind::actor:
      return "actor";
  }
  return "campaign";
}

core::Status validate_script_source_path(std::string_view source, const ContentLimits& limits)
{
  if (source.empty() || source.size() > limits.max_script_source_path_length)
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_script_source",
                               "Script source path '" + token_excerpt(source) + "' must be non-empty and within " +
                                 std::to_string(limits.max_script_source_path_length) + " bytes");
  }
  if (source.size() <= 5u || source.substr(source.size() - 5u) != ".luau")
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_script_source",
                               "Script source path '" + token_excerpt(source) + "' must end in '.luau'");
  }
  std::size_t start = 0;
  while (start <= source.size())
  {
    const std::size_t slash = source.find('/', start);
    const std::size_t end = slash == std::string_view::npos ? source.size() : slash;
    const std::string_view component = source.substr(start, end - start);
    if (component.empty() || component == "." || component == "..")
    {
      return core::Status::error(core::ErrorCategory::validation, "content.invalid_script_source",
                                 "Script source path '" + token_excerpt(source) + "' contains an unsafe component");
    }
    for (const char character : component)
    {
      const unsigned char value = static_cast<unsigned char>(character);
      const bool allowed = (value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z') ||
                           (value >= '0' && value <= '9') || character == '_' || character == '-' || character == '.';
      if (!allowed)
      {
        return core::Status::error(core::ErrorCategory::validation, "content.invalid_script_source",
                                   "Script source path '" + token_excerpt(source) +
                                     "' contains a disallowed character");
      }
    }
    if (slash == std::string_view::npos)
      break;
    start = slash + 1u;
  }
  return core::Status::ok();
}

core::Status validate_script_entry(std::string_view entry, const ContentLimits& limits)
{
  if (entry.empty() || entry.size() > limits.max_script_entry_length)
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_script_entry",
                               "Script entry '" + token_excerpt(entry) + "' must be non-empty and within " +
                                 std::to_string(limits.max_script_entry_length) + " bytes");
  }
  std::size_t start = 0;
  while (start <= entry.size())
  {
    const std::size_t dot = entry.find('.', start);
    const std::size_t end = dot == std::string_view::npos ? entry.size() : dot;
    const std::string_view component = entry.substr(start, end - start);
    if (component.empty())
    {
      return core::Status::error(core::ErrorCategory::validation, "content.invalid_script_entry",
                                 "Script entry '" + token_excerpt(entry) + "' is not a valid identifier path");
    }
    for (std::size_t index = 0; index < component.size(); ++index)
    {
      const char character = component[index];
      const bool letter = (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
                          character == '_';
      const bool digit = character >= '0' && character <= '9';
      if (index == 0u ? !letter : !(letter || digit))
      {
        return core::Status::error(core::ErrorCategory::validation, "content.invalid_script_entry",
                                   "Script entry '" + token_excerpt(entry) + "' is not a valid identifier path");
      }
    }
    if (dot == std::string_view::npos)
      break;
    start = dot + 1u;
  }
  return core::Status::ok();
}

core::Status validate_capability_token(std::string_view token, const ContentLimits& limits)
{
  if (token.empty() || token.size() > limits.max_capability_token_length)
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_capability_token",
                               "Capability token '" + token_excerpt(token) + "' must be non-empty and within " +
                                 std::to_string(limits.max_capability_token_length) + " bytes");
  }
  std::size_t start = 0;
  while (start <= token.size())
  {
    const std::size_t dot = token.find('.', start);
    const std::size_t end = dot == std::string_view::npos ? token.size() : dot;
    if (!valid_dot_token(token.substr(start, end - start)))
    {
      return core::Status::error(core::ErrorCategory::validation, "content.invalid_capability_token",
                                 "Invalid capability token '" + token_excerpt(token) + "'");
    }
    if (dot == std::string_view::npos)
      break;
    start = dot + 1u;
  }
  return core::Status::ok();
}

core::Status validate_event_trigger(std::string_view trigger, const ContentLimits& limits)
{
  if (trigger.empty() || trigger.size() > limits.max_event_trigger_length)
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_event_trigger",
                               "Event trigger '" + token_excerpt(trigger) + "' must be non-empty and within " +
                                 std::to_string(limits.max_event_trigger_length) + " bytes");
  }
  if (trigger.front() < 'a' || trigger.front() > 'z')
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_event_trigger",
                               "Event trigger '" + token_excerpt(trigger) +
                                 "' must start with a lowercase ASCII letter");
  }
  for (std::size_t index = 1; index < trigger.size(); ++index)
  {
    const char character = trigger[index];
    if (!((character >= 'a' && character <= 'z') || (character >= '0' && character <= '9') || character == '_'))
    {
      return core::Status::error(core::ErrorCategory::validation, "content.invalid_event_trigger",
                                 "Event trigger '" + token_excerpt(trigger) +
                                   "' contains a disallowed character");
    }
  }
  return core::Status::ok();
}

core::Status validate_script_definition_payload(std::string_view label, std::string_view description,
                                                std::string_view source, std::string_view entry,
                                                std::uint32_t host_api_version,
                                                const std::vector<std::string>& capabilities,
                                                const ContentLimits& limits)
{
  core::Status status = validate_content_label(label, limits);
  if (!status)
    return status;
  status = validate_content_description(description, limits);
  if (!status)
    return status;
  status = validate_script_source_path(source, limits);
  if (!status)
    return status;
  status = validate_script_entry(entry, limits);
  if (!status)
    return status;
  if (host_api_version != kScriptHostApiVersion)
  {
    return core::Status::error(core::ErrorCategory::validation, "content.unsupported_script_host_api",
                               "Script requests unsupported host API version " + std::to_string(host_api_version) +
                                 "; supported version is " + std::to_string(kScriptHostApiVersion));
  }
  if (capabilities.size() > limits.max_script_capabilities)
  {
    return core::Status::error(core::ErrorCategory::resource_exhausted, "content.limit_exceeded",
                               "Script requests " + std::to_string(capabilities.size()) +
                                 " capabilities; limit is " + std::to_string(limits.max_script_capabilities));
  }
  for (std::size_t index = 0; index < capabilities.size(); ++index)
  {
    status = validate_capability_token(capabilities[index], limits);
    if (!status)
      return status;
    for (std::size_t prior = 0; prior < index; ++prior)
    {
      if (capabilities[prior] == capabilities[index])
      {
        return core::Status::error(core::ErrorCategory::validation, "content.duplicate_capability",
                                   "Script requests capability '" + capabilities[index] + "' more than once");
      }
    }
  }
  return core::Status::ok();
}

core::Status validate_event_definition_payload(std::string_view label, std::string_view description,
                                               std::string_view trigger, EventContextKind context,
                                               const ContentReference& script, const ContentLimits& limits)
{
  core::Status status = validate_content_label(label, limits);
  if (!status)
    return status;
  status = validate_content_description(description, limits);
  if (!status)
    return status;
  status = validate_event_trigger(trigger, limits);
  if (!status)
    return status;
  if (context != EventContextKind::campaign && context != EventContextKind::actor)
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_event_context",
                               "Event definition has an invalid context kind");
  }
  if (!script.structurally_valid() || script.expected_family.value() != kScriptDefinitionFamily ||
      script.target.family().value() != kScriptDefinitionFamily)
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_reference",
                               "Event definition script reference must target family 'script.definition'");
  }
  return core::Status::ok();
}

core::Status validate_new_script_definition(const ScriptDefinition& definition, const ContentLimits& limits)
{
  core::Status status = check_identity_family(definition.id, kScriptDefinitionFamily);
  if (!status)
    return status;
  return validate_script_definition_payload(definition.label, definition.description, definition.source,
                                            definition.entry, definition.host_api_version,
                                            definition.requested_capabilities, limits);
}

core::Status validate_new_event_definition(const EventDefinition& definition, const ContentLimits& limits)
{
  core::Status status = check_identity_family(definition.id, kEventDefinitionFamily);
  if (!status)
    return status;
  return validate_event_definition_payload(definition.label, definition.description, definition.trigger,
                                           definition.context, definition.script, limits);
}

} // namespace ct::content
