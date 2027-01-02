#pragma once

#include <ct/content/identity.hpp>
#include <ct/core/ascii.hpp>

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>

namespace ct::content::detail
{

inline constexpr std::size_t kDiagnosticExcerptLimit = 48u;

constexpr bool is_token_char(char value, bool allow_hyphen) noexcept
{
  return core::is_ascii_lower(value) || core::is_ascii_digit(value) || value == '_' || (allow_hyphen && value == '-');
}

constexpr bool valid_lower_token(std::string_view text, bool allow_hyphen) noexcept
{
  if (text.empty() || !core::is_ascii_lower(text.front()))
    return false;
  for (std::size_t index = 1; index < text.size(); ++index)
    if (!is_token_char(text[index], allow_hyphen))
      return false;
  return true;
}

constexpr bool valid_dotted_tokens(std::string_view text) noexcept
{
  if (text.empty())
    return false;
  std::size_t start = 0;
  while (start <= text.size())
  {
    const std::size_t separator = text.find('.', start);
    const std::size_t length = separator == std::string_view::npos ? text.size() - start : separator - start;
    if (!valid_lower_token(text.substr(start, length), false))
      return false;
    if (separator == std::string_view::npos)
      return true;
    start = separator + 1u;
  }
  return false;
}

constexpr bool valid_profile_name(std::string_view name, const ContentLimits& limits) noexcept
{
  if (name.empty() || name.size() > limits.max_profile_name_length)
    return false;
  if (!core::is_ascii_lower(name.front()))
    return false;
  for (std::size_t index = 1; index < name.size(); ++index)
  {
    const char character = name[index];
    const bool valid = core::is_ascii_lower(character) || core::is_ascii_digit(character) || character == '_' ||
                       character == '-' || character == '.';
    if (!valid)
      return false;
  }
  return true;
}

constexpr bool has_ascii_control(std::string_view text) noexcept
{
  for (const char character : text)
    if (core::is_ascii_control(static_cast<unsigned char>(character)))
      return true;
  return false;
}

constexpr bool is_path_segment_char(char character) noexcept
{
  return core::is_ascii_lower(character) || core::is_ascii_upper(character) || core::is_ascii_digit(character) ||
         character == '_' || character == '-' || character == '.';
}

constexpr bool reference_family_shape_valid(const ContentReference& reference, const ContentLimits& limits) noexcept
{
  return reference.expected_family.valid() && reference.expected_family.value().size() <= limits.max_family_length;
}

constexpr bool reference_target_shape_valid(const ContentReference& reference, const ContentLimits& limits) noexcept
{
  return reference.target.valid() && reference.target.canonical().size() <= limits.max_namespace_length +
                                                                              limits.max_family_length +
                                                                              limits.max_local_name_length + 2u;
}

constexpr bool reference_shape_valid(const ContentReference& reference, const ContentLimits& limits) noexcept
{
  return reference_family_shape_valid(reference, limits) && reference_target_shape_valid(reference, limits);
}

inline std::string diagnostic_excerpt(std::string_view text)
{
  constexpr char digits[] = "0123456789ABCDEF";
  std::string result;
  const std::size_t limit = std::min(text.size(), kDiagnosticExcerptLimit);
  result.reserve(limit + 4u);
  for (std::size_t index = 0; index < limit; ++index)
  {
    const unsigned char value = static_cast<unsigned char>(text[index]);
    if (core::is_ascii_printable(value) && value != '\\')
    {
      result.push_back(static_cast<char>(value));
    }
    else
    {
      result += "\\x";
      result.push_back(digits[(value >> 4u) & 0x0Fu]);
      result.push_back(digits[value & 0x0Fu]);
    }
  }
  if (text.size() > kDiagnosticExcerptLimit)
    result += "...";
  return result;
}

inline core::Status check_definition_family(const ContentId& id, std::string_view expected_family)
{
  if (!id.valid())
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_identity",
                               "Content definition has an invalid identity");
  if (id.family().value() != expected_family)
    return core::Status::error(core::ErrorCategory::validation, "content.definition_family_mismatch",
                               "Definition '" + id.canonical() + "' must use family '" + std::string(expected_family) +
                                 "'");
  return core::Status::ok();
}

inline core::Status content_limit_error(std::string_view domain, std::string_view what, std::size_t count,
                                        std::size_t limit)
{
  return core::Status::error(core::ErrorCategory::resource_exhausted, "content.limit_exceeded",
                             std::string(domain) + " content exceeds " + std::string(what) + ": " +
                               std::to_string(count) + " declared, limit " + std::to_string(limit));
}

} // namespace ct::content::detail
