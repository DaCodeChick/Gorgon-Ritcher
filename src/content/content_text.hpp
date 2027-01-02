#pragma once

#include <ct/content/identity.hpp>
#include <ct/core/ascii.hpp>

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>

namespace CT::Content::Detail
{

inline constexpr std::size_t DiagnosticExcerptLimit = 48u;

constexpr bool IsTokenChar(char value, bool allowHyphen) noexcept
{
  return Core::IsAsciiLower(value) || Core::IsAsciiDigit(value) || value == '_' || (allowHyphen && value == '-');
}

constexpr bool ValidLowerToken(std::string_view text, bool allowHyphen) noexcept
{
  if (text.empty() || !Core::IsAsciiLower(text.front()))
    return false;
  for (std::size_t index = 1; index < text.size(); ++index)
    if (!IsTokenChar(text[index], allowHyphen))
      return false;
  return true;
}

constexpr bool ValidDottedTokens(std::string_view text) noexcept
{
  if (text.empty())
    return false;
  std::size_t start = 0;
  while (start <= text.size())
  {
    const std::size_t separator = text.find('.', start);
    const std::size_t length = separator == std::string_view::npos ? text.size() - start : separator - start;
    if (!ValidLowerToken(text.substr(start, length), false))
      return false;
    if (separator == std::string_view::npos)
      return true;
    start = separator + 1u;
  }
  return false;
}

constexpr bool ValidProfileName(std::string_view name, const ContentLimits& limits) noexcept
{
  if (name.empty() || name.size() > limits.maxProfileNameLength)
    return false;
  if (!Core::IsAsciiLower(name.front()))
    return false;
  for (std::size_t index = 1; index < name.size(); ++index)
  {
    const char character = name[index];
    const bool valid = Core::IsAsciiLower(character) || Core::IsAsciiDigit(character) || character == '_' ||
                       character == '-' || character == '.';
    if (!valid)
      return false;
  }
  return true;
}

constexpr bool HasAsciiControl(std::string_view text) noexcept
{
  for (const char character : text)
    if (Core::IsAsciiControl(static_cast<unsigned char>(character)))
      return true;
  return false;
}

constexpr bool IsPathSegmentChar(char character) noexcept
{
  return Core::IsAsciiLower(character) || Core::IsAsciiUpper(character) || Core::IsAsciiDigit(character) ||
         character == '_' || character == '-' || character == '.';
}

constexpr bool ReferenceFamilyShapeValid(const ContentReference& reference, const ContentLimits& limits) noexcept
{
  return reference.expectedFamily.Valid() && reference.expectedFamily.Value().size() <= limits.maxFamilyLength;
}

constexpr bool ReferenceTargetShapeValid(const ContentReference& reference, const ContentLimits& limits) noexcept
{
  return reference.target.Valid() && reference.target.Canonical().size() <= limits.maxNamespaceLength +
                                                                              limits.maxFamilyLength +
                                                                              limits.maxLocalNameLength + 2u;
}

constexpr bool ReferenceShapeValid(const ContentReference& reference, const ContentLimits& limits) noexcept
{
  return ReferenceFamilyShapeValid(reference, limits) && ReferenceTargetShapeValid(reference, limits);
}

inline std::string DiagnosticExcerpt(std::string_view text)
{
  constexpr char Digits[] = "0123456789ABCDEF";
  std::string result;
  const std::size_t limit = std::min(text.size(), DiagnosticExcerptLimit);
  result.reserve(limit + 4u);
  for (std::size_t index = 0; index < limit; ++index)
  {
    const unsigned char value = static_cast<unsigned char>(text[index]);
    if (Core::IsAsciiPrintable(value) && value != '\\')
    {
      result.push_back(static_cast<char>(value));
    }
    else
    {
      result += "\\x";
      result.push_back(Digits[(value >> 4u) & 0x0Fu]);
      result.push_back(Digits[value & 0x0Fu]);
    }
  }
  if (text.size() > DiagnosticExcerptLimit)
    result += "...";
  return result;
}

inline Core::Status CheckDefinitionFamily(const ContentID& id, std::string_view expectedFamily)
{
  if (!id.Valid())
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_identity",
                               "Content definition has an invalid identity");
  if (id.Family().Value() != expectedFamily)
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.definition_family_mismatch",
                               "Definition '" + id.Canonical() + "' must use family '" + std::string(expectedFamily) +
                                 "'");
  return Core::Status::Ok();
}

inline Core::Status ContentLimitError(std::string_view domain, std::string_view what, std::size_t count,
                                      std::size_t limit)
{
  return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "content.limit_exceeded",
                             std::string(domain) + " content exceeds " + std::string(what) + ": " +
                               std::to_string(count) + " declared, limit " + std::to_string(limit));
}

} // namespace CT::Content::Detail
