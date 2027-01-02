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

namespace CT::ContentIO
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

Core::Status ParseError(Core::ErrorCategory category, std::string_view code, std::string_view source, std::size_t line,
                        std::string_view message)
{
  return Core::Status::Error(category, std::string(code),
                             std::string(source) + ":" + std::to_string(line) + ": " + std::string(message));
}

Core::Status Contextualize(Core::Status status, std::string_view source, std::size_t line)
{
  if (status)
    return status;
  const Core::Diagnostic& diagnostic = status.Diagnostics().front();
  return Core::Status::Error(diagnostic.category, diagnostic.code,
                             std::string(source) + ":" + std::to_string(line) + ": " + diagnostic.message);
}

Core::Status Contextualize(Core::Status status, std::string_view source)
{
  if (status)
    return status;
  const Core::Diagnostic& diagnostic = status.Diagnostics().front();
  return Core::Status::Error(diagnostic.category, diagnostic.code, std::string(source) + ": " + diagnostic.message);
}

Core::Status ValidateText(std::string_view text, std::string_view source, const AuthoredContentLimits& limits,
                          std::vector<Line>& lines)
{
  if (text.size() > limits.maxFileBytes)
  {
    return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "content_io.limit_exceeded",
                               std::string(source) + ": file exceeds " + std::to_string(limits.maxFileBytes) +
                                 " byte limit");
  }
  const auto invalid = [&]()
  {
    return Core::Status::Error(Core::ErrorCategory::MalformedInput, "content_io.invalid_text",
                               std::string(source) +
                                 ": malformed UTF-8, disallowed control byte or malformed line ending");
  };
  const auto lineTooLong = [&]()
  {
    return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "content_io.limit_exceeded",
                               std::string(source) + ": line exceeds " + std::to_string(limits.maxLineLength) +
                                 " byte limit");
  };
  std::size_t lineNumber = 1;
  std::size_t lineStart = 0;
  std::size_t index = 0;
  while (index < text.size())
  {
    const unsigned char value = static_cast<unsigned char>(text[index]);
    if (value == '\n')
    {
      std::size_t end = index;
      if (end > lineStart && text[end - 1u] == '\r')
        --end;
      const std::string_view raw = text.substr(lineStart, end - lineStart);
      if (raw.size() > limits.maxLineLength)
        return lineTooLong();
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
          line.number = lineNumber;
          line.text = std::string(trimmed);
          lines.push_back(std::move(line));
        }
      }
      ++lineNumber;
      lineStart = index + 1u;
      ++index;
      continue;
    }
    if ((Core::IsAsciiControl(value) && value != '\r') ||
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
  if (lineStart < text.size())
  {
    const std::size_t end = text.size();
    if (end > lineStart && text[end - 1u] == '\r')
      return invalid();
    const std::string_view raw = text.substr(lineStart, end - lineStart);
    if (raw.size() > limits.maxLineLength)
      return lineTooLong();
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
        line.number = lineNumber;
        line.text = std::string(trimmed);
        lines.push_back(std::move(line));
      }
    }
  }
  return Core::Status::Ok();
}

Core::Status SplitLines(std::string_view text, std::string_view source, const AuthoredContentLimits& limits,
                        std::vector<Line>& lines)
{
  std::vector<Line> parsed;
  Core::Status status = ValidateText(text, source, limits, parsed);
  if (!status)
    return status;
  lines = std::move(parsed);
  return Core::Status::Ok();
}

bool TokenizeLine(std::string_view text, std::vector<Token>& tokens, std::string& error)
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
          if (escaped == '\\' || escaped == '"' || escaped == 'n')
          {
            value.push_back(escaped == 'n' ? '\n' : escaped);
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

bool ParseI64(const Token& token, std::int64_t& out, std::string& error)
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

bool ParseBoolToken(const Token& token, bool& out, std::string& error)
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

Core::Status ParseFamilyLiteral(std::string_view text, CT::Content::ContentFamily& out)
{
  return CT::Content::ParseContentFamily(text, out);
}

Core::Status ReferenceFromID(std::string_view family, std::string_view idText, CT::Content::ContentReference& out,
                             const std::string& source, std::size_t line, const AuthoredContentLimits& limits)
{
  CT::Content::ContentID id;
  Core::Status status = CT::Content::ContentID::Parse(idText, id, limits.contentLimits);
  if (!status)
    return Contextualize(std::move(status), source, line);
  CT::Content::ContentFamily contentFamily;
  status = ParseFamilyLiteral(family, contentFamily);
  if (!status)
    return Contextualize(std::move(status), source, line);
  out = CT::Content::ContentReference{contentFamily, id};
  return Core::Status::Ok();
}

Core::Status ReferenceFromTargetID(std::string_view idText, CT::Content::ContentReference& out,
                                   const std::string& source, std::size_t line, const AuthoredContentLimits& limits)
{
  CT::Content::ContentID id;
  Core::Status status = CT::Content::ContentID::Parse(idText, id, limits.contentLimits);
  if (!status)
    return Contextualize(std::move(status), source, line);
  out = CT::Content::ContentReference{id.Family(), id};
  return Core::Status::Ok();
}

struct TraitPayload final
{
  bool hasLabel{false};
  std::string label{};
  bool hasMagnitude{false};
  std::int64_t magnitude{0};
};

struct OptionPayload final
{
  bool overlay{false};
  bool hasLabel{false};
  std::string label{};
  bool hasValue{false};
  std::int64_t value{0};
  bool hasTrait{false};
  CT::Content::ContentReference trait{};
  bool clearTrait{false};
};

struct CampaignDefinitionPayload final
{
  bool hasLabel{false};
  std::string label{};
  bool hasDescription{false};
  std::string description{};
  bool hasProfile{false};
  std::string profile{};
  std::vector<CT::Content::PackageID> roots{};
  bool hasBootstrap{false};
  CT::Content::ContentReference bootstrap{};
};

struct BootstrapPayload final
{
  bool hasLabel{false};
  std::string label{};
  bool hasStage{false};
  CT::Content::ContentReference stage{};
  bool hasField{false};
  CT::Content::ContentReference field{};
  bool hasPresentation{false};
  CT::Content::ContentReference presentation{};
  std::vector<CT::Content::CampaignCounterInitial> counters{};
  std::vector<CT::Content::CampaignFlagInitial> flags{};
};

struct CounterPayload final
{
  bool hasLabel{false};
  std::string label{};
  bool hasMinimum{false};
  std::int64_t minimum{0};
  bool hasMaximum{false};
  std::int64_t maximum{0};
  bool hasInitial{false};
  std::int64_t initial{0};
};

struct FlagPayload final
{
  bool hasLabel{false};
  std::string label{};
};

struct StagePayload final
{
  bool overlay{false};
  bool hasLabel{false};
  std::string label{};
  bool hasDescription{false};
  std::string description{};
  bool transitionsPresent{false};
  bool transitionsNone{false};
  std::vector<CT::Content::CampaignTransition> transitions{};
};

struct OutcomePayload final
{
  bool overlay{false};
  bool hasLabel{false};
  std::string label{};
  bool hasDescription{false};
  std::string description{};
  bool hasSuccess{false};
  bool success{true};
};

struct ScriptPayload final
{
  bool hasLabel{false};
  std::string label{};
  bool hasDescription{false};
  std::string description{};
  bool hasSource{false};
  std::string source{};
  bool hasEntry{false};
  std::string entry{};
  bool hasHostAPI{false};
  std::uint32_t hostAPI{CT::Content::ScriptHostAPIVersion};
  std::vector<std::string> capabilities{};
};

struct EventPayload final
{
  bool hasLabel{false};
  std::string label{};
  bool hasDescription{false};
  std::string description{};
  bool hasTrigger{false};
  std::string trigger{};
  bool hasContext{false};
  CT::Content::EventContextKind context{CT::Content::EventContextKind::Campaign};
  bool hasScript{false};
  CT::Content::ContentReference script{};
};

using CampaignTransition = CT::Content::CampaignTransition;

Core::Status ParseSyntheticTraitPayload(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                        TraitPayload& out)
{
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "definition block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    std::string tokenError;
    if (!TokenizeLine(line.text, tokens, tokenError))
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        tokenError);
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      return Core::Status::Ok();
    }
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected a field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'label' requires one quoted text value");
      if (out.hasLabel)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'label'");
      out.hasLabel = true;
      out.label = tokens[1].text;
    }
    else if (keyword == "magnitude")
    {
      if (tokens.size() != 2)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'magnitude' requires one integer value");
      if (out.hasMagnitude)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'magnitude'");
      std::string intError;
      if (!ParseI64(tokens[1], out.magnitude, intError))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          intError);
      out.hasMagnitude = true;
    }
    else
    {
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                        "unknown trait field '" + keyword + "'");
    }
    ++index;
  }
}

Core::Status ParseSyntheticOptionPayload(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                         bool overlay, OptionPayload& out)
{
  out.overlay = overlay;
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "definition block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    std::string tokenError;
    if (!TokenizeLine(line.text, tokens, tokenError))
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        tokenError);
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      return Core::Status::Ok();
    }
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected a field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'label' requires one quoted text value");
      if (out.hasLabel)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'label'");
      out.hasLabel = true;
      out.label = tokens[1].text;
    }
    else if (keyword == "value")
    {
      if (tokens.size() != 2)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'value' requires one integer value");
      if (out.hasValue)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'value'");
      std::string intError;
      if (!ParseI64(tokens[1], out.value, intError))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          intError);
      out.hasValue = true;
    }
    else if ((!overlay && keyword == "trait") || (overlay && keyword == "set_trait"))
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires 'none' or a content identity");
      if (out.hasTrait || out.clearTrait)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate trait field");
      if (tokens[1].text == "none")
      {
        if (overlay)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                            "field 'set_trait' requires a content identity");
        out.hasTrait = false;
      }
      else
      {
        CT::Content::ContentReference reference;
        Core::Status status = ReferenceFromID(CT::Content::SyntheticTraitFamily, tokens[1].text, reference,
                                              std::string(ctx.source), line.number, *ctx.limits);
        if (!status)
          return status;
        out.hasTrait = true;
        out.trait = reference;
      }
    }
    else if (overlay && keyword == "clear_trait")
    {
      if (tokens.size() != 1)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'clear_trait' takes no value");
      if (out.hasTrait || out.clearTrait)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate trait field");
      out.clearTrait = true;
    }
    else
    {
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                        "unknown option field '" + keyword + "'");
    }
    ++index;
  }
}

Core::Status ParseCampaignDefinitionPayload(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                            CampaignDefinitionPayload& out)
{
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "campaign definition block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    std::string tokenError;
    if (!TokenizeLine(line.text, tokens, tokenError))
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        tokenError);
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      return Core::Status::Ok();
    }
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected a field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label" || keyword == "description" || keyword == "profile")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires one quoted text value");
      bool* present = keyword == "label"         ? &out.hasLabel
                      : keyword == "description" ? &out.hasDescription
                                                 : &out.hasProfile;
      std::string* target = keyword == "label"         ? &out.label
                            : keyword == "description" ? &out.description
                                                       : &out.profile;
      if (*present)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field '" + keyword + "'");
      *present = true;
      *target = tokens[1].text;
    }
    else if (keyword == "root")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'root' requires one package identifier");
      CT::Content::PackageID packageID;
      Core::Status status = CT::Content::ParsePackageID(tokens[1].text, packageID, ctx.limits->contentLimits);
      if (!status)
        return Contextualize(std::move(status), ctx.source, line.number);
      out.roots.push_back(packageID);
    }
    else if (keyword == "bootstrap")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'bootstrap' requires one content identity");
      if (out.hasBootstrap)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'bootstrap'");
      Core::Status status = ReferenceFromID(CT::Content::CampaignBootstrapFamily, tokens[1].text, out.bootstrap,
                                            std::string(ctx.source), line.number, *ctx.limits);
      if (!status)
        return status;
      out.hasBootstrap = true;
    }
    else
    {
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                        "unknown campaign definition field '" + keyword + "'");
    }
    ++index;
  }
}

Core::Status ParseCampaignBootstrapPayload(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                           BootstrapPayload& out)
{
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "campaign bootstrap block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    std::string tokenError;
    if (!TokenizeLine(line.text, tokens, tokenError))
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        tokenError);
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      return Core::Status::Ok();
    }
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected a field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'label' requires one quoted text value");
      if (out.hasLabel)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'label'");
      out.hasLabel = true;
      out.label = tokens[1].text;
    }
    else if (keyword == "stage")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'stage' requires one content identity");
      if (out.hasStage)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'stage'");
      Core::Status status = ReferenceFromID(CT::Content::CampaignStageFamily, tokens[1].text, out.stage,
                                            std::string(ctx.source), line.number, *ctx.limits);
      if (!status)
        return status;
      out.hasStage = true;
    }
    else if (keyword == "field")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'field' requires one field-world content identity");
      if (out.hasField)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'field'");
      Core::Status status = ReferenceFromID(CT::Content::FieldWorldFamily, tokens[1].text, out.field,
                                            std::string(ctx.source), line.number, *ctx.limits);
      if (!status)
        return status;
      out.hasField = true;
    }
    else if (keyword == "presentation")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'presentation' requires one presentation show content identity");
      if (out.hasPresentation)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'presentation'");
      Core::Status status = ReferenceFromID(CT::Content::PresentationShowFamily, tokens[1].text, out.presentation,
                                            std::string(ctx.source), line.number, *ctx.limits);
      if (!status)
        return status;
      out.hasPresentation = true;
    }
    else if (keyword == "initial_counter")
    {
      if (tokens.size() != 3 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'initial_counter' requires a counter identity and integer value");
      CT::Content::CampaignCounterInitial entry;
      Core::Status status = ReferenceFromID(CT::Content::CampaignCounterFamily, tokens[1].text, entry.counter,
                                            std::string(ctx.source), line.number, *ctx.limits);
      if (!status)
        return status;
      std::string intError;
      if (!ParseI64(tokens[2], entry.value, intError))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          intError);
      out.counters.push_back(entry);
    }
    else if (keyword == "initial_flag")
    {
      if (tokens.size() != 3 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'initial_flag' requires a flag identity and boolean value");
      CT::Content::CampaignFlagInitial entry;
      Core::Status status = ReferenceFromID(CT::Content::CampaignFlagFamily, tokens[1].text, entry.flag,
                                            std::string(ctx.source), line.number, *ctx.limits);
      if (!status)
        return status;
      std::string boolError;
      if (!ParseBoolToken(tokens[2], entry.value, boolError))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          boolError);
      out.flags.push_back(entry);
    }
    else
    {
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                        "unknown campaign bootstrap field '" + keyword + "'");
    }
    ++index;
  }
}

Core::Status ParseCampaignCounterPayload(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                         CounterPayload& out)
{
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "campaign counter block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    std::string tokenError;
    if (!TokenizeLine(line.text, tokens, tokenError))
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        tokenError);
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      return Core::Status::Ok();
    }
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected a field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'label' requires one quoted text value");
      if (out.hasLabel)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'label'");
      out.hasLabel = true;
      out.label = tokens[1].text;
    }
    else if (keyword == "minimum" || keyword == "maximum" || keyword == "initial")
    {
      if (tokens.size() != 2)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires one integer value");
      bool* present = keyword == "minimum" ? &out.hasMinimum : keyword == "maximum" ? &out.hasMaximum : &out.hasInitial;
      std::int64_t* target = keyword == "minimum" ? &out.minimum : keyword == "maximum" ? &out.maximum : &out.initial;
      if (*present)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field '" + keyword + "'");
      std::string intError;
      if (!ParseI64(tokens[1], *target, intError))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          intError);
      *present = true;
    }
    else
    {
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                        "unknown campaign counter field '" + keyword + "'");
    }
    ++index;
  }
}

Core::Status ParseCampaignFlagPayload(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                      FlagPayload& out)
{
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "campaign flag block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    std::string tokenError;
    if (!TokenizeLine(line.text, tokens, tokenError))
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        tokenError);
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      return Core::Status::Ok();
    }
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected a field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'label' requires one quoted text value");
      if (out.hasLabel)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'label'");
      out.hasLabel = true;
      out.label = tokens[1].text;
    }
    else
    {
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                        "unknown campaign flag field '" + keyword + "'");
    }
    ++index;
  }
}

Core::Status ParseConditionKind(std::string_view text, CT::Content::CampaignConditionKind& out)
{
  if (text == "counter_at_least")
    out = CT::Content::CampaignConditionKind::CounterAtLeast;
  else if (text == "counter_at_most")
    out = CT::Content::CampaignConditionKind::CounterAtMost;
  else if (text == "counter_equals")
    out = CT::Content::CampaignConditionKind::CounterEquals;
  else if (text == "flag_equals")
    out = CT::Content::CampaignConditionKind::FlagEquals;
  else
    return Core::Status::Error(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct",
                               "unknown campaign condition kind '" + std::string(text) + "'");
  return Core::Status::Ok();
}

Core::Status ParseEffectKind(std::string_view text, CT::Content::CampaignEffectKind& out)
{
  if (text == "counter_add")
    out = CT::Content::CampaignEffectKind::CounterAdd;
  else if (text == "counter_set")
    out = CT::Content::CampaignEffectKind::CounterSet;
  else if (text == "flag_set")
    out = CT::Content::CampaignEffectKind::FlagSet;
  else
    return Core::Status::Error(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct",
                               "unknown campaign effect kind '" + std::string(text) + "'");
  return Core::Status::Ok();
}

Core::Status ParseTransitionBlock(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                  CampaignTransition& out)
{
  if (ctx.limits->maxBlockDepth < 2u)
  {
    return ParseError(Core::ErrorCategory::ResourceExhausted, "content_io.limit_exceeded", ctx.source, headerLine,
                      "transition block exceeds configured block depth limit");
  }
  bool hasTarget = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "transition block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    std::string tokenError;
    if (!TokenizeLine(line.text, tokens, tokenError))
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        tokenError);
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      if (!hasTarget)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                          "transition requires a 'target' field");
      return Core::Status::Ok();
    }
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected a field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "condition")
    {
      if (tokens.size() != 4 || tokens[1].quoted || tokens[2].quoted || tokens[3].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'condition' requires kind, target identity and integer value");
      CT::Content::CampaignCondition condition;
      Core::Status status = ParseConditionKind(tokens[1].text, condition.kind);
      if (!status)
        return Contextualize(std::move(status), ctx.source, line.number);
      const std::string_view required = condition.kind == CT::Content::CampaignConditionKind::FlagEquals
                                          ? CT::Content::CampaignFlagFamily
                                          : CT::Content::CampaignCounterFamily;
      status =
        ReferenceFromID(required, tokens[2].text, condition.target, std::string(ctx.source), line.number, *ctx.limits);
      if (!status)
        return status;
      std::string intError;
      if (!ParseI64(tokens[3], condition.value, intError))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          intError);
      out.conditions.push_back(condition);
    }
    else if (keyword == "effect")
    {
      if (tokens.size() != 4 || tokens[1].quoted || tokens[2].quoted || tokens[3].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'effect' requires kind, target identity and integer value");
      CT::Content::CampaignEffect effect;
      Core::Status status = ParseEffectKind(tokens[1].text, effect.kind);
      if (!status)
        return Contextualize(std::move(status), ctx.source, line.number);
      const std::string_view required = effect.kind == CT::Content::CampaignEffectKind::FlagSet
                                          ? CT::Content::CampaignFlagFamily
                                          : CT::Content::CampaignCounterFamily;
      status =
        ReferenceFromID(required, tokens[2].text, effect.target, std::string(ctx.source), line.number, *ctx.limits);
      if (!status)
        return status;
      std::string intError;
      if (!ParseI64(tokens[3], effect.value, intError))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          intError);
      out.effects.push_back(effect);
    }
    else if (keyword == "target")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'target' requires one content identity");
      if (hasTarget)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'target'");
      Core::Status status =
        ReferenceFromTargetID(tokens[1].text, out.target, std::string(ctx.source), line.number, *ctx.limits);
      if (!status)
        return status;
      hasTarget = true;
    }
    else
    {
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                        "unknown transition field '" + keyword + "'");
    }
    ++index;
  }
}

Core::Status ParseCampaignStagePayload(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                       bool overlay, StagePayload& out)
{
  out.overlay = overlay;
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "campaign stage block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    std::string tokenError;
    if (!TokenizeLine(line.text, tokens, tokenError))
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        tokenError);
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      return Core::Status::Ok();
    }
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected a field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label" || keyword == "description")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires one quoted text value");
      bool* present = keyword == "label" ? &out.hasLabel : &out.hasDescription;
      std::string* target = keyword == "label" ? &out.label : &out.description;
      if (*present)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field '" + keyword + "'");
      *present = true;
      *target = tokens[1].text;
    }
    else if (keyword == "transitions" && overlay)
    {
      if (tokens.size() != 2 || tokens[1].text != "none")
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'transitions' supports only 'none'");
      if (out.transitionsPresent)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate transitions declaration");
      out.transitionsPresent = true;
      out.transitionsNone = true;
    }
    else if (keyword == "transition")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'transition' requires one input token");
      if (out.transitionsNone)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "transitions 'none' cannot be combined with transition blocks");
      if (out.transitions.size() >= ctx.limits->contentLimits.maxTransitionsPerStage)
        return ParseError(Core::ErrorCategory::ResourceExhausted, "content_io.limit_exceeded", ctx.source, line.number,
                          "stage exceeds configured transition limit");
      CampaignTransition transition;
      transition.input = tokens[1].text;
      const std::size_t transitionLine = line.number;
      ++index;
      Core::Status status = ParseTransitionBlock(ctx, index, transitionLine, transition);
      if (!status)
        return status;
      out.transitionsPresent = true;
      out.transitions.push_back(std::move(transition));
      continue;
    }
    else
    {
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                        "unknown campaign stage field '" + keyword + "'");
    }
    ++index;
  }
}

Core::Status ParseCampaignOutcomePayload(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                         bool overlay, OutcomePayload& out)
{
  out.overlay = overlay;
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "campaign outcome block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    std::string tokenError;
    if (!TokenizeLine(line.text, tokens, tokenError))
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        tokenError);
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      return Core::Status::Ok();
    }
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected a field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label" || keyword == "description")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires one quoted text value");
      bool* present = keyword == "label" ? &out.hasLabel : &out.hasDescription;
      std::string* target = keyword == "label" ? &out.label : &out.description;
      if (*present)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field '" + keyword + "'");
      *present = true;
      *target = tokens[1].text;
    }
    else if (keyword == "success")
    {
      if (tokens.size() != 2)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'success' requires 'true' or 'false'");
      if (out.hasSuccess)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'success'");
      std::string boolError;
      if (!ParseBoolToken(tokens[1], out.success, boolError))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          boolError);
      out.hasSuccess = true;
    }
    else
    {
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                        "unknown campaign outcome field '" + keyword + "'");
    }
    ++index;
  }
}

Core::Status ParseScriptDefinitionPayload(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                          ScriptPayload& out)
{
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "script definition block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    std::string tokenError;
    if (!TokenizeLine(line.text, tokens, tokenError))
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        tokenError);
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      return Core::Status::Ok();
    }
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected a field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label" || keyword == "description")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires one quoted text value");
      bool* present = keyword == "label" ? &out.hasLabel : &out.hasDescription;
      std::string* target = keyword == "label" ? &out.label : &out.description;
      if (*present)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field '" + keyword + "'");
      *present = true;
      *target = tokens[1].text;
    }
    else if (keyword == "source")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'source' requires one quoted relative path");
      if (out.hasSource)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'source'");
      out.hasSource = true;
      out.source = tokens[1].text;
    }
    else if (keyword == "entry")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'entry' requires one quoted function path");
      if (out.hasEntry)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'entry'");
      out.hasEntry = true;
      out.entry = tokens[1].text;
    }
    else if (keyword == "host_api")
    {
      if (tokens.size() != 2 || tokens[1].quoted || tokens[1].text.empty())
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'host_api' requires an unsigned integer");
      if (out.hasHostAPI)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'host_api'");
      std::uint32_t value = 0;
      const char* const begin = tokens[1].text.data();
      const char* const end = begin + tokens[1].text.size();
      const auto result = std::from_chars(begin, end, value, 10);
      if (result.ec != std::errc{} || result.ptr != end)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "invalid or out-of-range host API version '" + tokens[1].text + "'");
      out.hasHostAPI = true;
      out.hostAPI = value;
    }
    else if (keyword == "capability")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'capability' requires one unquoted capability token");
      if (out.capabilities.size() >= ctx.limits->contentLimits.maxScriptCapabilities)
        return ParseError(Core::ErrorCategory::ResourceExhausted, "content_io.limit_exceeded", ctx.source, line.number,
                          "script exceeds configured capability declaration limit");
      out.capabilities.push_back(tokens[1].text);
    }
    else
    {
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                        "unknown script field '" + keyword + "'");
    }
    ++index;
  }
}

Core::Status ParseEventDefinitionPayload(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                         EventPayload& out)
{
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "event definition block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    std::string tokenError;
    if (!TokenizeLine(line.text, tokens, tokenError))
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        tokenError);
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      return Core::Status::Ok();
    }
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected a field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label" || keyword == "description")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires one quoted text value");
      bool* present = keyword == "label" ? &out.hasLabel : &out.hasDescription;
      std::string* target = keyword == "label" ? &out.label : &out.description;
      if (*present)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field '" + keyword + "'");
      *present = true;
      *target = tokens[1].text;
    }
    else if (keyword == "trigger")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'trigger' requires one lowercase trigger token");
      if (out.hasTrigger)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'trigger'");
      out.hasTrigger = true;
      out.trigger = tokens[1].text;
    }
    else if (keyword == "context")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'context' requires 'campaign' or 'actor'");
      if (out.hasContext)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'context'");
      if (tokens[1].text == "campaign")
        out.context = CT::Content::EventContextKind::Campaign;
      else if (tokens[1].text == "actor")
        out.context = CT::Content::EventContextKind::Actor;
      else
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "context must be 'campaign' or 'actor'");
      out.hasContext = true;
    }
    else if (keyword == "script")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'script' requires one script content identity");
      if (out.hasScript)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'script'");
      Core::Status status = ReferenceFromID(CT::Content::ScriptDefinitionFamily, tokens[1].text, out.script,
                                            std::string(ctx.source), line.number, *ctx.limits);
      if (!status)
        return status;
      out.hasScript = true;
    }
    else
    {
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                        "unknown event field '" + keyword + "'");
    }
    ++index;
  }
}

Core::Status RequirePresent(const ParserContext& ctx, std::size_t line, bool present, std::string_view field)
{
  if (present)
    return Core::Status::Ok();
  return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, line,
                    "missing required field '" + std::string(field) + "'");
}

bool ParseI32Token(const Token& token, std::int32_t& out, std::string& error)
{
  std::int64_t value = 0;
  if (!ParseI64(token, value, error))
    return false;
  if (value < std::numeric_limits<std::int32_t>::min() || value > std::numeric_limits<std::int32_t>::max())
  {
    error = "coordinate is outside the 32-bit signed range";
    return false;
  }
  out = static_cast<std::int32_t>(value);
  return true;
}

Core::Status ReadFieldTokens(const ParserContext& ctx, const Line& line, std::vector<Token>& tokens)
{
  std::string tokenError;
  if (!TokenizeLine(line.text, tokens, tokenError))
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                      tokenError);
  return Core::Status::Ok();
}

Core::Status ParseFieldMapPayload(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                  CT::Content::FieldMapDefinition& out)
{
  bool hasLabel = false;
  bool hasWidth = false;
  bool hasHeight = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "map block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (Core::Status status = ReadFieldTokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected a map field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'label' requires one quoted text value");
      if (hasLabel)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate map field 'label'");
      hasLabel = true;
      out.label = tokens[1].text;
    }
    else if (keyword == "width" || keyword == "height")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires one integer value");
      bool& present = keyword == "width" ? hasWidth : hasHeight;
      std::int32_t& target = keyword == "width" ? out.width : out.height;
      if (present)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate map field '" + keyword + "'");
      std::string intError;
      if (!ParseI32Token(tokens[1], target, intError))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          intError);
      present = true;
    }
    else if (keyword == "row")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'row' requires one quoted tile row");
      if (out.rows.size() >= ctx.limits->contentLimits.maxFieldHeight)
        return ParseError(Core::ErrorCategory::ResourceExhausted, "content_io.limit_exceeded", ctx.source, line.number,
                          "map exceeds configured row limit");
      out.rows.push_back(tokens[1].text);
    }
    else
    {
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                        "unknown map field '" + keyword + "'");
    }
    ++index;
  }
  if (Core::Status status = RequirePresent(ctx, headerLine, hasLabel, "label"); !status)
    return status;
  if (Core::Status status = RequirePresent(ctx, headerLine, hasWidth, "width"); !status)
    return status;
  return RequirePresent(ctx, headerLine, hasHeight, "height");
}

Core::Status ParseFieldPlacePayload(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                    CT::Content::FieldPlaceDefinition& out)
{
  bool hasLabel = false;
  bool hasMap = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "place block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (Core::Status status = ReadFieldTokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected a place field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'label' requires one quoted text value");
      if (hasLabel)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate place field 'label'");
      hasLabel = true;
      out.label = tokens[1].text;
    }
    else if (keyword == "map")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'map' requires one map name");
      if (hasMap)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate place field 'map'");
      hasMap = true;
      out.map = tokens[1].text;
    }
    else if (keyword == "connect")
    {
      if (tokens.size() != 8 || tokens[1].quoted || tokens[2].quoted || tokens[3].quoted || tokens[3].text != "to" ||
          tokens[4].quoted || tokens[5].quoted || tokens[5].text != "at" || tokens[6].quoted || tokens[7].quoted)
      {
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'connect' requires '<x> <y> to <place> at <x> <y>'");
      }
      CT::Content::FieldConnection connection;
      std::string intError;
      if (!ParseI32Token(tokens[1], connection.fromX, intError) ||
          !ParseI32Token(tokens[2], connection.fromY, intError) ||
          !ParseI32Token(tokens[6], connection.toX, intError) || !ParseI32Token(tokens[7], connection.toY, intError))
      {
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          intError);
      }
      connection.targetPlace = tokens[4].text;
      out.connections.push_back(std::move(connection));
    }
    else
    {
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                        "unknown place field '" + keyword + "'");
    }
    ++index;
  }
  if (Core::Status status = RequirePresent(ctx, headerLine, hasLabel, "label"); !status)
    return status;
  return RequirePresent(ctx, headerLine, hasMap, "map");
}

Core::Status ParseFieldActorPayload(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                    CT::Content::FieldActorDefinition& out)
{
  bool hasLabel = false;
  bool hasRole = false;
  bool hasPersistent = false;
  bool hasPlace = false;
  bool hasPosition = false;
  bool hasFacing = false;
  bool hasInteraction = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "actor block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (Core::Status status = ReadFieldTokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected an actor field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'label' requires one quoted text value");
      if (hasLabel)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate actor field 'label'");
      hasLabel = true;
      out.label = tokens[1].text;
    }
    else if (keyword == "role")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'role' requires 'leader' or 'npc'");
      if (hasRole)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate actor field 'role'");
      const std::optional<CT::Content::FieldActorRole> role = CT::Content::FieldActorRoleFromToken(tokens[1].text);
      if (!role.has_value())
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'role' requires 'leader' or 'npc'");
      out.role = *role;
      hasRole = true;
    }
    else if (keyword == "persistent")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'persistent' requires 'true' or 'false'");
      if (hasPersistent)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate actor field 'persistent'");
      std::string boolError;
      if (!ParseBoolToken(tokens[1], out.persistent, boolError))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          boolError);
      hasPersistent = true;
    }
    else if (keyword == "place")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'place' requires 'none' or a place name");
      if (hasPlace)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate actor field 'place'");
      hasPlace = true;
      out.place = tokens[1].text == "none" ? std::string{} : tokens[1].text;
    }
    else if (keyword == "position")
    {
      if (tokens.size() == 2 && !tokens[1].quoted && tokens[1].text == "none")
      {
        if (hasPosition)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                            "duplicate actor field 'position'");
        hasPosition = true;
        out.hasPosition = false;
      }
      else if (tokens.size() == 3 && !tokens[1].quoted && !tokens[2].quoted)
      {
        if (hasPosition)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                            "duplicate actor field 'position'");
        std::string intError;
        if (!ParseI32Token(tokens[1], out.x, intError) || !ParseI32Token(tokens[2], out.y, intError))
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                            intError);
        hasPosition = true;
        out.hasPosition = true;
      }
      else
      {
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'position' requires 'none' or two integer coordinates");
      }
    }
    else if (keyword == "facing")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'facing' requires a cardinal direction");
      if (hasFacing)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate actor field 'facing'");
      const std::optional<CT::Content::FieldDirection> direction = CT::Content::FieldDirectionFromToken(tokens[1].text);
      if (!direction.has_value())
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'facing' requires north, east, south or west");
      out.facing = *direction;
      hasFacing = true;
    }
    else if (keyword == "interact")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'interact' requires 'none' or an event identity");
      if (hasInteraction)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate actor field 'interact'");
      hasInteraction = true;
      if (tokens[1].text != "none")
      {
        CT::Content::ContentReference reference;
        Core::Status status = ReferenceFromID(CT::Content::EventDefinitionFamily, tokens[1].text, reference,
                                              std::string(ctx.source), line.number, *ctx.limits);
        if (!status)
          return status;
        out.interaction = reference;
      }
    }
    else
    {
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                        "unknown actor field '" + keyword + "'");
    }
    ++index;
  }
  if (Core::Status status = RequirePresent(ctx, headerLine, hasLabel, "label"); !status)
    return status;
  if (Core::Status status = RequirePresent(ctx, headerLine, hasRole, "role"); !status)
    return status;
  if (Core::Status status = RequirePresent(ctx, headerLine, hasPersistent, "persistent"); !status)
    return status;
  if (Core::Status status = RequirePresent(ctx, headerLine, hasPlace, "place"); !status)
    return status;
  if (Core::Status status = RequirePresent(ctx, headerLine, hasPosition, "position"); !status)
    return status;
  if (Core::Status status = RequirePresent(ctx, headerLine, hasFacing, "facing"); !status)
    return status;
  return RequirePresent(ctx, headerLine, hasInteraction, "interact");
}

Core::Status ParseFieldObjectPayload(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                     CT::Content::FieldObjectDefinition& out)
{
  bool hasLabel = false;
  bool hasPlace = false;
  bool hasPosition = false;
  bool hasBlocking = false;
  bool hasPersistent = false;
  bool hasInteraction = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "object block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (Core::Status status = ReadFieldTokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected an object field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'label' requires one quoted text value");
      if (hasLabel)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate object field 'label'");
      hasLabel = true;
      out.label = tokens[1].text;
    }
    else if (keyword == "place")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'place' requires one place name");
      if (hasPlace)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate object field 'place'");
      hasPlace = true;
      out.place = tokens[1].text;
    }
    else if (keyword == "position")
    {
      if (tokens.size() != 3 || tokens[1].quoted || tokens[2].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'position' requires two integer coordinates");
      if (hasPosition)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate object field 'position'");
      std::string intError;
      if (!ParseI32Token(tokens[1], out.x, intError) || !ParseI32Token(tokens[2], out.y, intError))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          intError);
      hasPosition = true;
    }
    else if (keyword == "blocking" || keyword == "persistent")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires 'true' or 'false'");
      bool& present = keyword == "blocking" ? hasBlocking : hasPersistent;
      bool& target = keyword == "blocking" ? out.blocking : out.persistent;
      if (present)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate object field '" + keyword + "'");
      std::string boolError;
      if (!ParseBoolToken(tokens[1], target, boolError))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          boolError);
      present = true;
    }
    else if (keyword == "interact")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'interact' requires 'none' or an event identity");
      if (hasInteraction)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate object field 'interact'");
      hasInteraction = true;
      if (tokens[1].text != "none")
      {
        CT::Content::ContentReference reference;
        Core::Status status = ReferenceFromID(CT::Content::EventDefinitionFamily, tokens[1].text, reference,
                                              std::string(ctx.source), line.number, *ctx.limits);
        if (!status)
          return status;
        out.interaction = reference;
      }
    }
    else
    {
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                        "unknown object field '" + keyword + "'");
    }
    ++index;
  }
  if (Core::Status status = RequirePresent(ctx, headerLine, hasLabel, "label"); !status)
    return status;
  if (Core::Status status = RequirePresent(ctx, headerLine, hasPlace, "place"); !status)
    return status;
  if (Core::Status status = RequirePresent(ctx, headerLine, hasPosition, "position"); !status)
    return status;
  if (Core::Status status = RequirePresent(ctx, headerLine, hasBlocking, "blocking"); !status)
    return status;
  if (Core::Status status = RequirePresent(ctx, headerLine, hasPersistent, "persistent"); !status)
    return status;
  return RequirePresent(ctx, headerLine, hasInteraction, "interact");
}

Core::Status ParseFieldWorldPayload(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                    CT::Content::FieldWorldDefinition& out)
{
  bool hasLabel = false;
  bool hasDescription = false;
  bool hasStart = false;
  bool hasLeader = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "field world block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (Core::Status status = ReadFieldTokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected a field world keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label" || keyword == "description")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires one quoted text value");
      if (keyword == "label")
      {
        if (hasLabel)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                            "duplicate field 'label'");
        hasLabel = true;
        out.label = tokens[1].text;
      }
      else
      {
        if (hasDescription)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                            "duplicate field 'description'");
        hasDescription = true;
        out.description = tokens[1].text;
      }
    }
    else if (keyword == "start")
    {
      if (tokens.size() != 4 || tokens[1].quoted || tokens[2].quoted || tokens[3].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'start' requires '<place> <x> <y>'");
      if (hasStart)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'start'");
      std::string intError;
      if (!ParseI32Token(tokens[2], out.startX, intError) || !ParseI32Token(tokens[3], out.startY, intError))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          intError);
      out.startPlace = tokens[1].text;
      hasStart = true;
    }
    else if (keyword == "leader")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'leader' requires one actor name");
      if (hasLeader)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'leader'");
      out.leader = tokens[1].text;
      hasLeader = true;
    }
    else if (keyword == "map" || keyword == "place" || keyword == "actor" || keyword == "object")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "block '" + keyword + "' requires one local name");
      const std::string name = tokens[1].text;
      const std::size_t blockLine = line.number;
      ++index;
      Core::Status status = Core::Status::Ok();
      if (keyword == "map")
      {
        if (out.maps.size() >= ctx.limits->contentLimits.maxFieldMaps)
          return ParseError(Core::ErrorCategory::ResourceExhausted, "content_io.limit_exceeded", ctx.source,
                            line.number, "world exceeds configured map limit");
        CT::Content::FieldMapDefinition map;
        map.name = name;
        status = ParseFieldMapPayload(ctx, index, blockLine, map);
        if (!status)
          return status;
        out.maps.push_back(std::move(map));
      }
      else if (keyword == "place")
      {
        if (out.places.size() >= ctx.limits->contentLimits.maxFieldPlaces)
          return ParseError(Core::ErrorCategory::ResourceExhausted, "content_io.limit_exceeded", ctx.source,
                            line.number, "world exceeds configured place limit");
        CT::Content::FieldPlaceDefinition place;
        place.name = name;
        status = ParseFieldPlacePayload(ctx, index, blockLine, place);
        if (!status)
          return status;
        out.places.push_back(std::move(place));
      }
      else if (keyword == "actor")
      {
        if (out.actors.size() + out.objects.size() >= ctx.limits->contentLimits.maxFieldEntities)
          return ParseError(Core::ErrorCategory::ResourceExhausted, "content_io.limit_exceeded", ctx.source,
                            line.number, "world exceeds configured actor and object limit");
        CT::Content::FieldActorDefinition actor;
        actor.name = name;
        status = ParseFieldActorPayload(ctx, index, blockLine, actor);
        if (!status)
          return status;
        out.actors.push_back(std::move(actor));
      }
      else
      {
        if (out.actors.size() + out.objects.size() >= ctx.limits->contentLimits.maxFieldEntities)
          return ParseError(Core::ErrorCategory::ResourceExhausted, "content_io.limit_exceeded", ctx.source,
                            line.number, "world exceeds configured actor and object limit");
        CT::Content::FieldObjectDefinition object;
        object.name = name;
        status = ParseFieldObjectPayload(ctx, index, blockLine, object);
        if (!status)
          return status;
        out.objects.push_back(std::move(object));
      }
      continue;
    }
    else
    {
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                        "unknown field world keyword '" + keyword + "'");
    }
    ++index;
  }
  if (Core::Status status = RequirePresent(ctx, headerLine, hasLabel, "label"); !status)
    return status;
  if (Core::Status status = RequirePresent(ctx, headerLine, hasStart, "start"); !status)
    return status;
  return RequirePresent(ctx, headerLine, hasLeader, "leader");
}

#include "authored_parse_common.hpp"
#include "battle_parse.hpp"
#include "persistence_parse.hpp"
#include "presentation_parse.hpp"

Core::Status ParseDefinitionBlock(const ParserContext& ctx, std::size_t& index, CT::Content::ContentPackage& package)
{
  const Line header = (*ctx.lines)[index];
  std::vector<Token> tokens;
  std::string tokenError;
  if (!TokenizeLine(header.text, tokens, tokenError))
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, header.number,
                      tokenError);
  if (tokens.size() != 2 || tokens[0].quoted || tokens[1].quoted || tokens[0].text != "definition")
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, header.number,
                      "expected 'definition <content-id>'");
  CT::Content::ContentID id;
  Core::Status status = CT::Content::ContentID::Parse(tokens[1].text, id, ctx.limits->contentLimits);
  if (!status)
    return Contextualize(std::move(status), ctx.source, header.number);
  std::size_t cursor = index + 1u;
  const std::string_view family = id.Family().Value();
  CT::Content::ContentDefinition definition;
  if (family == CT::Content::SyntheticTraitFamily)
  {
    TraitPayload payload;
    status = ParseSyntheticTraitPayload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    status = RequirePresent(ctx, header.number, payload.hasLabel, "label");
    if (!status)
      return status;
    status = RequirePresent(ctx, header.number, payload.hasMagnitude, "magnitude");
    if (!status)
      return status;
    definition = CT::Content::SyntheticTraitDefinition{id, std::move(payload.label), payload.magnitude};
  }
  else if (family == CT::Content::SyntheticOptionFamily)
  {
    OptionPayload payload;
    status = ParseSyntheticOptionPayload(ctx, cursor, header.number, false, payload);
    if (!status)
      return status;
    status = RequirePresent(ctx, header.number, payload.hasLabel, "label");
    if (!status)
      return status;
    status = RequirePresent(ctx, header.number, payload.hasValue, "value");
    if (!status)
      return status;
    CT::Content::SyntheticOptionDefinition option{id, std::move(payload.label), payload.value, std::nullopt};
    if (payload.hasTrait)
      option.trait = payload.trait;
    definition = std::move(option);
  }
  else if (family == CT::Content::CampaignDefinitionFamily)
  {
    CampaignDefinitionPayload payload;
    status = ParseCampaignDefinitionPayload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    status = RequirePresent(ctx, header.number, payload.hasLabel, "label");
    if (!status)
      return status;
    status = RequirePresent(ctx, header.number, payload.hasProfile, "profile");
    if (!status)
      return status;
    status = RequirePresent(ctx, header.number, payload.hasBootstrap, "bootstrap");
    if (!status)
      return status;
    CT::Content::CampaignDefinition campaign;
    campaign.id = id;
    campaign.label = std::move(payload.label);
    campaign.description = std::move(payload.description);
    campaign.profileName = std::move(payload.profile);
    campaign.rootPackages = std::move(payload.roots);
    campaign.bootstrap = payload.bootstrap;
    definition = std::move(campaign);
  }
  else if (family == CT::Content::CampaignBootstrapFamily)
  {
    BootstrapPayload payload;
    status = ParseCampaignBootstrapPayload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    status = RequirePresent(ctx, header.number, payload.hasLabel, "label");
    if (!status)
      return status;
    status = RequirePresent(ctx, header.number, payload.hasStage, "stage");
    if (!status)
      return status;
    CT::Content::CampaignBootstrapDefinition bootstrap;
    bootstrap.id = id;
    bootstrap.label = std::move(payload.label);
    bootstrap.initialStage = payload.stage;
    if (payload.hasField)
      bootstrap.fieldWorld = payload.field;
    if (payload.hasPresentation)
      bootstrap.presentation = payload.presentation;
    bootstrap.initialCounters = std::move(payload.counters);
    bootstrap.initialFlags = std::move(payload.flags);
    definition = std::move(bootstrap);
  }
  else if (family == CT::Content::CampaignCounterFamily)
  {
    CounterPayload payload;
    status = ParseCampaignCounterPayload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    status = RequirePresent(ctx, header.number, payload.hasLabel, "label");
    if (!status)
      return status;
    status = RequirePresent(ctx, header.number, payload.hasMinimum, "minimum");
    if (!status)
      return status;
    status = RequirePresent(ctx, header.number, payload.hasMaximum, "maximum");
    if (!status)
      return status;
    status = RequirePresent(ctx, header.number, payload.hasInitial, "initial");
    if (!status)
      return status;
    definition = CT::Content::CampaignCounterDefinition{id, std::move(payload.label), payload.minimum, payload.maximum,
                                                        payload.initial};
  }
  else if (family == CT::Content::CampaignFlagFamily)
  {
    FlagPayload payload;
    status = ParseCampaignFlagPayload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    status = RequirePresent(ctx, header.number, payload.hasLabel, "label");
    if (!status)
      return status;
    definition = CT::Content::CampaignFlagDefinition{id, std::move(payload.label)};
  }
  else if (family == CT::Content::CampaignStageFamily)
  {
    StagePayload payload;
    status = ParseCampaignStagePayload(ctx, cursor, header.number, false, payload);
    if (!status)
      return status;
    status = RequirePresent(ctx, header.number, payload.hasLabel, "label");
    if (!status)
      return status;
    CT::Content::CampaignStageDefinition stage;
    stage.id = id;
    stage.label = std::move(payload.label);
    stage.description = std::move(payload.description);
    stage.transitions = std::move(payload.transitions);
    definition = std::move(stage);
  }
  else if (family == CT::Content::CampaignOutcomeFamily)
  {
    OutcomePayload payload;
    status = ParseCampaignOutcomePayload(ctx, cursor, header.number, false, payload);
    if (!status)
      return status;
    status = RequirePresent(ctx, header.number, payload.hasLabel, "label");
    if (!status)
      return status;
    status = RequirePresent(ctx, header.number, payload.hasSuccess, "success");
    if (!status)
      return status;
    CT::Content::CampaignOutcomeDefinition outcome;
    outcome.id = id;
    outcome.label = std::move(payload.label);
    outcome.description = std::move(payload.description);
    outcome.success = payload.success;
    definition = std::move(outcome);
  }
  else if (family == CT::Content::ScriptDefinitionFamily)
  {
    ScriptPayload payload;
    status = ParseScriptDefinitionPayload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    status = RequirePresent(ctx, header.number, payload.hasLabel, "label");
    if (!status)
      return status;
    status = RequirePresent(ctx, header.number, payload.hasSource, "source");
    if (!status)
      return status;
    status = RequirePresent(ctx, header.number, payload.hasEntry, "entry");
    if (!status)
      return status;
    status = RequirePresent(ctx, header.number, payload.hasHostAPI, "host_api");
    if (!status)
      return status;
    CT::Content::ScriptDefinition script;
    script.id = id;
    script.label = std::move(payload.label);
    script.description = std::move(payload.description);
    script.source = std::move(payload.source);
    script.entry = std::move(payload.entry);
    script.hostAPIVersion = payload.hostAPI;
    script.requestedCapabilities = std::move(payload.capabilities);
    definition = std::move(script);
  }
  else if (family == CT::Content::EventDefinitionFamily)
  {
    EventPayload payload;
    status = ParseEventDefinitionPayload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    status = RequirePresent(ctx, header.number, payload.hasLabel, "label");
    if (!status)
      return status;
    status = RequirePresent(ctx, header.number, payload.hasTrigger, "trigger");
    if (!status)
      return status;
    status = RequirePresent(ctx, header.number, payload.hasContext, "context");
    if (!status)
      return status;
    status = RequirePresent(ctx, header.number, payload.hasScript, "script");
    if (!status)
      return status;
    CT::Content::EventDefinition event;
    event.id = id;
    event.label = std::move(payload.label);
    event.description = std::move(payload.description);
    event.trigger = std::move(payload.trigger);
    event.context = payload.context;
    event.script = payload.script;
    definition = std::move(event);
  }
  else if (family == CT::Content::FieldWorldFamily)
  {
    CT::Content::FieldWorldDefinition world;
    world.id = id;
    status = ParseFieldWorldPayload(ctx, cursor, header.number, world);
    if (!status)
      return status;
    definition = std::move(world);
  }
  else if (family == CT::Content::PresentationVisualFamily)
  {
    CT::Content::PresentationVisualDefinition payload;
    payload.id = id;
    status = ParsePresentationVisualPayload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    definition = std::move(payload);
  }
  else if (family == CT::Content::PresentationAnimationFamily)
  {
    CT::Content::PresentationAnimationDefinition payload;
    payload.id = id;
    status = ParsePresentationAnimationPayload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    definition = std::move(payload);
  }
  else if (family == CT::Content::PresentationSceneFamily)
  {
    CT::Content::PresentationSceneDefinition payload;
    payload.id = id;
    status = ParsePresentationScenePayload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    definition = std::move(payload);
  }
  else if (family == CT::Content::PresentationFontFamily)
  {
    CT::Content::PresentationFontDefinition payload;
    payload.id = id;
    status = ParsePresentationFontPayload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    definition = std::move(payload);
  }
  else if (family == CT::Content::PresentationTextFamily)
  {
    CT::Content::PresentationTextDefinition payload;
    payload.id = id;
    status = ParsePresentationTextPayload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    definition = std::move(payload);
  }
  else if (family == CT::Content::PresentationUIFamily)
  {
    CT::Content::PresentationUIDefinition payload;
    payload.id = id;
    status = ParsePresentationUIPayload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    definition = std::move(payload);
  }
  else if (family == CT::Content::PresentationAudioFamily)
  {
    CT::Content::PresentationAudioDefinition payload;
    payload.id = id;
    status = ParsePresentationAudioPayload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    definition = std::move(payload);
  }
  else if (family == CT::Content::PresentationCueFamily)
  {
    CT::Content::PresentationCueDefinition payload;
    payload.id = id;
    status = ParsePresentationCuePayload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    definition = std::move(payload);
  }
  else if (family == CT::Content::PresentationShowFamily)
  {
    CT::Content::PresentationShowDefinition payload;
    payload.id = id;
    status = ParsePresentationShowPayload(ctx, cursor, header.number, payload);
    if (!status)
      return status;
    definition = std::move(payload);
  }
  else if (family == CT::Content::BattleProfileFamily)
  {
    CT::Content::BattleProfileDefinition payload;
    status = ParseBattleProfilePayload(ctx, cursor, header.number, id, payload);
    if (!status)
      return status;
    definition = std::move(payload);
  }
  else
  {
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, header.number,
                      "unknown content family '" + std::string(family) + "'");
  }

  status = CT::Content::ValidateNewDefinition(definition, ctx.limits->contentLimits);
  if (!status)
    return Contextualize(std::move(status), ctx.source, header.number);
  package.definitions.push_back(std::move(definition));
  index = cursor;
  return Core::Status::Ok();
}

Core::Status ParseOperationBlock(const ParserContext& ctx, std::size_t& index, CT::Content::ContentPackage& package)
{
  const Line header = (*ctx.lines)[index];
  std::vector<Token> tokens;
  std::string tokenError;
  if (!TokenizeLine(header.text, tokens, tokenError))
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, header.number,
                      tokenError);
  if (tokens.size() != 3 || tokens[0].quoted || tokens[1].quoted || tokens[2].quoted || tokens[0].text != "operation")
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, header.number,
                      "expected 'operation <target-id> <replace|overlay|disable|remove>'");
  CT::Content::ContentOperation operation;
  Core::Status status = CT::Content::ContentID::Parse(tokens[1].text, operation.target, ctx.limits->contentLimits);
  if (!status)
    return Contextualize(std::move(status), ctx.source, header.number);
  const std::string& action = tokens[2].text;
  if (action != "replace" && action != "overlay" && action != "disable" && action != "remove")
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, header.number,
                      "unknown operation action '" + action + "'");
  std::size_t cursor = index + 1u;
  if (action == "disable" || action == "remove")
  {
    while (true)
    {
      if (cursor >= ctx.lines->size())
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, header.number,
                          "operation block is missing terminating 'end'");
      const Line& line = (*ctx.lines)[cursor];
      std::vector<Token> bodyTokens;
      if (!TokenizeLine(line.text, bodyTokens, tokenError))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                          tokenError);
      if (bodyTokens.size() == 1 && !bodyTokens[0].quoted && bodyTokens[0].text == "end")
      {
        ++cursor;
        break;
      }
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                        "disable/remove operation takes no body fields");
    }
    operation.action = action == "disable" ? CT::Content::CompositionAction{CT::Content::DisableOperation{}}
                                           : CT::Content::CompositionAction{CT::Content::RemoveOperation{}};
  }
  else
  {
    const bool overlay = action == "overlay";
    const std::string_view family = operation.target.Family().Value();
    if (family == CT::Content::SyntheticTraitFamily)
    {
      TraitPayload payload;
      status = ParseSyntheticTraitPayload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      if (overlay)
      {
        if (!payload.hasLabel && !payload.hasMagnitude)
          return ParseError(Core::ErrorCategory::Validation, "content.invalid_operation", ctx.source, header.number,
                            "trait overlay must change at least one field");
        CT::Content::SyntheticTraitOverlay traitOverlay;
        if (payload.hasLabel)
          traitOverlay.label = std::move(payload.label);
        if (payload.hasMagnitude)
          traitOverlay.magnitude = payload.magnitude;
        operation.action = std::move(traitOverlay);
      }
      else
      {
        status = RequirePresent(ctx, header.number, payload.hasLabel, "label");
        if (!status)
          return status;
        status = RequirePresent(ctx, header.number, payload.hasMagnitude, "magnitude");
        if (!status)
          return status;
        operation.action = CT::Content::SyntheticTraitReplacement{std::move(payload.label), payload.magnitude};
      }
    }
    else if (family == CT::Content::SyntheticOptionFamily)
    {
      OptionPayload payload;
      status = ParseSyntheticOptionPayload(ctx, cursor, header.number, overlay, payload);
      if (!status)
        return status;
      if (overlay)
      {
        if (!payload.hasLabel && !payload.hasValue && !payload.hasTrait && !payload.clearTrait)
          return ParseError(Core::ErrorCategory::Validation, "content.invalid_operation", ctx.source, header.number,
                            "option overlay must change at least one field or the trait reference");
        CT::Content::SyntheticOptionOverlay optionOverlay;
        if (payload.hasLabel)
          optionOverlay.label = std::move(payload.label);
        if (payload.hasValue)
          optionOverlay.value = payload.value;
        if (payload.hasTrait)
          optionOverlay.setTrait = payload.trait;
        optionOverlay.clearTrait = payload.clearTrait;
        operation.action = std::move(optionOverlay);
      }
      else
      {
        status = RequirePresent(ctx, header.number, payload.hasLabel, "label");
        if (!status)
          return status;
        status = RequirePresent(ctx, header.number, payload.hasValue, "value");
        if (!status)
          return status;
        CT::Content::SyntheticOptionReplacement replacement{std::move(payload.label), payload.value, std::nullopt};
        if (payload.hasTrait)
          replacement.trait = payload.trait;
        operation.action = std::move(replacement);
      }
    }
    else if (family == CT::Content::CampaignDefinitionFamily && !overlay)
    {
      CampaignDefinitionPayload payload;
      status = ParseCampaignDefinitionPayload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      status = RequirePresent(ctx, header.number, payload.hasLabel, "label");
      if (!status)
        return status;
      status = RequirePresent(ctx, header.number, payload.hasProfile, "profile");
      if (!status)
        return status;
      status = RequirePresent(ctx, header.number, payload.hasBootstrap, "bootstrap");
      if (!status)
        return status;
      operation.action = CT::Content::CampaignDefinitionReplacement{
        std::move(payload.label), std::move(payload.description), std::move(payload.profile), std::move(payload.roots),
        payload.bootstrap};
    }
    else if (family == CT::Content::CampaignBootstrapFamily && !overlay)
    {
      BootstrapPayload payload;
      status = ParseCampaignBootstrapPayload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      status = RequirePresent(ctx, header.number, payload.hasLabel, "label");
      if (!status)
        return status;
      status = RequirePresent(ctx, header.number, payload.hasStage, "stage");
      if (!status)
        return status;
      std::optional<CT::Content::ContentReference> fieldWorld;
      if (payload.hasField)
        fieldWorld = payload.field;
      std::optional<CT::Content::ContentReference> presentation;
      if (payload.hasPresentation)
        presentation = payload.presentation;
      operation.action = CT::Content::CampaignBootstrapReplacement{
        std::move(payload.label),    payload.stage,           fieldWorld, presentation,
        std::move(payload.counters), std::move(payload.flags)};
    }
    else if (family == CT::Content::CampaignCounterFamily && !overlay)
    {
      CounterPayload payload;
      status = ParseCampaignCounterPayload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      status = RequirePresent(ctx, header.number, payload.hasLabel, "label");
      if (!status)
        return status;
      status = RequirePresent(ctx, header.number, payload.hasMinimum, "minimum");
      if (!status)
        return status;
      status = RequirePresent(ctx, header.number, payload.hasMaximum, "maximum");
      if (!status)
        return status;
      status = RequirePresent(ctx, header.number, payload.hasInitial, "initial");
      if (!status)
        return status;
      operation.action = CT::Content::CampaignCounterReplacement{std::move(payload.label), payload.minimum,
                                                                 payload.maximum, payload.initial};
    }
    else if (family == CT::Content::CampaignFlagFamily && !overlay)
    {
      FlagPayload payload;
      status = ParseCampaignFlagPayload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      status = RequirePresent(ctx, header.number, payload.hasLabel, "label");
      if (!status)
        return status;
      operation.action = CT::Content::CampaignFlagReplacement{std::move(payload.label)};
    }
    else if (family == CT::Content::CampaignStageFamily)
    {
      StagePayload payload;
      status = ParseCampaignStagePayload(ctx, cursor, header.number, overlay, payload);
      if (!status)
        return status;
      if (overlay)
      {
        if (!payload.hasLabel && !payload.hasDescription && !payload.transitionsPresent)
          return ParseError(Core::ErrorCategory::Validation, "content.invalid_operation", ctx.source, header.number,
                            "stage overlay must change at least one field");
        CT::Content::CampaignStageOverlay stageOverlay;
        if (payload.hasLabel)
          stageOverlay.label = std::move(payload.label);
        if (payload.hasDescription)
          stageOverlay.description = std::move(payload.description);
        if (payload.transitionsPresent)
          stageOverlay.transitions = std::move(payload.transitions);
        operation.action = std::move(stageOverlay);
      }
      else
      {
        status = RequirePresent(ctx, header.number, payload.hasLabel, "label");
        if (!status)
          return status;
        operation.action = CT::Content::CampaignStageReplacement{
          std::move(payload.label), std::move(payload.description), std::move(payload.transitions)};
      }
    }
    else if (family == CT::Content::CampaignOutcomeFamily)
    {
      OutcomePayload payload;
      status = ParseCampaignOutcomePayload(ctx, cursor, header.number, overlay, payload);
      if (!status)
        return status;
      if (overlay)
      {
        if (!payload.hasLabel && !payload.hasDescription && !payload.hasSuccess)
          return ParseError(Core::ErrorCategory::Validation, "content.invalid_operation", ctx.source, header.number,
                            "outcome overlay must change at least one field");
        CT::Content::CampaignOutcomeOverlay outcomeOverlay;
        if (payload.hasLabel)
          outcomeOverlay.label = std::move(payload.label);
        if (payload.hasDescription)
          outcomeOverlay.description = std::move(payload.description);
        if (payload.hasSuccess)
          outcomeOverlay.success = payload.success;
        operation.action = std::move(outcomeOverlay);
      }
      else
      {
        status = RequirePresent(ctx, header.number, payload.hasLabel, "label");
        if (!status)
          return status;
        status = RequirePresent(ctx, header.number, payload.hasSuccess, "success");
        if (!status)
          return status;
        operation.action = CT::Content::CampaignOutcomeReplacement{std::move(payload.label),
                                                                   std::move(payload.description), payload.success};
      }
    }
    else if (family == CT::Content::ScriptDefinitionFamily && !overlay)
    {
      ScriptPayload payload;
      status = ParseScriptDefinitionPayload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      status = RequirePresent(ctx, header.number, payload.hasLabel, "label");
      if (!status)
        return status;
      status = RequirePresent(ctx, header.number, payload.hasSource, "source");
      if (!status)
        return status;
      status = RequirePresent(ctx, header.number, payload.hasEntry, "entry");
      if (!status)
        return status;
      status = RequirePresent(ctx, header.number, payload.hasHostAPI, "host_api");
      if (!status)
        return status;
      operation.action = CT::Content::ScriptDefinitionReplacement{
        std::move(payload.label), std::move(payload.description), std::move(payload.source), std::move(payload.entry),
        payload.hostAPI,          std::move(payload.capabilities)};
    }
    else if (family == CT::Content::EventDefinitionFamily && !overlay)
    {
      EventPayload payload;
      status = ParseEventDefinitionPayload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      status = RequirePresent(ctx, header.number, payload.hasLabel, "label");
      if (!status)
        return status;
      status = RequirePresent(ctx, header.number, payload.hasTrigger, "trigger");
      if (!status)
        return status;
      status = RequirePresent(ctx, header.number, payload.hasContext, "context");
      if (!status)
        return status;
      status = RequirePresent(ctx, header.number, payload.hasScript, "script");
      if (!status)
        return status;
      operation.action =
        CT::Content::EventDefinitionReplacement{std::move(payload.label), std::move(payload.description),
                                                std::move(payload.trigger), payload.context, payload.script};
    }
    else if (family == CT::Content::FieldWorldFamily && !overlay)
    {
      CT::Content::FieldWorldDefinition world;
      world.id = operation.target;
      status = ParseFieldWorldPayload(ctx, cursor, header.number, world);
      if (!status)
        return status;
      operation.action = CT::Content::FieldWorldReplacement{std::move(world)};
    }
    else if (family == CT::Content::PresentationVisualFamily && !overlay)
    {
      CT::Content::PresentationVisualDefinition payload;
      payload.id = operation.target;
      status = ParsePresentationVisualPayload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      operation.action = CT::Content::PresentationVisualReplacement{std::move(payload)};
    }
    else if (family == CT::Content::PresentationAnimationFamily && !overlay)
    {
      CT::Content::PresentationAnimationDefinition payload;
      payload.id = operation.target;
      status = ParsePresentationAnimationPayload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      operation.action = CT::Content::PresentationAnimationReplacement{std::move(payload)};
    }
    else if (family == CT::Content::PresentationSceneFamily && !overlay)
    {
      CT::Content::PresentationSceneDefinition payload;
      payload.id = operation.target;
      status = ParsePresentationScenePayload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      operation.action = CT::Content::PresentationSceneReplacement{std::move(payload)};
    }
    else if (family == CT::Content::PresentationFontFamily && !overlay)
    {
      CT::Content::PresentationFontDefinition payload;
      payload.id = operation.target;
      status = ParsePresentationFontPayload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      operation.action = CT::Content::PresentationFontReplacement{std::move(payload)};
    }
    else if (family == CT::Content::PresentationTextFamily && !overlay)
    {
      CT::Content::PresentationTextDefinition payload;
      payload.id = operation.target;
      status = ParsePresentationTextPayload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      operation.action = CT::Content::PresentationTextReplacement{std::move(payload)};
    }
    else if (family == CT::Content::PresentationUIFamily && !overlay)
    {
      CT::Content::PresentationUIDefinition payload;
      payload.id = operation.target;
      status = ParsePresentationUIPayload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      operation.action = CT::Content::PresentationUIReplacement{std::move(payload)};
    }
    else if (family == CT::Content::PresentationAudioFamily && !overlay)
    {
      CT::Content::PresentationAudioDefinition payload;
      payload.id = operation.target;
      status = ParsePresentationAudioPayload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      operation.action = CT::Content::PresentationAudioReplacement{std::move(payload)};
    }
    else if (family == CT::Content::PresentationCueFamily && !overlay)
    {
      CT::Content::PresentationCueDefinition payload;
      payload.id = operation.target;
      status = ParsePresentationCuePayload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      operation.action = CT::Content::PresentationCueReplacement{std::move(payload)};
    }
    else if (family == CT::Content::BattleProfileFamily && !overlay)
    {
      CT::Content::BattleProfileDefinition payload;
      status = ParseBattleProfilePayload(ctx, cursor, header.number, operation.target, payload);
      if (!status)
        return status;
      operation.action = CT::Content::BattleProfileReplacement{std::move(payload)};
    }
    else if (family == CT::Content::PresentationShowFamily && !overlay)
    {
      CT::Content::PresentationShowDefinition payload;
      payload.id = operation.target;
      status = ParsePresentationShowPayload(ctx, cursor, header.number, payload);
      if (!status)
        return status;
      operation.action = CT::Content::PresentationShowReplacement{std::move(payload)};
    }
    else
    {
      return ParseError(Core::ErrorCategory::Unsupported, "content_io.unsupported_operation", ctx.source, header.number,
                        "operation action '" + action + "' is not supported for family '" + std::string(family) + "'");
    }
  }
  status = CT::Content::ValidateOperationShape(operation, ctx.limits->contentLimits);
  if (!status)
    return Contextualize(std::move(status), ctx.source, header.number);
  package.operations.push_back(std::move(operation));
  index = cursor;
  return Core::Status::Ok();
}

bool ConditionSortLess(const CT::Content::CampaignCondition& first, const CT::Content::CampaignCondition& second)
{
  const std::string_view firstKind = CT::Content::ToString(first.kind);
  const std::string_view secondKind = CT::Content::ToString(second.kind);
  return std::tie(firstKind, first.target.target, first.value) <
         std::tie(secondKind, second.target.target, second.value);
}

void NormalizeTransition(CT::Content::CampaignTransition& transition)
{
  std::sort(transition.conditions.begin(), transition.conditions.end(), ConditionSortLess);
}

void NormalizeTransitions(std::vector<CT::Content::CampaignTransition>& transitions)
{
  for (CT::Content::CampaignTransition& transition : transitions)
    NormalizeTransition(transition);
  std::sort(transitions.begin(), transitions.end(),
            [](const CT::Content::CampaignTransition& first, const CT::Content::CampaignTransition& second)
            { return first.input < second.input; });
}

void NormalizeDefinition(CT::Content::ContentDefinition& definition)
{
  if (auto* campaign = std::get_if<CT::Content::CampaignDefinition>(&definition))
  {
    std::sort(campaign->rootPackages.begin(), campaign->rootPackages.end(),
              [](const CT::Content::PackageID& first, const CT::Content::PackageID& second)
              { return first.Value() < second.Value(); });
  }
  else if (auto* bootstrap = std::get_if<CT::Content::CampaignBootstrapDefinition>(&definition))
  {
    std::sort(bootstrap->initialCounters.begin(), bootstrap->initialCounters.end(),
              [](const CT::Content::CampaignCounterInitial& first, const CT::Content::CampaignCounterInitial& second)
              { return first.counter.target < second.counter.target; });
    std::sort(bootstrap->initialFlags.begin(), bootstrap->initialFlags.end(),
              [](const CT::Content::CampaignFlagInitial& first, const CT::Content::CampaignFlagInitial& second)
              { return first.flag.target < second.flag.target; });
  }
  else if (auto* stage = std::get_if<CT::Content::CampaignStageDefinition>(&definition))
  {
    NormalizeTransitions(stage->transitions);
  }
  else if (auto* script = std::get_if<CT::Content::ScriptDefinition>(&definition))
  {
    std::sort(script->requestedCapabilities.begin(), script->requestedCapabilities.end());
  }
  else if (auto* fieldWorld = std::get_if<CT::Content::FieldWorldDefinition>(&definition))
  {
    CT::Content::NormalizeFieldWorldDefinition(*fieldWorld);
  }
  else if (auto* visual = std::get_if<CT::Content::PresentationVisualDefinition>(&definition))
    CT::Content::NormalizePresentationDefinition(*visual);
  else if (auto* animation = std::get_if<CT::Content::PresentationAnimationDefinition>(&definition))
    CT::Content::NormalizePresentationDefinition(*animation);
  else if (auto* scene = std::get_if<CT::Content::PresentationSceneDefinition>(&definition))
    CT::Content::NormalizePresentationDefinition(*scene);
  else if (auto* font = std::get_if<CT::Content::PresentationFontDefinition>(&definition))
    CT::Content::NormalizePresentationDefinition(*font);
  else if (auto* text = std::get_if<CT::Content::PresentationTextDefinition>(&definition))
    CT::Content::NormalizePresentationDefinition(*text);
  else if (auto* ui = std::get_if<CT::Content::PresentationUIDefinition>(&definition))
    CT::Content::NormalizePresentationDefinition(*ui);
  else if (auto* audio = std::get_if<CT::Content::PresentationAudioDefinition>(&definition))
    CT::Content::NormalizePresentationDefinition(*audio);
  else if (auto* cue = std::get_if<CT::Content::PresentationCueDefinition>(&definition))
    CT::Content::NormalizePresentationDefinition(*cue);
  else if (auto* show = std::get_if<CT::Content::PresentationShowDefinition>(&definition))
    CT::Content::NormalizePresentationDefinition(*show);
  else if (auto* battle = std::get_if<CT::Content::BattleProfileDefinition>(&definition))
    CT::Content::NormalizeBattleProfile(*battle);
}

void NormalizeAction(CT::Content::CompositionAction& action)
{
  if (auto* campaign = std::get_if<CT::Content::CampaignDefinitionReplacement>(&action))
  {
    std::sort(campaign->rootPackages.begin(), campaign->rootPackages.end(),
              [](const CT::Content::PackageID& first, const CT::Content::PackageID& second)
              { return first.Value() < second.Value(); });
  }
  else if (auto* bootstrap = std::get_if<CT::Content::CampaignBootstrapReplacement>(&action))
  {
    std::sort(bootstrap->initialCounters.begin(), bootstrap->initialCounters.end(),
              [](const CT::Content::CampaignCounterInitial& first, const CT::Content::CampaignCounterInitial& second)
              { return first.counter.target < second.counter.target; });
    std::sort(bootstrap->initialFlags.begin(), bootstrap->initialFlags.end(),
              [](const CT::Content::CampaignFlagInitial& first, const CT::Content::CampaignFlagInitial& second)
              { return first.flag.target < second.flag.target; });
  }
  else if (auto* script = std::get_if<CT::Content::ScriptDefinitionReplacement>(&action))
  {
    std::sort(script->requestedCapabilities.begin(), script->requestedCapabilities.end());
  }
  else if (auto* stage = std::get_if<CT::Content::CampaignStageReplacement>(&action))
  {
    NormalizeTransitions(stage->transitions);
  }
  else if (auto* stageOverlay = std::get_if<CT::Content::CampaignStageOverlay>(&action))
  {
    if (stageOverlay->transitions.has_value())
      NormalizeTransitions(*stageOverlay->transitions);
  }
  else if (auto* fieldWorld = std::get_if<CT::Content::FieldWorldReplacement>(&action))
  {
    CT::Content::NormalizeFieldWorldDefinition(fieldWorld->world);
  }
  else if (auto* visual = std::get_if<CT::Content::PresentationVisualReplacement>(&action))
    CT::Content::NormalizePresentationDefinition(visual->visual);
  else if (auto* animation = std::get_if<CT::Content::PresentationAnimationReplacement>(&action))
    CT::Content::NormalizePresentationDefinition(animation->animation);
  else if (auto* scene = std::get_if<CT::Content::PresentationSceneReplacement>(&action))
    CT::Content::NormalizePresentationDefinition(scene->scene);
  else if (auto* font = std::get_if<CT::Content::PresentationFontReplacement>(&action))
    CT::Content::NormalizePresentationDefinition(font->font);
  else if (auto* text = std::get_if<CT::Content::PresentationTextReplacement>(&action))
    CT::Content::NormalizePresentationDefinition(text->text);
  else if (auto* ui = std::get_if<CT::Content::PresentationUIReplacement>(&action))
    CT::Content::NormalizePresentationDefinition(ui->ui);
  else if (auto* audio = std::get_if<CT::Content::PresentationAudioReplacement>(&action))
    CT::Content::NormalizePresentationDefinition(audio->audio);
  else if (auto* cue = std::get_if<CT::Content::PresentationCueReplacement>(&action))
    CT::Content::NormalizePresentationDefinition(cue->cue);
  else if (auto* show = std::get_if<CT::Content::PresentationShowReplacement>(&action))
    CT::Content::NormalizePresentationDefinition(show->show);
  else if (auto* battle = std::get_if<CT::Content::BattleProfileReplacement>(&action))
    CT::Content::NormalizeBattleProfile(battle->profile);
}

void NormalizePackage(CT::Content::ContentPackage& package)
{
  std::sort(package.ownedNamespaces.begin(), package.ownedNamespaces.end());
  for (CT::Content::PersistenceSchemaDefinition& schema : package.persistenceSchemas)
    std::sort(schema.fields.begin(), schema.fields.end(),
              [](const CT::Content::PersistenceFieldDefinition& first,
                 const CT::Content::PersistenceFieldDefinition& second) { return first.name < second.name; });
  std::sort(
    package.persistenceSchemas.begin(), package.persistenceSchemas.end(),
    [](const CT::Content::PersistenceSchemaDefinition& first, const CT::Content::PersistenceSchemaDefinition& second)
    { return std::tie(first.nameSpace, first.version) < std::tie(second.nameSpace, second.version); });
  std::sort(package.persistenceMigrations.begin(), package.persistenceMigrations.end(),
            [](const CT::Content::PersistenceMigrationDefinition& first,
               const CT::Content::PersistenceMigrationDefinition& second)
            {
              return std::tie(first.sourceNamespace, first.sourceVersion, first.targetNamespace, first.targetVersion) <
                     std::tie(second.sourceNamespace, second.sourceVersion, second.targetNamespace,
                              second.targetVersion);
            });
  std::sort(package.persistenceReplacements.begin(), package.persistenceReplacements.end(),
            [](const CT::Content::PersistenceReplacementDefinition& first,
               const CT::Content::PersistenceReplacementDefinition& second)
            { return first.replacedPackage < second.replacedPackage; });
  std::sort(package.dependencies.begin(), package.dependencies.end(),
            [](const CT::Content::PackageDependency& first, const CT::Content::PackageDependency& second)
            { return first.id < second.id; });
  for (CT::Content::ContentDefinition& definition : package.definitions)
    NormalizeDefinition(definition);
  std::sort(package.definitions.begin(), package.definitions.end(),
            [](const CT::Content::ContentDefinition& first, const CT::Content::ContentDefinition& second)
            { return CT::Content::DefinitionID(first) < CT::Content::DefinitionID(second); });
  for (CT::Content::ContentOperation& operation : package.operations)
    NormalizeAction(operation.action);
  std::sort(package.operations.begin(), package.operations.end(),
            [](const CT::Content::ContentOperation& first, const CT::Content::ContentOperation& second)
            { return first.target < second.target; });
}

void AppendQuoted(std::string& out, std::string_view text)
{
  out.push_back('"');
  for (const char character : text)
  {
    if (character == '\\' || character == '"')
      out.push_back('\\');
    if (character == '\n')
    {
      out += "\\n";
      continue;
    }
    out.push_back(character);
  }
  out.push_back('"');
}

void AppendLine(std::string& out, std::string_view text)
{
  out += text;
  out.push_back('\n');
}

void AppendTransitionsBlock(std::vector<CT::Content::CampaignTransition> transitions, std::string& out)
{
  NormalizeTransitions(transitions);
  for (const CT::Content::CampaignTransition& transition : transitions)
  {
    out += "  transition ";
    out += transition.input;
    out.push_back('\n');
    const std::vector<CT::Content::CampaignCondition> conditions = transition.conditions;
    for (const CT::Content::CampaignCondition& condition : conditions)
    {
      out += "    condition ";
      out += CT::Content::ToString(condition.kind);
      out.push_back(' ');
      out += condition.target.target.Canonical();
      out.push_back(' ');
      out += std::to_string(condition.value);
      out.push_back('\n');
    }
    for (const CT::Content::CampaignEffect& effect : transition.effects)
    {
      out += "    effect ";
      out += CT::Content::ToString(effect.kind);
      out.push_back(' ');
      out += effect.target.target.Canonical();
      out.push_back(' ');
      out += std::to_string(effect.value);
      out.push_back('\n');
    }
    out += "    target ";
    out += transition.target.target.Canonical();
    out.push_back('\n');
    AppendLine(out, "  end");
  }
}

void AppendCounterInitialBlock(const std::vector<CT::Content::CampaignCounterInitial>& counters, std::string& out)
{
  std::vector<CT::Content::CampaignCounterInitial> sorted = counters;
  std::sort(sorted.begin(), sorted.end(),
            [](const CT::Content::CampaignCounterInitial& first, const CT::Content::CampaignCounterInitial& second)
            { return first.counter.target < second.counter.target; });
  for (const CT::Content::CampaignCounterInitial& entry : sorted)
  {
    out += "  initial_counter ";
    out += entry.counter.target.Canonical();
    out.push_back(' ');
    out += std::to_string(entry.value);
    out.push_back('\n');
  }
}

void AppendFlagInitialBlock(const std::vector<CT::Content::CampaignFlagInitial>& flags, std::string& out)
{
  std::vector<CT::Content::CampaignFlagInitial> sorted = flags;
  std::sort(sorted.begin(), sorted.end(),
            [](const CT::Content::CampaignFlagInitial& first, const CT::Content::CampaignFlagInitial& second)
            { return first.flag.target < second.flag.target; });
  for (const CT::Content::CampaignFlagInitial& entry : sorted)
  {
    out += "  initial_flag ";
    out += entry.flag.target.Canonical();
    out.push_back(' ');
    out += entry.value ? "true" : "false";
    out.push_back('\n');
  }
}

void AppendStageFields(const std::string& label, const std::string& description,
                       const std::vector<CT::Content::CampaignTransition>& transitions, bool overlay,
                       bool transitionsPresent, std::string& out)
{
  if (overlay || !label.empty())
  {
    out += "  label ";
    AppendQuoted(out, label);
    out.push_back('\n');
  }
  if (overlay || !description.empty())
  {
    out += "  description ";
    AppendQuoted(out, description);
    out.push_back('\n');
  }
  if (overlay)
  {
    if (transitionsPresent)
    {
      if (transitions.empty())
        AppendLine(out, "  transitions none");
      else
        AppendTransitionsBlock(transitions, out);
    }
  }
  else
  {
    AppendTransitionsBlock(transitions, out);
  }
}

void EmitFieldWorldPayload(const CT::Content::FieldWorldDefinition& source, std::string& out, std::string_view indent)
{
  CT::Content::FieldWorldDefinition world = source;
  CT::Content::NormalizeFieldWorldDefinition(world);
  const std::string inner(indent);
  const std::string nested = inner + "  ";
  out += inner + "label ";
  AppendQuoted(out, world.label);
  out.push_back('\n');
  out += inner + "description ";
  AppendQuoted(out, world.description);
  out.push_back('\n');
  out += inner + "start " + world.startPlace + " " + std::to_string(world.startX) + " " + std::to_string(world.startY) +
         "\n";
  out += inner + "leader " + world.leader + "\n";
  for (const CT::Content::FieldMapDefinition& map : world.maps)
  {
    out += inner + "map " + map.name + "\n";
    out += nested + "label ";
    AppendQuoted(out, map.label);
    out.push_back('\n');
    out += nested + "width " + std::to_string(map.width) + "\n";
    out += nested + "height " + std::to_string(map.height) + "\n";
    for (const std::string& row : map.rows)
    {
      out += nested + "row ";
      AppendQuoted(out, row);
      out.push_back('\n');
    }
    out += inner + "end\n";
  }
  for (const CT::Content::FieldPlaceDefinition& place : world.places)
  {
    out += inner + "place " + place.name + "\n";
    out += nested + "label ";
    AppendQuoted(out, place.label);
    out.push_back('\n');
    out += nested + "map " + place.map + "\n";
    for (const CT::Content::FieldConnection& connection : place.connections)
    {
      out += nested + "connect " + std::to_string(connection.fromX) + " " + std::to_string(connection.fromY) + " to " +
             connection.targetPlace + " at " + std::to_string(connection.toX) + " " + std::to_string(connection.toY) +
             "\n";
    }
    out += inner + "end\n";
  }
  for (const CT::Content::FieldActorDefinition& actor : world.actors)
  {
    out += inner + "actor " + actor.name + "\n";
    out += nested + "label ";
    AppendQuoted(out, actor.label);
    out.push_back('\n');
    out += nested + "role " + CT::Content::ToString(actor.role) + "\n";
    out += nested + "persistent " + (actor.persistent ? "true" : "false") + "\n";
    out += nested + "place " + (actor.place.empty() ? "none" : actor.place) + "\n";
    if (actor.hasPosition)
      out += nested + "position " + std::to_string(actor.x) + " " + std::to_string(actor.y) + "\n";
    else
      out += nested + "position none\n";
    out += nested + "facing " + CT::Content::ToString(actor.facing) + "\n";
    out += nested + "interact " +
           (actor.interaction.has_value() ? actor.interaction->target.Canonical() : std::string("none")) + "\n";
    out += inner + "end\n";
  }
  for (const CT::Content::FieldObjectDefinition& object : world.objects)
  {
    out += inner + "object " + object.name + "\n";
    out += nested + "label ";
    AppendQuoted(out, object.label);
    out.push_back('\n');
    out += nested + "place " + object.place + "\n";
    out += nested + "position " + std::to_string(object.x) + " " + std::to_string(object.y) + "\n";
    out += nested + "blocking " + (object.blocking ? "true" : "false") + "\n";
    out += nested + "persistent " + (object.persistent ? "true" : "false") + "\n";
    out += nested + "interact " +
           (object.interaction.has_value() ? object.interaction->target.Canonical() : std::string("none")) + "\n";
    out += inner + "end\n";
  }
}

#include "battle_serialize.hpp"
#include "presentation_serialize.hpp"

Core::Status EmitDefinitionPayload(const CT::Content::ContentDefinition& definition, std::string& out)
{
  if (const auto* trait = std::get_if<CT::Content::SyntheticTraitDefinition>(&definition))
  {
    out += "  label ";
    AppendQuoted(out, trait->label);
    out.push_back('\n');
    out += "  magnitude " + std::to_string(trait->magnitude) + "\n";
  }
  else if (const auto* option = std::get_if<CT::Content::SyntheticOptionDefinition>(&definition))
  {
    out += "  label ";
    AppendQuoted(out, option->label);
    out.push_back('\n');
    out += "  value " + std::to_string(option->value) + "\n";
    out += option->trait.has_value() ? "  trait " + option->trait->target.Canonical() + "\n" : "  trait none\n";
  }
  else if (const auto* campaign = std::get_if<CT::Content::CampaignDefinition>(&definition))
  {
    out += "  label ";
    AppendQuoted(out, campaign->label);
    out.push_back('\n');
    out += "  description ";
    AppendQuoted(out, campaign->description);
    out.push_back('\n');
    out += "  profile ";
    AppendQuoted(out, campaign->profileName);
    out.push_back('\n');
    std::vector<CT::Content::PackageID> roots = campaign->rootPackages;
    std::sort(roots.begin(), roots.end(), [](const CT::Content::PackageID& first, const CT::Content::PackageID& second)
              { return first.Value() < second.Value(); });
    for (const CT::Content::PackageID& root : roots)
      out += "  root " + root.Value() + "\n";
    out += "  bootstrap " + campaign->bootstrap.target.Canonical() + "\n";
  }
  else if (const auto* bootstrap = std::get_if<CT::Content::CampaignBootstrapDefinition>(&definition))
  {
    out += "  label ";
    AppendQuoted(out, bootstrap->label);
    out.push_back('\n');
    out += "  stage " + bootstrap->initialStage.target.Canonical() + "\n";
    if (bootstrap->fieldWorld.has_value())
      out += "  field " + bootstrap->fieldWorld->target.Canonical() + "\n";
    if (bootstrap->presentation.has_value())
      out += "  presentation " + bootstrap->presentation->target.Canonical() + "\n";
    AppendCounterInitialBlock(bootstrap->initialCounters, out);
    AppendFlagInitialBlock(bootstrap->initialFlags, out);
  }
  else if (const auto* counter = std::get_if<CT::Content::CampaignCounterDefinition>(&definition))
  {
    out += "  label ";
    AppendQuoted(out, counter->label);
    out.push_back('\n');
    out += "  minimum " + std::to_string(counter->minimum) + "\n";
    out += "  maximum " + std::to_string(counter->maximum) + "\n";
    out += "  initial " + std::to_string(counter->initialValue) + "\n";
  }
  else if (const auto* flag = std::get_if<CT::Content::CampaignFlagDefinition>(&definition))
  {
    out += "  label ";
    AppendQuoted(out, flag->label);
    out.push_back('\n');
  }
  else if (const auto* stage = std::get_if<CT::Content::CampaignStageDefinition>(&definition))
  {
    AppendStageFields(stage->label, stage->description, stage->transitions, false, true, out);
  }
  else if (const auto* outcome = std::get_if<CT::Content::CampaignOutcomeDefinition>(&definition))
  {
    out += "  label ";
    AppendQuoted(out, outcome->label);
    out.push_back('\n');
    out += "  description ";
    AppendQuoted(out, outcome->description);
    out.push_back('\n');
    out += outcome->success ? "  success true\n" : "  success false\n";
  }
  else if (const auto* script = std::get_if<CT::Content::ScriptDefinition>(&definition))
  {
    out += "  label ";
    AppendQuoted(out, script->label);
    out.push_back('\n');
    out += "  description ";
    AppendQuoted(out, script->description);
    out.push_back('\n');
    out += "  source ";
    AppendQuoted(out, script->source);
    out.push_back('\n');
    out += "  entry ";
    AppendQuoted(out, script->entry);
    out.push_back('\n');
    out += "  host_api " + std::to_string(script->hostAPIVersion) + "\n";
    std::vector<std::string> capabilities = script->requestedCapabilities;
    std::sort(capabilities.begin(), capabilities.end());
    for (const std::string& capability : capabilities)
      out += "  capability " + capability + "\n";
  }
  else if (const auto* fieldWorld = std::get_if<CT::Content::FieldWorldDefinition>(&definition))
  {
    EmitFieldWorldPayload(*fieldWorld, out, "  ");
  }
  else if (const auto* visual = std::get_if<CT::Content::PresentationVisualDefinition>(&definition))
    return EmitPresentationDefinitionPayload(*visual, out);
  else if (const auto* animation = std::get_if<CT::Content::PresentationAnimationDefinition>(&definition))
    return EmitPresentationDefinitionPayload(*animation, out);
  else if (const auto* scene = std::get_if<CT::Content::PresentationSceneDefinition>(&definition))
    return EmitPresentationDefinitionPayload(*scene, out);
  else if (const auto* font = std::get_if<CT::Content::PresentationFontDefinition>(&definition))
    return EmitPresentationDefinitionPayload(*font, out);
  else if (const auto* text = std::get_if<CT::Content::PresentationTextDefinition>(&definition))
    return EmitPresentationDefinitionPayload(*text, out);
  else if (const auto* ui = std::get_if<CT::Content::PresentationUIDefinition>(&definition))
    return EmitPresentationDefinitionPayload(*ui, out);
  else if (const auto* audio = std::get_if<CT::Content::PresentationAudioDefinition>(&definition))
    return EmitPresentationDefinitionPayload(*audio, out);
  else if (const auto* cue = std::get_if<CT::Content::PresentationCueDefinition>(&definition))
    return EmitPresentationDefinitionPayload(*cue, out);
  else if (const auto* show = std::get_if<CT::Content::PresentationShowDefinition>(&definition))
    return EmitPresentationDefinitionPayload(*show, out);
  else if (const auto* battle = std::get_if<CT::Content::BattleProfileDefinition>(&definition))
    return EmitBattleProfilePayload(*battle, out);
  else
  {
    const auto& event = std::get<CT::Content::EventDefinition>(definition);
    out += "  label ";
    AppendQuoted(out, event.label);
    out.push_back('\n');
    out += "  description ";
    AppendQuoted(out, event.description);
    out.push_back('\n');
    out += "  trigger " + event.trigger + "\n";
    out += "  context " + std::string(CT::Content::ToString(event.context)) + "\n";
    out += "  script " + event.script.target.Canonical() + "\n";
  }
  return Core::Status::Ok();
}

Core::Status EmitOperationPayload(const CT::Content::ContentOperation& operation, std::string& out)
{
  if (std::holds_alternative<CT::Content::DisableOperation>(operation.action) ||
      std::holds_alternative<CT::Content::RemoveOperation>(operation.action))
    return Core::Status::Ok();
  if (const auto* traitReplacement = std::get_if<CT::Content::SyntheticTraitReplacement>(&operation.action))
  {
    out += "  label ";
    AppendQuoted(out, traitReplacement->label);
    out.push_back('\n');
    out += "  magnitude " + std::to_string(traitReplacement->magnitude) + "\n";
  }
  else if (const auto* traitOverlay = std::get_if<CT::Content::SyntheticTraitOverlay>(&operation.action))
  {
    if (traitOverlay->label.has_value())
    {
      out += "  label ";
      AppendQuoted(out, *traitOverlay->label);
      out.push_back('\n');
    }
    if (traitOverlay->magnitude.has_value())
      out += "  magnitude " + std::to_string(*traitOverlay->magnitude) + "\n";
  }
  else if (const auto* optionReplacement = std::get_if<CT::Content::SyntheticOptionReplacement>(&operation.action))
  {
    out += "  label ";
    AppendQuoted(out, optionReplacement->label);
    out.push_back('\n');
    out += "  value " + std::to_string(optionReplacement->value) + "\n";
    out += optionReplacement->trait.has_value() ? "  trait " + optionReplacement->trait->target.Canonical() + "\n"
                                                : "  trait none\n";
  }
  else if (const auto* optionOverlay = std::get_if<CT::Content::SyntheticOptionOverlay>(&operation.action))
  {
    if (optionOverlay->label.has_value())
    {
      out += "  label ";
      AppendQuoted(out, *optionOverlay->label);
      out.push_back('\n');
    }
    if (optionOverlay->value.has_value())
      out += "  value " + std::to_string(*optionOverlay->value) + "\n";
    if (optionOverlay->setTrait.has_value())
      out += "  set_trait " + optionOverlay->setTrait->target.Canonical() + "\n";
    if (optionOverlay->clearTrait)
      AppendLine(out, "  clear_trait");
  }
  else if (const auto* definitionReplacement =
             std::get_if<CT::Content::CampaignDefinitionReplacement>(&operation.action))
  {
    out += "  label ";
    AppendQuoted(out, definitionReplacement->label);
    out.push_back('\n');
    out += "  description ";
    AppendQuoted(out, definitionReplacement->description);
    out.push_back('\n');
    out += "  profile ";
    AppendQuoted(out, definitionReplacement->profileName);
    out.push_back('\n');
    std::vector<CT::Content::PackageID> roots = definitionReplacement->rootPackages;
    std::sort(roots.begin(), roots.end(), [](const CT::Content::PackageID& first, const CT::Content::PackageID& second)
              { return first.Value() < second.Value(); });
    for (const CT::Content::PackageID& root : roots)
      out += "  root " + root.Value() + "\n";
    out += "  bootstrap " + definitionReplacement->bootstrap.target.Canonical() + "\n";
  }
  else if (const auto* bootstrapReplacement = std::get_if<CT::Content::CampaignBootstrapReplacement>(&operation.action))
  {
    out += "  label ";
    AppendQuoted(out, bootstrapReplacement->label);
    out.push_back('\n');
    out += "  stage " + bootstrapReplacement->initialStage.target.Canonical() + "\n";
    if (bootstrapReplacement->fieldWorld.has_value())
      out += "  field " + bootstrapReplacement->fieldWorld->target.Canonical() + "\n";
    if (bootstrapReplacement->presentation.has_value())
      out += "  presentation " + bootstrapReplacement->presentation->target.Canonical() + "\n";
    AppendCounterInitialBlock(bootstrapReplacement->initialCounters, out);
    AppendFlagInitialBlock(bootstrapReplacement->initialFlags, out);
  }
  else if (const auto* counterReplacement = std::get_if<CT::Content::CampaignCounterReplacement>(&operation.action))
  {
    out += "  label ";
    AppendQuoted(out, counterReplacement->label);
    out.push_back('\n');
    out += "  minimum " + std::to_string(counterReplacement->minimum) + "\n";
    out += "  maximum " + std::to_string(counterReplacement->maximum) + "\n";
    out += "  initial " + std::to_string(counterReplacement->initialValue) + "\n";
  }
  else if (const auto* flagReplacement = std::get_if<CT::Content::CampaignFlagReplacement>(&operation.action))
  {
    out += "  label ";
    AppendQuoted(out, flagReplacement->label);
    out.push_back('\n');
  }
  else if (const auto* stageReplacement = std::get_if<CT::Content::CampaignStageReplacement>(&operation.action))
  {
    AppendStageFields(stageReplacement->label, stageReplacement->description, stageReplacement->transitions, false,
                      true, out);
  }
  else if (const auto* stageOverlayAction = std::get_if<CT::Content::CampaignStageOverlay>(&operation.action))
  {
    bool hasLabel = stageOverlayAction->label.has_value();
    bool hasDescription = stageOverlayAction->description.has_value();
    if (hasLabel)
    {
      out += "  label ";
      AppendQuoted(out, *stageOverlayAction->label);
      out.push_back('\n');
    }
    if (hasDescription)
    {
      out += "  description ";
      AppendQuoted(out, *stageOverlayAction->description);
      out.push_back('\n');
    }
    if (stageOverlayAction->transitions.has_value())
    {
      if (stageOverlayAction->transitions->empty())
        AppendLine(out, "  transitions none");
      else
        AppendTransitionsBlock(*stageOverlayAction->transitions, out);
    }
  }
  else if (const auto* outcomeReplacement = std::get_if<CT::Content::CampaignOutcomeReplacement>(&operation.action))
  {
    out += "  label ";
    AppendQuoted(out, outcomeReplacement->label);
    out.push_back('\n');
    out += "  description ";
    AppendQuoted(out, outcomeReplacement->description);
    out.push_back('\n');
    out += outcomeReplacement->success ? "  success true\n" : "  success false\n";
  }
  else if (const auto* scriptReplacement = std::get_if<CT::Content::ScriptDefinitionReplacement>(&operation.action))
  {
    out += "  label ";
    AppendQuoted(out, scriptReplacement->label);
    out.push_back('\n');
    out += "  description ";
    AppendQuoted(out, scriptReplacement->description);
    out.push_back('\n');
    out += "  source ";
    AppendQuoted(out, scriptReplacement->source);
    out.push_back('\n');
    out += "  entry ";
    AppendQuoted(out, scriptReplacement->entry);
    out.push_back('\n');
    out += "  host_api " + std::to_string(scriptReplacement->hostAPIVersion) + "\n";
    std::vector<std::string> capabilities = scriptReplacement->requestedCapabilities;
    std::sort(capabilities.begin(), capabilities.end());
    for (const std::string& capability : capabilities)
      out += "  capability " + capability + "\n";
  }
  else if (const auto* eventReplacement = std::get_if<CT::Content::EventDefinitionReplacement>(&operation.action))
  {
    out += "  label ";
    AppendQuoted(out, eventReplacement->label);
    out.push_back('\n');
    out += "  description ";
    AppendQuoted(out, eventReplacement->description);
    out.push_back('\n');
    out += "  trigger " + eventReplacement->trigger + "\n";
    out += "  context " + std::string(CT::Content::ToString(eventReplacement->context)) + "\n";
    out += "  script " + eventReplacement->script.target.Canonical() + "\n";
  }
  else if (const auto* fieldReplacement = std::get_if<CT::Content::FieldWorldReplacement>(&operation.action))
  {
    EmitFieldWorldPayload(fieldReplacement->world, out, "  ");
  }
  else if (const auto* visual = std::get_if<CT::Content::PresentationVisualReplacement>(&operation.action))
    return EmitPresentationDefinitionPayload(visual->visual, out);
  else if (const auto* animation = std::get_if<CT::Content::PresentationAnimationReplacement>(&operation.action))
    return EmitPresentationDefinitionPayload(animation->animation, out);
  else if (const auto* scene = std::get_if<CT::Content::PresentationSceneReplacement>(&operation.action))
    return EmitPresentationDefinitionPayload(scene->scene, out);
  else if (const auto* font = std::get_if<CT::Content::PresentationFontReplacement>(&operation.action))
    return EmitPresentationDefinitionPayload(font->font, out);
  else if (const auto* text = std::get_if<CT::Content::PresentationTextReplacement>(&operation.action))
    return EmitPresentationDefinitionPayload(text->text, out);
  else if (const auto* ui = std::get_if<CT::Content::PresentationUIReplacement>(&operation.action))
    return EmitPresentationDefinitionPayload(ui->ui, out);
  else if (const auto* audio = std::get_if<CT::Content::PresentationAudioReplacement>(&operation.action))
    return EmitPresentationDefinitionPayload(audio->audio, out);
  else if (const auto* cue = std::get_if<CT::Content::PresentationCueReplacement>(&operation.action))
    return EmitPresentationDefinitionPayload(cue->cue, out);
  else if (const auto* show = std::get_if<CT::Content::PresentationShowReplacement>(&operation.action))
    return EmitPresentationDefinitionPayload(show->show, out);
  else if (const auto* battle = std::get_if<CT::Content::BattleProfileReplacement>(&operation.action))
    return EmitBattleProfilePayload(battle->profile, out);
  else
  {
    const auto& outcomeOverlayAction = std::get<CT::Content::CampaignOutcomeOverlay>(operation.action);
    if (outcomeOverlayAction.label.has_value())
    {
      out += "  label ";
      AppendQuoted(out, *outcomeOverlayAction.label);
      out.push_back('\n');
    }
    if (outcomeOverlayAction.description.has_value())
    {
      out += "  description ";
      AppendQuoted(out, *outcomeOverlayAction.description);
      out.push_back('\n');
    }
    if (outcomeOverlayAction.success.has_value())
      out += *outcomeOverlayAction.success ? "  success true\n" : "  success false\n";
  }
  return Core::Status::Ok();
}

bool ValidPathComponent(std::string_view component)
{
  if (component.empty() || component == "." || component == "..")
    return false;
  for (const char character : component)
  {
    const unsigned char value = static_cast<unsigned char>(character);
    if (Core::IsAsciiControl(value) || character == '/' || character == '\\' || character == ':')
      return false;
  }
  return true;
}

struct CollectedFile final
{
  std::filesystem::path path{};
  std::string relative{};
};

Core::Status CollectFiles(const std::filesystem::path& root, const AuthoredContentLimits& limits,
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
      return Core::Status::Error(Core::ErrorCategory::Validation, "content_io.io_error",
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
      if (!ValidPathComponent(name))
      {
        return Core::Status::Error(Core::ErrorCategory::Validation, "content_io.unsafe_path",
                                   "Campaign content entry has an unsafe path component");
      }
      const std::string relative = current.relative.empty() ? name : current.relative + "/" + name;
      if (relative.size() > 512u)
      {
        return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "content_io.limit_exceeded",
                                   "Campaign content relative path exceeds 512 bytes");
      }
      std::error_code statusEc;
      const std::filesystem::file_status status = entry.symlink_status(statusEc);
      if (statusEc)
      {
        return Core::Status::Error(Core::ErrorCategory::Validation, "content_io.io_error",
                                   "Cannot inspect campaign content entry '" + relative + "': " + statusEc.message());
      }
      if (std::filesystem::is_symlink(status))
      {
        return Core::Status::Error(Core::ErrorCategory::Validation, "content_io.symlink_rejected",
                                   "Campaign content symlink is not allowed: '" + relative + "'");
      }
      if (std::filesystem::is_directory(status))
      {
        if (current.depth + 1u > limits.maxDirectoryDepth)
        {
          return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "content_io.limit_exceeded",
                                     "Campaign content directory depth exceeds " +
                                       std::to_string(limits.maxDirectoryDepth));
        }
        pending.push_back(PendingDirectory{entry.path(), relative, current.depth + 1u});
      }
      else if (std::filesystem::is_regular_file(status))
      {
        if (entry.path().extension() != ".ctpkg")
          continue;
        if (files.size() >= limits.maxFiles)
        {
          return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "content_io.limit_exceeded",
                                     "Campaign content file count exceeds " + std::to_string(limits.maxFiles));
        }
        if (!std::filesystem::path(relative).is_relative())
        {
          return Core::Status::Error(Core::ErrorCategory::Validation, "content_io.unsafe_path",
                                     "Campaign content path escapes the selected root");
        }
        files.push_back(CollectedFile{entry.path(), relative});
      }
      else
      {
        return Core::Status::Error(Core::ErrorCategory::Validation, "content_io.unsafe_path",
                                   "Campaign content entry is not a regular file or directory: '" + relative + "'");
      }
    }
  }
  std::sort(files.begin(), files.end(),
            [](const CollectedFile& first, const CollectedFile& second) { return first.relative < second.relative; });
  return Core::Status::Ok();
}

Core::Status ValidateSourceText(std::string_view text, std::string_view source)
{
  std::size_t index = 0;
  while (index < text.size())
  {
    const unsigned char value = static_cast<unsigned char>(text[index]);
    if (value < 0x80u)
    {
      if (Core::IsAsciiControl(value) && value != '\n' && value != '\r' && value != '\t')
      {
        return Core::Status::Error(Core::ErrorCategory::MalformedInput, "content_io.invalid_source",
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
      return Core::Status::Error(Core::ErrorCategory::MalformedInput, "content_io.invalid_source",
                                 std::string(source) + ": source contains malformed UTF-8");
    }
    if (index + continuation >= text.size())
    {
      return Core::Status::Error(Core::ErrorCategory::MalformedInput, "content_io.invalid_source",
                                 std::string(source) + ": source contains truncated UTF-8");
    }
    for (std::size_t offset = 1; offset <= continuation; ++offset)
    {
      const unsigned char next = static_cast<unsigned char>(text[index + offset]);
      if ((next & 0xC0u) != 0x80u)
      {
        return Core::Status::Error(Core::ErrorCategory::MalformedInput, "content_io.invalid_source",
                                   std::string(source) + ": source contains malformed UTF-8");
      }
      codepoint = (codepoint << 6u) | (next & 0x3Fu);
    }
    if ((continuation == 2 && codepoint < 0x800u) || (continuation == 3 && codepoint < 0x10000u) ||
        (codepoint >= 0xD800u && codepoint <= 0xDFFFu) || codepoint > 0x10FFFFu)
    {
      return Core::Status::Error(Core::ErrorCategory::MalformedInput, "content_io.invalid_source",
                                 std::string(source) + ": source contains invalid UTF-8");
    }
    index += continuation + 1u;
  }
  return Core::Status::Ok();
}

Core::Status LoadSourceFile(const std::filesystem::path& root, const std::string& relative,
                            const AuthoredContentLimits& limits, std::string& out)
{
  Core::Status status = CT::Content::ValidateScriptSourcePath(relative, limits.contentLimits);
  if (!status)
    return status;
  std::error_code ec;
  const std::filesystem::path canonicalRoot = std::filesystem::weakly_canonical(root, ec);
  if (ec)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content_io.io_error",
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
    const std::filesystem::file_status componentStatus = std::filesystem::symlink_status(current, ec);
    if (ec == std::errc::no_such_file_or_directory || ec == std::errc::not_a_directory)
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content_io.missing_source",
                                 "Declared script source '" + relative + "' is missing");
    }
    if (ec || !std::filesystem::exists(componentStatus))
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content_io.missing_source",
                                 "Declared script source '" + relative + "' is missing or unreadable");
    }
    if (std::filesystem::is_symlink(componentStatus))
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content_io.symlink_rejected",
                                 "Script source path must not contain symbolic links: '" + relative + "'");
    }
    if (slash == std::string::npos)
      break;
    if (!std::filesystem::is_directory(componentStatus))
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content_io.missing_source",
                                 "Declared script source '" + relative + "' is missing");
    }
    start = slash + 1u;
  }
  const std::filesystem::file_status fileStatus = std::filesystem::symlink_status(current, ec);
  if (ec || std::filesystem::is_symlink(fileStatus) || !std::filesystem::is_regular_file(fileStatus))
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content_io.invalid_source",
                               "Declared script source '" + relative + "' is not a regular file");
  }
  const std::filesystem::path canonicalFile = std::filesystem::weakly_canonical(current, ec);
  if (ec)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content_io.io_error",
                               "Cannot resolve declared script source '" + relative + "': " + ec.message());
  }
  const std::filesystem::path contained = std::filesystem::relative(canonicalFile, canonicalRoot, ec);
  if (ec || contained.empty() || contained.is_absolute() || *contained.begin() == "..")
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content_io.unsafe_path",
                               "Declared script source '" + relative + "' escapes the campaign content root");
  }
  const std::uintmax_t size = std::filesystem::file_size(current, ec);
  if (ec)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content_io.io_error",
                               "Cannot read size of script source '" + relative + "': " + ec.message());
  }
  if (size > limits.maxSourceBytes)
  {
    return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "content_io.limit_exceeded",
                               relative + ": script source exceeds " + std::to_string(limits.maxSourceBytes) +
                                 " byte limit");
  }
  std::ifstream stream(current, std::ios::binary);
  if (!stream)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content_io.io_error",
                               "Cannot open script source '" + relative + "'");
  }
  std::string content;
  content.resize(limits.maxSourceBytes + 1u);
  stream.read(content.data(), static_cast<std::streamsize>(content.size()));
  const std::streamsize got = stream.gcount();
  if (stream.bad() || (!stream.eof() && got <= 0))
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content_io.io_error",
                               "Cannot read script source '" + relative + "'");
  }
  content.resize(static_cast<std::size_t>(got));
  if (content.size() > limits.maxSourceBytes)
  {
    return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "content_io.limit_exceeded",
                               relative + ": script source exceeds " + std::to_string(limits.maxSourceBytes) +
                                 " byte limit");
  }
  status = ValidateSourceText(content, relative);
  if (!status)
    return status;
  out = std::move(content);
  return Core::Status::Ok();
}

} // namespace

Core::Status ParsePackageText(std::string_view text, std::string_view sourceID, CT::Content::ContentPackage& out,
                              const AuthoredContentLimits& limits)
{
  std::vector<Line> lines;
  Core::Status status = SplitLines(text, sourceID, limits, lines);
  if (!status)
    return status;
  if (lines.empty())
  {
    return Core::Status::Error(Core::ErrorCategory::MalformedInput, "content_io.invalid_format",
                               std::string(sourceID) + ": empty file; expected 'format ct-authored-content-v1'");
  }
  auto tokenizeAt = [&](const Line& line, std::vector<Token>& tokens) -> Core::Status
  {
    std::string tokenError;
    if (!TokenizeLine(line.text, tokens, tokenError))
    {
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", sourceID, line.number,
                        tokenError);
    }
    if (tokens.empty())
    {
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", sourceID, line.number,
                        "empty content line");
    }
    return Core::Status::Ok();
  };
  {
    std::vector<Token> tokens;
    status = tokenizeAt(lines.front(), tokens);
    if (!status)
      return status;
    if (tokens.size() != 2 || tokens[0].quoted || tokens[1].quoted || tokens[0].text != "format" ||
        tokens[1].text != "ct-authored-content-v1")
    {
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", sourceID,
                        lines.front().number, "expected 'format ct-authored-content-v1' as the first content line");
    }
  }

  CT::Content::ContentPackage package;
  bool hasPackage = false;
  bool hasVersion = false;
  bool hasContributor = false;
  bool hasOrigin = false;
  std::string packageText;
  std::string versionText;
  std::string contributorText;
  std::size_t scalarLine = lines.front().number;
  const ParserContext ctx{sourceID, &limits, &lines};
  std::size_t index = 1;
  while (index < lines.size())
  {
    const Line& line = lines[index];
    std::vector<Token> tokens;
    status = tokenizeAt(line, tokens);
    if (!status)
      return status;
    if (tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", sourceID, line.number,
                        "expected a top-level keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "package" || keyword == "version" || keyword == "contributor")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", sourceID, line.number,
                          "field '" + keyword + "' requires one unquoted value");
      bool* present = keyword == "package" ? &hasPackage : keyword == "version" ? &hasVersion : &hasContributor;
      std::string* target = keyword == "package"   ? &packageText
                            : keyword == "version" ? &versionText
                                                   : &contributorText;
      if (*present)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", sourceID, line.number,
                          "duplicate field '" + keyword + "'");
      *present = true;
      *target = tokens[1].text;
      if (keyword == "package")
        scalarLine = line.number;
      ++index;
    }
    else if (keyword == "origin")
    {
      if (tokens.size() != 2 && tokens.size() != 3)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", sourceID, line.number,
                          "field 'origin' requires a kind and optional locator");
      if (tokens[1].quoted || (tokens.size() == 3 && tokens[2].quoted))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", sourceID, line.number,
                          "origin fields must be unquoted tokens");
      if (hasOrigin)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", sourceID, line.number,
                          "duplicate field 'origin'");
      hasOrigin = true;
      CT::Content::SourceOrigin origin;
      origin.kind = tokens[1].text;
      if (tokens.size() == 3)
        origin.locator = tokens[2].text;
      package.sourceOrigin = std::move(origin);
      ++index;
    }
    else if (keyword == "namespace")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", sourceID, line.number,
                          "field 'namespace' requires one namespace token");
      CT::Content::ContentNamespace nameSpace;
      status = CT::Content::ParseContentNamespace(tokens[1].text, nameSpace, limits.contentLimits);
      if (!status)
        return Contextualize(std::move(status), sourceID, line.number);
      package.ownedNamespaces.push_back(nameSpace);
      ++index;
    }
    else if (keyword == "dependency")
    {
      if (tokens.size() != 3 && tokens.size() != 4)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", sourceID, line.number,
                          "field 'dependency' requires package id, constraint and optional 'optional' flag");
      if (tokens[1].quoted || tokens[2].quoted || (tokens.size() == 4 && tokens[3].quoted))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", sourceID, line.number,
                          "dependency fields must be unquoted tokens");
      CT::Content::PackageDependency dependency;
      status = CT::Content::ParsePackageID(tokens[1].text, dependency.id, limits.contentLimits);
      if (!status)
        return Contextualize(std::move(status), sourceID, line.number);
      status = CT::Content::ParseVersionConstraint(tokens[2].text, dependency.constraint, limits.contentLimits);
      if (!status)
        return Contextualize(std::move(status), sourceID, line.number);
      if (tokens.size() == 4)
      {
        if (tokens[3].text != "optional")
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", sourceID, line.number,
                            "unexpected dependency flag '" + tokens[3].text + "'");
        dependency.optional = true;
      }
      package.dependencies.push_back(std::move(dependency));
      ++index;
    }
    else if (keyword == "definition")
    {
      status = ParseDefinitionBlock(ctx, index, package);
      if (!status)
        return status;
    }
    else if (keyword == "operation")
    {
      status = ParseOperationBlock(ctx, index, package);
      if (!status)
        return status;
    }
    else if (keyword == "persistence_profile")
    {
      if (tokens.size() != 3u || tokens[1].quoted || tokens[2].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", sourceID, line.number,
                          "expected 'persistence_profile <profile-name> <version>'");
      if (package.persistenceProfile.has_value())
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", sourceID, line.number,
                          "duplicate persistence_profile declaration");
      CT::Content::PersistenceProfileDefinition profile;
      profile.name = tokens[1].text;
      status = ParsePositiveU32Field(ctx, line, tokens[2], profile.version);
      if (!status)
        return status;
      package.persistenceProfile = std::move(profile);
      ++index;
    }
    else if (keyword == "persistence_schema")
    {
      std::size_t cursor = index + 1u;
      status = ParsePersistenceSchemaBlock(ctx, cursor, line, tokens, package);
      if (!status)
        return status;
      index = cursor;
    }
    else if (keyword == "persistence_migration")
    {
      std::size_t cursor = index + 1u;
      status = ParsePersistenceMigrationBlock(ctx, cursor, line, tokens, package);
      if (!status)
        return status;
      index = cursor;
    }
    else if (keyword == "persistence_replacement")
    {
      status = ParsePersistenceReplacementLine(ctx, line, tokens, package);
      if (!status)
        return status;
      ++index;
    }
    else
    {
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", sourceID, line.number,
                        "unknown top-level construct '" + keyword + "'");
    }
  }

  if (!hasPackage)
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", sourceID, 1,
                      "missing required field 'package'");
  if (!hasVersion)
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", sourceID, 1,
                      "missing required field 'version'");
  if (!hasContributor)
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", sourceID, 1,
                      "missing required field 'contributor'");
  (void)scalarLine;
  status = CT::Content::ParsePackageID(packageText, package.id, limits.contentLimits);
  if (!status)
    return Contextualize(std::move(status), sourceID, 1);
  status = CT::Content::PackageVersion::Parse(versionText, package.version, limits.contentLimits);
  if (!status)
    return Contextualize(std::move(status), sourceID, 1);
  status = CT::Content::ParseContributorID(contributorText, package.contributor, limits.contentLimits);
  if (!status)
    return Contextualize(std::move(status), sourceID, 1);

  NormalizePackage(package);
  status = CT::Content::ValidatePackage(package, limits.contentLimits);
  if (!status)
    return Contextualize(std::move(status), sourceID);
  out = std::move(package);
  return Core::Status::Ok();
}

Core::Status SerializePackageCanonical(const CT::Content::ContentPackage& package, std::string& out)
{
  Core::Status status = CT::Content::ValidatePackage(package);
  if (!status)
    return status;
  CT::Content::ContentPackage normalized = package;
  NormalizePackage(normalized);
  std::string text;
  text += "format ct-authored-content-v1\n";
  text += "package " + normalized.id.Value() + "\n";
  text += "version " + normalized.version.Canonical() + "\n";
  text += "contributor " + normalized.contributor.Value() + "\n";
  if (normalized.sourceOrigin.has_value())
  {
    text += "origin " + normalized.sourceOrigin->kind;
    if (!normalized.sourceOrigin->locator.empty())
      text += " " + normalized.sourceOrigin->locator;
    text.push_back('\n');
  }
  for (const CT::Content::ContentNamespace& nameSpace : normalized.ownedNamespaces)
    text += "namespace " + nameSpace.Value() + "\n";
  for (const CT::Content::PackageDependency& dependency : normalized.dependencies)
  {
    text += "dependency " + dependency.id.Value() + " " + dependency.constraint.Canonical();
    if (dependency.optional)
      text += " optional";
    text.push_back('\n');
  }
  if (normalized.persistenceProfile.has_value())
    text += "persistence_profile " + normalized.persistenceProfile->name + " " +
            std::to_string(normalized.persistenceProfile->version) + "\n";
  for (const CT::Content::PersistenceReplacementDefinition& replacement : normalized.persistenceReplacements)
  {
    text += "persistence_replacement " + replacement.replacedPackage.Value() + " " +
            replacement.replacedVersion.Canonical() + " " + replacement.sourceNamespace.Value() + " " +
            replacement.targetNamespace.Value() + "\n";
  }
  for (const CT::Content::PersistenceSchemaDefinition& schema : normalized.persistenceSchemas)
  {
    text += "persistence_schema " + schema.nameSpace.Value() + " " + std::to_string(schema.version) + "\n";
    for (const CT::Content::PersistenceFieldDefinition& field : schema.fields)
    {
      text += "  field " + std::string(CT::Content::ToString(field.type)) + " " + field.name;
      if (field.type == CT::Content::PersistenceFieldType::Integer)
        text += " " + std::to_string(field.minimum) + " " + std::to_string(field.maximum);
      else if (field.type == CT::Content::PersistenceFieldType::Text)
        text += " " + std::to_string(field.maxBytes);
      else if (field.type == CT::Content::PersistenceFieldType::Reference)
        text += " " + field.referenceFamily.Value();
      text.push_back('\n');
    }
    text += "end\n";
  }
  for (const CT::Content::PersistenceMigrationDefinition& migration : normalized.persistenceMigrations)
  {
    text += "persistence_migration " + migration.sourceNamespace.Value() + " " +
            std::to_string(migration.sourceVersion) + " " + migration.targetNamespace.Value() + " " +
            std::to_string(migration.targetVersion) + "\n";
    for (const CT::Content::PersistenceMigrationOperation& operation : migration.operations)
    {
      using Kind = CT::Content::PersistenceMigrationOperationKind;
      switch (operation.kind)
      {
        case Kind::RenameField:
          text += "  rename " + operation.field + " " + operation.targetField + "\n";
          break;
        case Kind::RemoveField:
          text += "  remove " + operation.field + "\n";
          break;
        case Kind::AddIntegerField:
          text += "  add integer " + operation.field + " " + std::to_string(operation.value) + " " +
                  std::to_string(operation.minimum) + " " + std::to_string(operation.maximum) + "\n";
          break;
        case Kind::AddBooleanField:
          text += "  add bool " + operation.field + " " + (operation.value != 0 ? "true" : "false") + "\n";
          break;
        case Kind::AddTextField:
          text += "  add text " + operation.field + " ";
          AppendQuoted(text, operation.text);
          text += " " + std::to_string(operation.maxBytes) + "\n";
          break;
        case Kind::TransformAdd:
          text += "  transform add " + operation.field + " " + std::to_string(operation.value) + "\n";
          break;
        case Kind::TransformSet:
          text += "  transform set " + operation.field + " " + std::to_string(operation.value) + "\n";
          break;
        case Kind::TransformClamp:
          text += "  transform clamp " + operation.field + " " + std::to_string(operation.minimum) + " " +
                  std::to_string(operation.maximum) + "\n";
          break;
        case Kind::RemapReference:
          text += "  remap " + operation.field + " " + operation.oldReference.Canonical() + " " +
                  operation.newReference.Canonical() + "\n";
          break;
      }
    }
    text += "end\n";
  }
  for (const CT::Content::ContentDefinition& definition : normalized.definitions)
  {
    text += "definition " + CT::Content::DefinitionID(definition).Canonical() + "\n";
    status = EmitDefinitionPayload(definition, text);
    if (!status)
      return status;
    text += "end\n";
  }
  for (const CT::Content::ContentOperation& operation : normalized.operations)
  {
    text += "operation " + operation.target.Canonical() + " " +
            CT::Content::ToString(CT::Content::OperationKind(operation.action)) + "\n";
    status = EmitOperationPayload(operation, text);
    if (!status)
      return status;
    text += "end\n";
  }
  out = std::move(text);
  return Core::Status::Ok();
}

Core::Status IngestAuthoredContentDirectory(const std::filesystem::path& root, AuthoredContentSet& out,
                                            const AuthoredContentLimits& limits)
{
  if (root.empty())
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content_io.invalid_root",
                               "Campaign content root directory must not be empty");
  }
  std::error_code ec;
  const std::filesystem::file_status rootStatus = std::filesystem::symlink_status(root, ec);
  if (ec)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content_io.io_error",
                               "Cannot inspect campaign content root: " + ec.message());
  }
  if (std::filesystem::is_symlink(rootStatus))
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content_io.symlink_rejected",
                               "Campaign content root must not be a symbolic link");
  }
  if (!std::filesystem::is_directory(rootStatus))
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content_io.invalid_root",
                               "Campaign content root is not a directory");
  }
  std::vector<CollectedFile> collected;
  Core::Status status = CollectFiles(root, limits, collected);
  if (!status)
    return status;

  AuthoredContentSet result;
  result.catalog = CT::Content::PackageCatalog(limits.contentLimits);
  for (const CollectedFile& file : collected)
  {
    std::error_code statusEc;
    const std::filesystem::file_status fileStatus = std::filesystem::symlink_status(file.path, statusEc);
    if (statusEc)
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content_io.io_error",
                                 "Cannot inspect '" + file.relative + "': " + statusEc.message());
    }
    if (std::filesystem::is_symlink(fileStatus) || !std::filesystem::is_regular_file(fileStatus))
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content_io.symlink_rejected",
                                 "Campaign content path is not a regular file: '" + file.relative + "'");
    }
    const std::uintmax_t size = std::filesystem::file_size(file.path, statusEc);
    if (statusEc)
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content_io.io_error",
                                 "Cannot read size of '" + file.relative + "': " + statusEc.message());
    }
    if (size > limits.maxFileBytes)
    {
      return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "content_io.limit_exceeded",
                                 file.relative + ": file exceeds " + std::to_string(limits.maxFileBytes) +
                                   " byte limit");
    }
    std::ifstream stream(file.path, std::ios::binary);
    if (!stream)
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content_io.io_error",
                                 "Cannot open campaign content file '" + file.relative + "'");
    }
    std::string content;
    content.resize(limits.maxFileBytes + 1u);
    stream.read(content.data(), static_cast<std::streamsize>(content.size()));
    const std::streamsize got = stream.gcount();
    if (stream.bad() || (!stream.eof() && got <= 0))
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content_io.io_error",
                                 "Cannot read campaign content file '" + file.relative + "'");
    }
    content.resize(static_cast<std::size_t>(got));
    if (content.size() > limits.maxFileBytes)
    {
      return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "content_io.limit_exceeded",
                                 file.relative + ": file exceeds " + std::to_string(limits.maxFileBytes) +
                                   " byte limit");
    }
    CT::Content::ContentPackage package;
    status = ParsePackageText(content, file.relative, package, limits);
    if (!status)
      return status;
    status = result.catalog.Add(package);
    if (!status)
      return Contextualize(std::move(status), file.relative);
    result.files.push_back(AuthoredContentFile{file.relative, std::move(package)});
  }
  std::sort(result.files.begin(), result.files.end(),
            [](const AuthoredContentFile& first, const AuthoredContentFile& second)
            { return first.relativePath < second.relativePath; });
  std::set<std::string> declaredSources;
  for (const AuthoredContentFile& file : result.files)
  {
    for (const CT::Content::ContentDefinition& definition : file.package.definitions)
      if (const auto* script = std::get_if<CT::Content::ScriptDefinition>(&definition))
        declaredSources.insert(script->source);
    for (const CT::Content::ContentOperation& operation : file.package.operations)
      if (const auto* replacement = std::get_if<CT::Content::ScriptDefinitionReplacement>(&operation.action))
        declaredSources.insert(replacement->source);
  }
  if (declaredSources.size() > limits.maxSourceFiles)
  {
    return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "content_io.limit_exceeded",
                               "Campaign content references " + std::to_string(declaredSources.size()) +
                                 " script sources; limit is " + std::to_string(limits.maxSourceFiles));
  }
  for (const std::string& sourcePath : declaredSources)
  {
    ScriptSourceFile source;
    source.path = sourcePath;
    status = LoadSourceFile(root, sourcePath, limits, source.text);
    if (!status)
      return status;
    result.scriptSources.push_back(std::move(source));
  }
  out = std::move(result);
  return Core::Status::Ok();
}

Core::Status ResolveAuthoredCampaign(const CT::Content::PackageCatalog& catalog,
                                     const CT::Content::ContentID& campaignID,
                                     std::shared_ptr<const CT::Content::ResolvedContent>& out,
                                     const CT::Content::ResolutionOptions& options)
{
  if (!campaignID.Valid())
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_identity",
                               "Campaign identity must be a valid content identity");
  }
  if (campaignID.Family().Value() != CT::Content::CampaignDefinitionFamily)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.missing_campaign",
                               "Content identity '" + campaignID.Canonical() +
                                 "' is not a campaign definition (family 'campaign.definition')");
  }
  const CT::Content::CampaignDefinition* found = nullptr;
  for (const CT::Content::ContentPackage& package : catalog.Packages())
  {
    for (const CT::Content::ContentDefinition& definition : package.definitions)
    {
      if (CT::Content::DefinitionID(definition) == campaignID)
      {
        if (found != nullptr)
        {
          return Core::Status::Error(Core::ErrorCategory::Validation, "content.ambiguous_campaign",
                                     "Campaign identity '" + campaignID.Canonical() +
                                       "' is defined by more than one catalog package");
        }
        found = std::get_if<CT::Content::CampaignDefinition>(&definition);
        if (found == nullptr)
        {
          return Core::Status::Error(Core::ErrorCategory::Validation, "content.missing_campaign",
                                     "Content identity '" + campaignID.Canonical() + "' is not a campaign definition");
        }
      }
    }
  }
  if (found == nullptr)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.missing_campaign",
                               "Campaign definition '" + campaignID.Canonical() + "' is not present in the catalog");
  }
  CT::Content::ContentProfile profile;
  profile.name = found->profileName;
  profile.packages = found->rootPackages;
  std::shared_ptr<const CT::Content::ResolvedContent> resolved;
  Core::Status status = CT::Content::ResolveContent(catalog, profile, resolved, options);
  if (!status)
    return status;
  if (resolved == nullptr)
  {
    return Core::Status::Error(Core::ErrorCategory::InternalDefect, "content_io.internal_defect",
                               "Resolution succeeded without publishing resolved content");
  }
  const CT::Content::ContentDefinition* resolvedDefinition = resolved->Find(campaignID);
  if (resolvedDefinition == nullptr)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.campaign_unavailable",
                               "Campaign definition '" + campaignID.Canonical() +
                                 "' is disabled or removed in the resolved content");
  }
  const auto* resolvedCampaign = std::get_if<CT::Content::CampaignDefinition>(resolvedDefinition);
  if (resolvedCampaign == nullptr)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.campaign_unavailable",
                               "Resolved identity '" + campaignID.Canonical() + "' is not a campaign definition");
  }
  if (resolvedCampaign->profileName != profile.name)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.campaign_profile_mismatch",
                               "Resolved campaign definition '" + campaignID.Canonical() + "' selects profile '" +
                                 resolvedCampaign->profileName + "' but resolution used profile '" + profile.name +
                                 "'");
  }
  out = std::move(resolved);
  return Core::Status::Ok();
}

} // namespace CT::ContentIO
