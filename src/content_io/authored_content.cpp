#include <ct/content/campaign_definition.hpp>
#include <ct/content/definition.hpp>
#include <ct/content/identity.hpp>
#include <ct/content_io/authored_content.hpp>
#include <ct/core/ascii.hpp>

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

namespace ct::content_io
{

namespace
{

struct Line final
{
  std::size_t number{1};
  std::string text{};
};

struct Token final
{
  std::string text{};
  bool quoted{false};
};

struct ParserContext final
{
  std::string_view source{};
  const AuthoredContentLimits* limits{nullptr};
  const std::vector<Line>* lines{nullptr};
};

core::Status parse_error(core::ErrorCategory category, std::string_view code, std::string_view source, std::size_t line,
                         std::string_view message)
{
  return core::Status::error(category, std::string(code),
                             std::string(source) + ":" + std::to_string(line) + ": " + std::string(message));
}

core::Status contextualize(core::Status status, std::string_view source, std::size_t line)
{
  if (status)
    return status;
  const core::Diagnostic& diagnostic = status.diagnostics().front();
  return core::Status::error(diagnostic.category, diagnostic.code,
                             std::string(source) + ":" + std::to_string(line) + ": " + diagnostic.message);
}

core::Status contextualize(core::Status status, std::string_view source)
{
  if (status)
    return status;
  const core::Diagnostic& diagnostic = status.diagnostics().front();
  return core::Status::error(diagnostic.category, diagnostic.code, std::string(source) + ": " + diagnostic.message);
}

core::Status validate_text(std::string_view text, std::string_view source, const AuthoredContentLimits& limits,
                           std::vector<Line>& lines)
{
  if (text.size() > limits.max_file_bytes)
  {
    return core::Status::error(core::ErrorCategory::resource_exhausted, "content_io.limit_exceeded",
                               std::string(source) + ": file exceeds " + std::to_string(limits.max_file_bytes) +
                                 " byte limit");
  }
  const auto invalid = [&]()
  {
    return core::Status::error(core::ErrorCategory::malformed_input, "content_io.invalid_text",
                               std::string(source) +
                                 ": malformed UTF-8, disallowed control byte or malformed line ending");
  };
  const auto line_too_long = [&]()
  {
    return core::Status::error(core::ErrorCategory::resource_exhausted, "content_io.limit_exceeded",
                               std::string(source) + ": line exceeds " + std::to_string(limits.max_line_length) +
                                 " byte limit");
  };
  std::size_t line_number = 1;
  std::size_t line_start = 0;
  std::size_t index = 0;
  while (index < text.size())
  {
    const unsigned char value = static_cast<unsigned char>(text[index]);
    if (value == '\n')
    {
      std::size_t end = index;
      if (end > line_start && text[end - 1u] == '\r')
        --end;
      const std::string_view raw = text.substr(line_start, end - line_start);
      if (raw.size() > limits.max_line_length)
        return line_too_long();
      if (raw.find('\r') != std::string_view::npos)
        return invalid();
      std::size_t first = 0;
      while (first < raw.size() && raw[first] == ' ')
        ++first;
      std::size_t last = raw.size();
      while (last > first && raw[last - 1u] == ' ')
        --last;
      if (first < last)
      {
        const std::string_view trimmed = raw.substr(first, last - first);
        if (trimmed.front() != '#')
        {
          Line line;
          line.number = line_number;
          line.text = std::string(trimmed);
          lines.push_back(std::move(line));
        }
      }
      ++line_number;
      line_start = index + 1u;
      ++index;
      continue;
    }
    if ((core::is_ascii_control(value) && value != '\r') ||
        (value == '\r' && (index + 1u >= text.size() || text[index + 1u] != '\n')))
      return invalid();
    if (value < 0x80u)
    {
      ++index;
      continue;
    }
    std::size_t continuation = 0;
    std::uint32_t codepoint = 0;
    if (value >= 0xC2u && value <= 0xDFu)
    {
      continuation = 1;
      codepoint = value & 0x1Fu;
    }
    else if (value >= 0xE0u && value <= 0xEFu)
    {
      continuation = 2;
      codepoint = value & 0x0Fu;
    }
    else if (value >= 0xF0u && value <= 0xF4u)
    {
      continuation = 3;
      codepoint = value & 0x07u;
    }
    else
    {
      return invalid();
    }
    if (index + continuation >= text.size())
      return invalid();
    for (std::size_t offset = 1; offset <= continuation; ++offset)
    {
      const unsigned char next = static_cast<unsigned char>(text[index + offset]);
      if ((next & 0xC0u) != 0x80u)
        return invalid();
      codepoint = (codepoint << 6u) | (next & 0x3Fu);
    }
    if (continuation == 2 && codepoint < 0x800u)
      return invalid();
    if (continuation == 3 && codepoint < 0x10000u)
      return invalid();
    if (codepoint >= 0xD800u && codepoint <= 0xDFFFu)
      return invalid();
    if (codepoint > 0x10FFFFu)
      return invalid();
    index += continuation + 1u;
  }
  if (line_start < text.size())
  {
    const std::size_t end = text.size();
    if (end > line_start && text[end - 1u] == '\r')
      return invalid();
    const std::string_view raw = text.substr(line_start, end - line_start);
    if (raw.size() > limits.max_line_length)
      return line_too_long();
    if (raw.find('\r') != std::string_view::npos)
      return invalid();
    std::size_t first = 0;
    while (first < raw.size() && raw[first] == ' ')
      ++first;
    std::size_t last = raw.size();
    while (last > first && raw[last - 1u] == ' ')
      --last;
    if (first < last)
    {
      const std::string_view trimmed = raw.substr(first, last - first);
      if (trimmed.front() != '#')
      {
        Line line;
        line.number = line_number;
        line.text = std::string(trimmed);
        lines.push_back(std::move(line));
      }
    }
  }
  return core::Status::ok();
}

core::Status split_lines(std::string_view text, std::string_view source, const AuthoredContentLimits& limits,
                         std::vector<Line>& lines)
{
  std::vector<Line> parsed;
  core::Status status = validate_text(text, source, limits, parsed);
  if (!status)
    return status;
  lines = std::move(parsed);
  return core::Status::ok();
}

bool tokenize_line(std::string_view text, std::vector<Token>& tokens, std::string& error)
{
  tokens.clear();
  std::size_t index = 0;
  while (index < text.size())
  {
    while (index < text.size() && text[index] == ' ')
      ++index;
    if (index >= text.size())
      break;
    if (text[index] == '"')
    {
      ++index;
      std::string value;
      bool closed = false;
      while (index < text.size())
      {
        const char character = text[index];
        if (character == '\\')
        {
          if (index + 1u >= text.size())
          {
            error = "unterminated escape sequence in quoted text";
            return false;
          }
          const char escaped = text[index + 1u];
          if (escaped == '\\' || escaped == '"')
          {
            value.push_back(escaped);
            index += 2u;
            continue;
          }
          error = "unsupported escape sequence in quoted text";
          return false;
        }
        if (character == '"')
        {
          closed = true;
          ++index;
          break;
        }
        value.push_back(character);
        ++index;
      }
      if (!closed)
      {
        error = "unterminated quoted text";
        return false;
      }
      if (index < text.size() && text[index] != ' ')
      {
        error = "quoted text must be followed by a space or line end";
        return false;
      }
      tokens.push_back(Token{std::move(value), true});
      continue;
    }
    const std::size_t start = index;
    while (index < text.size() && text[index] != ' ')
    {
      if (text[index] == '"')
      {
        error = "unexpected quote inside unquoted token";
        return false;
      }
      ++index;
    }
    tokens.push_back(Token{std::string(text.substr(start, index - start)), false});
  }
  return true;
}

bool parse_i64(const Token& token, std::int64_t& out, std::string& error)
{
  if (token.quoted || token.text.empty())
  {
    error = "expected a decimal integer";
    return false;
  }
  std::int64_t value = 0;
  const char* const begin = token.text.data();
  const char* const end = begin + token.text.size();
  const auto result = std::from_chars(begin, end, value, 10);
  if (result.ec != std::errc{} || result.ptr != end)
  {
    error = "invalid or out-of-range decimal integer '" + token.text + "'";
    return false;
  }
  out = value;
  return true;
}

bool parse_bool_token(const Token& token, bool& out, std::string& error)
{
  if (!token.quoted && token.text == "true")
  {
    out = true;
    return true;
  }
  if (!token.quoted && token.text == "false")
  {
    out = false;
    return true;
  }
  error = "expected 'true' or 'false'";
  return false;
}

core::Status parse_family_literal(std::string_view text, ct::content::ContentFamily& out)
{
  return ct::content::parse_content_family(text, out);
}

core::Status reference_from_id(std::string_view family, std::string_view id_text, ct::content::ContentReference& out,
                               const std::string& source, std::size_t line, const AuthoredContentLimits& limits)
{
  ct::content::ContentId id;
  core::Status status = ct::content::ContentId::parse(id_text, id, limits.content_limits);
  if (!status)
    return contextualize(std::move(status), source, line);
  ct::content::ContentFamily content_family;
  status = parse_family_literal(family, content_family);
  if (!status)
    return contextualize(std::move(status), source, line);
  out = ct::content::ContentReference{content_family, id};
  return core::Status::ok();
}

core::Status reference_from_target_id(std::string_view id_text, ct::content::ContentReference& out,
                                      const std::string& source, std::size_t line, const AuthoredContentLimits& limits)
{
  ct::content::ContentId id;
  core::Status status = ct::content::ContentId::parse(id_text, id, limits.content_limits);
  if (!status)
    return contextualize(std::move(status), source, line);
  out = ct::content::ContentReference{id.family(), id};
  return core::Status::ok();
}

struct TraitPayload final
{
  bool has_label{false};
  std::string label{};
  bool has_magnitude{false};
  std::int64_t magnitude{0};
};

struct OptionPayload final
{
  bool overlay{false};
  bool has_label{false};
  std::string label{};
  bool has_value{false};
  std::int64_t value{0};
  bool has_trait{false};
  ct::content::ContentReference trait{};
  bool clear_trait{false};
};

struct CampaignDefinitionPayload final
{
  bool has_label{false};
  std::string label{};
  bool has_description{false};
  std::string description{};
  bool has_profile{false};
  std::string profile{};
  std::vector<ct::content::PackageId> roots{};
  bool has_bootstrap{false};
  ct::content::ContentReference bootstrap{};
};

struct BootstrapPayload final
{
  bool has_label{false};
  std::string label{};
  bool has_stage{false};
  ct::content::ContentReference stage{};
  bool has_field{false};
  ct::content::ContentReference field{};
  bool has_presentation{false};
  ct::content::ContentReference presentation{};
  std::vector<ct::content::CampaignCounterInitial> counters{};
  std::vector<ct::content::CampaignFlagInitial> flags{};
};

struct CounterPayload final
{
  bool has_label{false};
  std::string label{};
  bool has_minimum{false};
  std::int64_t minimum{0};
  bool has_maximum{false};
  std::int64_t maximum{0};
  bool has_initial{false};
  std::int64_t initial{0};
};

struct FlagPayload final
{
  bool has_label{false};
  std::string label{};
};

struct StagePayload final
{
  bool overlay{false};
  bool has_label{false};
  std::string label{};
  bool has_description{false};
  std::string description{};
  bool transitions_present{false};
  bool transitions_none{false};
  std::vector<ct::content::CampaignTransition> transitions{};
};

struct OutcomePayload final
{
  bool overlay{false};
  bool has_label{false};
  std::string label{};
  bool has_description{false};
  std::string description{};
  bool has_success{false};
  bool success{true};
};

struct ScriptPayload final
{
  bool has_label{false};
  std::string label{};
  bool has_description{false};
  std::string description{};
  bool has_source{false};
  std::string source{};
  bool has_entry{false};
  std::string entry{};
  bool has_host_api{false};
  std::uint32_t host_api{ct::content::kScriptHostApiVersion};
  std::vector<std::string> capabilities{};
};

struct EventPayload final
{
  bool has_label{false};
  std::string label{};
  bool has_description{false};
  std::string description{};
  bool has_trigger{false};
  std::string trigger{};
  bool has_context{false};
  ct::content::EventContextKind context{ct::content::EventContextKind::campaign};
  bool has_script{false};
  ct::content::ContentReference script{};
};

using CampaignTransition = ct::content::CampaignTransition;

core::Status parse_synthetic_trait_payload(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                           TraitPayload& out)
{
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "definition block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    std::string token_error;
    if (!tokenize_line(line.text, tokens, token_error))
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         token_error);
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      return core::Status::ok();
    }
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected a field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'label' requires one quoted text value");
      if (out.has_label)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'label'");
      out.has_label = true;
      out.label = tokens[1].text;
    }
    else if (keyword == "magnitude")
    {
      if (tokens.size() != 2)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'magnitude' requires one integer value");
      if (out.has_magnitude)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'magnitude'");
      std::string int_error;
      if (!parse_i64(tokens[1], out.magnitude, int_error))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           int_error);
      out.has_magnitude = true;
    }
    else
    {
      return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source, line.number,
                         "unknown trait field '" + keyword + "'");
    }
    ++index;
  }
}

core::Status parse_synthetic_option_payload(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                            bool overlay, OptionPayload& out)
{
  out.overlay = overlay;
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "definition block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    std::string token_error;
    if (!tokenize_line(line.text, tokens, token_error))
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         token_error);
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      return core::Status::ok();
    }
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected a field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'label' requires one quoted text value");
      if (out.has_label)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'label'");
      out.has_label = true;
      out.label = tokens[1].text;
    }
    else if (keyword == "value")
    {
      if (tokens.size() != 2)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'value' requires one integer value");
      if (out.has_value)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'value'");
      std::string int_error;
      if (!parse_i64(tokens[1], out.value, int_error))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           int_error);
      out.has_value = true;
    }
    else if ((!overlay && keyword == "trait") || (overlay && keyword == "set_trait"))
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires 'none' or a content identity");
      if (out.has_trait || out.clear_trait)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate trait field");
      if (tokens[1].text == "none")
      {
        if (overlay)
          return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                             "field 'set_trait' requires a content identity");
        out.has_trait = false;
      }
      else
      {
        ct::content::ContentReference reference;
        core::Status status = reference_from_id(ct::content::kSyntheticTraitFamily, tokens[1].text, reference,
                                                std::string(ctx.source), line.number, *ctx.limits);
        if (!status)
          return status;
        out.has_trait = true;
        out.trait = reference;
      }
    }
    else if (overlay && keyword == "clear_trait")
    {
      if (tokens.size() != 1)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'clear_trait' takes no value");
      if (out.has_trait || out.clear_trait)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate trait field");
      out.clear_trait = true;
    }
    else
    {
      return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source, line.number,
                         "unknown option field '" + keyword + "'");
    }
    ++index;
  }
}

core::Status parse_campaign_definition_payload(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                               CampaignDefinitionPayload& out)
{
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "campaign definition block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    std::string token_error;
    if (!tokenize_line(line.text, tokens, token_error))
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         token_error);
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      return core::Status::ok();
    }
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected a field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label" || keyword == "description" || keyword == "profile")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires one quoted text value");
      bool* present = keyword == "label"         ? &out.has_label
                      : keyword == "description" ? &out.has_description
                                                 : &out.has_profile;
      std::string* target = keyword == "label"         ? &out.label
                            : keyword == "description" ? &out.description
                                                       : &out.profile;
      if (*present)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field '" + keyword + "'");
      *present = true;
      *target = tokens[1].text;
    }
    else if (keyword == "root")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'root' requires one package identifier");
      ct::content::PackageId package_id;
      core::Status status = ct::content::parse_package_id(tokens[1].text, package_id, ctx.limits->content_limits);
      if (!status)
        return contextualize(std::move(status), ctx.source, line.number);
      out.roots.push_back(package_id);
    }
    else if (keyword == "bootstrap")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'bootstrap' requires one content identity");
      if (out.has_bootstrap)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'bootstrap'");
      core::Status status = reference_from_id(ct::content::kCampaignBootstrapFamily, tokens[1].text, out.bootstrap,
                                              std::string(ctx.source), line.number, *ctx.limits);
      if (!status)
        return status;
      out.has_bootstrap = true;
    }
    else
    {
      return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source, line.number,
                         "unknown campaign definition field '" + keyword + "'");
    }
    ++index;
  }
}

core::Status parse_campaign_bootstrap_payload(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                              BootstrapPayload& out)
{
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "campaign bootstrap block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    std::string token_error;
    if (!tokenize_line(line.text, tokens, token_error))
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         token_error);
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      return core::Status::ok();
    }
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected a field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'label' requires one quoted text value");
      if (out.has_label)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'label'");
      out.has_label = true;
      out.label = tokens[1].text;
    }
    else if (keyword == "stage")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'stage' requires one content identity");
      if (out.has_stage)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'stage'");
      core::Status status = reference_from_id(ct::content::kCampaignStageFamily, tokens[1].text, out.stage,
                                              std::string(ctx.source), line.number, *ctx.limits);
      if (!status)
        return status;
      out.has_stage = true;
    }
    else if (keyword == "field")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'field' requires one field-world content identity");
      if (out.has_field)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'field'");
      core::Status status = reference_from_id(ct::content::kFieldWorldFamily, tokens[1].text, out.field,
                                              std::string(ctx.source), line.number, *ctx.limits);
      if (!status)
        return status;
      out.has_field = true;
    }
    else if (keyword == "presentation")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'presentation' requires one presentation show content identity");
      if (out.has_presentation)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'presentation'");
      core::Status status = reference_from_id(ct::content::kPresentationShowFamily, tokens[1].text, out.presentation,
                                              std::string(ctx.source), line.number, *ctx.limits);
      if (!status)
        return status;
      out.has_presentation = true;
    }
    else if (keyword == "initial_counter")
    {
      if (tokens.size() != 3 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'initial_counter' requires a counter identity and integer value");
      ct::content::CampaignCounterInitial entry;
      core::Status status = reference_from_id(ct::content::kCampaignCounterFamily, tokens[1].text, entry.counter,
                                              std::string(ctx.source), line.number, *ctx.limits);
      if (!status)
        return status;
      std::string int_error;
      if (!parse_i64(tokens[2], entry.value, int_error))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           int_error);
      out.counters.push_back(entry);
    }
    else if (keyword == "initial_flag")
    {
      if (tokens.size() != 3 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'initial_flag' requires a flag identity and boolean value");
      ct::content::CampaignFlagInitial entry;
      core::Status status = reference_from_id(ct::content::kCampaignFlagFamily, tokens[1].text, entry.flag,
                                              std::string(ctx.source), line.number, *ctx.limits);
      if (!status)
        return status;
      std::string bool_error;
      if (!parse_bool_token(tokens[2], entry.value, bool_error))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           bool_error);
      out.flags.push_back(entry);
    }
    else
    {
      return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source, line.number,
                         "unknown campaign bootstrap field '" + keyword + "'");
    }
    ++index;
  }
}

core::Status parse_campaign_counter_payload(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                            CounterPayload& out)
{
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "campaign counter block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    std::string token_error;
    if (!tokenize_line(line.text, tokens, token_error))
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         token_error);
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      return core::Status::ok();
    }
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected a field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'label' requires one quoted text value");
      if (out.has_label)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'label'");
      out.has_label = true;
      out.label = tokens[1].text;
    }
    else if (keyword == "minimum" || keyword == "maximum" || keyword == "initial")
    {
      if (tokens.size() != 2)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires one integer value");
      bool* present = keyword == "minimum"   ? &out.has_minimum
                      : keyword == "maximum" ? &out.has_maximum
                                             : &out.has_initial;
      std::int64_t* target = keyword == "minimum" ? &out.minimum : keyword == "maximum" ? &out.maximum : &out.initial;
      if (*present)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field '" + keyword + "'");
      std::string int_error;
      if (!parse_i64(tokens[1], *target, int_error))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           int_error);
      *present = true;
    }
    else
    {
      return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source, line.number,
                         "unknown campaign counter field '" + keyword + "'");
    }
    ++index;
  }
}

core::Status parse_campaign_flag_payload(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                         FlagPayload& out)
{
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "campaign flag block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    std::string token_error;
    if (!tokenize_line(line.text, tokens, token_error))
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         token_error);
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      return core::Status::ok();
    }
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected a field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'label' requires one quoted text value");
      if (out.has_label)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'label'");
      out.has_label = true;
      out.label = tokens[1].text;
    }
    else
    {
      return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source, line.number,
                         "unknown campaign flag field '" + keyword + "'");
    }
    ++index;
  }
}

core::Status parse_condition_kind(std::string_view text, ct::content::CampaignConditionKind& out)
{
  if (text == "counter_at_least")
    out = ct::content::CampaignConditionKind::counter_at_least;
  else if (text == "counter_at_most")
    out = ct::content::CampaignConditionKind::counter_at_most;
  else if (text == "counter_equals")
    out = ct::content::CampaignConditionKind::counter_equals;
  else if (text == "flag_equals")
    out = ct::content::CampaignConditionKind::flag_equals;
  else
    return core::Status::error(core::ErrorCategory::malformed_input, "content_io.unknown_construct",
                               "unknown campaign condition kind '" + std::string(text) + "'");
  return core::Status::ok();
}

core::Status parse_effect_kind(std::string_view text, ct::content::CampaignEffectKind& out)
{
  if (text == "counter_add")
    out = ct::content::CampaignEffectKind::counter_add;
  else if (text == "counter_set")
    out = ct::content::CampaignEffectKind::counter_set;
  else if (text == "flag_set")
    out = ct::content::CampaignEffectKind::flag_set;
  else
    return core::Status::error(core::ErrorCategory::malformed_input, "content_io.unknown_construct",
                               "unknown campaign effect kind '" + std::string(text) + "'");
  return core::Status::ok();
}

core::Status parse_transition_block(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                    CampaignTransition& out)
{
  if (ctx.limits->max_block_depth < 2u)
  {
    return parse_error(core::ErrorCategory::resource_exhausted, "content_io.limit_exceeded", ctx.source, header_line,
                       "transition block exceeds configured block depth limit");
  }
  bool has_target = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "transition block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    std::string token_error;
    if (!tokenize_line(line.text, tokens, token_error))
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         token_error);
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      if (!has_target)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                           "transition requires a 'target' field");
      return core::Status::ok();
    }
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected a field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "condition")
    {
      if (tokens.size() != 4 || tokens[1].quoted || tokens[2].quoted || tokens[3].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'condition' requires kind, target identity and integer value");
      ct::content::CampaignCondition condition;
      core::Status status = parse_condition_kind(tokens[1].text, condition.kind);
      if (!status)
        return contextualize(std::move(status), ctx.source, line.number);
      const std::string_view required = condition.kind == ct::content::CampaignConditionKind::flag_equals
                                          ? ct::content::kCampaignFlagFamily
                                          : ct::content::kCampaignCounterFamily;
      status = reference_from_id(required, tokens[2].text, condition.target, std::string(ctx.source), line.number,
                                 *ctx.limits);
      if (!status)
        return status;
      std::string int_error;
      if (!parse_i64(tokens[3], condition.value, int_error))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           int_error);
      out.conditions.push_back(condition);
    }
    else if (keyword == "effect")
    {
      if (tokens.size() != 4 || tokens[1].quoted || tokens[2].quoted || tokens[3].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'effect' requires kind, target identity and integer value");
      ct::content::CampaignEffect effect;
      core::Status status = parse_effect_kind(tokens[1].text, effect.kind);
      if (!status)
        return contextualize(std::move(status), ctx.source, line.number);
      const std::string_view required = effect.kind == ct::content::CampaignEffectKind::flag_set
                                          ? ct::content::kCampaignFlagFamily
                                          : ct::content::kCampaignCounterFamily;
      status =
        reference_from_id(required, tokens[2].text, effect.target, std::string(ctx.source), line.number, *ctx.limits);
      if (!status)
        return status;
      std::string int_error;
      if (!parse_i64(tokens[3], effect.value, int_error))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           int_error);
      out.effects.push_back(effect);
    }
    else if (keyword == "target")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'target' requires one content identity");
      if (has_target)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'target'");
      core::Status status =
        reference_from_target_id(tokens[1].text, out.target, std::string(ctx.source), line.number, *ctx.limits);
      if (!status)
        return status;
      has_target = true;
    }
    else
    {
      return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source, line.number,
                         "unknown transition field '" + keyword + "'");
    }
    ++index;
  }
}

core::Status parse_campaign_stage_payload(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                          bool overlay, StagePayload& out)
{
  out.overlay = overlay;
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "campaign stage block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    std::string token_error;
    if (!tokenize_line(line.text, tokens, token_error))
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         token_error);
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      return core::Status::ok();
    }
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected a field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label" || keyword == "description")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires one quoted text value");
      bool* present = keyword == "label" ? &out.has_label : &out.has_description;
      std::string* target = keyword == "label" ? &out.label : &out.description;
      if (*present)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field '" + keyword + "'");
      *present = true;
      *target = tokens[1].text;
    }
    else if (keyword == "transitions" && overlay)
    {
      if (tokens.size() != 2 || tokens[1].text != "none")
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'transitions' supports only 'none'");
      if (out.transitions_present)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate transitions declaration");
      out.transitions_present = true;
      out.transitions_none = true;
    }
    else if (keyword == "transition")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'transition' requires one input token");
      if (out.transitions_none)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "transitions 'none' cannot be combined with transition blocks");
      if (out.transitions.size() >= ctx.limits->content_limits.max_transitions_per_stage)
        return parse_error(core::ErrorCategory::resource_exhausted, "content_io.limit_exceeded", ctx.source,
                           line.number, "stage exceeds configured transition limit");
      CampaignTransition transition;
      transition.input = tokens[1].text;
      const std::size_t transition_line = line.number;
      ++index;
      core::Status status = parse_transition_block(ctx, index, transition_line, transition);
      if (!status)
        return status;
      out.transitions_present = true;
      out.transitions.push_back(std::move(transition));
      continue;
    }
    else
    {
      return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source, line.number,
                         "unknown campaign stage field '" + keyword + "'");
    }
    ++index;
  }
}

core::Status parse_campaign_outcome_payload(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                            bool overlay, OutcomePayload& out)
{
  out.overlay = overlay;
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "campaign outcome block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    std::string token_error;
    if (!tokenize_line(line.text, tokens, token_error))
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         token_error);
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      return core::Status::ok();
    }
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected a field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label" || keyword == "description")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires one quoted text value");
      bool* present = keyword == "label" ? &out.has_label : &out.has_description;
      std::string* target = keyword == "label" ? &out.label : &out.description;
      if (*present)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field '" + keyword + "'");
      *present = true;
      *target = tokens[1].text;
    }
    else if (keyword == "success")
    {
      if (tokens.size() != 2)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'success' requires 'true' or 'false'");
      if (out.has_success)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'success'");
      std::string bool_error;
      if (!parse_bool_token(tokens[1], out.success, bool_error))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           bool_error);
      out.has_success = true;
    }
    else
    {
      return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source, line.number,
                         "unknown campaign outcome field '" + keyword + "'");
    }
    ++index;
  }
}

core::Status parse_script_definition_payload(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                             ScriptPayload& out)
{
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "script definition block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    std::string token_error;
    if (!tokenize_line(line.text, tokens, token_error))
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         token_error);
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      return core::Status::ok();
    }
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected a field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label" || keyword == "description")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires one quoted text value");
      bool* present = keyword == "label" ? &out.has_label : &out.has_description;
      std::string* target = keyword == "label" ? &out.label : &out.description;
      if (*present)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field '" + keyword + "'");
      *present = true;
      *target = tokens[1].text;
    }
    else if (keyword == "source")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'source' requires one quoted relative path");
      if (out.has_source)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'source'");
      out.has_source = true;
      out.source = tokens[1].text;
    }
    else if (keyword == "entry")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'entry' requires one quoted function path");
      if (out.has_entry)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'entry'");
      out.has_entry = true;
      out.entry = tokens[1].text;
    }
    else if (keyword == "host_api")
    {
      if (tokens.size() != 2 || tokens[1].quoted || tokens[1].text.empty())
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'host_api' requires an unsigned integer");
      if (out.has_host_api)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'host_api'");
      std::uint32_t value = 0;
      const char* const begin = tokens[1].text.data();
      const char* const end = begin + tokens[1].text.size();
      const auto result = std::from_chars(begin, end, value, 10);
      if (result.ec != std::errc{} || result.ptr != end)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "invalid or out-of-range host API version '" + tokens[1].text + "'");
      out.has_host_api = true;
      out.host_api = value;
    }
    else if (keyword == "capability")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'capability' requires one unquoted capability token");
      if (out.capabilities.size() >= ctx.limits->content_limits.max_script_capabilities)
        return parse_error(core::ErrorCategory::resource_exhausted, "content_io.limit_exceeded", ctx.source,
                           line.number, "script exceeds configured capability declaration limit");
      out.capabilities.push_back(tokens[1].text);
    }
    else
    {
      return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source, line.number,
                         "unknown script field '" + keyword + "'");
    }
    ++index;
  }
}

core::Status parse_event_definition_payload(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                            EventPayload& out)
{
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "event definition block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    std::string token_error;
    if (!tokenize_line(line.text, tokens, token_error))
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         token_error);
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      return core::Status::ok();
    }
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected a field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label" || keyword == "description")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires one quoted text value");
      bool* present = keyword == "label" ? &out.has_label : &out.has_description;
      std::string* target = keyword == "label" ? &out.label : &out.description;
      if (*present)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field '" + keyword + "'");
      *present = true;
      *target = tokens[1].text;
    }
    else if (keyword == "trigger")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'trigger' requires one lowercase trigger token");
      if (out.has_trigger)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'trigger'");
      out.has_trigger = true;
      out.trigger = tokens[1].text;
    }
    else if (keyword == "context")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'context' requires 'campaign' or 'actor'");
      if (out.has_context)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'context'");
      if (tokens[1].text == "campaign")
        out.context = ct::content::EventContextKind::campaign;
      else if (tokens[1].text == "actor")
        out.context = ct::content::EventContextKind::actor;
      else
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "context must be 'campaign' or 'actor'");
      out.has_context = true;
    }
    else if (keyword == "script")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'script' requires one script content identity");
      if (out.has_script)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'script'");
      core::Status status = reference_from_id(ct::content::kScriptDefinitionFamily, tokens[1].text, out.script,
                                              std::string(ctx.source), line.number, *ctx.limits);
      if (!status)
        return status;
      out.has_script = true;
    }
    else
    {
      return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source, line.number,
                         "unknown event field '" + keyword + "'");
    }
    ++index;
  }
}

core::Status require_present(const ParserContext& ctx, std::size_t line, bool present, std::string_view field)
{
  if (present)
    return core::Status::ok();
  return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, line,
                     "missing required field '" + std::string(field) + "'");
}

bool parse_i32_token(const Token& token, std::int32_t& out, std::string& error)
{
  std::int64_t value = 0;
  if (!parse_i64(token, value, error))
    return false;
  if (value < std::numeric_limits<std::int32_t>::min() || value > std::numeric_limits<std::int32_t>::max())
  {
    error = "coordinate is outside the 32-bit signed range";
    return false;
  }
  out = static_cast<std::int32_t>(value);
  return true;
}

core::Status read_field_tokens(const ParserContext& ctx, const Line& line, std::vector<Token>& tokens)
{
  std::string token_error;
  if (!tokenize_line(line.text, tokens, token_error))
    return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                       token_error);
  return core::Status::ok();
}

core::Status parse_field_map_payload(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                     ct::content::FieldMapDefinition& out)
{
  bool has_label = false;
  bool has_width = false;
  bool has_height = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "map block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (core::Status status = read_field_tokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected a map field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'label' requires one quoted text value");
      if (has_label)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate map field 'label'");
      has_label = true;
      out.label = tokens[1].text;
    }
    else if (keyword == "width" || keyword == "height")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires one integer value");
      bool& present = keyword == "width" ? has_width : has_height;
      std::int32_t& target = keyword == "width" ? out.width : out.height;
      if (present)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate map field '" + keyword + "'");
      std::string int_error;
      if (!parse_i32_token(tokens[1], target, int_error))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           int_error);
      present = true;
    }
    else if (keyword == "row")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'row' requires one quoted tile row");
      if (out.rows.size() >= ctx.limits->content_limits.max_field_height)
        return parse_error(core::ErrorCategory::resource_exhausted, "content_io.limit_exceeded", ctx.source,
                           line.number, "map exceeds configured row limit");
      out.rows.push_back(tokens[1].text);
    }
    else
    {
      return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source, line.number,
                         "unknown map field '" + keyword + "'");
    }
    ++index;
  }
  if (core::Status status = require_present(ctx, header_line, has_label, "label"); !status)
    return status;
  if (core::Status status = require_present(ctx, header_line, has_width, "width"); !status)
    return status;
  return require_present(ctx, header_line, has_height, "height");
}

core::Status parse_field_place_payload(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                       ct::content::FieldPlaceDefinition& out)
{
  bool has_label = false;
  bool has_map = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "place block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (core::Status status = read_field_tokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected a place field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'label' requires one quoted text value");
      if (has_label)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate place field 'label'");
      has_label = true;
      out.label = tokens[1].text;
    }
    else if (keyword == "map")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'map' requires one map name");
      if (has_map)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate place field 'map'");
      has_map = true;
      out.map = tokens[1].text;
    }
    else if (keyword == "connect")
    {
      if (tokens.size() != 8 || tokens[1].quoted || tokens[2].quoted || tokens[3].quoted || tokens[3].text != "to" ||
          tokens[4].quoted || tokens[5].quoted || tokens[5].text != "at" || tokens[6].quoted || tokens[7].quoted)
      {
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'connect' requires '<x> <y> to <place> at <x> <y>'");
      }
      ct::content::FieldConnection connection;
      std::string int_error;
      if (!parse_i32_token(tokens[1], connection.from_x, int_error) ||
          !parse_i32_token(tokens[2], connection.from_y, int_error) ||
          !parse_i32_token(tokens[6], connection.to_x, int_error) ||
          !parse_i32_token(tokens[7], connection.to_y, int_error))
      {
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           int_error);
      }
      connection.target_place = tokens[4].text;
      out.connections.push_back(std::move(connection));
    }
    else
    {
      return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source, line.number,
                         "unknown place field '" + keyword + "'");
    }
    ++index;
  }
  if (core::Status status = require_present(ctx, header_line, has_label, "label"); !status)
    return status;
  return require_present(ctx, header_line, has_map, "map");
}

core::Status parse_field_actor_payload(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                       ct::content::FieldActorDefinition& out)
{
  bool has_label = false;
  bool has_role = false;
  bool has_persistent = false;
  bool has_place = false;
  bool has_position = false;
  bool has_facing = false;
  bool has_interaction = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "actor block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (core::Status status = read_field_tokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected an actor field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'label' requires one quoted text value");
      if (has_label)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate actor field 'label'");
      has_label = true;
      out.label = tokens[1].text;
    }
    else if (keyword == "role")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'role' requires 'leader' or 'npc'");
      if (has_role)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate actor field 'role'");
      const std::optional<ct::content::FieldActorRole> role = ct::content::field_actor_role_from_token(tokens[1].text);
      if (!role.has_value())
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'role' requires 'leader' or 'npc'");
      out.role = *role;
      has_role = true;
    }
    else if (keyword == "persistent")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'persistent' requires 'true' or 'false'");
      if (has_persistent)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate actor field 'persistent'");
      std::string bool_error;
      if (!parse_bool_token(tokens[1], out.persistent, bool_error))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           bool_error);
      has_persistent = true;
    }
    else if (keyword == "place")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'place' requires 'none' or a place name");
      if (has_place)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate actor field 'place'");
      has_place = true;
      out.place = tokens[1].text == "none" ? std::string{} : tokens[1].text;
    }
    else if (keyword == "position")
    {
      if (tokens.size() == 2 && !tokens[1].quoted && tokens[1].text == "none")
      {
        if (has_position)
          return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source,
                             line.number, "duplicate actor field 'position'");
        has_position = true;
        out.has_position = false;
      }
      else if (tokens.size() == 3 && !tokens[1].quoted && !tokens[2].quoted)
      {
        if (has_position)
          return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source,
                             line.number, "duplicate actor field 'position'");
        std::string int_error;
        if (!parse_i32_token(tokens[1], out.x, int_error) || !parse_i32_token(tokens[2], out.y, int_error))
          return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                             int_error);
        has_position = true;
        out.has_position = true;
      }
      else
      {
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'position' requires 'none' or two integer coordinates");
      }
    }
    else if (keyword == "facing")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'facing' requires a cardinal direction");
      if (has_facing)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate actor field 'facing'");
      const std::optional<ct::content::FieldDirection> direction =
        ct::content::field_direction_from_token(tokens[1].text);
      if (!direction.has_value())
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'facing' requires north, east, south or west");
      out.facing = *direction;
      has_facing = true;
    }
    else if (keyword == "interact")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'interact' requires 'none' or an event identity");
      if (has_interaction)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate actor field 'interact'");
      has_interaction = true;
      if (tokens[1].text != "none")
      {
        ct::content::ContentReference reference;
        core::Status status = reference_from_id(ct::content::kEventDefinitionFamily, tokens[1].text, reference,
                                                std::string(ctx.source), line.number, *ctx.limits);
        if (!status)
          return status;
        out.interaction = reference;
      }
    }
    else
    {
      return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source, line.number,
                         "unknown actor field '" + keyword + "'");
    }
    ++index;
  }
  if (core::Status status = require_present(ctx, header_line, has_label, "label"); !status)
    return status;
  if (core::Status status = require_present(ctx, header_line, has_role, "role"); !status)
    return status;
  if (core::Status status = require_present(ctx, header_line, has_persistent, "persistent"); !status)
    return status;
  if (core::Status status = require_present(ctx, header_line, has_place, "place"); !status)
    return status;
  if (core::Status status = require_present(ctx, header_line, has_position, "position"); !status)
    return status;
  if (core::Status status = require_present(ctx, header_line, has_facing, "facing"); !status)
    return status;
  return require_present(ctx, header_line, has_interaction, "interact");
}

core::Status parse_field_object_payload(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                        ct::content::FieldObjectDefinition& out)
{
  bool has_label = false;
  bool has_place = false;
  bool has_position = false;
  bool has_blocking = false;
  bool has_persistent = false;
  bool has_interaction = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "object block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (core::Status status = read_field_tokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected an object field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'label' requires one quoted text value");
      if (has_label)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate object field 'label'");
      has_label = true;
      out.label = tokens[1].text;
    }
    else if (keyword == "place")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'place' requires one place name");
      if (has_place)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate object field 'place'");
      has_place = true;
      out.place = tokens[1].text;
    }
    else if (keyword == "position")
    {
      if (tokens.size() != 3 || tokens[1].quoted || tokens[2].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'position' requires two integer coordinates");
      if (has_position)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate object field 'position'");
      std::string int_error;
      if (!parse_i32_token(tokens[1], out.x, int_error) || !parse_i32_token(tokens[2], out.y, int_error))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           int_error);
      has_position = true;
    }
    else if (keyword == "blocking" || keyword == "persistent")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires 'true' or 'false'");
      bool& present = keyword == "blocking" ? has_blocking : has_persistent;
      bool& target = keyword == "blocking" ? out.blocking : out.persistent;
      if (present)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate object field '" + keyword + "'");
      std::string bool_error;
      if (!parse_bool_token(tokens[1], target, bool_error))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           bool_error);
      present = true;
    }
    else if (keyword == "interact")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'interact' requires 'none' or an event identity");
      if (has_interaction)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate object field 'interact'");
      has_interaction = true;
      if (tokens[1].text != "none")
      {
        ct::content::ContentReference reference;
        core::Status status = reference_from_id(ct::content::kEventDefinitionFamily, tokens[1].text, reference,
                                                std::string(ctx.source), line.number, *ctx.limits);
        if (!status)
          return status;
        out.interaction = reference;
      }
    }
    else
    {
      return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source, line.number,
                         "unknown object field '" + keyword + "'");
    }
    ++index;
  }
  if (core::Status status = require_present(ctx, header_line, has_label, "label"); !status)
    return status;
  if (core::Status status = require_present(ctx, header_line, has_place, "place"); !status)
    return status;
  if (core::Status status = require_present(ctx, header_line, has_position, "position"); !status)
    return status;
  if (core::Status status = require_present(ctx, header_line, has_blocking, "blocking"); !status)
    return status;
  if (core::Status status = require_present(ctx, header_line, has_persistent, "persistent"); !status)
    return status;
  return require_present(ctx, header_line, has_interaction, "interact");
}

core::Status parse_field_world_payload(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                       ct::content::FieldWorldDefinition& out)
{
  bool has_label = false;
  bool has_description = false;
  bool has_start = false;
  bool has_leader = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "field world block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (core::Status status = read_field_tokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected a field world keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label" || keyword == "description")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires one quoted text value");
      if (keyword == "label")
      {
        if (has_label)
          return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source,
                             line.number, "duplicate field 'label'");
        has_label = true;
        out.label = tokens[1].text;
      }
      else
      {
        if (has_description)
          return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source,
                             line.number, "duplicate field 'description'");
        has_description = true;
        out.description = tokens[1].text;
      }
    }
    else if (keyword == "start")
    {
      if (tokens.size() != 4 || tokens[1].quoted || tokens[2].quoted || tokens[3].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'start' requires '<place> <x> <y>'");
      if (has_start)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'start'");
      std::string int_error;
      if (!parse_i32_token(tokens[2], out.start_x, int_error) || !parse_i32_token(tokens[3], out.start_y, int_error))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           int_error);
      out.start_place = tokens[1].text;
      has_start = true;
    }
    else if (keyword == "leader")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'leader' requires one actor name");
      if (has_leader)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'leader'");
      out.leader = tokens[1].text;
      has_leader = true;
    }
    else if (keyword == "map" || keyword == "place" || keyword == "actor" || keyword == "object")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "block '" + keyword + "' requires one local name");
      const std::string name = tokens[1].text;
      const std::size_t block_line = line.number;
      ++index;
      core::Status status = core::Status::ok();
      if (keyword == "map")
      {
        if (out.maps.size() >= ctx.limits->content_limits.max_field_maps)
          return parse_error(core::ErrorCategory::resource_exhausted, "content_io.limit_exceeded", ctx.source,
                             line.number, "world exceeds configured map limit");
        ct::content::FieldMapDefinition map;
        map.name = name;
        status = parse_field_map_payload(ctx, index, block_line, map);
        if (!status)
          return status;
        out.maps.push_back(std::move(map));
      }
      else if (keyword == "place")
      {
        if (out.places.size() >= ctx.limits->content_limits.max_field_places)
          return parse_error(core::ErrorCategory::resource_exhausted, "content_io.limit_exceeded", ctx.source,
                             line.number, "world exceeds configured place limit");
        ct::content::FieldPlaceDefinition place;
        place.name = name;
        status = parse_field_place_payload(ctx, index, block_line, place);
        if (!status)
          return status;
        out.places.push_back(std::move(place));
      }
      else if (keyword == "actor")
      {
        if (out.actors.size() + out.objects.size() >= ctx.limits->content_limits.max_field_entities)
          return parse_error(core::ErrorCategory::resource_exhausted, "content_io.limit_exceeded", ctx.source,
                             line.number, "world exceeds configured actor and object limit");
        ct::content::FieldActorDefinition actor;
        actor.name = name;
        status = parse_field_actor_payload(ctx, index, block_line, actor);
        if (!status)
          return status;
        out.actors.push_back(std::move(actor));
      }
      else
      {
        if (out.actors.size() + out.objects.size() >= ctx.limits->content_limits.max_field_entities)
          return parse_error(core::ErrorCategory::resource_exhausted, "content_io.limit_exceeded", ctx.source,
                             line.number, "world exceeds configured actor and object limit");
        ct::content::FieldObjectDefinition object;
        object.name = name;
        status = parse_field_object_payload(ctx, index, block_line, object);
        if (!status)
          return status;
        out.objects.push_back(std::move(object));
      }
      continue;
    }
    else
    {
      return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source, line.number,
                         "unknown field world keyword '" + keyword + "'");
    }
    ++index;
  }
  if (core::Status status = require_present(ctx, header_line, has_label, "label"); !status)
    return status;
  if (core::Status status = require_present(ctx, header_line, has_start, "start"); !status)
    return status;
  return require_present(ctx, header_line, has_leader, "leader");
}

#include "authored_parse_common.hpp"
#include "battle_parse.hpp"
#include "presentation_parse.hpp"

core::Status parse_definition_block(const ParserContext& ctx, std::size_t& index, ct::content::ContentPackage& package)
{
  const Line header = (*ctx.lines)[index];
  std::vector<Token> tokens;
  std::string token_error;
  if (!tokenize_line(header.text, tokens, token_error))
    return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, header.number,
                       token_error);
  if (tokens.size() != 2 || tokens[0].quoted || tokens[1].quoted || tokens[0].text != "definition")
    return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, header.number,
                       "expected 'definition <content-id>'");
  ct::content::ContentId id;
  core::Status status = ct::content::ContentId::parse(tokens[1].text, id, ctx.limits->content_limits);
  if (!status)
    return contextualize(std::move(status), ctx.source, header.number);
  std::size_t cursor = index + 1u;
  const std::string_view family = id.family().value();
  ct::content::ContentDefinition definition;
  if (family == ct::content::kSyntheticTraitFamily)
  {
    TraitPayload payload;
    status = parse_synthetic_trait_payload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    status = require_present(ctx, header.number, payload.has_label, "label");
    if (!status)
      return status;
    status = require_present(ctx, header.number, payload.has_magnitude, "magnitude");
    if (!status)
      return status;
    definition = ct::content::SyntheticTraitDefinition{id, std::move(payload.label), payload.magnitude};
  }
  else if (family == ct::content::kSyntheticOptionFamily)
  {
    OptionPayload payload;
    status = parse_synthetic_option_payload(ctx, cursor, header.number, false, payload);
    if (!status)
      return status;
    status = require_present(ctx, header.number, payload.has_label, "label");
    if (!status)
      return status;
    status = require_present(ctx, header.number, payload.has_value, "value");
    if (!status)
      return status;
    ct::content::SyntheticOptionDefinition option{id, std::move(payload.label), payload.value, std::nullopt};
    if (payload.has_trait)
      option.trait = payload.trait;
    definition = std::move(option);
  }
  else if (family == ct::content::kCampaignDefinitionFamily)
  {
    CampaignDefinitionPayload payload;
    status = parse_campaign_definition_payload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    status = require_present(ctx, header.number, payload.has_label, "label");
    if (!status)
      return status;
    status = require_present(ctx, header.number, payload.has_profile, "profile");
    if (!status)
      return status;
    status = require_present(ctx, header.number, payload.has_bootstrap, "bootstrap");
    if (!status)
      return status;
    ct::content::CampaignDefinition campaign;
    campaign.id = id;
    campaign.label = std::move(payload.label);
    campaign.description = std::move(payload.description);
    campaign.profile_name = std::move(payload.profile);
    campaign.root_packages = std::move(payload.roots);
    campaign.bootstrap = payload.bootstrap;
    definition = std::move(campaign);
  }
  else if (family == ct::content::kCampaignBootstrapFamily)
  {
    BootstrapPayload payload;
    status = parse_campaign_bootstrap_payload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    status = require_present(ctx, header.number, payload.has_label, "label");
    if (!status)
      return status;
    status = require_present(ctx, header.number, payload.has_stage, "stage");
    if (!status)
      return status;
    ct::content::CampaignBootstrapDefinition bootstrap;
    bootstrap.id = id;
    bootstrap.label = std::move(payload.label);
    bootstrap.initial_stage = payload.stage;
    if (payload.has_field)
      bootstrap.field_world = payload.field;
    if (payload.has_presentation)
      bootstrap.presentation = payload.presentation;
    bootstrap.initial_counters = std::move(payload.counters);
    bootstrap.initial_flags = std::move(payload.flags);
    definition = std::move(bootstrap);
  }
  else if (family == ct::content::kCampaignCounterFamily)
  {
    CounterPayload payload;
    status = parse_campaign_counter_payload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    status = require_present(ctx, header.number, payload.has_label, "label");
    if (!status)
      return status;
    status = require_present(ctx, header.number, payload.has_minimum, "minimum");
    if (!status)
      return status;
    status = require_present(ctx, header.number, payload.has_maximum, "maximum");
    if (!status)
      return status;
    status = require_present(ctx, header.number, payload.has_initial, "initial");
    if (!status)
      return status;
    definition = ct::content::CampaignCounterDefinition{id, std::move(payload.label), payload.minimum, payload.maximum,
                                                        payload.initial};
  }
  else if (family == ct::content::kCampaignFlagFamily)
  {
    FlagPayload payload;
    status = parse_campaign_flag_payload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    status = require_present(ctx, header.number, payload.has_label, "label");
    if (!status)
      return status;
    definition = ct::content::CampaignFlagDefinition{id, std::move(payload.label)};
  }
  else if (family == ct::content::kCampaignStageFamily)
  {
    StagePayload payload;
    status = parse_campaign_stage_payload(ctx, cursor, header.number, false, payload);
    if (!status)
      return status;
    status = require_present(ctx, header.number, payload.has_label, "label");
    if (!status)
      return status;
    ct::content::CampaignStageDefinition stage;
    stage.id = id;
    stage.label = std::move(payload.label);
    stage.description = std::move(payload.description);
    stage.transitions = std::move(payload.transitions);
    definition = std::move(stage);
  }
  else if (family == ct::content::kCampaignOutcomeFamily)
  {
    OutcomePayload payload;
    status = parse_campaign_outcome_payload(ctx, cursor, header.number, false, payload);
    if (!status)
      return status;
    status = require_present(ctx, header.number, payload.has_label, "label");
    if (!status)
      return status;
    status = require_present(ctx, header.number, payload.has_success, "success");
    if (!status)
      return status;
    ct::content::CampaignOutcomeDefinition outcome;
    outcome.id = id;
    outcome.label = std::move(payload.label);
    outcome.description = std::move(payload.description);
    outcome.success = payload.success;
    definition = std::move(outcome);
  }
  else if (family == ct::content::kScriptDefinitionFamily)
  {
    ScriptPayload payload;
    status = parse_script_definition_payload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    status = require_present(ctx, header.number, payload.has_label, "label");
    if (!status)
      return status;
    status = require_present(ctx, header.number, payload.has_source, "source");
    if (!status)
      return status;
    status = require_present(ctx, header.number, payload.has_entry, "entry");
    if (!status)
      return status;
    status = require_present(ctx, header.number, payload.has_host_api, "host_api");
    if (!status)
      return status;
    ct::content::ScriptDefinition script;
    script.id = id;
    script.label = std::move(payload.label);
    script.description = std::move(payload.description);
    script.source = std::move(payload.source);
    script.entry = std::move(payload.entry);
    script.host_api_version = payload.host_api;
    script.requested_capabilities = std::move(payload.capabilities);
    definition = std::move(script);
  }
  else if (family == ct::content::kEventDefinitionFamily)
  {
    EventPayload payload;
    status = parse_event_definition_payload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    status = require_present(ctx, header.number, payload.has_label, "label");
    if (!status)
      return status;
    status = require_present(ctx, header.number, payload.has_trigger, "trigger");
    if (!status)
      return status;
    status = require_present(ctx, header.number, payload.has_context, "context");
    if (!status)
      return status;
    status = require_present(ctx, header.number, payload.has_script, "script");
    if (!status)
      return status;
    ct::content::EventDefinition event;
    event.id = id;
    event.label = std::move(payload.label);
    event.description = std::move(payload.description);
    event.trigger = std::move(payload.trigger);
    event.context = payload.context;
    event.script = payload.script;
    definition = std::move(event);
  }
  else if (family == ct::content::kFieldWorldFamily)
  {
    ct::content::FieldWorldDefinition world;
    world.id = id;
    status = parse_field_world_payload(ctx, cursor, header.number, world);
    if (!status)
      return status;
    definition = std::move(world);
  }
  else if (family == ct::content::kPresentationVisualFamily)
  {
    ct::content::PresentationVisualDefinition payload;
    payload.id = id;
    status = parse_presentation_visual_payload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    definition = std::move(payload);
  }
  else if (family == ct::content::kPresentationAnimationFamily)
  {
    ct::content::PresentationAnimationDefinition payload;
    payload.id = id;
    status = parse_presentation_animation_payload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    definition = std::move(payload);
  }
  else if (family == ct::content::kPresentationSceneFamily)
  {
    ct::content::PresentationSceneDefinition payload;
    payload.id = id;
    status = parse_presentation_scene_payload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    definition = std::move(payload);
  }
  else if (family == ct::content::kPresentationFontFamily)
  {
    ct::content::PresentationFontDefinition payload;
    payload.id = id;
    status = parse_presentation_font_payload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    definition = std::move(payload);
  }
  else if (family == ct::content::kPresentationTextFamily)
  {
    ct::content::PresentationTextDefinition payload;
    payload.id = id;
    status = parse_presentation_text_payload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    definition = std::move(payload);
  }
  else if (family == ct::content::kPresentationUiFamily)
  {
    ct::content::PresentationUiDefinition payload;
    payload.id = id;
    status = parse_presentation_ui_payload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    definition = std::move(payload);
  }
  else if (family == ct::content::kPresentationAudioFamily)
  {
    ct::content::PresentationAudioDefinition payload;
    payload.id = id;
    status = parse_presentation_audio_payload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    definition = std::move(payload);
  }
  else if (family == ct::content::kPresentationCueFamily)
  {
    ct::content::PresentationCueDefinition payload;
    payload.id = id;
    status = parse_presentation_cue_payload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    definition = std::move(payload);
  }
  else if (family == ct::content::kPresentationShowFamily)
  {
    ct::content::PresentationShowDefinition payload;
    payload.id = id;
    status = parse_presentation_show_payload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    definition = std::move(payload);
  }
  else if (family == ct::content::kBattleProfileFamily)
  {
    ct::content::BattleProfileDefinition payload;
    status = parse_battle_profile_payload(ctx, cursor, header.number, id, payload);
    if (!status)
      return status;
    definition = std::move(payload);
  }
  else
  {
    return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source, header.number,
                       "unknown content family '" + std::string(family) + "'");
  }

  status = ct::content::validate_new_definition(definition, ctx.limits->content_limits);
  if (!status)
    return contextualize(std::move(status), ctx.source, header.number);
  package.definitions.push_back(std::move(definition));
  index = cursor;
  return core::Status::ok();
}

core::Status parse_operation_block(const ParserContext& ctx, std::size_t& index, ct::content::ContentPackage& package)
{
  const Line header = (*ctx.lines)[index];
  std::vector<Token> tokens;
  std::string token_error;
  if (!tokenize_line(header.text, tokens, token_error))
    return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, header.number,
                       token_error);
  if (tokens.size() != 3 || tokens[0].quoted || tokens[1].quoted || tokens[2].quoted || tokens[0].text != "operation")
    return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, header.number,
                       "expected 'operation <target-id> <replace|overlay|disable|remove>'");
  ct::content::ContentOperation operation;
  core::Status status = ct::content::ContentId::parse(tokens[1].text, operation.target, ctx.limits->content_limits);
  if (!status)
    return contextualize(std::move(status), ctx.source, header.number);
  const std::string& action = tokens[2].text;
  if (action != "replace" && action != "overlay" && action != "disable" && action != "remove")
    return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source, header.number,
                       "unknown operation action '" + action + "'");
  std::size_t cursor = index + 1u;
  if (action == "disable" || action == "remove")
  {
    while (true)
    {
      if (cursor >= ctx.lines->size())
        return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header.number,
                           "operation block is missing terminating 'end'");
      const Line& line = (*ctx.lines)[cursor];
      std::vector<Token> body_tokens;
      if (!tokenize_line(line.text, body_tokens, token_error))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                           token_error);
      if (body_tokens.size() == 1 && !body_tokens[0].quoted && body_tokens[0].text == "end")
      {
        ++cursor;
        break;
      }
      return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source, line.number,
                         "disable/remove operation takes no body fields");
    }
    operation.action = action == "disable" ? ct::content::CompositionAction{ct::content::DisableOperation{}}
                                           : ct::content::CompositionAction{ct::content::RemoveOperation{}};
  }
  else
  {
    const bool overlay = action == "overlay";
    const std::string_view family = operation.target.family().value();
    if (family == ct::content::kSyntheticTraitFamily)
    {
      TraitPayload payload;
      status = parse_synthetic_trait_payload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      if (overlay)
      {
        if (!payload.has_label && !payload.has_magnitude)
          return parse_error(core::ErrorCategory::validation, "content.invalid_operation", ctx.source, header.number,
                             "trait overlay must change at least one field");
        ct::content::SyntheticTraitOverlay trait_overlay;
        if (payload.has_label)
          trait_overlay.label = std::move(payload.label);
        if (payload.has_magnitude)
          trait_overlay.magnitude = payload.magnitude;
        operation.action = std::move(trait_overlay);
      }
      else
      {
        status = require_present(ctx, header.number, payload.has_label, "label");
        if (!status)
          return status;
        status = require_present(ctx, header.number, payload.has_magnitude, "magnitude");
        if (!status)
          return status;
        operation.action = ct::content::SyntheticTraitReplacement{std::move(payload.label), payload.magnitude};
      }
    }
    else if (family == ct::content::kSyntheticOptionFamily)
    {
      OptionPayload payload;
      status = parse_synthetic_option_payload(ctx, cursor, header.number, overlay, payload);
      if (!status)
        return status;
      if (overlay)
      {
        if (!payload.has_label && !payload.has_value && !payload.has_trait && !payload.clear_trait)
          return parse_error(core::ErrorCategory::validation, "content.invalid_operation", ctx.source, header.number,
                             "option overlay must change at least one field or the trait reference");
        ct::content::SyntheticOptionOverlay option_overlay;
        if (payload.has_label)
          option_overlay.label = std::move(payload.label);
        if (payload.has_value)
          option_overlay.value = payload.value;
        if (payload.has_trait)
          option_overlay.set_trait = payload.trait;
        option_overlay.clear_trait = payload.clear_trait;
        operation.action = std::move(option_overlay);
      }
      else
      {
        status = require_present(ctx, header.number, payload.has_label, "label");
        if (!status)
          return status;
        status = require_present(ctx, header.number, payload.has_value, "value");
        if (!status)
          return status;
        ct::content::SyntheticOptionReplacement replacement{std::move(payload.label), payload.value, std::nullopt};
        if (payload.has_trait)
          replacement.trait = payload.trait;
        operation.action = std::move(replacement);
      }
    }
    else if (family == ct::content::kCampaignDefinitionFamily && !overlay)
    {
      CampaignDefinitionPayload payload;
      status = parse_campaign_definition_payload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      status = require_present(ctx, header.number, payload.has_label, "label");
      if (!status)
        return status;
      status = require_present(ctx, header.number, payload.has_profile, "profile");
      if (!status)
        return status;
      status = require_present(ctx, header.number, payload.has_bootstrap, "bootstrap");
      if (!status)
        return status;
      operation.action = ct::content::CampaignDefinitionReplacement{
        std::move(payload.label), std::move(payload.description), std::move(payload.profile), std::move(payload.roots),
        payload.bootstrap};
    }
    else if (family == ct::content::kCampaignBootstrapFamily && !overlay)
    {
      BootstrapPayload payload;
      status = parse_campaign_bootstrap_payload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      status = require_present(ctx, header.number, payload.has_label, "label");
      if (!status)
        return status;
      status = require_present(ctx, header.number, payload.has_stage, "stage");
      if (!status)
        return status;
      std::optional<ct::content::ContentReference> field_world;
      if (payload.has_field)
        field_world = payload.field;
      std::optional<ct::content::ContentReference> presentation;
      if (payload.has_presentation)
        presentation = payload.presentation;
      operation.action = ct::content::CampaignBootstrapReplacement{
        std::move(payload.label),    payload.stage,           field_world, presentation,
        std::move(payload.counters), std::move(payload.flags)};
    }
    else if (family == ct::content::kCampaignCounterFamily && !overlay)
    {
      CounterPayload payload;
      status = parse_campaign_counter_payload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      status = require_present(ctx, header.number, payload.has_label, "label");
      if (!status)
        return status;
      status = require_present(ctx, header.number, payload.has_minimum, "minimum");
      if (!status)
        return status;
      status = require_present(ctx, header.number, payload.has_maximum, "maximum");
      if (!status)
        return status;
      status = require_present(ctx, header.number, payload.has_initial, "initial");
      if (!status)
        return status;
      operation.action = ct::content::CampaignCounterReplacement{std::move(payload.label), payload.minimum,
                                                                 payload.maximum, payload.initial};
    }
    else if (family == ct::content::kCampaignFlagFamily && !overlay)
    {
      FlagPayload payload;
      status = parse_campaign_flag_payload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      status = require_present(ctx, header.number, payload.has_label, "label");
      if (!status)
        return status;
      operation.action = ct::content::CampaignFlagReplacement{std::move(payload.label)};
    }
    else if (family == ct::content::kCampaignStageFamily)
    {
      StagePayload payload;
      status = parse_campaign_stage_payload(ctx, cursor, header.number, overlay, payload);
      if (!status)
        return status;
      if (overlay)
      {
        if (!payload.has_label && !payload.has_description && !payload.transitions_present)
          return parse_error(core::ErrorCategory::validation, "content.invalid_operation", ctx.source, header.number,
                             "stage overlay must change at least one field");
        ct::content::CampaignStageOverlay stage_overlay;
        if (payload.has_label)
          stage_overlay.label = std::move(payload.label);
        if (payload.has_description)
          stage_overlay.description = std::move(payload.description);
        if (payload.transitions_present)
          stage_overlay.transitions = std::move(payload.transitions);
        operation.action = std::move(stage_overlay);
      }
      else
      {
        status = require_present(ctx, header.number, payload.has_label, "label");
        if (!status)
          return status;
        operation.action = ct::content::CampaignStageReplacement{
          std::move(payload.label), std::move(payload.description), std::move(payload.transitions)};
      }
    }
    else if (family == ct::content::kCampaignOutcomeFamily)
    {
      OutcomePayload payload;
      status = parse_campaign_outcome_payload(ctx, cursor, header.number, overlay, payload);
      if (!status)
        return status;
      if (overlay)
      {
        if (!payload.has_label && !payload.has_description && !payload.has_success)
          return parse_error(core::ErrorCategory::validation, "content.invalid_operation", ctx.source, header.number,
                             "outcome overlay must change at least one field");
        ct::content::CampaignOutcomeOverlay outcome_overlay;
        if (payload.has_label)
          outcome_overlay.label = std::move(payload.label);
        if (payload.has_description)
          outcome_overlay.description = std::move(payload.description);
        if (payload.has_success)
          outcome_overlay.success = payload.success;
        operation.action = std::move(outcome_overlay);
      }
      else
      {
        status = require_present(ctx, header.number, payload.has_label, "label");
        if (!status)
          return status;
        status = require_present(ctx, header.number, payload.has_success, "success");
        if (!status)
          return status;
        operation.action = ct::content::CampaignOutcomeReplacement{std::move(payload.label),
                                                                   std::move(payload.description), payload.success};
      }
    }
    else if (family == ct::content::kScriptDefinitionFamily && !overlay)
    {
      ScriptPayload payload;
      status = parse_script_definition_payload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      status = require_present(ctx, header.number, payload.has_label, "label");
      if (!status)
        return status;
      status = require_present(ctx, header.number, payload.has_source, "source");
      if (!status)
        return status;
      status = require_present(ctx, header.number, payload.has_entry, "entry");
      if (!status)
        return status;
      status = require_present(ctx, header.number, payload.has_host_api, "host_api");
      if (!status)
        return status;
      operation.action = ct::content::ScriptDefinitionReplacement{
        std::move(payload.label), std::move(payload.description), std::move(payload.source), std::move(payload.entry),
        payload.host_api,         std::move(payload.capabilities)};
    }
    else if (family == ct::content::kEventDefinitionFamily && !overlay)
    {
      EventPayload payload;
      status = parse_event_definition_payload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      status = require_present(ctx, header.number, payload.has_label, "label");
      if (!status)
        return status;
      status = require_present(ctx, header.number, payload.has_trigger, "trigger");
      if (!status)
        return status;
      status = require_present(ctx, header.number, payload.has_context, "context");
      if (!status)
        return status;
      status = require_present(ctx, header.number, payload.has_script, "script");
      if (!status)
        return status;
      operation.action =
        ct::content::EventDefinitionReplacement{std::move(payload.label), std::move(payload.description),
                                                std::move(payload.trigger), payload.context, payload.script};
    }
    else if (family == ct::content::kFieldWorldFamily && !overlay)
    {
      ct::content::FieldWorldDefinition world;
      world.id = operation.target;
      status = parse_field_world_payload(ctx, cursor, header.number, world);
      if (!status)
        return status;
      operation.action = ct::content::FieldWorldReplacement{std::move(world)};
    }
    else if (family == ct::content::kPresentationVisualFamily && !overlay)
    {
      ct::content::PresentationVisualDefinition payload;
      payload.id = operation.target;
      status = parse_presentation_visual_payload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      operation.action = ct::content::PresentationVisualReplacement{std::move(payload)};
    }
    else if (family == ct::content::kPresentationAnimationFamily && !overlay)
    {
      ct::content::PresentationAnimationDefinition payload;
      payload.id = operation.target;
      status = parse_presentation_animation_payload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      operation.action = ct::content::PresentationAnimationReplacement{std::move(payload)};
    }
    else if (family == ct::content::kPresentationSceneFamily && !overlay)
    {
      ct::content::PresentationSceneDefinition payload;
      payload.id = operation.target;
      status = parse_presentation_scene_payload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      operation.action = ct::content::PresentationSceneReplacement{std::move(payload)};
    }
    else if (family == ct::content::kPresentationFontFamily && !overlay)
    {
      ct::content::PresentationFontDefinition payload;
      payload.id = operation.target;
      status = parse_presentation_font_payload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      operation.action = ct::content::PresentationFontReplacement{std::move(payload)};
    }
    else if (family == ct::content::kPresentationTextFamily && !overlay)
    {
      ct::content::PresentationTextDefinition payload;
      payload.id = operation.target;
      status = parse_presentation_text_payload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      operation.action = ct::content::PresentationTextReplacement{std::move(payload)};
    }
    else if (family == ct::content::kPresentationUiFamily && !overlay)
    {
      ct::content::PresentationUiDefinition payload;
      payload.id = operation.target;
      status = parse_presentation_ui_payload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      operation.action = ct::content::PresentationUiReplacement{std::move(payload)};
    }
    else if (family == ct::content::kPresentationAudioFamily && !overlay)
    {
      ct::content::PresentationAudioDefinition payload;
      payload.id = operation.target;
      status = parse_presentation_audio_payload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      operation.action = ct::content::PresentationAudioReplacement{std::move(payload)};
    }
    else if (family == ct::content::kPresentationCueFamily && !overlay)
    {
      ct::content::PresentationCueDefinition payload;
      payload.id = operation.target;
      status = parse_presentation_cue_payload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      operation.action = ct::content::PresentationCueReplacement{std::move(payload)};
    }
    else if (family == ct::content::kBattleProfileFamily && !overlay)
    {
      ct::content::BattleProfileDefinition payload;
      status = parse_battle_profile_payload(ctx, cursor, header.number, operation.target, payload);
      if (!status)
        return status;
      operation.action = ct::content::BattleProfileReplacement{std::move(payload)};
    }
    else if (family == ct::content::kPresentationShowFamily && !overlay)
    {
      ct::content::PresentationShowDefinition payload;
      payload.id = operation.target;
      status = parse_presentation_show_payload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      operation.action = ct::content::PresentationShowReplacement{std::move(payload)};
    }
    else
    {
      return parse_error(core::ErrorCategory::unsupported, "content_io.unsupported_operation", ctx.source,
                         header.number,
                         "operation action '" + action + "' is not supported for family '" + std::string(family) + "'");
    }
  }
  status = ct::content::validate_operation_shape(operation, ctx.limits->content_limits);
  if (!status)
    return contextualize(std::move(status), ctx.source, header.number);
  package.operations.push_back(std::move(operation));
  index = cursor;
  return core::Status::ok();
}

bool condition_sort_less(const ct::content::CampaignCondition& first, const ct::content::CampaignCondition& second)
{
  const std::string_view first_kind = ct::content::to_string(first.kind);
  const std::string_view second_kind = ct::content::to_string(second.kind);
  return std::tie(first_kind, first.target.target, first.value) <
         std::tie(second_kind, second.target.target, second.value);
}

void normalize_transition(ct::content::CampaignTransition& transition)
{
  std::sort(transition.conditions.begin(), transition.conditions.end(), condition_sort_less);
}

void normalize_transitions(std::vector<ct::content::CampaignTransition>& transitions)
{
  for (ct::content::CampaignTransition& transition : transitions)
    normalize_transition(transition);
  std::sort(transitions.begin(), transitions.end(),
            [](const ct::content::CampaignTransition& first, const ct::content::CampaignTransition& second)
            { return first.input < second.input; });
}

void normalize_definition(ct::content::ContentDefinition& definition)
{
  if (auto* campaign = std::get_if<ct::content::CampaignDefinition>(&definition))
  {
    std::sort(campaign->root_packages.begin(), campaign->root_packages.end(),
              [](const ct::content::PackageId& first, const ct::content::PackageId& second)
              { return first.value() < second.value(); });
  }
  else if (auto* bootstrap = std::get_if<ct::content::CampaignBootstrapDefinition>(&definition))
  {
    std::sort(bootstrap->initial_counters.begin(), bootstrap->initial_counters.end(),
              [](const ct::content::CampaignCounterInitial& first, const ct::content::CampaignCounterInitial& second)
              { return first.counter.target < second.counter.target; });
    std::sort(bootstrap->initial_flags.begin(), bootstrap->initial_flags.end(),
              [](const ct::content::CampaignFlagInitial& first, const ct::content::CampaignFlagInitial& second)
              { return first.flag.target < second.flag.target; });
  }
  else if (auto* stage = std::get_if<ct::content::CampaignStageDefinition>(&definition))
  {
    normalize_transitions(stage->transitions);
  }
  else if (auto* script = std::get_if<ct::content::ScriptDefinition>(&definition))
  {
    std::sort(script->requested_capabilities.begin(), script->requested_capabilities.end());
  }
  else if (auto* field_world = std::get_if<ct::content::FieldWorldDefinition>(&definition))
  {
    ct::content::normalize_field_world_definition(*field_world);
  }
  else if (auto* visual = std::get_if<ct::content::PresentationVisualDefinition>(&definition))
    ct::content::normalize_presentation_definition(*visual);
  else if (auto* animation = std::get_if<ct::content::PresentationAnimationDefinition>(&definition))
    ct::content::normalize_presentation_definition(*animation);
  else if (auto* scene = std::get_if<ct::content::PresentationSceneDefinition>(&definition))
    ct::content::normalize_presentation_definition(*scene);
  else if (auto* font = std::get_if<ct::content::PresentationFontDefinition>(&definition))
    ct::content::normalize_presentation_definition(*font);
  else if (auto* text = std::get_if<ct::content::PresentationTextDefinition>(&definition))
    ct::content::normalize_presentation_definition(*text);
  else if (auto* ui = std::get_if<ct::content::PresentationUiDefinition>(&definition))
    ct::content::normalize_presentation_definition(*ui);
  else if (auto* audio = std::get_if<ct::content::PresentationAudioDefinition>(&definition))
    ct::content::normalize_presentation_definition(*audio);
  else if (auto* cue = std::get_if<ct::content::PresentationCueDefinition>(&definition))
    ct::content::normalize_presentation_definition(*cue);
  else if (auto* show = std::get_if<ct::content::PresentationShowDefinition>(&definition))
    ct::content::normalize_presentation_definition(*show);
  else if (auto* battle = std::get_if<ct::content::BattleProfileDefinition>(&definition))
    ct::content::normalize_battle_profile(*battle);
}

void normalize_action(ct::content::CompositionAction& action)
{
  if (auto* campaign = std::get_if<ct::content::CampaignDefinitionReplacement>(&action))
  {
    std::sort(campaign->root_packages.begin(), campaign->root_packages.end(),
              [](const ct::content::PackageId& first, const ct::content::PackageId& second)
              { return first.value() < second.value(); });
  }
  else if (auto* bootstrap = std::get_if<ct::content::CampaignBootstrapReplacement>(&action))
  {
    std::sort(bootstrap->initial_counters.begin(), bootstrap->initial_counters.end(),
              [](const ct::content::CampaignCounterInitial& first, const ct::content::CampaignCounterInitial& second)
              { return first.counter.target < second.counter.target; });
    std::sort(bootstrap->initial_flags.begin(), bootstrap->initial_flags.end(),
              [](const ct::content::CampaignFlagInitial& first, const ct::content::CampaignFlagInitial& second)
              { return first.flag.target < second.flag.target; });
  }
  else if (auto* script = std::get_if<ct::content::ScriptDefinitionReplacement>(&action))
  {
    std::sort(script->requested_capabilities.begin(), script->requested_capabilities.end());
  }
  else if (auto* stage = std::get_if<ct::content::CampaignStageReplacement>(&action))
  {
    normalize_transitions(stage->transitions);
  }
  else if (auto* stage_overlay = std::get_if<ct::content::CampaignStageOverlay>(&action))
  {
    if (stage_overlay->transitions.has_value())
      normalize_transitions(*stage_overlay->transitions);
  }
  else if (auto* field_world = std::get_if<ct::content::FieldWorldReplacement>(&action))
  {
    ct::content::normalize_field_world_definition(field_world->world);
  }
  else if (auto* visual = std::get_if<ct::content::PresentationVisualReplacement>(&action))
    ct::content::normalize_presentation_definition(visual->visual);
  else if (auto* animation = std::get_if<ct::content::PresentationAnimationReplacement>(&action))
    ct::content::normalize_presentation_definition(animation->animation);
  else if (auto* scene = std::get_if<ct::content::PresentationSceneReplacement>(&action))
    ct::content::normalize_presentation_definition(scene->scene);
  else if (auto* font = std::get_if<ct::content::PresentationFontReplacement>(&action))
    ct::content::normalize_presentation_definition(font->font);
  else if (auto* text = std::get_if<ct::content::PresentationTextReplacement>(&action))
    ct::content::normalize_presentation_definition(text->text);
  else if (auto* ui = std::get_if<ct::content::PresentationUiReplacement>(&action))
    ct::content::normalize_presentation_definition(ui->ui);
  else if (auto* audio = std::get_if<ct::content::PresentationAudioReplacement>(&action))
    ct::content::normalize_presentation_definition(audio->audio);
  else if (auto* cue = std::get_if<ct::content::PresentationCueReplacement>(&action))
    ct::content::normalize_presentation_definition(cue->cue);
  else if (auto* show = std::get_if<ct::content::PresentationShowReplacement>(&action))
    ct::content::normalize_presentation_definition(show->show);
  else if (auto* battle = std::get_if<ct::content::BattleProfileReplacement>(&action))
    ct::content::normalize_battle_profile(battle->profile);
}

void normalize_package(ct::content::ContentPackage& package)
{
  std::sort(package.owned_namespaces.begin(), package.owned_namespaces.end());
  std::sort(package.dependencies.begin(), package.dependencies.end(),
            [](const ct::content::PackageDependency& first, const ct::content::PackageDependency& second)
            { return first.id < second.id; });
  for (ct::content::ContentDefinition& definition : package.definitions)
    normalize_definition(definition);
  std::sort(package.definitions.begin(), package.definitions.end(),
            [](const ct::content::ContentDefinition& first, const ct::content::ContentDefinition& second)
            { return ct::content::definition_id(first) < ct::content::definition_id(second); });
  for (ct::content::ContentOperation& operation : package.operations)
    normalize_action(operation.action);
  std::sort(package.operations.begin(), package.operations.end(),
            [](const ct::content::ContentOperation& first, const ct::content::ContentOperation& second)
            { return first.target < second.target; });
}

void append_quoted(std::string& out, std::string_view text)
{
  out.push_back('"');
  for (const char character : text)
  {
    if (character == '\\' || character == '"')
      out.push_back('\\');
    out.push_back(character);
  }
  out.push_back('"');
}

void append_line(std::string& out, std::string_view text)
{
  out += text;
  out.push_back('\n');
}

void append_transitions_block(std::vector<ct::content::CampaignTransition> transitions, std::string& out)
{
  normalize_transitions(transitions);
  for (const ct::content::CampaignTransition& transition : transitions)
  {
    out += "  transition ";
    out += transition.input;
    out.push_back('\n');
    const std::vector<ct::content::CampaignCondition> conditions = transition.conditions;
    for (const ct::content::CampaignCondition& condition : conditions)
    {
      out += "    condition ";
      out += ct::content::to_string(condition.kind);
      out.push_back(' ');
      out += condition.target.target.canonical();
      out.push_back(' ');
      out += std::to_string(condition.value);
      out.push_back('\n');
    }
    for (const ct::content::CampaignEffect& effect : transition.effects)
    {
      out += "    effect ";
      out += ct::content::to_string(effect.kind);
      out.push_back(' ');
      out += effect.target.target.canonical();
      out.push_back(' ');
      out += std::to_string(effect.value);
      out.push_back('\n');
    }
    out += "    target ";
    out += transition.target.target.canonical();
    out.push_back('\n');
    append_line(out, "  end");
  }
}

void append_counter_initial_block(const std::vector<ct::content::CampaignCounterInitial>& counters, std::string& out)
{
  std::vector<ct::content::CampaignCounterInitial> sorted = counters;
  std::sort(sorted.begin(), sorted.end(),
            [](const ct::content::CampaignCounterInitial& first, const ct::content::CampaignCounterInitial& second)
            { return first.counter.target < second.counter.target; });
  for (const ct::content::CampaignCounterInitial& entry : sorted)
  {
    out += "  initial_counter ";
    out += entry.counter.target.canonical();
    out.push_back(' ');
    out += std::to_string(entry.value);
    out.push_back('\n');
  }
}

void append_flag_initial_block(const std::vector<ct::content::CampaignFlagInitial>& flags, std::string& out)
{
  std::vector<ct::content::CampaignFlagInitial> sorted = flags;
  std::sort(sorted.begin(), sorted.end(),
            [](const ct::content::CampaignFlagInitial& first, const ct::content::CampaignFlagInitial& second)
            { return first.flag.target < second.flag.target; });
  for (const ct::content::CampaignFlagInitial& entry : sorted)
  {
    out += "  initial_flag ";
    out += entry.flag.target.canonical();
    out.push_back(' ');
    out += entry.value ? "true" : "false";
    out.push_back('\n');
  }
}

void append_stage_fields(const std::string& label, const std::string& description,
                         const std::vector<ct::content::CampaignTransition>& transitions, bool overlay,
                         bool transitions_present, std::string& out)
{
  if (overlay || !label.empty())
  {
    out += "  label ";
    append_quoted(out, label);
    out.push_back('\n');
  }
  if (overlay || !description.empty())
  {
    out += "  description ";
    append_quoted(out, description);
    out.push_back('\n');
  }
  if (overlay)
  {
    if (transitions_present)
    {
      if (transitions.empty())
        append_line(out, "  transitions none");
      else
        append_transitions_block(transitions, out);
    }
  }
  else
  {
    append_transitions_block(transitions, out);
  }
}

void emit_field_world_payload(const ct::content::FieldWorldDefinition& source, std::string& out,
                              std::string_view indent)
{
  ct::content::FieldWorldDefinition world = source;
  ct::content::normalize_field_world_definition(world);
  const std::string inner(indent);
  const std::string nested = inner + "  ";
  out += inner + "label ";
  append_quoted(out, world.label);
  out.push_back('\n');
  out += inner + "description ";
  append_quoted(out, world.description);
  out.push_back('\n');
  out += inner + "start " + world.start_place + " " + std::to_string(world.start_x) + " " +
         std::to_string(world.start_y) + "\n";
  out += inner + "leader " + world.leader + "\n";
  for (const ct::content::FieldMapDefinition& map : world.maps)
  {
    out += inner + "map " + map.name + "\n";
    out += nested + "label ";
    append_quoted(out, map.label);
    out.push_back('\n');
    out += nested + "width " + std::to_string(map.width) + "\n";
    out += nested + "height " + std::to_string(map.height) + "\n";
    for (const std::string& row : map.rows)
    {
      out += nested + "row ";
      append_quoted(out, row);
      out.push_back('\n');
    }
    out += inner + "end\n";
  }
  for (const ct::content::FieldPlaceDefinition& place : world.places)
  {
    out += inner + "place " + place.name + "\n";
    out += nested + "label ";
    append_quoted(out, place.label);
    out.push_back('\n');
    out += nested + "map " + place.map + "\n";
    for (const ct::content::FieldConnection& connection : place.connections)
    {
      out += nested + "connect " + std::to_string(connection.from_x) + " " + std::to_string(connection.from_y) +
             " to " + connection.target_place + " at " + std::to_string(connection.to_x) + " " +
             std::to_string(connection.to_y) + "\n";
    }
    out += inner + "end\n";
  }
  for (const ct::content::FieldActorDefinition& actor : world.actors)
  {
    out += inner + "actor " + actor.name + "\n";
    out += nested + "label ";
    append_quoted(out, actor.label);
    out.push_back('\n');
    out += nested + "role " + ct::content::to_string(actor.role) + "\n";
    out += nested + "persistent " + (actor.persistent ? "true" : "false") + "\n";
    out += nested + "place " + (actor.place.empty() ? "none" : actor.place) + "\n";
    if (actor.has_position)
      out += nested + "position " + std::to_string(actor.x) + " " + std::to_string(actor.y) + "\n";
    else
      out += nested + "position none\n";
    out += nested + "facing " + ct::content::to_string(actor.facing) + "\n";
    out += nested + "interact " +
           (actor.interaction.has_value() ? actor.interaction->target.canonical() : std::string("none")) + "\n";
    out += inner + "end\n";
  }
  for (const ct::content::FieldObjectDefinition& object : world.objects)
  {
    out += inner + "object " + object.name + "\n";
    out += nested + "label ";
    append_quoted(out, object.label);
    out.push_back('\n');
    out += nested + "place " + object.place + "\n";
    out += nested + "position " + std::to_string(object.x) + " " + std::to_string(object.y) + "\n";
    out += nested + "blocking " + (object.blocking ? "true" : "false") + "\n";
    out += nested + "persistent " + (object.persistent ? "true" : "false") + "\n";
    out += nested + "interact " +
           (object.interaction.has_value() ? object.interaction->target.canonical() : std::string("none")) + "\n";
    out += inner + "end\n";
  }
}

#include "battle_serialize.hpp"
#include "presentation_serialize.hpp"

core::Status emit_definition_payload(const ct::content::ContentDefinition& definition, std::string& out)
{
  if (const auto* trait = std::get_if<ct::content::SyntheticTraitDefinition>(&definition))
  {
    out += "  label ";
    append_quoted(out, trait->label);
    out.push_back('\n');
    out += "  magnitude " + std::to_string(trait->magnitude) + "\n";
  }
  else if (const auto* option = std::get_if<ct::content::SyntheticOptionDefinition>(&definition))
  {
    out += "  label ";
    append_quoted(out, option->label);
    out.push_back('\n');
    out += "  value " + std::to_string(option->value) + "\n";
    out += option->trait.has_value() ? "  trait " + option->trait->target.canonical() + "\n" : "  trait none\n";
  }
  else if (const auto* campaign = std::get_if<ct::content::CampaignDefinition>(&definition))
  {
    out += "  label ";
    append_quoted(out, campaign->label);
    out.push_back('\n');
    out += "  description ";
    append_quoted(out, campaign->description);
    out.push_back('\n');
    out += "  profile ";
    append_quoted(out, campaign->profile_name);
    out.push_back('\n');
    std::vector<ct::content::PackageId> roots = campaign->root_packages;
    std::sort(roots.begin(), roots.end(), [](const ct::content::PackageId& first, const ct::content::PackageId& second)
              { return first.value() < second.value(); });
    for (const ct::content::PackageId& root : roots)
      out += "  root " + root.value() + "\n";
    out += "  bootstrap " + campaign->bootstrap.target.canonical() + "\n";
  }
  else if (const auto* bootstrap = std::get_if<ct::content::CampaignBootstrapDefinition>(&definition))
  {
    out += "  label ";
    append_quoted(out, bootstrap->label);
    out.push_back('\n');
    out += "  stage " + bootstrap->initial_stage.target.canonical() + "\n";
    if (bootstrap->field_world.has_value())
      out += "  field " + bootstrap->field_world->target.canonical() + "\n";
    if (bootstrap->presentation.has_value())
      out += "  presentation " + bootstrap->presentation->target.canonical() + "\n";
    append_counter_initial_block(bootstrap->initial_counters, out);
    append_flag_initial_block(bootstrap->initial_flags, out);
  }
  else if (const auto* counter = std::get_if<ct::content::CampaignCounterDefinition>(&definition))
  {
    out += "  label ";
    append_quoted(out, counter->label);
    out.push_back('\n');
    out += "  minimum " + std::to_string(counter->minimum) + "\n";
    out += "  maximum " + std::to_string(counter->maximum) + "\n";
    out += "  initial " + std::to_string(counter->initial_value) + "\n";
  }
  else if (const auto* flag = std::get_if<ct::content::CampaignFlagDefinition>(&definition))
  {
    out += "  label ";
    append_quoted(out, flag->label);
    out.push_back('\n');
  }
  else if (const auto* stage = std::get_if<ct::content::CampaignStageDefinition>(&definition))
  {
    append_stage_fields(stage->label, stage->description, stage->transitions, false, true, out);
  }
  else if (const auto* outcome = std::get_if<ct::content::CampaignOutcomeDefinition>(&definition))
  {
    out += "  label ";
    append_quoted(out, outcome->label);
    out.push_back('\n');
    out += "  description ";
    append_quoted(out, outcome->description);
    out.push_back('\n');
    out += outcome->success ? "  success true\n" : "  success false\n";
  }
  else if (const auto* script = std::get_if<ct::content::ScriptDefinition>(&definition))
  {
    out += "  label ";
    append_quoted(out, script->label);
    out.push_back('\n');
    out += "  description ";
    append_quoted(out, script->description);
    out.push_back('\n');
    out += "  source ";
    append_quoted(out, script->source);
    out.push_back('\n');
    out += "  entry ";
    append_quoted(out, script->entry);
    out.push_back('\n');
    out += "  host_api " + std::to_string(script->host_api_version) + "\n";
    std::vector<std::string> capabilities = script->requested_capabilities;
    std::sort(capabilities.begin(), capabilities.end());
    for (const std::string& capability : capabilities)
      out += "  capability " + capability + "\n";
  }
  else if (const auto* field_world = std::get_if<ct::content::FieldWorldDefinition>(&definition))
  {
    emit_field_world_payload(*field_world, out, "  ");
  }
  else if (const auto* visual = std::get_if<ct::content::PresentationVisualDefinition>(&definition))
    return emit_presentation_definition_payload(*visual, out);
  else if (const auto* animation = std::get_if<ct::content::PresentationAnimationDefinition>(&definition))
    return emit_presentation_definition_payload(*animation, out);
  else if (const auto* scene = std::get_if<ct::content::PresentationSceneDefinition>(&definition))
    return emit_presentation_definition_payload(*scene, out);
  else if (const auto* font = std::get_if<ct::content::PresentationFontDefinition>(&definition))
    return emit_presentation_definition_payload(*font, out);
  else if (const auto* text = std::get_if<ct::content::PresentationTextDefinition>(&definition))
    return emit_presentation_definition_payload(*text, out);
  else if (const auto* ui = std::get_if<ct::content::PresentationUiDefinition>(&definition))
    return emit_presentation_definition_payload(*ui, out);
  else if (const auto* audio = std::get_if<ct::content::PresentationAudioDefinition>(&definition))
    return emit_presentation_definition_payload(*audio, out);
  else if (const auto* cue = std::get_if<ct::content::PresentationCueDefinition>(&definition))
    return emit_presentation_definition_payload(*cue, out);
  else if (const auto* show = std::get_if<ct::content::PresentationShowDefinition>(&definition))
    return emit_presentation_definition_payload(*show, out);
  else if (const auto* battle = std::get_if<ct::content::BattleProfileDefinition>(&definition))
    return emit_battle_profile_payload(*battle, out);
  else
  {
    const auto& event = std::get<ct::content::EventDefinition>(definition);
    out += "  label ";
    append_quoted(out, event.label);
    out.push_back('\n');
    out += "  description ";
    append_quoted(out, event.description);
    out.push_back('\n');
    out += "  trigger " + event.trigger + "\n";
    out += "  context " + std::string(ct::content::to_string(event.context)) + "\n";
    out += "  script " + event.script.target.canonical() + "\n";
  }
  return core::Status::ok();
}

core::Status emit_operation_payload(const ct::content::ContentOperation& operation, std::string& out)
{
  if (std::holds_alternative<ct::content::DisableOperation>(operation.action) ||
      std::holds_alternative<ct::content::RemoveOperation>(operation.action))
    return core::Status::ok();
  if (const auto* trait_replacement = std::get_if<ct::content::SyntheticTraitReplacement>(&operation.action))
  {
    out += "  label ";
    append_quoted(out, trait_replacement->label);
    out.push_back('\n');
    out += "  magnitude " + std::to_string(trait_replacement->magnitude) + "\n";
  }
  else if (const auto* trait_overlay = std::get_if<ct::content::SyntheticTraitOverlay>(&operation.action))
  {
    if (trait_overlay->label.has_value())
    {
      out += "  label ";
      append_quoted(out, *trait_overlay->label);
      out.push_back('\n');
    }
    if (trait_overlay->magnitude.has_value())
      out += "  magnitude " + std::to_string(*trait_overlay->magnitude) + "\n";
  }
  else if (const auto* option_replacement = std::get_if<ct::content::SyntheticOptionReplacement>(&operation.action))
  {
    out += "  label ";
    append_quoted(out, option_replacement->label);
    out.push_back('\n');
    out += "  value " + std::to_string(option_replacement->value) + "\n";
    out += option_replacement->trait.has_value() ? "  trait " + option_replacement->trait->target.canonical() + "\n"
                                                 : "  trait none\n";
  }
  else if (const auto* option_overlay = std::get_if<ct::content::SyntheticOptionOverlay>(&operation.action))
  {
    if (option_overlay->label.has_value())
    {
      out += "  label ";
      append_quoted(out, *option_overlay->label);
      out.push_back('\n');
    }
    if (option_overlay->value.has_value())
      out += "  value " + std::to_string(*option_overlay->value) + "\n";
    if (option_overlay->set_trait.has_value())
      out += "  set_trait " + option_overlay->set_trait->target.canonical() + "\n";
    if (option_overlay->clear_trait)
      append_line(out, "  clear_trait");
  }
  else if (const auto* definition_replacement =
             std::get_if<ct::content::CampaignDefinitionReplacement>(&operation.action))
  {
    out += "  label ";
    append_quoted(out, definition_replacement->label);
    out.push_back('\n');
    out += "  description ";
    append_quoted(out, definition_replacement->description);
    out.push_back('\n');
    out += "  profile ";
    append_quoted(out, definition_replacement->profile_name);
    out.push_back('\n');
    std::vector<ct::content::PackageId> roots = definition_replacement->root_packages;
    std::sort(roots.begin(), roots.end(), [](const ct::content::PackageId& first, const ct::content::PackageId& second)
              { return first.value() < second.value(); });
    for (const ct::content::PackageId& root : roots)
      out += "  root " + root.value() + "\n";
    out += "  bootstrap " + definition_replacement->bootstrap.target.canonical() + "\n";
  }
  else if (const auto* bootstrap_replacement =
             std::get_if<ct::content::CampaignBootstrapReplacement>(&operation.action))
  {
    out += "  label ";
    append_quoted(out, bootstrap_replacement->label);
    out.push_back('\n');
    out += "  stage " + bootstrap_replacement->initial_stage.target.canonical() + "\n";
    if (bootstrap_replacement->field_world.has_value())
      out += "  field " + bootstrap_replacement->field_world->target.canonical() + "\n";
    if (bootstrap_replacement->presentation.has_value())
      out += "  presentation " + bootstrap_replacement->presentation->target.canonical() + "\n";
    append_counter_initial_block(bootstrap_replacement->initial_counters, out);
    append_flag_initial_block(bootstrap_replacement->initial_flags, out);
  }
  else if (const auto* counter_replacement = std::get_if<ct::content::CampaignCounterReplacement>(&operation.action))
  {
    out += "  label ";
    append_quoted(out, counter_replacement->label);
    out.push_back('\n');
    out += "  minimum " + std::to_string(counter_replacement->minimum) + "\n";
    out += "  maximum " + std::to_string(counter_replacement->maximum) + "\n";
    out += "  initial " + std::to_string(counter_replacement->initial_value) + "\n";
  }
  else if (const auto* flag_replacement = std::get_if<ct::content::CampaignFlagReplacement>(&operation.action))
  {
    out += "  label ";
    append_quoted(out, flag_replacement->label);
    out.push_back('\n');
  }
  else if (const auto* stage_replacement = std::get_if<ct::content::CampaignStageReplacement>(&operation.action))
  {
    append_stage_fields(stage_replacement->label, stage_replacement->description, stage_replacement->transitions, false,
                        true, out);
  }
  else if (const auto* stage_overlay_action = std::get_if<ct::content::CampaignStageOverlay>(&operation.action))
  {
    bool has_label = stage_overlay_action->label.has_value();
    bool has_description = stage_overlay_action->description.has_value();
    if (has_label)
    {
      out += "  label ";
      append_quoted(out, *stage_overlay_action->label);
      out.push_back('\n');
    }
    if (has_description)
    {
      out += "  description ";
      append_quoted(out, *stage_overlay_action->description);
      out.push_back('\n');
    }
    if (stage_overlay_action->transitions.has_value())
    {
      if (stage_overlay_action->transitions->empty())
        append_line(out, "  transitions none");
      else
        append_transitions_block(*stage_overlay_action->transitions, out);
    }
  }
  else if (const auto* outcome_replacement = std::get_if<ct::content::CampaignOutcomeReplacement>(&operation.action))
  {
    out += "  label ";
    append_quoted(out, outcome_replacement->label);
    out.push_back('\n');
    out += "  description ";
    append_quoted(out, outcome_replacement->description);
    out.push_back('\n');
    out += outcome_replacement->success ? "  success true\n" : "  success false\n";
  }
  else if (const auto* script_replacement = std::get_if<ct::content::ScriptDefinitionReplacement>(&operation.action))
  {
    out += "  label ";
    append_quoted(out, script_replacement->label);
    out.push_back('\n');
    out += "  description ";
    append_quoted(out, script_replacement->description);
    out.push_back('\n');
    out += "  source ";
    append_quoted(out, script_replacement->source);
    out.push_back('\n');
    out += "  entry ";
    append_quoted(out, script_replacement->entry);
    out.push_back('\n');
    out += "  host_api " + std::to_string(script_replacement->host_api_version) + "\n";
    std::vector<std::string> capabilities = script_replacement->requested_capabilities;
    std::sort(capabilities.begin(), capabilities.end());
    for (const std::string& capability : capabilities)
      out += "  capability " + capability + "\n";
  }
  else if (const auto* event_replacement = std::get_if<ct::content::EventDefinitionReplacement>(&operation.action))
  {
    out += "  label ";
    append_quoted(out, event_replacement->label);
    out.push_back('\n');
    out += "  description ";
    append_quoted(out, event_replacement->description);
    out.push_back('\n');
    out += "  trigger " + event_replacement->trigger + "\n";
    out += "  context " + std::string(ct::content::to_string(event_replacement->context)) + "\n";
    out += "  script " + event_replacement->script.target.canonical() + "\n";
  }
  else if (const auto* field_replacement = std::get_if<ct::content::FieldWorldReplacement>(&operation.action))
  {
    emit_field_world_payload(field_replacement->world, out, "  ");
  }
  else if (const auto* visual = std::get_if<ct::content::PresentationVisualReplacement>(&operation.action))
    return emit_presentation_definition_payload(visual->visual, out);
  else if (const auto* animation = std::get_if<ct::content::PresentationAnimationReplacement>(&operation.action))
    return emit_presentation_definition_payload(animation->animation, out);
  else if (const auto* scene = std::get_if<ct::content::PresentationSceneReplacement>(&operation.action))
    return emit_presentation_definition_payload(scene->scene, out);
  else if (const auto* font = std::get_if<ct::content::PresentationFontReplacement>(&operation.action))
    return emit_presentation_definition_payload(font->font, out);
  else if (const auto* text = std::get_if<ct::content::PresentationTextReplacement>(&operation.action))
    return emit_presentation_definition_payload(text->text, out);
  else if (const auto* ui = std::get_if<ct::content::PresentationUiReplacement>(&operation.action))
    return emit_presentation_definition_payload(ui->ui, out);
  else if (const auto* audio = std::get_if<ct::content::PresentationAudioReplacement>(&operation.action))
    return emit_presentation_definition_payload(audio->audio, out);
  else if (const auto* cue = std::get_if<ct::content::PresentationCueReplacement>(&operation.action))
    return emit_presentation_definition_payload(cue->cue, out);
  else if (const auto* show = std::get_if<ct::content::PresentationShowReplacement>(&operation.action))
    return emit_presentation_definition_payload(show->show, out);
  else if (const auto* battle = std::get_if<ct::content::BattleProfileReplacement>(&operation.action))
    return emit_battle_profile_payload(battle->profile, out);
  else
  {
    const auto& outcome_overlay_action = std::get<ct::content::CampaignOutcomeOverlay>(operation.action);
    if (outcome_overlay_action.label.has_value())
    {
      out += "  label ";
      append_quoted(out, *outcome_overlay_action.label);
      out.push_back('\n');
    }
    if (outcome_overlay_action.description.has_value())
    {
      out += "  description ";
      append_quoted(out, *outcome_overlay_action.description);
      out.push_back('\n');
    }
    if (outcome_overlay_action.success.has_value())
      out += *outcome_overlay_action.success ? "  success true\n" : "  success false\n";
  }
  return core::Status::ok();
}

bool valid_path_component(std::string_view component)
{
  if (component.empty() || component == "." || component == "..")
    return false;
  for (const char character : component)
  {
    const unsigned char value = static_cast<unsigned char>(character);
    if (core::is_ascii_control(value) || character == '/' || character == '\\' || character == ':')
      return false;
  }
  return true;
}

struct CollectedFile final
{
  std::filesystem::path path{};
  std::string relative{};
};

core::Status collect_files(const std::filesystem::path& root, const AuthoredContentLimits& limits,
                           std::vector<CollectedFile>& files)
{
  struct PendingDirectory final
  {
    std::filesystem::path path{};
    std::string relative{};
    std::size_t depth{0};
  };
  std::vector<PendingDirectory> pending;
  pending.push_back(PendingDirectory{root, {}, 0});
  while (!pending.empty())
  {
    PendingDirectory current = std::move(pending.back());
    pending.pop_back();
    std::error_code ec;
    std::vector<std::filesystem::directory_entry> entries;
    for (std::filesystem::directory_iterator iterator(current.path, std::filesystem::directory_options::none, ec);
         !ec && iterator != std::filesystem::directory_iterator(); iterator.increment(ec))
    {
      entries.push_back(*iterator);
    }
    if (ec)
    {
      return core::Status::error(core::ErrorCategory::validation, "content_io.io_error",
                                 "Cannot enumerate campaign content directory '" + current.relative +
                                   "': " + ec.message());
    }
    std::sort(entries.begin(), entries.end(),
              [](const std::filesystem::directory_entry& first, const std::filesystem::directory_entry& second)
              { return first.path().filename().generic_string() < second.path().filename().generic_string(); });
    for (auto iterator = entries.rbegin(); iterator != entries.rend(); ++iterator)
    {
      const std::filesystem::directory_entry& entry = *iterator;
      const std::string name = entry.path().filename().generic_string();
      if (!valid_path_component(name))
      {
        return core::Status::error(core::ErrorCategory::validation, "content_io.unsafe_path",
                                   "Campaign content entry has an unsafe path component");
      }
      const std::string relative = current.relative.empty() ? name : current.relative + "/" + name;
      if (relative.size() > 512u)
      {
        return core::Status::error(core::ErrorCategory::resource_exhausted, "content_io.limit_exceeded",
                                   "Campaign content relative path exceeds 512 bytes");
      }
      std::error_code status_ec;
      const std::filesystem::file_status status = entry.symlink_status(status_ec);
      if (status_ec)
      {
        return core::Status::error(core::ErrorCategory::validation, "content_io.io_error",
                                   "Cannot inspect campaign content entry '" + relative + "': " + status_ec.message());
      }
      if (std::filesystem::is_symlink(status))
      {
        return core::Status::error(core::ErrorCategory::validation, "content_io.symlink_rejected",
                                   "Campaign content symlink is not allowed: '" + relative + "'");
      }
      if (std::filesystem::is_directory(status))
      {
        if (current.depth + 1u > limits.max_directory_depth)
        {
          return core::Status::error(core::ErrorCategory::resource_exhausted, "content_io.limit_exceeded",
                                     "Campaign content directory depth exceeds " +
                                       std::to_string(limits.max_directory_depth));
        }
        pending.push_back(PendingDirectory{entry.path(), relative, current.depth + 1u});
      }
      else if (std::filesystem::is_regular_file(status))
      {
        if (entry.path().extension() != ".ctpkg")
          continue;
        if (files.size() >= limits.max_files)
        {
          return core::Status::error(core::ErrorCategory::resource_exhausted, "content_io.limit_exceeded",
                                     "Campaign content file count exceeds " + std::to_string(limits.max_files));
        }
        if (!std::filesystem::path(relative).is_relative())
        {
          return core::Status::error(core::ErrorCategory::validation, "content_io.unsafe_path",
                                     "Campaign content path escapes the selected root");
        }
        files.push_back(CollectedFile{entry.path(), relative});
      }
      else
      {
        return core::Status::error(core::ErrorCategory::validation, "content_io.unsafe_path",
                                   "Campaign content entry is not a regular file or directory: '" + relative + "'");
      }
    }
  }
  std::sort(files.begin(), files.end(),
            [](const CollectedFile& first, const CollectedFile& second) { return first.relative < second.relative; });
  return core::Status::ok();
}

core::Status validate_source_text(std::string_view text, std::string_view source)
{
  std::size_t index = 0;
  while (index < text.size())
  {
    const unsigned char value = static_cast<unsigned char>(text[index]);
    if (value < 0x80u)
    {
      if (core::is_ascii_control(value) && value != '\n' && value != '\r' && value != '\t')
      {
        return core::Status::error(core::ErrorCategory::malformed_input, "content_io.invalid_source",
                                   std::string(source) + ": source contains a disallowed control byte");
      }
      ++index;
      continue;
    }
    std::size_t continuation = 0;
    std::uint32_t codepoint = 0;
    if (value >= 0xC2u && value <= 0xDFu)
    {
      continuation = 1;
      codepoint = value & 0x1Fu;
    }
    else if (value >= 0xE0u && value <= 0xEFu)
    {
      continuation = 2;
      codepoint = value & 0x0Fu;
    }
    else if (value >= 0xF0u && value <= 0xF4u)
    {
      continuation = 3;
      codepoint = value & 0x07u;
    }
    else
    {
      return core::Status::error(core::ErrorCategory::malformed_input, "content_io.invalid_source",
                                 std::string(source) + ": source contains malformed UTF-8");
    }
    if (index + continuation >= text.size())
    {
      return core::Status::error(core::ErrorCategory::malformed_input, "content_io.invalid_source",
                                 std::string(source) + ": source contains truncated UTF-8");
    }
    for (std::size_t offset = 1; offset <= continuation; ++offset)
    {
      const unsigned char next = static_cast<unsigned char>(text[index + offset]);
      if ((next & 0xC0u) != 0x80u)
      {
        return core::Status::error(core::ErrorCategory::malformed_input, "content_io.invalid_source",
                                   std::string(source) + ": source contains malformed UTF-8");
      }
      codepoint = (codepoint << 6u) | (next & 0x3Fu);
    }
    if ((continuation == 2 && codepoint < 0x800u) || (continuation == 3 && codepoint < 0x10000u) ||
        (codepoint >= 0xD800u && codepoint <= 0xDFFFu) || codepoint > 0x10FFFFu)
    {
      return core::Status::error(core::ErrorCategory::malformed_input, "content_io.invalid_source",
                                 std::string(source) + ": source contains invalid UTF-8");
    }
    index += continuation + 1u;
  }
  return core::Status::ok();
}

core::Status load_source_file(const std::filesystem::path& root, const std::string& relative,
                              const AuthoredContentLimits& limits, std::string& out)
{
  core::Status status = ct::content::validate_script_source_path(relative, limits.content_limits);
  if (!status)
    return status;
  std::error_code ec;
  const std::filesystem::path canonical_root = std::filesystem::weakly_canonical(root, ec);
  if (ec)
  {
    return core::Status::error(core::ErrorCategory::validation, "content_io.io_error",
                               "Cannot resolve campaign content root for source '" + relative + "': " + ec.message());
  }
  std::filesystem::path current = root;
  std::size_t start = 0;
  while (start <= relative.size())
  {
    const std::size_t slash = relative.find('/', start);
    const std::size_t end = slash == std::string::npos ? relative.size() : slash;
    const std::string component = relative.substr(start, end - start);
    current /= component;
    const std::filesystem::file_status component_status = std::filesystem::symlink_status(current, ec);
    if (ec == std::errc::no_such_file_or_directory || ec == std::errc::not_a_directory)
    {
      return core::Status::error(core::ErrorCategory::validation, "content_io.missing_source",
                                 "Declared script source '" + relative + "' is missing");
    }
    if (ec || !std::filesystem::exists(component_status))
    {
      return core::Status::error(core::ErrorCategory::validation, "content_io.missing_source",
                                 "Declared script source '" + relative + "' is missing or unreadable");
    }
    if (std::filesystem::is_symlink(component_status))
    {
      return core::Status::error(core::ErrorCategory::validation, "content_io.symlink_rejected",
                                 "Script source path must not contain symbolic links: '" + relative + "'");
    }
    if (slash == std::string::npos)
      break;
    if (!std::filesystem::is_directory(component_status))
    {
      return core::Status::error(core::ErrorCategory::validation, "content_io.missing_source",
                                 "Declared script source '" + relative + "' is missing");
    }
    start = slash + 1u;
  }
  const std::filesystem::file_status file_status = std::filesystem::symlink_status(current, ec);
  if (ec || std::filesystem::is_symlink(file_status) || !std::filesystem::is_regular_file(file_status))
  {
    return core::Status::error(core::ErrorCategory::validation, "content_io.invalid_source",
                               "Declared script source '" + relative + "' is not a regular file");
  }
  const std::filesystem::path canonical_file = std::filesystem::weakly_canonical(current, ec);
  if (ec)
  {
    return core::Status::error(core::ErrorCategory::validation, "content_io.io_error",
                               "Cannot resolve declared script source '" + relative + "': " + ec.message());
  }
  const std::filesystem::path contained = std::filesystem::relative(canonical_file, canonical_root, ec);
  if (ec || contained.empty() || contained.is_absolute() || *contained.begin() == "..")
  {
    return core::Status::error(core::ErrorCategory::validation, "content_io.unsafe_path",
                               "Declared script source '" + relative + "' escapes the campaign content root");
  }
  const std::uintmax_t size = std::filesystem::file_size(current, ec);
  if (ec)
  {
    return core::Status::error(core::ErrorCategory::validation, "content_io.io_error",
                               "Cannot read size of script source '" + relative + "': " + ec.message());
  }
  if (size > limits.max_source_bytes)
  {
    return core::Status::error(core::ErrorCategory::resource_exhausted, "content_io.limit_exceeded",
                               relative + ": script source exceeds " + std::to_string(limits.max_source_bytes) +
                                 " byte limit");
  }
  std::ifstream stream(current, std::ios::binary);
  if (!stream)
  {
    return core::Status::error(core::ErrorCategory::validation, "content_io.io_error",
                               "Cannot open script source '" + relative + "'");
  }
  std::string content;
  content.resize(limits.max_source_bytes + 1u);
  stream.read(content.data(), static_cast<std::streamsize>(content.size()));
  const std::streamsize got = stream.gcount();
  if (stream.bad() || (!stream.eof() && got <= 0))
  {
    return core::Status::error(core::ErrorCategory::validation, "content_io.io_error",
                               "Cannot read script source '" + relative + "'");
  }
  content.resize(static_cast<std::size_t>(got));
  if (content.size() > limits.max_source_bytes)
  {
    return core::Status::error(core::ErrorCategory::resource_exhausted, "content_io.limit_exceeded",
                               relative + ": script source exceeds " + std::to_string(limits.max_source_bytes) +
                                 " byte limit");
  }
  status = validate_source_text(content, relative);
  if (!status)
    return status;
  out = std::move(content);
  return core::Status::ok();
}

} // namespace

core::Status parse_package_text(std::string_view text, std::string_view source_id, ct::content::ContentPackage& out,
                                const AuthoredContentLimits& limits)
{
  std::vector<Line> lines;
  core::Status status = split_lines(text, source_id, limits, lines);
  if (!status)
    return status;
  if (lines.empty())
  {
    return core::Status::error(core::ErrorCategory::malformed_input, "content_io.invalid_format",
                               std::string(source_id) + ": empty file; expected 'format ct-authored-content-v1'");
  }
  auto tokenize_at = [&](const Line& line, std::vector<Token>& tokens) -> core::Status
  {
    std::string token_error;
    if (!tokenize_line(line.text, tokens, token_error))
    {
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", source_id, line.number,
                         token_error);
    }
    if (tokens.empty())
    {
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", source_id, line.number,
                         "empty content line");
    }
    return core::Status::ok();
  };
  {
    std::vector<Token> tokens;
    status = tokenize_at(lines.front(), tokens);
    if (!status)
      return status;
    if (tokens.size() != 2 || tokens[0].quoted || tokens[1].quoted || tokens[0].text != "format" ||
        tokens[1].text != "ct-authored-content-v1")
    {
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", source_id,
                         lines.front().number, "expected 'format ct-authored-content-v1' as the first content line");
    }
  }

  ct::content::ContentPackage package;
  bool has_package = false;
  bool has_version = false;
  bool has_contributor = false;
  bool has_origin = false;
  std::string package_text;
  std::string version_text;
  std::string contributor_text;
  std::size_t scalar_line = lines.front().number;
  const ParserContext ctx{source_id, &limits, &lines};
  std::size_t index = 1;
  while (index < lines.size())
  {
    const Line& line = lines[index];
    std::vector<Token> tokens;
    status = tokenize_at(line, tokens);
    if (!status)
      return status;
    if (tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", source_id, line.number,
                         "expected a top-level keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "package" || keyword == "version" || keyword == "contributor")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", source_id, line.number,
                           "field '" + keyword + "' requires one unquoted value");
      bool* present = keyword == "package" ? &has_package : keyword == "version" ? &has_version : &has_contributor;
      std::string* target = keyword == "package"   ? &package_text
                            : keyword == "version" ? &version_text
                                                   : &contributor_text;
      if (*present)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", source_id, line.number,
                           "duplicate field '" + keyword + "'");
      *present = true;
      *target = tokens[1].text;
      if (keyword == "package")
        scalar_line = line.number;
      ++index;
    }
    else if (keyword == "origin")
    {
      if (tokens.size() != 2 && tokens.size() != 3)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", source_id, line.number,
                           "field 'origin' requires a kind and optional locator");
      if (tokens[1].quoted || (tokens.size() == 3 && tokens[2].quoted))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", source_id, line.number,
                           "origin fields must be unquoted tokens");
      if (has_origin)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", source_id, line.number,
                           "duplicate field 'origin'");
      has_origin = true;
      ct::content::SourceOrigin origin;
      origin.kind = tokens[1].text;
      if (tokens.size() == 3)
        origin.locator = tokens[2].text;
      package.source_origin = std::move(origin);
      ++index;
    }
    else if (keyword == "namespace")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", source_id, line.number,
                           "field 'namespace' requires one namespace token");
      ct::content::ContentNamespace name_space;
      status = ct::content::parse_content_namespace(tokens[1].text, name_space, limits.content_limits);
      if (!status)
        return contextualize(std::move(status), source_id, line.number);
      package.owned_namespaces.push_back(name_space);
      ++index;
    }
    else if (keyword == "dependency")
    {
      if (tokens.size() != 3 && tokens.size() != 4)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", source_id, line.number,
                           "field 'dependency' requires package id, constraint and optional 'optional' flag");
      if (tokens[1].quoted || tokens[2].quoted || (tokens.size() == 4 && tokens[3].quoted))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", source_id, line.number,
                           "dependency fields must be unquoted tokens");
      ct::content::PackageDependency dependency;
      status = ct::content::parse_package_id(tokens[1].text, dependency.id, limits.content_limits);
      if (!status)
        return contextualize(std::move(status), source_id, line.number);
      status = ct::content::parse_version_constraint(tokens[2].text, dependency.constraint, limits.content_limits);
      if (!status)
        return contextualize(std::move(status), source_id, line.number);
      if (tokens.size() == 4)
      {
        if (tokens[3].text != "optional")
          return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", source_id, line.number,
                             "unexpected dependency flag '" + tokens[3].text + "'");
        dependency.optional = true;
      }
      package.dependencies.push_back(std::move(dependency));
      ++index;
    }
    else if (keyword == "definition")
    {
      status = parse_definition_block(ctx, index, package);
      if (!status)
        return status;
    }
    else if (keyword == "operation")
    {
      status = parse_operation_block(ctx, index, package);
      if (!status)
        return status;
    }
    else
    {
      return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", source_id, line.number,
                         "unknown top-level construct '" + keyword + "'");
    }
  }

  if (!has_package)
    return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", source_id, 1,
                       "missing required field 'package'");
  if (!has_version)
    return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", source_id, 1,
                       "missing required field 'version'");
  if (!has_contributor)
    return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", source_id, 1,
                       "missing required field 'contributor'");
  (void)scalar_line;
  status = ct::content::parse_package_id(package_text, package.id, limits.content_limits);
  if (!status)
    return contextualize(std::move(status), source_id, 1);
  status = ct::content::PackageVersion::parse(version_text, package.version, limits.content_limits);
  if (!status)
    return contextualize(std::move(status), source_id, 1);
  status = ct::content::parse_contributor_id(contributor_text, package.contributor, limits.content_limits);
  if (!status)
    return contextualize(std::move(status), source_id, 1);

  normalize_package(package);
  status = ct::content::validate_package(package, limits.content_limits);
  if (!status)
    return contextualize(std::move(status), source_id);
  out = std::move(package);
  return core::Status::ok();
}

core::Status serialize_package_canonical(const ct::content::ContentPackage& package, std::string& out)
{
  core::Status status = ct::content::validate_package(package);
  if (!status)
    return status;
  ct::content::ContentPackage normalized = package;
  normalize_package(normalized);
  std::string text;
  text += "format ct-authored-content-v1\n";
  text += "package " + normalized.id.value() + "\n";
  text += "version " + normalized.version.canonical() + "\n";
  text += "contributor " + normalized.contributor.value() + "\n";
  if (normalized.source_origin.has_value())
  {
    text += "origin " + normalized.source_origin->kind;
    if (!normalized.source_origin->locator.empty())
      text += " " + normalized.source_origin->locator;
    text.push_back('\n');
  }
  for (const ct::content::ContentNamespace& name_space : normalized.owned_namespaces)
    text += "namespace " + name_space.value() + "\n";
  for (const ct::content::PackageDependency& dependency : normalized.dependencies)
  {
    text += "dependency " + dependency.id.value() + " " + dependency.constraint.canonical();
    if (dependency.optional)
      text += " optional";
    text.push_back('\n');
  }
  for (const ct::content::ContentDefinition& definition : normalized.definitions)
  {
    text += "definition " + ct::content::definition_id(definition).canonical() + "\n";
    status = emit_definition_payload(definition, text);
    if (!status)
      return status;
    text += "end\n";
  }
  for (const ct::content::ContentOperation& operation : normalized.operations)
  {
    text += "operation " + operation.target.canonical() + " " +
            ct::content::to_string(ct::content::operation_kind(operation.action)) + "\n";
    status = emit_operation_payload(operation, text);
    if (!status)
      return status;
    text += "end\n";
  }
  out = std::move(text);
  return core::Status::ok();
}

core::Status ingest_authored_content_directory(const std::filesystem::path& root, AuthoredContentSet& out,
                                               const AuthoredContentLimits& limits)
{
  if (root.empty())
  {
    return core::Status::error(core::ErrorCategory::validation, "content_io.invalid_root",
                               "Campaign content root directory must not be empty");
  }
  std::error_code ec;
  const std::filesystem::file_status root_status = std::filesystem::symlink_status(root, ec);
  if (ec)
  {
    return core::Status::error(core::ErrorCategory::validation, "content_io.io_error",
                               "Cannot inspect campaign content root: " + ec.message());
  }
  if (std::filesystem::is_symlink(root_status))
  {
    return core::Status::error(core::ErrorCategory::validation, "content_io.symlink_rejected",
                               "Campaign content root must not be a symbolic link");
  }
  if (!std::filesystem::is_directory(root_status))
  {
    return core::Status::error(core::ErrorCategory::validation, "content_io.invalid_root",
                               "Campaign content root is not a directory");
  }
  std::vector<CollectedFile> collected;
  core::Status status = collect_files(root, limits, collected);
  if (!status)
    return status;

  AuthoredContentSet result;
  result.catalog = ct::content::PackageCatalog(limits.content_limits);
  for (const CollectedFile& file : collected)
  {
    std::error_code status_ec;
    const std::filesystem::file_status file_status = std::filesystem::symlink_status(file.path, status_ec);
    if (status_ec)
    {
      return core::Status::error(core::ErrorCategory::validation, "content_io.io_error",
                                 "Cannot inspect '" + file.relative + "': " + status_ec.message());
    }
    if (std::filesystem::is_symlink(file_status) || !std::filesystem::is_regular_file(file_status))
    {
      return core::Status::error(core::ErrorCategory::validation, "content_io.symlink_rejected",
                                 "Campaign content path is not a regular file: '" + file.relative + "'");
    }
    const std::uintmax_t size = std::filesystem::file_size(file.path, status_ec);
    if (status_ec)
    {
      return core::Status::error(core::ErrorCategory::validation, "content_io.io_error",
                                 "Cannot read size of '" + file.relative + "': " + status_ec.message());
    }
    if (size > limits.max_file_bytes)
    {
      return core::Status::error(core::ErrorCategory::resource_exhausted, "content_io.limit_exceeded",
                                 file.relative + ": file exceeds " + std::to_string(limits.max_file_bytes) +
                                   " byte limit");
    }
    std::ifstream stream(file.path, std::ios::binary);
    if (!stream)
    {
      return core::Status::error(core::ErrorCategory::validation, "content_io.io_error",
                                 "Cannot open campaign content file '" + file.relative + "'");
    }
    std::string content;
    content.resize(limits.max_file_bytes + 1u);
    stream.read(content.data(), static_cast<std::streamsize>(content.size()));
    const std::streamsize got = stream.gcount();
    if (stream.bad() || (!stream.eof() && got <= 0))
    {
      return core::Status::error(core::ErrorCategory::validation, "content_io.io_error",
                                 "Cannot read campaign content file '" + file.relative + "'");
    }
    content.resize(static_cast<std::size_t>(got));
    if (content.size() > limits.max_file_bytes)
    {
      return core::Status::error(core::ErrorCategory::resource_exhausted, "content_io.limit_exceeded",
                                 file.relative + ": file exceeds " + std::to_string(limits.max_file_bytes) +
                                   " byte limit");
    }
    ct::content::ContentPackage package;
    status = parse_package_text(content, file.relative, package, limits);
    if (!status)
      return status;
    status = result.catalog.add(package);
    if (!status)
      return contextualize(std::move(status), file.relative);
    result.files.push_back(AuthoredContentFile{file.relative, std::move(package)});
  }
  std::sort(result.files.begin(), result.files.end(),
            [](const AuthoredContentFile& first, const AuthoredContentFile& second)
            { return first.relative_path < second.relative_path; });
  std::set<std::string> declared_sources;
  for (const AuthoredContentFile& file : result.files)
  {
    for (const ct::content::ContentDefinition& definition : file.package.definitions)
      if (const auto* script = std::get_if<ct::content::ScriptDefinition>(&definition))
        declared_sources.insert(script->source);
    for (const ct::content::ContentOperation& operation : file.package.operations)
      if (const auto* replacement = std::get_if<ct::content::ScriptDefinitionReplacement>(&operation.action))
        declared_sources.insert(replacement->source);
  }
  if (declared_sources.size() > limits.max_source_files)
  {
    return core::Status::error(core::ErrorCategory::resource_exhausted, "content_io.limit_exceeded",
                               "Campaign content references " + std::to_string(declared_sources.size()) +
                                 " script sources; limit is " + std::to_string(limits.max_source_files));
  }
  for (const std::string& source_path : declared_sources)
  {
    ScriptSourceFile source;
    source.path = source_path;
    status = load_source_file(root, source_path, limits, source.text);
    if (!status)
      return status;
    result.script_sources.push_back(std::move(source));
  }
  out = std::move(result);
  return core::Status::ok();
}

core::Status resolve_authored_campaign(const ct::content::PackageCatalog& catalog,
                                       const ct::content::ContentId& campaign_id,
                                       std::shared_ptr<const ct::content::ResolvedContent>& out,
                                       const ct::content::ResolutionOptions& options)
{
  if (!campaign_id.valid())
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_identity",
                               "Campaign identity must be a valid content identity");
  }
  if (campaign_id.family().value() != ct::content::kCampaignDefinitionFamily)
  {
    return core::Status::error(core::ErrorCategory::validation, "content.missing_campaign",
                               "Content identity '" + campaign_id.canonical() +
                                 "' is not a campaign definition (family 'campaign.definition')");
  }
  const ct::content::CampaignDefinition* found = nullptr;
  for (const ct::content::ContentPackage& package : catalog.packages())
  {
    for (const ct::content::ContentDefinition& definition : package.definitions)
    {
      if (ct::content::definition_id(definition) == campaign_id)
      {
        if (found != nullptr)
        {
          return core::Status::error(core::ErrorCategory::validation, "content.ambiguous_campaign",
                                     "Campaign identity '" + campaign_id.canonical() +
                                       "' is defined by more than one catalog package");
        }
        found = std::get_if<ct::content::CampaignDefinition>(&definition);
        if (found == nullptr)
        {
          return core::Status::error(core::ErrorCategory::validation, "content.missing_campaign",
                                     "Content identity '" + campaign_id.canonical() + "' is not a campaign definition");
        }
      }
    }
  }
  if (found == nullptr)
  {
    return core::Status::error(core::ErrorCategory::validation, "content.missing_campaign",
                               "Campaign definition '" + campaign_id.canonical() + "' is not present in the catalog");
  }
  ct::content::ContentProfile profile;
  profile.name = found->profile_name;
  profile.packages = found->root_packages;
  std::shared_ptr<const ct::content::ResolvedContent> resolved;
  core::Status status = ct::content::resolve_content(catalog, profile, resolved, options);
  if (!status)
    return status;
  if (resolved == nullptr)
  {
    return core::Status::error(core::ErrorCategory::internal_defect, "content_io.internal_defect",
                               "Resolution succeeded without publishing resolved content");
  }
  const ct::content::ContentDefinition* resolved_definition = resolved->find(campaign_id);
  if (resolved_definition == nullptr)
  {
    return core::Status::error(core::ErrorCategory::validation, "content.campaign_unavailable",
                               "Campaign definition '" + campaign_id.canonical() +
                                 "' is disabled or removed in the resolved content");
  }
  const auto* resolved_campaign = std::get_if<ct::content::CampaignDefinition>(resolved_definition);
  if (resolved_campaign == nullptr)
  {
    return core::Status::error(core::ErrorCategory::validation, "content.campaign_unavailable",
                               "Resolved identity '" + campaign_id.canonical() + "' is not a campaign definition");
  }
  if (resolved_campaign->profile_name != profile.name)
  {
    return core::Status::error(core::ErrorCategory::validation, "content.campaign_profile_mismatch",
                               "Resolved campaign definition '" + campaign_id.canonical() + "' selects profile '" +
                                 resolved_campaign->profile_name + "' but resolution used profile '" + profile.name +
                                 "'");
  }
  out = std::move(resolved);
  return core::Status::ok();
}

} // namespace ct::content_io
