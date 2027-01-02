#include "content_text.hpp"

#include <ct/content/identity.hpp>

#include <charconv>
#include <cstdint>
#include <string>
#include <string_view>
#include <system_error>

namespace CT::Content
{

namespace
{

bool ParseComponent(std::string_view text, std::uint64_t& out) noexcept
{
  if (text.empty() || (text.size() > 1u && text.front() == '0'))
    return false;
  std::uint64_t value = 0;
  const char* const begin = text.data();
  const char* const end = begin + text.size();
  const auto result = std::from_chars(begin, end, value, 10);
  if (result.ec != std::errc{} || result.ptr != end)
    return false;
  out = value;
  return true;
}

Core::Status InvalidNamespace(std::string_view text, const ContentLimits& limits)
{
  return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_namespace",
                             "Invalid content namespace '" + Detail::DiagnosticExcerpt(text) +
                               "': expected dot-separated lowercase ASCII tokens " + "starting with a letter, within " +
                               std::to_string(limits.maxNamespaceLength) + " bytes");
}

} // namespace

Core::Status ParseContentNamespace(std::string_view text, ContentNamespace& out, const ContentLimits& limits)
{
  if (text.size() > limits.maxNamespaceLength || !Detail::ValidDottedTokens(text))
    return InvalidNamespace(text, limits);
  out = ContentNamespace(std::string(text));
  return Core::Status::Ok();
}

Core::Status ParseContentFamily(std::string_view text, ContentFamily& out, const ContentLimits& limits)
{
  if (text.size() > limits.maxFamilyLength || !Detail::ValidDottedTokens(text))
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_family",
                               "Invalid content family '" + Detail::DiagnosticExcerpt(text) +
                                 "': expected dot-separated lowercase ASCII tokens " +
                                 "starting with a letter, within " + std::to_string(limits.maxFamilyLength) + " bytes");
  }
  out = ContentFamily(std::string(text));
  return Core::Status::Ok();
}

Core::Status ParseContentLocalName(std::string_view text, ContentLocalName& out, const ContentLimits& limits)
{
  if (text.size() > limits.maxLocalNameLength || !Detail::ValidLowerToken(text, false))
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_local_name",
                               "Invalid content local name '" + Detail::DiagnosticExcerpt(text) +
                                 "': expected a single lowercase ASCII token " + "starting with a letter, within " +
                                 std::to_string(limits.maxLocalNameLength) + " bytes");
  }
  out = ContentLocalName(std::string(text));
  return Core::Status::Ok();
}

Core::Status ContentID::Parse(std::string_view text, ContentID& out, const ContentLimits& limits)
{
  const std::size_t colon = text.find(':');
  if (text.empty() || colon == std::string_view::npos || text.find(':', colon + 1u) != std::string_view::npos)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_identity",
                               "Invalid content identity '" + Detail::DiagnosticExcerpt(text) +
                                 "': expected <namespace>:<family>/<local-name> with exactly one ':'");
  }
  const std::size_t slash = text.find('/', colon + 1u);
  if (slash == std::string_view::npos || text.find('/', slash + 1u) != std::string_view::npos)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_identity",
                               "Invalid content identity '" + Detail::DiagnosticExcerpt(text) +
                                 "': expected <namespace>:<family>/<local-name> with exactly one '/' after ':'");
  }

  ContentNamespace namespaceValue;
  Core::Status status = ParseContentNamespace(text.substr(0, colon), namespaceValue, limits);
  if (!status)
    return status;
  ContentFamily familyValue;
  status = ParseContentFamily(text.substr(colon + 1u, slash - colon - 1u), familyValue, limits);
  if (!status)
    return status;
  ContentLocalName localValue;
  status = ParseContentLocalName(text.substr(slash + 1u), localValue, limits);
  if (!status)
    return status;

  std::string canonical;
  canonical.reserve(namespaceValue.Value().size() + familyValue.Value().size() + localValue.Value().size() + 2u);
  canonical += namespaceValue.Value();
  canonical += ':';
  canonical += familyValue.Value();
  canonical += '/';
  canonical += localValue.Value();
  out = ContentID(std::move(namespaceValue), std::move(familyValue), std::move(localValue), std::move(canonical));
  return Core::Status::Ok();
}

Core::Status ParsePackageID(std::string_view text, PackageID& out, const ContentLimits& limits)
{
  if (text.size() > limits.maxPackageIDLength || !Detail::ValidLowerToken(text, false))
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_package_id",
                               "Invalid package identifier '" + Detail::DiagnosticExcerpt(text) +
                                 "': expected a single lowercase ASCII token " + "starting with a letter, within " +
                                 std::to_string(limits.maxPackageIDLength) + " bytes");
  }
  out = PackageID(std::string(text));
  return Core::Status::Ok();
}

Core::Status ParseContributorID(std::string_view text, ContributorID& out, const ContentLimits& limits)
{
  if (text.size() > limits.maxContributorIDLength || !Detail::ValidLowerToken(text, false))
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_contributor",
                               "Invalid contributor identifier '" + Detail::DiagnosticExcerpt(text) +
                                 "': expected a single lowercase ASCII token " + "starting with a letter, within " +
                                 std::to_string(limits.maxContributorIDLength) + " bytes");
  }
  out = ContributorID(std::string(text));
  return Core::Status::Ok();
}

Core::Status PackageVersion::Parse(std::string_view text, PackageVersion& out, const ContentLimits& limits)
{
  const auto invalid = [&]()
  {
    return Core::Status::Error(
      Core::ErrorCategory::Validation, "content.invalid_version",
      "Invalid package version '" + Detail::DiagnosticExcerpt(text) +
        "': expected major.minor.patch using unsigned 64-bit decimal components without leading zeros, within " +
        std::to_string(limits.maxVersionLength) + " bytes");
  };
  if (text.size() > limits.maxVersionLength)
    return invalid();

  const std::size_t firstDot = text.find('.');
  if (firstDot == std::string_view::npos)
    return invalid();
  const std::size_t secondDot = text.find('.', firstDot + 1u);
  if (secondDot == std::string_view::npos || text.find('.', secondDot + 1u) != std::string_view::npos)
    return invalid();

  std::uint64_t major = 0;
  std::uint64_t minor = 0;
  std::uint64_t patch = 0;
  if (!ParseComponent(text.substr(0, firstDot), major) ||
      !ParseComponent(text.substr(firstDot + 1u, secondDot - firstDot - 1u), minor) ||
      !ParseComponent(text.substr(secondDot + 1u), patch))
    return invalid();

  PackageVersion result;
  result.valid_ = true;
  result.major_ = major;
  result.minor_ = minor;
  result.patch_ = patch;
  result.canonical_ = std::to_string(major) + '.' + std::to_string(minor) + '.' + std::to_string(patch);
  out = std::move(result);
  return Core::Status::Ok();
}

const char* ToString(VersionOperator op) noexcept
{
  switch (op)
  {
    case VersionOperator::Any:
      return "any";
    case VersionOperator::Equal:
      return "=";
    case VersionOperator::Greater:
      return ">";
    case VersionOperator::GreaterEqual:
      return ">=";
    case VersionOperator::Less:
      return "<";
    case VersionOperator::LessEqual:
      return "<=";
  }
  return "any";
}

bool VersionConstraint::Matches(const PackageVersion& candidate) const noexcept
{
  if (!candidate.Valid())
    return false;
  if (op == VersionOperator::Any)
    return true;
  if (!version.Valid())
    return false;
  switch (op)
  {
    case VersionOperator::Any:
      return true;
    case VersionOperator::Equal:
      return candidate == version;
    case VersionOperator::Greater:
      return candidate > version;
    case VersionOperator::GreaterEqual:
      return candidate >= version;
    case VersionOperator::Less:
      return candidate < version;
    case VersionOperator::LessEqual:
      return candidate <= version;
  }
  return false;
}

std::string VersionConstraint::Canonical() const
{
  if (op == VersionOperator::Any)
    return "any";
  return std::string(ToString(op)) + version.Canonical();
}

Core::Status ParseVersionConstraint(std::string_view text, VersionConstraint& out, const ContentLimits& limits)
{
  const auto invalid = [&]()
  {
    return Core::Status::Error(
      Core::ErrorCategory::Validation, "content.invalid_version_constraint",
      "Invalid version constraint '" + Detail::DiagnosticExcerpt(text) +
        "': expected 'any', a major.minor.patch version, or one of =, >, >=, <, <= directly followed by a version");
  };
  if (text == "any")
  {
    out = VersionConstraint{};
    return Core::Status::Ok();
  }
  VersionOperator op = VersionOperator::Equal;
  std::string_view versionText = text;
  if (text.starts_with(">="))
  {
    op = VersionOperator::GreaterEqual;
    versionText = text.substr(2u);
  }
  else if (text.starts_with("<="))
  {
    op = VersionOperator::LessEqual;
    versionText = text.substr(2u);
  }
  else if (text.starts_with('>'))
  {
    op = VersionOperator::Greater;
    versionText = text.substr(1u);
  }
  else if (text.starts_with('<'))
  {
    op = VersionOperator::Less;
    versionText = text.substr(1u);
  }
  else if (text.starts_with('='))
  {
    op = VersionOperator::Equal;
    versionText = text.substr(1u);
  }
  if (versionText.empty() || versionText.size() > limits.maxVersionLength)
    return invalid();

  PackageVersion version;
  const Core::Status parsed = PackageVersion::Parse(versionText, version, limits);
  if (!parsed)
    return invalid();

  VersionConstraint result;
  result.op = op;
  result.version = std::move(version);
  out = std::move(result);
  return Core::Status::Ok();
}

Core::Status ValidateSourceOrigin(const SourceOrigin& origin, const ContentLimits& limits)
{
  if (origin.kind.empty() || origin.kind.size() > limits.maxOriginKindLength ||
      !Detail::ValidLowerToken(origin.kind, true))
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_origin",
                               "Invalid source origin kind '" + Detail::DiagnosticExcerpt(origin.kind) +
                                 "': expected a lowercase ASCII token starting with a letter, within " +
                                 std::to_string(limits.maxOriginKindLength) + " bytes");
  }
  if (origin.locator.empty())
    return Core::Status::Ok();
  if (origin.locator.size() > limits.maxOriginLocatorLength)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_origin",
                               "Unsafe source origin locator: length exceeds " +
                                 std::to_string(limits.maxOriginLocatorLength) + " bytes");
  }
  std::size_t start = 0;
  while (start <= origin.locator.size())
  {
    const std::size_t slash = origin.locator.find('/', start);
    const std::size_t length = slash == std::string::npos ? origin.locator.size() - start : slash - start;
    const std::string_view segment(origin.locator.data() + start, length);
    bool segmentOk = !segment.empty() && segment != "." && segment != "..";
    for (const char character : segment)
    {
      const bool allowed = Detail::IsPathSegmentChar(character);
      if (!allowed)
      {
        segmentOk = false;
        break;
      }
    }
    if (!segmentOk)
    {
      return Core::Status::Error(
        Core::ErrorCategory::Validation, "content.invalid_origin",
        "Unsafe source origin locator '" + Detail::DiagnosticExcerpt(origin.locator) +
          "': expected a relative forward-slash path with non-empty segments that are not '.' or '..'");
    }
    if (slash == std::string::npos)
      break;
    start = slash + 1u;
  }
  return Core::Status::Ok();
}

} // namespace CT::Content

namespace std
{

std::size_t hash<CT::Content::ContentNamespace>::operator()(const CT::Content::ContentNamespace& value) const noexcept
{
  return std::hash<std::string>{}(value.Value());
}

std::size_t hash<CT::Content::ContentFamily>::operator()(const CT::Content::ContentFamily& value) const noexcept
{
  return std::hash<std::string>{}(value.Value());
}

std::size_t hash<CT::Content::ContentLocalName>::operator()(const CT::Content::ContentLocalName& value) const noexcept
{
  return std::hash<std::string>{}(value.Value());
}

std::size_t hash<CT::Content::ContentID>::operator()(const CT::Content::ContentID& value) const noexcept
{
  return std::hash<std::string>{}(value.Canonical());
}

std::size_t hash<CT::Content::PackageID>::operator()(const CT::Content::PackageID& value) const noexcept
{
  return std::hash<std::string>{}(value.Value());
}

std::size_t hash<CT::Content::ContributorID>::operator()(const CT::Content::ContributorID& value) const noexcept
{
  return std::hash<std::string>{}(value.Value());
}

std::size_t hash<CT::Content::PackageVersion>::operator()(const CT::Content::PackageVersion& value) const noexcept
{
  return std::hash<std::string>{}(value.Canonical());
}

} // namespace std
