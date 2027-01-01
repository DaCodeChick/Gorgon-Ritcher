#include <ct/content/identity.hpp>

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <string>
#include <string_view>
#include <system_error>

namespace ct::content
{

namespace
{

constexpr std::size_t kDiagnosticExcerptLimit = 48;

std::string diagnostic_excerpt(std::string_view text)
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

bool is_lower_ascii(char value) noexcept
{
  return value >= 'a' && value <= 'z';
}

bool is_digit_ascii(char value) noexcept
{
  return value >= '0' && value <= '9';
}

bool is_token_char(char value, bool allow_hyphen) noexcept
{
  return is_lower_ascii(value) || is_digit_ascii(value) || value == '_' || (allow_hyphen && value == '-');
}

bool valid_token(std::string_view text, bool allow_hyphen) noexcept
{
  if (text.empty() || !is_lower_ascii(text.front()))
    return false;
  for (std::size_t index = 1; index < text.size(); ++index)
    if (!is_token_char(text[index], allow_hyphen))
      return false;
  return true;
}

bool valid_dotted_tokens(std::string_view text) noexcept
{
  if (text.empty())
    return false;
  std::size_t start = 0;
  while (start <= text.size())
  {
    const std::size_t separator = text.find('.', start);
    const std::size_t length = separator == std::string_view::npos ? text.size() - start : separator - start;
    if (!valid_token(text.substr(start, length), false))
      return false;
    if (separator == std::string_view::npos)
      return true;
    start = separator + 1u;
  }
  return false;
}

bool parse_component(std::string_view text, std::uint64_t& out) noexcept
{
  if (text.empty())
    return false;
  if (text.size() > 1u && text.front() == '0')
    return false;
  for (const char character : text)
    if (!is_digit_ascii(character))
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

core::Status invalid_namespace(std::string_view text, const ContentLimits& limits)
{
  return core::Status::error(core::ErrorCategory::validation, "content.invalid_namespace",
                             "Invalid content namespace '" + diagnostic_excerpt(text) +
                               "': expected dot-separated lowercase ASCII tokens " + "starting with a letter, within " +
                               std::to_string(limits.max_namespace_length) + " bytes");
}

} // namespace

core::Status parse_content_namespace(std::string_view text, ContentNamespace& out, const ContentLimits& limits)
{
  if (text.size() > limits.max_namespace_length || !valid_dotted_tokens(text))
    return invalid_namespace(text, limits);
  out = ContentNamespace(std::string(text));
  return core::Status::ok();
}

core::Status parse_content_family(std::string_view text, ContentFamily& out, const ContentLimits& limits)
{
  if (text.size() > limits.max_family_length || !valid_dotted_tokens(text))
  {
    return core::Status::error(
      core::ErrorCategory::validation, "content.invalid_family",
      "Invalid content family '" + diagnostic_excerpt(text) + "': expected dot-separated lowercase ASCII tokens " +
        "starting with a letter, within " + std::to_string(limits.max_family_length) + " bytes");
  }
  out = ContentFamily(std::string(text));
  return core::Status::ok();
}

core::Status parse_content_local_name(std::string_view text, ContentLocalName& out, const ContentLimits& limits)
{
  if (text.size() > limits.max_local_name_length || !valid_token(text, false))
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_local_name",
                               "Invalid content local name '" + diagnostic_excerpt(text) +
                                 "': expected a single lowercase ASCII token " + "starting with a letter, within " +
                                 std::to_string(limits.max_local_name_length) + " bytes");
  }
  out = ContentLocalName(std::string(text));
  return core::Status::ok();
}

core::Status ContentId::parse(std::string_view text, ContentId& out, const ContentLimits& limits)
{
  const std::size_t colon = text.find(':');
  if (text.empty() || colon == std::string_view::npos || text.find(':', colon + 1u) != std::string_view::npos)
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_identity",
                               "Invalid content identity '" + diagnostic_excerpt(text) +
                                 "': expected <namespace>:<family>/<local-name> with exactly one ':'");
  }
  const std::size_t slash = text.find('/', colon + 1u);
  if (slash == std::string_view::npos || text.find('/', slash + 1u) != std::string_view::npos)
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_identity",
                               "Invalid content identity '" + diagnostic_excerpt(text) +
                                 "': expected <namespace>:<family>/<local-name> with exactly one '/' after ':'");
  }

  ContentNamespace namespace_value;
  core::Status status = parse_content_namespace(text.substr(0, colon), namespace_value, limits);
  if (!status)
    return status;
  ContentFamily family_value;
  status = parse_content_family(text.substr(colon + 1u, slash - colon - 1u), family_value, limits);
  if (!status)
    return status;
  ContentLocalName local_value;
  status = parse_content_local_name(text.substr(slash + 1u), local_value, limits);
  if (!status)
    return status;

  std::string canonical;
  canonical.reserve(namespace_value.value().size() + family_value.value().size() + local_value.value().size() + 2u);
  canonical += namespace_value.value();
  canonical += ':';
  canonical += family_value.value();
  canonical += '/';
  canonical += local_value.value();
  out = ContentId(std::move(namespace_value), std::move(family_value), std::move(local_value), std::move(canonical));
  return core::Status::ok();
}

core::Status parse_package_id(std::string_view text, PackageId& out, const ContentLimits& limits)
{
  if (text.size() > limits.max_package_id_length || !valid_token(text, false))
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_package_id",
                               "Invalid package identifier '" + diagnostic_excerpt(text) +
                                 "': expected a single lowercase ASCII token " + "starting with a letter, within " +
                                 std::to_string(limits.max_package_id_length) + " bytes");
  }
  out = PackageId(std::string(text));
  return core::Status::ok();
}

core::Status parse_contributor_id(std::string_view text, ContributorId& out, const ContentLimits& limits)
{
  if (text.size() > limits.max_contributor_id_length || !valid_token(text, false))
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_contributor",
                               "Invalid contributor identifier '" + diagnostic_excerpt(text) +
                                 "': expected a single lowercase ASCII token " + "starting with a letter, within " +
                                 std::to_string(limits.max_contributor_id_length) + " bytes");
  }
  out = ContributorId(std::string(text));
  return core::Status::ok();
}

core::Status PackageVersion::parse(std::string_view text, PackageVersion& out, const ContentLimits& limits)
{
  const auto invalid = [&]()
  {
    return core::Status::error(
      core::ErrorCategory::validation, "content.invalid_version",
      "Invalid package version '" + diagnostic_excerpt(text) +
        "': expected major.minor.patch using unsigned 64-bit decimal components without leading zeros, within " +
        std::to_string(limits.max_version_length) + " bytes");
  };
  if (text.size() > limits.max_version_length)
    return invalid();

  const std::size_t first_dot = text.find('.');
  if (first_dot == std::string_view::npos)
    return invalid();
  const std::size_t second_dot = text.find('.', first_dot + 1u);
  if (second_dot == std::string_view::npos || text.find('.', second_dot + 1u) != std::string_view::npos)
    return invalid();

  std::uint64_t major = 0;
  std::uint64_t minor = 0;
  std::uint64_t patch = 0;
  if (!parse_component(text.substr(0, first_dot), major) ||
      !parse_component(text.substr(first_dot + 1u, second_dot - first_dot - 1u), minor) ||
      !parse_component(text.substr(second_dot + 1u), patch))
    return invalid();

  PackageVersion result;
  result.valid_ = true;
  result.major_ = major;
  result.minor_ = minor;
  result.patch_ = patch;
  result.canonical_ = std::to_string(major) + '.' + std::to_string(minor) + '.' + std::to_string(patch);
  out = std::move(result);
  return core::Status::ok();
}

const char* to_string(VersionOperator op) noexcept
{
  switch (op)
  {
    case VersionOperator::any:
      return "any";
    case VersionOperator::equal:
      return "=";
    case VersionOperator::greater:
      return ">";
    case VersionOperator::greater_equal:
      return ">=";
    case VersionOperator::less:
      return "<";
    case VersionOperator::less_equal:
      return "<=";
  }
  return "any";
}

bool VersionConstraint::matches(const PackageVersion& candidate) const noexcept
{
  if (!candidate.valid())
    return false;
  if (op == VersionOperator::any)
    return true;
  if (!version.valid())
    return false;
  switch (op)
  {
    case VersionOperator::any:
      return true;
    case VersionOperator::equal:
      return candidate == version;
    case VersionOperator::greater:
      return candidate > version;
    case VersionOperator::greater_equal:
      return candidate >= version;
    case VersionOperator::less:
      return candidate < version;
    case VersionOperator::less_equal:
      return candidate <= version;
  }
  return false;
}

std::string VersionConstraint::canonical() const
{
  if (op == VersionOperator::any)
    return "any";
  return std::string(to_string(op)) + version.canonical();
}

core::Status parse_version_constraint(std::string_view text, VersionConstraint& out, const ContentLimits& limits)
{
  const auto invalid = [&]()
  {
    return core::Status::error(
      core::ErrorCategory::validation, "content.invalid_version_constraint",
      "Invalid version constraint '" + diagnostic_excerpt(text) +
        "': expected 'any', a major.minor.patch version, or one of =, >, >=, <, <= directly followed by a version");
  };
  if (text == "any")
  {
    out = VersionConstraint{};
    return core::Status::ok();
  }
  VersionOperator op = VersionOperator::equal;
  std::string_view version_text = text;
  if (text.starts_with(">="))
  {
    op = VersionOperator::greater_equal;
    version_text = text.substr(2u);
  }
  else if (text.starts_with("<="))
  {
    op = VersionOperator::less_equal;
    version_text = text.substr(2u);
  }
  else if (text.starts_with('>'))
  {
    op = VersionOperator::greater;
    version_text = text.substr(1u);
  }
  else if (text.starts_with('<'))
  {
    op = VersionOperator::less;
    version_text = text.substr(1u);
  }
  else if (text.starts_with('='))
  {
    op = VersionOperator::equal;
    version_text = text.substr(1u);
  }
  if (version_text.empty() || version_text.size() > limits.max_version_length)
    return invalid();

  PackageVersion version;
  const core::Status parsed = PackageVersion::parse(version_text, version, limits);
  if (!parsed)
    return invalid();

  VersionConstraint result;
  result.op = op;
  result.version = std::move(version);
  out = std::move(result);
  return core::Status::ok();
}

core::Status validate_source_origin(const SourceOrigin& origin, const ContentLimits& limits)
{
  if (origin.kind.empty() || origin.kind.size() > limits.max_origin_kind_length || !valid_token(origin.kind, true))
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_origin",
                               "Invalid source origin kind '" + diagnostic_excerpt(origin.kind) +
                                 "': expected a lowercase ASCII token starting with a letter, within " +
                                 std::to_string(limits.max_origin_kind_length) + " bytes");
  }
  if (origin.locator.empty())
    return core::Status::ok();
  if (origin.locator.size() > limits.max_origin_locator_length)
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_origin",
                               "Unsafe source origin locator: length exceeds " +
                                 std::to_string(limits.max_origin_locator_length) + " bytes");
  }
  std::size_t start = 0;
  while (start <= origin.locator.size())
  {
    const std::size_t slash = origin.locator.find('/', start);
    const std::size_t length = slash == std::string::npos ? origin.locator.size() - start : slash - start;
    const std::string_view segment(origin.locator.data() + start, length);
    bool segment_ok = !segment.empty() && segment != "." && segment != "..";
    for (const char character : segment)
    {
      const bool allowed = is_lower_ascii(character) || (character >= 'A' && character <= 'Z') ||
                           is_digit_ascii(character) || character == '_' || character == '-' || character == '.';
      if (!allowed)
      {
        segment_ok = false;
        break;
      }
    }
    if (!segment_ok)
    {
      return core::Status::error(
        core::ErrorCategory::validation, "content.invalid_origin",
        "Unsafe source origin locator '" + diagnostic_excerpt(origin.locator) +
          "': expected a relative forward-slash path with non-empty segments that are not '.' or '..'");
    }
    if (slash == std::string::npos)
      break;
    start = slash + 1u;
  }
  return core::Status::ok();
}

} // namespace ct::content

namespace std
{

std::size_t hash<ct::content::ContentNamespace>::operator()(const ct::content::ContentNamespace& value) const noexcept
{
  return std::hash<std::string>{}(value.value());
}

std::size_t hash<ct::content::ContentFamily>::operator()(const ct::content::ContentFamily& value) const noexcept
{
  return std::hash<std::string>{}(value.value());
}

std::size_t hash<ct::content::ContentLocalName>::operator()(const ct::content::ContentLocalName& value) const noexcept
{
  return std::hash<std::string>{}(value.value());
}

std::size_t hash<ct::content::ContentId>::operator()(const ct::content::ContentId& value) const noexcept
{
  return std::hash<std::string>{}(value.canonical());
}

std::size_t hash<ct::content::PackageId>::operator()(const ct::content::PackageId& value) const noexcept
{
  return std::hash<std::string>{}(value.value());
}

std::size_t hash<ct::content::ContributorId>::operator()(const ct::content::ContributorId& value) const noexcept
{
  return std::hash<std::string>{}(value.value());
}

std::size_t hash<ct::content::PackageVersion>::operator()(const ct::content::PackageVersion& value) const noexcept
{
  return std::hash<std::string>{}(value.canonical());
}

} // namespace std
