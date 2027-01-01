#pragma once

#include <ct/content/identity.hpp>

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>

namespace ct::content::detail
{

inline constexpr std::size_t kDiagnosticExcerptLimit = 48u;

inline bool is_lower_ascii(char value) noexcept
{
  return value >= 'a' && value <= 'z';
}

inline bool is_upper_ascii(char value) noexcept
{
  return value >= 'A' && value <= 'Z';
}

inline bool is_digit_ascii(char value) noexcept
{
  return value >= '0' && value <= '9';
}

inline bool is_token_char(char value, bool allow_hyphen) noexcept
{
  return is_lower_ascii(value) || is_digit_ascii(value) || value == '_' || (allow_hyphen && value == '-');
}

inline bool valid_lower_token(std::string_view text, bool allow_hyphen) noexcept
{
  if (text.empty() || !is_lower_ascii(text.front()))
    return false;
  for (std::size_t index = 1; index < text.size(); ++index)
    if (!is_token_char(text[index], allow_hyphen))
      return false;
  return true;
}

inline bool valid_dotted_tokens(std::string_view text) noexcept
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

inline bool valid_profile_name(std::string_view name, const ContentLimits& limits) noexcept
{
  if (name.empty() || name.size() > limits.max_profile_name_length)
    return false;
  if (!is_lower_ascii(name.front()))
    return false;
  for (std::size_t index = 1; index < name.size(); ++index)
  {
    const char character = name[index];
    const bool valid = is_lower_ascii(character) || is_digit_ascii(character) || character == '_' || character == '-' ||
                       character == '.';
    if (!valid)
      return false;
  }
  return true;
}

inline bool has_ascii_control(std::string_view text) noexcept
{
  for (const char character : text)
  {
    const unsigned char value = static_cast<unsigned char>(character);
    if (value < 0x20u || value == 0x7Fu)
      return true;
  }
  return false;
}

inline bool is_path_segment_char(char character) noexcept
{
  return is_lower_ascii(character) || is_upper_ascii(character) || is_digit_ascii(character) || character == '_' ||
         character == '-' || character == '.';
}

inline bool reference_family_shape_valid(const ContentReference& reference, const ContentLimits& limits) noexcept
{
  return reference.expected_family.valid() && reference.expected_family.value().size() <= limits.max_family_length;
}

inline bool reference_target_shape_valid(const ContentReference& reference, const ContentLimits& limits) noexcept
{
  return reference.target.valid() && reference.target.canonical().size() <= limits.max_namespace_length +
                                                                              limits.max_family_length +
                                                                              limits.max_local_name_length + 2u;
}

inline bool reference_shape_valid(const ContentReference& reference, const ContentLimits& limits) noexcept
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
    if (value >= 0x20u && value <= 0x7Eu && value != '\\')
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

} // namespace ct::content::detail
