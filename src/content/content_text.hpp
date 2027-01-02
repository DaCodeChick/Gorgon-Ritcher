#pragma once

#include <ct/content/identity.hpp>
#include <ct/core/ascii.hpp>

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>

namespace CT::Content
{

/// @brief Maximum byte count preserved in a diagnostic excerpt.
inline constexpr std::size_t DiagnosticExcerptLimit = 48u;

/// @brief Tests whether one character is valid in a lowercase content token.
/// @param value Character to test.
/// @param allowHyphen Whether a hyphen is accepted.
/// @return True when the character is valid.
constexpr bool IsTokenChar(char value, bool allowHyphen) noexcept
{
  return Core::IsAsciiLower(value) || Core::IsAsciiDigit(value) || value == '_' || (allowHyphen && value == '-');
}

/// @brief Tests whether text is a valid lowercase content token.
/// @param text Token text to validate.
/// @param allowHyphen Whether a hyphen is accepted.
/// @return True when the token is valid.
constexpr bool ValidLowerToken(std::string_view text, bool allowHyphen) noexcept
{
  if (text.empty() || !Core::IsAsciiLower(text.front()))
    return false;
  for (std::size_t index = 1; index < text.size(); ++index)
    if (!IsTokenChar(text[index], allowHyphen))
      return false;
  return true;
}

/// @brief Tests whether text is one or more dot-separated lowercase tokens.
/// @param text Dotted token text to validate.
/// @return True when the dotted text is valid.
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

/// @brief Tests whether a profile name is valid and within the content limit.
/// @param name Profile name to validate.
/// @param limits Content limits applied to the name.
/// @return True when the profile name is valid.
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

/// @brief Tests whether text contains any ASCII control byte.
/// @param text Text to inspect.
/// @return True when an ASCII control byte is present.
constexpr bool HasAsciiControl(std::string_view text) noexcept
{
  for (const char character : text)
    if (Core::IsAsciiControl(static_cast<unsigned char>(character)))
      return true;
  return false;
}

/// @brief Tests whether one character is valid in a path segment.
/// @param character Character to test.
/// @return True when the character is valid.
constexpr bool IsPathSegmentChar(char character) noexcept
{
  return Core::IsAsciiLower(character) || Core::IsAsciiUpper(character) || Core::IsAsciiDigit(character) ||
         character == '_' || character == '-' || character == '.';
}

/// @brief Tests whether a reference family shape is valid and within the content limit.
/// @param reference Reference to validate.
/// @param limits Content limits applied to the reference.
/// @return True when the family shape is valid.
constexpr bool ReferenceFamilyShapeValid(const ContentReference& reference, const ContentLimits& limits) noexcept
{
  return reference.expectedFamily.Valid() && reference.expectedFamily.Value().size() <= limits.maxFamilyLength;
}

/// @brief Tests whether a reference target shape is valid and within the content limit.
/// @param reference Reference to validate.
/// @param limits Content limits applied to the reference.
/// @return True when the target shape is valid.
constexpr bool ReferenceTargetShapeValid(const ContentReference& reference, const ContentLimits& limits) noexcept
{
  return reference.target.Valid() && reference.target.Canonical().size() <= limits.maxNamespaceLength +
                                                                              limits.maxFamilyLength +
                                                                              limits.maxLocalNameLength + 2u;
}

/// @brief Tests whether both reference family and target shapes are valid.
/// @param reference Reference to validate.
/// @param limits Content limits applied to the reference.
/// @return True when the reference shape is valid.
constexpr bool ReferenceShapeValid(const ContentReference& reference, const ContentLimits& limits) noexcept
{
  return ReferenceFamilyShapeValid(reference, limits) && ReferenceTargetShapeValid(reference, limits);
}

/// @brief Builds a bounded printable excerpt of diagnostic text.
/// @param text Diagnostic text to excerpt.
/// @return Escaped single-line diagnostic excerpt.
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

/// @brief Validates that a content identity belongs to the expected family.
/// @param id Content identity to validate.
/// @param expectedFamily Required content family.
/// @return Status::Ok() on success, or a validation error.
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

/// @brief Builds a resource-exhausted content-limit diagnostic status.
/// @param domain Content domain name.
/// @param what Declared item description.
/// @param count Declared item count.
/// @param limit Permitted item limit.
/// @return Resource-exhausted status with the content limit diagnostic.
inline Core::Status ContentLimitError(std::string_view domain, std::string_view what, std::size_t count,
                                      std::size_t limit)
{
  return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "content.limit_exceeded",
                             std::string(domain) + " content exceeds " + std::string(what) + ": " +
                               std::to_string(count) + " declared, limit " + std::to_string(limit));
}

} // namespace CT::Content
