#include <ct/core/ascii.hpp>
#include <ct/core/hash.hpp>
#include <ct/core/text.hpp>
#include <ct/persistence/save_document.hpp>

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace CT::Persistence
{

namespace
{

struct ParseToken final
{
  std::string text{};
  bool quoted{false};
};

Core::Status SaveError(Core::ErrorCategory category, std::string code, std::string message)
{
  return Core::Status::Error(category, std::move(code), std::move(message));
}

Core::Status LimitError(std::string message)
{
  return SaveError(Core::ErrorCategory::ResourceExhausted, "save.limit_exceeded", std::move(message));
}

Core::Status MalformedError(std::string code, std::string message)
{
  return SaveError(Core::ErrorCategory::MalformedInput, std::move(code), std::move(message));
}

bool ValidUTF8(std::string_view text) noexcept
{
  std::size_t index = 0;
  while (index < text.size())
  {
    const unsigned char value = static_cast<unsigned char>(text[index]);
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
      return false;
    }
    if (index + continuation >= text.size())
      return false;
    for (std::size_t offset = 1; offset <= continuation; ++offset)
    {
      const unsigned char next = static_cast<unsigned char>(text[index + offset]);
      if ((next & 0xC0u) != 0x80u)
        return false;
      codepoint = (codepoint << 6u) | (next & 0x3Fu);
    }
    if ((continuation == 2 && (codepoint < 0x800u || (codepoint >= 0xD800u && codepoint <= 0xDFFFu))) ||
        (continuation == 3 && (codepoint < 0x10000u || codepoint > 0x10FFFFu)))
      return false;
    index += continuation + 1u;
  }
  return true;
}

bool HasControl(std::string_view text) noexcept
{
  for (const char character : text)
  {
    const unsigned char value = static_cast<unsigned char>(character);
    if (value < 0x20u || value == 0x7Fu)
      return true;
  }
  return false;
}

Core::Status ValidatePersistedString(std::string_view text, std::size_t maxBytes, std::string_view field)
{
  if (text.size() > maxBytes)
    return LimitError("Save field '" + std::string(field) + "' exceeds configured string byte limit");
  if (!ValidUTF8(text) || HasControl(text))
    return SaveError(Core::ErrorCategory::Validation, "save.invalid_string",
                     "Save field '" + std::string(field) + "' contains malformed UTF-8 or control bytes");
  return Core::Status::Ok();
}

bool ValidFieldName(std::string_view text) noexcept
{
  if (text.empty() || text.size() > Content::PersistenceFieldNameLength || !Core::IsAsciiLower(text.front()))
    return false;
  for (const char character : text)
    if (!Core::IsAsciiLower(character) && !Core::IsAsciiDigit(character) && character != '_')
      return false;
  return true;
}

bool ValidLifecycleToken(std::string_view text, Campaign::CampaignLifecycle& out) noexcept
{
  if (text == "active")
  {
    out = Campaign::CampaignLifecycle::Active;
    return true;
  }
  if (text == "paused")
  {
    out = Campaign::CampaignLifecycle::Paused;
    return true;
  }
  if (text == "completed")
  {
    out = Campaign::CampaignLifecycle::Completed;
    return true;
  }
  if (text == "terminated")
  {
    out = Campaign::CampaignLifecycle::Terminated;
    return true;
  }
  return false;
}

bool ValidContextStateToken(std::string_view text, Scripting::ContextState& out) noexcept
{
  if (text == "queued")
    out = Scripting::ContextState::Queued;
  else if (text == "running")
    out = Scripting::ContextState::Running;
  else if (text == "waiting")
    out = Scripting::ContextState::Waiting;
  else if (text == "completed")
    out = Scripting::ContextState::Completed;
  else if (text == "failed")
    out = Scripting::ContextState::Failed;
  else if (text == "cancelled")
    out = Scripting::ContextState::Cancelled;
  else if (text == "invalidated")
    out = Scripting::ContextState::Invalidated;
  else
    return false;
  return true;
}

bool IsTerminalContextState(Scripting::ContextState state) noexcept
{
  return state == Scripting::ContextState::Completed || state == Scripting::ContextState::Failed ||
         state == Scripting::ContextState::Cancelled || state == Scripting::ContextState::Invalidated;
}

bool ValidSectionStateToken(std::string_view text, NamespaceSectionState& out) noexcept
{
  if (text == "active")
  {
    out = NamespaceSectionState::Active;
    return true;
  }
  if (text == "inactive")
  {
    out = NamespaceSectionState::Inactive;
    return true;
  }
  return false;
}

bool ValidFieldTypeToken(std::string_view text, Content::PersistenceFieldType& out) noexcept
{
  if (text == "integer")
    out = Content::PersistenceFieldType::Integer;
  else if (text == "bool")
    out = Content::PersistenceFieldType::Boolean;
  else if (text == "text")
    out = Content::PersistenceFieldType::Text;
  else if (text == "reference")
    out = Content::PersistenceFieldType::Reference;
  else
    return false;
  return true;
}

bool ParseI64Token(std::string_view text, std::int64_t& out) noexcept
{
  if (text.empty())
    return false;
  std::int64_t value = 0;
  const char* const begin = text.data();
  const char* const end = begin + text.size();
  const auto result = std::from_chars(begin, end, value, 10);
  if (result.ec != std::errc{} || result.ptr != end)
    return false;
  out = value;
  return true;
}

bool ParseU64Token(std::string_view text, std::uint64_t& out) noexcept
{
  if (text.empty())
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

bool ParseU32Token(std::string_view text, std::uint32_t& out) noexcept
{
  std::uint64_t value = 0;
  if (!ParseU64Token(text, value) || value > std::numeric_limits<std::uint32_t>::max())
    return false;
  out = static_cast<std::uint32_t>(value);
  return true;
}

bool ParseBoolToken(std::string_view text, bool& out) noexcept
{
  if (text == "0" || text == "false")
  {
    out = false;
    return true;
  }
  if (text == "1" || text == "true")
  {
    out = true;
    return true;
  }
  return false;
}

bool ParseHexU64(std::string_view text, std::uint64_t& out) noexcept
{
  if (text.size() != 16u)
    return false;
  std::uint64_t value = 0;
  const char* const begin = text.data();
  const char* const end = begin + text.size();
  const auto result = std::from_chars(begin, end, value, 16);
  if (result.ec != std::errc{} || result.ptr != end)
    return false;
  out = value;
  return true;
}

void AppendQuoted(std::string& out, std::string_view text)
{
  constexpr char Digits[] = "0123456789ABCDEF";
  out.push_back('"');
  for (const char character : text)
  {
    const unsigned char value = static_cast<unsigned char>(character);
    switch (character)
    {
      case '\\':
        out += "\\\\";
        break;
      case '"':
        out += "\\\"";
        break;
      case '\n':
        out += "\\n";
        break;
      case '\r':
        out += "\\r";
        break;
      case '\t':
        out += "\\t";
        break;
      default:
        if (value < 0x20u || value == 0x7Fu)
        {
          out += "\\x";
          out.push_back(Digits[(value >> 4u) & 0x0Fu]);
          out.push_back(Digits[value & 0x0Fu]);
        }
        else
          out.push_back(character);
        break;
    }
  }
  out.push_back('"');
}

void AppendLine(std::string& out, std::string_view line)
{
  out += line;
  out.push_back('\n');
}

Core::Status TokenizeSaveLine(std::string_view line, const SaveLimits& limits, std::vector<ParseToken>& out)
{
  out.clear();
  if (line.size() > limits.maxLineBytes)
    return LimitError("Save line exceeds configured line byte limit");
  std::size_t index = 0;
  while (index < line.size())
  {
    if (line[index] == ' ')
    {
      ++index;
      continue;
    }
    ParseToken token;
    if (line[index] == '"')
    {
      token.quoted = true;
      ++index;
      bool closed = false;
      while (index < line.size())
      {
        const char character = line[index];
        if (character == '"')
        {
          closed = true;
          ++index;
          break;
        }
        if (character == '\\')
        {
          ++index;
          if (index >= line.size())
            return MalformedError("save.malformed", "Save line ends inside an escape sequence");
          const char escape = line[index++];
          switch (escape)
          {
            case '\\':
              token.text.push_back('\\');
              break;
            case '"':
              token.text.push_back('"');
              break;
            case 'n':
              token.text.push_back('\n');
              break;
            case 'r':
              token.text.push_back('\r');
              break;
            case 't':
              token.text.push_back('\t');
              break;
            case 'x':
            {
              if (index + 2u > line.size())
                return MalformedError("save.malformed", "Save line has an incomplete hexadecimal escape");
              const auto hex = [](char value) -> int
              {
                if (value >= '0' && value <= '9')
                  return value - '0';
                if (value >= 'A' && value <= 'F')
                  return value - 'A' + 10;
                if (value >= 'a' && value <= 'f')
                  return value - 'a' + 10;
                return -1;
              };
              const int high = hex(line[index]);
              const int low = hex(line[index + 1u]);
              if (high < 0 || low < 0)
                return MalformedError("save.malformed", "Save line has an invalid hexadecimal escape");
              token.text.push_back(static_cast<char>((high << 4) | low));
              index += 2u;
              break;
            }
            default:
              return MalformedError("save.malformed", "Save line uses an unknown escape sequence");
          }
          continue;
        }
        const unsigned char value = static_cast<unsigned char>(character);
        if (value < 0x20u || value == 0x7Fu)
          return MalformedError("save.malformed", "Save line contains a raw control byte");
        token.text.push_back(character);
        ++index;
      }
      if (!closed)
        return MalformedError("save.malformed", "Save line has an unterminated quoted string");
      if (index < line.size() && line[index] != ' ')
        return MalformedError("save.malformed", "Quoted save token must be followed by a space");
    }
    else
    {
      const std::size_t start = index;
      while (index < line.size() && line[index] != ' ')
      {
        const unsigned char value = static_cast<unsigned char>(line[index]);
        if (value < 0x21u || value == 0x7Fu || line[index] == '"')
          return MalformedError("save.malformed", "Save line contains an invalid unquoted token byte");
        ++index;
      }
      token.text.assign(line.substr(start, index - start));
    }
    if (token.text.size() > limits.maxStringBytes)
      return LimitError("Save token exceeds configured string byte limit");
    out.push_back(std::move(token));
    if (out.size() > 64u)
      return MalformedError("save.malformed", "Save line contains too many tokens");
  }
  return Core::Status::Ok();
}

Core::Status ParseRequiredString(const std::vector<ParseToken>& tokens, std::size_t index, std::string& out,
                                 std::size_t maxBytes, std::string_view field)
{
  if (index >= tokens.size())
    return MalformedError("save.malformed", "Missing save token for '" + std::string(field) + "'");
  if (Core::Status status = ValidatePersistedString(tokens[index].text, maxBytes, field); !status)
    return status;
  out = tokens[index].text;
  return Core::Status::Ok();
}

Core::Status ParseContentIDToken(const std::vector<ParseToken>& tokens, std::size_t index, Content::ContentID& out,
                                 std::string_view field)
{
  if (index >= tokens.size())
    return MalformedError("save.malformed", "Missing content identity for '" + std::string(field) + "'");
  if (Core::Status status = Content::ContentID::Parse(tokens[index].text, out); !status)
    return SaveError(Core::ErrorCategory::Validation, "save.invalid_identity",
                     "Save field '" + std::string(field) +
                       "' has invalid content identity: " + status.Diagnostics().front().message);
  return Core::Status::Ok();
}

Core::Status ParseNamespaceToken(const std::vector<ParseToken>& tokens, std::size_t index,
                                 Content::ContentNamespace& out, std::string_view field)
{
  if (index >= tokens.size())
    return MalformedError("save.malformed", "Missing namespace for '" + std::string(field) + "'");
  if (Core::Status status = Content::ParseContentNamespace(tokens[index].text, out); !status)
    return SaveError(Core::ErrorCategory::Validation, "save.invalid_namespace",
                     "Save field '" + std::string(field) + "' has invalid namespace");
  return Core::Status::Ok();
}

Core::Status ParsePackageIDToken(const std::vector<ParseToken>& tokens, std::size_t index, Content::PackageID& out,
                                 std::string_view field)
{
  if (index >= tokens.size())
    return MalformedError("save.malformed", "Missing package identity for '" + std::string(field) + "'");
  if (Core::Status status = Content::ParsePackageID(tokens[index].text, out); !status)
    return SaveError(Core::ErrorCategory::Validation, "save.invalid_identity",
                     "Save field '" + std::string(field) + "' has invalid package identity");
  return Core::Status::Ok();
}

Core::Status ParsePackageVersionToken(const std::vector<ParseToken>& tokens, std::size_t index,
                                      Content::PackageVersion& out, std::string_view field)
{
  if (index >= tokens.size())
    return MalformedError("save.malformed", "Missing package version for '" + std::string(field) + "'");
  if (Core::Status status = Content::PackageVersion::Parse(tokens[index].text, out); !status)
    return SaveError(Core::ErrorCategory::Validation, "save.invalid_version",
                     "Save field '" + std::string(field) + "' has invalid package version");
  return Core::Status::Ok();
}

template <typename T>
Core::Status ParseNumberToken(const std::vector<ParseToken>& tokens, std::size_t index, T& out, std::string_view field)
{
  if (index >= tokens.size())
    return MalformedError("save.malformed", "Missing numeric value for '" + std::string(field) + "'");
  bool ok = false;
  if constexpr (std::is_same_v<T, std::int64_t>)
    ok = ParseI64Token(tokens[index].text, out);
  else if constexpr (std::is_same_v<T, std::int32_t>)
  {
    std::int64_t wide = 0;
    ok = ParseI64Token(tokens[index].text, wide) && wide >= std::numeric_limits<std::int32_t>::min() &&
         wide <= std::numeric_limits<std::int32_t>::max();
    if (ok)
      out = static_cast<std::int32_t>(wide);
  }
  else if constexpr (std::is_same_v<T, std::uint64_t>)
    ok = ParseU64Token(tokens[index].text, out);
  else
    ok = ParseU32Token(tokens[index].text, out);
  if (!ok)
    return SaveError(Core::ErrorCategory::Validation, "save.invalid_number",
                     "Save field '" + std::string(field) + "' has an invalid or out-of-range number");
  return Core::Status::Ok();
}

Core::Status ParseBoolTokenChecked(const std::vector<ParseToken>& tokens, std::size_t index, bool& out,
                                   std::string_view field)
{
  if (index >= tokens.size() || !ParseBoolToken(tokens[index].text, out))
    return SaveError(Core::ErrorCategory::Validation, "save.invalid_boolean",
                     "Save field '" + std::string(field) + "' has an invalid boolean");
  return Core::Status::Ok();
}

void AddReference(std::vector<Content::ContentReference>& out, std::string_view family, const Content::ContentID& id)
{
  Content::ContentFamily contentFamily;
  if (id.Valid() && !family.empty() && Content::ParseContentFamily(family, contentFamily) &&
      id.Family().Value() == family)
    out.push_back(Content::ContentReference{contentFamily, id});
}

void AppendFieldValue(std::string& text, const NamespaceField& field)
{
  text += "ns_field ";
  AppendQuoted(text, field.name);
  text.push_back(' ');
  if (const auto* integerValue = std::get_if<std::int64_t>(&field.value))
  {
    AppendQuoted(text, "integer");
    text += " " + std::to_string(*integerValue);
  }
  else if (const auto* booleanValue = std::get_if<bool>(&field.value))
  {
    AppendQuoted(text, "bool");
    text += *booleanValue ? " 1" : " 0";
  }
  else if (const auto* textValue = std::get_if<std::string>(&field.value))
  {
    AppendQuoted(text, "text");
    text.push_back(' ');
    AppendQuoted(text, *textValue);
  }
  else
  {
    AppendQuoted(text, "reference");
    text.push_back(' ');
    AppendQuoted(text, std::get<Content::ContentID>(field.value).Canonical());
  }
  text.push_back('\n');
}

} // namespace

const char* ToString(NamespaceSectionState state) noexcept
{
  switch (state)
  {
    case NamespaceSectionState::Active:
      return "active";
    case NamespaceSectionState::Inactive:
      return "inactive";
  }
  return "inactive";
}

std::uint32_t LatestSchemaVersion(const Content::ContentPackage& package,
                                  const Content::ContentNamespace& nameSpace) noexcept
{
  std::uint32_t latest = 0;
  for (const Content::PersistenceSchemaDefinition& schema : package.persistenceSchemas)
    if (schema.nameSpace == nameSpace && schema.version > latest)
      latest = schema.version;
  return latest;
}

const Content::PersistenceSchemaDefinition* FindSchema(const Content::ContentPackage& package,
                                                       const Content::ContentNamespace& nameSpace,
                                                       std::uint32_t version) noexcept
{
  for (const Content::PersistenceSchemaDefinition& schema : package.persistenceSchemas)
    if (schema.nameSpace == nameSpace && schema.version == version)
      return &schema;
  return nullptr;
}

Core::Status ValidateSaveDocument(const SaveDocument& document, const SaveLimits& limits)
{
  const SaveEnvelope& envelope = document.envelope;
  if (envelope.saveSchemaVersion != SaveSchemaVersion)
    return SaveError(Core::ErrorCategory::Unsupported, "save.unsupported_version",
                     "Save schema version " + std::to_string(envelope.saveSchemaVersion) +
                       " is not supported; expected " + std::to_string(SaveSchemaVersion));
  if (envelope.campaignStateSchemaVersion != CampaignStateSchemaVersion)
    return SaveError(Core::ErrorCategory::Unsupported, "save.unsupported_campaign_state_schema",
                     "Campaign state schema version " + std::to_string(envelope.campaignStateSchemaVersion) +
                       " is not supported");
  if (envelope.campaignID.Family().Value() != Content::CampaignDefinitionFamily)
    return SaveError(Core::ErrorCategory::Validation, "save.invalid_campaign",
                     "Save envelope campaign identity must be a campaign.definition");
  if (Core::Status status =
        ValidatePersistedString(envelope.contentRevision, limits.maxStringBytes, "content_revision");
      !status)
    return status;
  if (envelope.contentRevision.empty())
    return SaveError(Core::ErrorCategory::Validation, "save.invalid_campaign", "Save content revision is empty");
  if (Core::Status status = ValidatePersistedString(envelope.engineVersion, limits.maxStringBytes, "engine_version");
      !status)
    return status;
  if (Core::Status status = ValidatePersistedString(envelope.profileName, limits.maxStringBytes, "profile"); !status)
    return status;
  if (envelope.profileName.empty() || envelope.profileVersion == 0u)
    return SaveError(Core::ErrorCategory::Validation, "save.invalid_profile",
                     "Save envelope requires a profile name and positive profile version");
  if (envelope.packages.size() > limits.maxPackages)
    return LimitError("Save envelope exceeds package record limit");
  for (std::size_t index = 0; index < envelope.packages.size(); ++index)
  {
    const SavePackageRecord& record = envelope.packages[index];
    if (!record.id.Valid() || !record.version.Valid())
      return SaveError(Core::ErrorCategory::Validation, "save.invalid_package_record",
                       "Save envelope contains an invalid package identity or version");
    if (index > 0u && !(envelope.packages[index - 1u].id < record.id))
      return SaveError(Core::ErrorCategory::Validation, "save.invalid_package_order",
                       "Save envelope package records must be sorted and unique by package identity");
  }
  if (envelope.requiredReferences.size() > limits.maxReferences)
    return LimitError("Save envelope exceeds required reference limit");
  for (std::size_t index = 0; index < envelope.requiredReferences.size(); ++index)
  {
    const Content::ContentReference& reference = envelope.requiredReferences[index];
    if (!reference.StructurallyValid() || reference.expectedFamily.Value() != reference.target.Family().Value())
      return SaveError(Core::ErrorCategory::Validation, "save.invalid_reference",
                       "Save envelope contains an invalid or family-mismatched required reference");
    if (index > 0u)
    {
      const Content::ContentReference& previous = envelope.requiredReferences[index - 1u];
      if (previous.expectedFamily.Value() > reference.expectedFamily.Value() ||
          (previous.expectedFamily == reference.expectedFamily && !(previous.target < reference.target)))
        return SaveError(Core::ErrorCategory::Validation, "save.invalid_reference_order",
                         "Save required references must be sorted and unique");
    }
  }

  const Campaign::CampaignPersistentState& campaign = document.campaign;
  if (campaign.campaignID != envelope.campaignID)
    return SaveError(Core::ErrorCategory::Validation, "save.campaign_mismatch",
                     "Save campaign state identity does not match envelope campaign identity");
  if (campaign.contentRevision != envelope.contentRevision ||
      campaign.simulation.contentRevision != envelope.contentRevision)
    return SaveError(Core::ErrorCategory::Validation, "save.content_mismatch",
                     "Save campaign and simulation content revisions must match envelope content revision");
  if (campaign.lifecycle != Campaign::CampaignLifecycle::Active &&
      campaign.lifecycle != Campaign::CampaignLifecycle::Paused &&
      campaign.lifecycle != Campaign::CampaignLifecycle::Completed)
    return SaveError(Core::ErrorCategory::Validation, "save.invalid_document",
                     "Save campaign lifecycle must be active, paused or completed");
  if (campaign.currentStage.Family().Value() != Content::CampaignStageFamily)
    return SaveError(Core::ErrorCategory::Validation, "save.invalid_document", "Save current stage is invalid");
  if (campaign.lifecycle == Campaign::CampaignLifecycle::Completed)
  {
    if (!campaign.outcome.has_value() || !campaign.outcomeSuccess.has_value() ||
        campaign.outcome->Family().Value() != Content::CampaignOutcomeFamily)
      return SaveError(Core::ErrorCategory::Validation, "save.invalid_document",
                       "Completed save requires a valid outcome and success flag");
  }
  else if (campaign.outcome.has_value() || campaign.outcomeSuccess.has_value())
  {
    return SaveError(Core::ErrorCategory::Validation, "save.invalid_document",
                     "Active or paused save must not carry a terminal outcome");
  }
  if (campaign.simulation.paused != (campaign.lifecycle == Campaign::CampaignLifecycle::Paused))
    return SaveError(Core::ErrorCategory::Validation, "save.invalid_document",
                     "Save simulation pause state does not match campaign lifecycle");
  if (campaign.counters.size() > limits.maxCollectionItems || campaign.flags.size() > limits.maxCollectionItems ||
      campaign.simulation.entities.records.size() > limits.maxCollectionItems ||
      campaign.simulation.rngStreams.size() > limits.maxCollectionItems ||
      campaign.battle.roster.size() > limits.maxCollectionItems ||
      campaign.battle.appliedOutcomes.size() > limits.maxCollectionItems ||
      campaign.battle.counterTotals.size() > limits.maxCollectionItems ||
      campaign.battle.flagValues.size() > limits.maxCollectionItems ||
      campaign.eventRuntime.contexts.size() > limits.maxEventContexts)
    return LimitError("Save campaign state exceeds a configured collection limit");
  for (std::size_t index = 0; index < campaign.counters.size(); ++index)
  {
    const Campaign::CampaignStateCounter& counter = campaign.counters[index];
    if (counter.id.Family().Value() != Content::CampaignCounterFamily ||
        (index > 0u && !(campaign.counters[index - 1u].id < counter.id)))
      return SaveError(Core::ErrorCategory::Validation, "save.invalid_document",
                       "Save counters must be valid, sorted and unique");
  }
  for (std::size_t index = 0; index < campaign.flags.size(); ++index)
  {
    const Campaign::CampaignStateFlag& flag = campaign.flags[index];
    if (flag.id.Family().Value() != Content::CampaignFlagFamily ||
        (index > 0u && !(campaign.flags[index - 1u].id < flag.id)))
      return SaveError(Core::ErrorCategory::Validation, "save.invalid_document",
                       "Save flags must be valid, sorted and unique");
  }
  if (campaign.simulation.entities.version != Sim::EntitySnapshotVersion)
    return SaveError(Core::ErrorCategory::Validation, "save.invalid_document",
                     "Save entity snapshot version is unsupported");
  for (std::size_t index = 0; index < campaign.simulation.rngStreams.size(); ++index)
  {
    const Sim::RNGStreamSnapshot& stream = campaign.simulation.rngStreams[index];
    if (stream.name.empty() || stream.name.size() > limits.maxStringBytes ||
        (index > 0u && !(campaign.simulation.rngStreams[index - 1u].name < stream.name)))
      return SaveError(Core::ErrorCategory::Validation, "save.invalid_document",
                       "Save RNG streams must have valid names and be sorted and unique");
  }
  if (campaign.field.has_value() != campaign.fieldWorld.has_value())
    return SaveError(Core::ErrorCategory::Validation, "save.invalid_document",
                     "Save field state and field world identity must be present together");
  if (campaign.field.has_value())
  {
    if (campaign.field->version != Field::FieldSnapshotVersion)
      return SaveError(Core::ErrorCategory::Validation, "save.invalid_document",
                       "Save field snapshot version is unsupported");
    if (campaign.fieldWorld->Family().Value() != Content::FieldWorldFamily)
      return SaveError(Core::ErrorCategory::Validation, "save.invalid_document",
                       "Save field world identity is invalid");
    if (campaign.field->actors.size() > limits.maxCollectionItems ||
        campaign.field->objects.size() > limits.maxCollectionItems ||
        campaign.field->persistentActors.size() > limits.maxCollectionItems ||
        campaign.field->persistentObjects.size() > limits.maxCollectionItems)
      return LimitError("Save field state exceeds a configured collection limit");
  }
  else if (campaign.transitionCount > campaign.simulation.completedTicks)
  {
    return SaveError(Core::ErrorCategory::Validation, "save.invalid_document",
                     "Save transition count exceeds simulation ticks");
  }
  for (std::size_t index = 0; index < campaign.battle.roster.size(); ++index)
  {
    const Battle::BattleCampaignState::RosterEntry& entry = campaign.battle.roster[index];
    if (entry.character.Family().Value() != Content::BattleCharacterFamily || entry.experience < 0 || entry.level < 1 ||
        (index > 0u && !(campaign.battle.roster[index - 1u].character < entry.character)))
      return SaveError(Core::ErrorCategory::Validation, "save.invalid_document",
                       "Save battle roster entries must be valid, sorted and unique");
    for (std::size_t equipmentIndex = 0; equipmentIndex < entry.equipment.size(); ++equipmentIndex)
    {
      const Content::ContentID& equipment = entry.equipment[equipmentIndex];
      if (equipment.Family().Value() != Content::BattleEquipmentFamily ||
          (equipmentIndex > 0u && !(entry.equipment[equipmentIndex - 1u] < equipment)))
        return SaveError(Core::ErrorCategory::Validation, "save.invalid_document",
                         "Save roster equipment must be valid, sorted and unique");
    }
  }
  for (std::size_t index = 0; index < campaign.battle.appliedOutcomes.size(); ++index)
  {
    const std::string& token = campaign.battle.appliedOutcomes[index];
    if (token.empty() || (index > 0u && campaign.battle.appliedOutcomes[index - 1u] == token))
      return SaveError(Core::ErrorCategory::Validation, "save.invalid_document",
                       "Save battle applied outcome tokens must be non-empty and unique");
  }
  for (std::size_t index = 0; index < campaign.battle.counterTotals.size(); ++index)
  {
    const Content::ContentID& id = campaign.battle.counterTotals[index].first;
    if (id.Family().Value() != Content::CampaignCounterFamily ||
        (index > 0u && campaign.battle.counterTotals[index - 1u].first == id))
      return SaveError(Core::ErrorCategory::Validation, "save.invalid_document",
                       "Save battle counter totals must reference unique campaign counters");
  }
  for (std::size_t index = 0; index < campaign.battle.flagValues.size(); ++index)
  {
    const Content::ContentID& id = campaign.battle.flagValues[index].first;
    if (id.Family().Value() != Content::CampaignFlagFamily ||
        (index > 0u && campaign.battle.flagValues[index - 1u].first == id))
      return SaveError(Core::ErrorCategory::Validation, "save.invalid_document",
                       "Save battle flag values must reference unique campaign flags");
  }
  if (campaign.eventRuntime.nextContextID == 0u)
    return SaveError(Core::ErrorCategory::Validation, "save.invalid_document",
                     "Save event next context identity must be nonzero");
  if (!campaign.hasEventRuntime &&
      (!campaign.eventRuntime.contexts.empty() || campaign.eventRuntime.nextContextID != 1u))
    return SaveError(Core::ErrorCategory::Validation, "save.invalid_document",
                     "Save contains event execution history without an event runtime flag");
  Scripting::ContextID previousContext = 0;
  for (const Scripting::EventContextSnapshot& entry : campaign.eventRuntime.contexts)
  {
    if (entry.id == 0u || entry.id >= campaign.eventRuntime.nextContextID ||
        (previousContext != 0u && entry.id <= previousContext) || !IsTerminalContextState(entry.state) ||
        !entry.eventID.Valid() || !entry.scriptID.Valid())
      return SaveError(Core::ErrorCategory::Validation, "save.invalid_document",
                       "Save event context history is invalid or contains non-terminal state");
    previousContext = entry.id;
    if (entry.hasActor != entry.actorRecordIndex.has_value())
      return SaveError(Core::ErrorCategory::Validation, "save.invalid_document",
                       "Save event context actor descriptor is inconsistent");
    if (Core::Status status = ValidatePersistedString(entry.trigger, limits.maxStringBytes, "event_trigger"); !status)
      return status;
    if (Core::Status status =
          ValidatePersistedString(entry.diagnosticCode, limits.maxStringBytes, "event_diagnostic_code");
        !status)
      return status;
    if (Core::Status status =
          ValidatePersistedString(entry.diagnosticMessage, limits.maxStringBytes, "event_diagnostic_message");
        !status)
      return status;
  }
  if (!campaign.presentationShow.has_value())
  {
    if (Core::Status status =
          ValidatePersistedString(campaign.presentationLocale, limits.maxStringBytes, "presentation_locale");
        !status)
      return status;
    if (Core::Status status =
          ValidatePersistedString(campaign.presentationFocus, limits.maxStringBytes, "presentation_focus");
        !status)
      return status;
    if (!campaign.presentationLocale.empty() || !campaign.presentationFocus.empty())
      return SaveError(Core::ErrorCategory::Validation, "save.invalid_document",
                       "Presentation settings require a presentation show identity");
  }
  else
  {
    if (campaign.presentationShow->Family().Value() != Content::PresentationShowFamily ||
        campaign.presentationFocus.size() > 256u)
      return SaveError(Core::ErrorCategory::Validation, "save.invalid_document",
                       "Save presentation show or focus descriptor is invalid");
    if (Core::Status status =
          ValidatePersistedString(campaign.presentationLocale, limits.maxStringBytes, "presentation_locale");
        !status)
      return status;
    if (Core::Status status =
          ValidatePersistedString(campaign.presentationFocus, limits.maxStringBytes, "presentation_focus");
        !status)
      return status;
  }
  if (campaign.lastFieldInteraction.accepted && campaign.lastFieldInteraction.context == 0u)
    return SaveError(Core::ErrorCategory::Validation, "save.invalid_document",
                     "Save field interaction context is invalid");

  if (document.sections.size() > limits.maxSections)
    return LimitError("Save exceeds configured namespaced section limit");
  std::size_t totalFields = 0;
  for (std::size_t index = 0; index < document.sections.size(); ++index)
  {
    const NamespaceSection& section = document.sections[index];
    if (!section.nameSpace.Valid() || !section.ownerPackage.Valid() || section.schemaVersion == 0u)
      return SaveError(Core::ErrorCategory::Validation, "save.invalid_section",
                       "Save namespaced section has invalid namespace, owner or schema version");
    if (section.ownerPackageVersion.has_value() && !section.ownerPackageVersion->Valid())
      return SaveError(Core::ErrorCategory::Validation, "save.invalid_section_provenance",
                       "Save namespaced section has an invalid owner package version");
    if (section.state == NamespaceSectionState::Active && section.ownerPackageVersion.has_value())
    {
      for (const SavePackageRecord& record : envelope.packages)
        if (record.id == section.ownerPackage && record.version != *section.ownerPackageVersion)
          return SaveError(Core::ErrorCategory::Validation, "save.inconsistent_section_provenance",
                           "Active namespaced section owner package version conflicts with the selected package "
                           "record");
    }
    if (index > 0u && !(document.sections[index - 1u].nameSpace < section.nameSpace))
      return SaveError(Core::ErrorCategory::Validation, "save.duplicate_section",
                       "Save namespaced sections must be sorted and unique by namespace");
    if (section.fields.size() > limits.maxFieldsPerSection)
      return LimitError("Save namespaced section exceeds configured field limit");
    totalFields += section.fields.size();
    if (totalFields > limits.maxTotalFields)
      return LimitError("Save exceeds configured total namespaced field limit");
    for (std::size_t fieldIndex = 0; fieldIndex < section.fields.size(); ++fieldIndex)
    {
      const NamespaceField& field = section.fields[fieldIndex];
      if (!ValidFieldName(field.name))
        return SaveError(Core::ErrorCategory::Validation, "save.invalid_section_payload",
                         "Save namespaced field name is invalid");
      if (fieldIndex > 0u && !(section.fields[fieldIndex - 1u].name < field.name))
        return SaveError(Core::ErrorCategory::Validation, "save.duplicate_field",
                         "Save namespaced fields must be sorted and unique within a section");
      if (const auto* textValue = std::get_if<std::string>(&field.value))
      {
        if (Core::Status status = ValidatePersistedString(*textValue, limits.maxStringBytes, field.name); !status)
          return status;
      }
      else if (const auto* referenceValue = std::get_if<Content::ContentID>(&field.value))
      {
        if (!referenceValue->Valid())
          return SaveError(Core::ErrorCategory::Validation, "save.invalid_section_payload",
                           "Save reference field has an invalid content identity");
      }
    }
  }
  return Core::Status::Ok();
}

Core::Status SerializeSaveDocument(const SaveDocument& document, std::string& out, const SaveLimits& limits)
{
  if (Core::Status status = ValidateSaveDocument(document, limits); !status)
    return status;
  const SaveEnvelope& envelope = document.envelope;
  const Campaign::CampaignPersistentState& campaign = document.campaign;
  std::string text;
  text.reserve(1024u + document.sections.size() * 128u);
  AppendLine(text, "format " + std::string(SaveFormatToken));
  AppendLine(text, "save_schema " + std::to_string(envelope.saveSchemaVersion));
  AppendLine(text, "campaign_state_schema " + std::to_string(envelope.campaignStateSchemaVersion));
  text += "engine_version ";
  AppendQuoted(text, envelope.engineVersion);
  text.push_back('\n');
  text += "campaign ";
  AppendQuoted(text, envelope.campaignID.Canonical());
  text.push_back('\n');
  text += "content_revision ";
  AppendQuoted(text, envelope.contentRevision);
  text.push_back('\n');
  text += "content_fingerprint ";
  AppendQuoted(text, Core::HexU64(envelope.contentFingerprint));
  text.push_back('\n');
  text += "profile ";
  AppendQuoted(text, envelope.profileName);
  text.push_back('\n');
  AppendLine(text, "profile_version " + std::to_string(envelope.profileVersion));
  AppendLine(text, "generation " + std::to_string(envelope.generation));
  for (const SavePackageRecord& package : envelope.packages)
  {
    text += "package ";
    AppendQuoted(text, package.id.Value());
    text.push_back(' ');
    AppendQuoted(text, package.version.Canonical());
    text.push_back('\n');
  }
  for (const Content::ContentReference& reference : envelope.requiredReferences)
  {
    text += "required_ref ";
    AppendQuoted(text, reference.expectedFamily.Value());
    text.push_back(' ');
    AppendQuoted(text, reference.target.Canonical());
    text.push_back('\n');
  }
  text += "campaign_record ";
  AppendQuoted(text, Campaign::ToString(campaign.lifecycle));
  text.push_back(' ');
  AppendQuoted(text, campaign.currentStage.Canonical());
  text.push_back(' ');
  AppendQuoted(text, campaign.outcome.has_value() ? campaign.outcome->Canonical() : std::string{});
  text.push_back(' ');
  AppendQuoted(text, campaign.outcomeSuccess.value_or(false) ? "1" : "0");
  text += " " + std::to_string(campaign.transitionCount) + " " + std::to_string(campaign.seed) + "\n";
  for (const Campaign::CampaignStateCounter& counter : campaign.counters)
  {
    text += "counter ";
    AppendQuoted(text, counter.id.Canonical());
    text += " " + std::to_string(counter.value) + "\n";
  }
  for (const Campaign::CampaignStateFlag& flag : campaign.flags)
  {
    text += "flag ";
    AppendQuoted(text, flag.id.Canonical());
    text += flag.value ? " 1\n" : " 0\n";
  }
  text += "sim_state ";
  AppendQuoted(text, campaign.simulation.contentRevision);
  text += " " + std::to_string(campaign.simulation.completedTicks) + " " + (campaign.simulation.paused ? "1" : "0") +
          " " + std::to_string(campaign.simulation.state.counter) + " " +
          std::to_string(campaign.simulation.state.updates) + " " +
          std::to_string(campaign.simulation.nextTraceSequence) + "\n";
  for (const Sim::EntitySnapshotRecord& record : campaign.simulation.entities.records)
    if (record.payload.has_value())
      text += "entity 1 " + std::to_string(record.payload->tag) + " " + std::to_string(record.payload->value) + "\n";
    else
      text += "entity 0\n";
  for (const Sim::RNGStreamSnapshot& stream : campaign.simulation.rngStreams)
  {
    text += "rng ";
    AppendQuoted(text, stream.name);
    text += " " + std::to_string(stream.seed) + " " + std::to_string(stream.state) + "\n";
  }
  if (campaign.field.has_value())
  {
    text += "field_world ";
    AppendQuoted(text, campaign.fieldWorld->Canonical());
    text.push_back('\n');
    text += "field_header ";
    AppendQuoted(text, campaign.field->place.Value());
    text += " " + std::to_string(campaign.field->leader.x) + " " + std::to_string(campaign.field->leader.y) + " ";
    AppendQuoted(text, Content::ToString(campaign.field->leader.facing));
    text += " " + std::to_string(campaign.field->leader.steps) + "\n";
    for (const Field::FieldActorSnapshot& actor : campaign.field->actors)
    {
      text += "field_actor ";
      AppendQuoted(text, actor.id.Value());
      text += " " + std::to_string(actor.x) + " " + std::to_string(actor.y) + " ";
      AppendQuoted(text, Content::ToString(actor.facing));
      text += " " + std::to_string(actor.steps) + "\n";
    }
    for (const Field::FieldObjectSnapshot& object : campaign.field->objects)
    {
      text += "field_object ";
      AppendQuoted(text, object.id.Value());
      text += " " + std::to_string(object.x) + " " + std::to_string(object.y) + (object.solid ? " 1\n" : " 0\n");
    }
    for (const Field::FieldPersistentActorSnapshot& actor : campaign.field->persistentActors)
    {
      text += "field_persistent_actor ";
      AppendQuoted(text, actor.id.Value());
      text += actor.leftPlay ? " 1\n" : " 0\n";
    }
    for (const Field::FieldPersistentObjectSnapshot& object : campaign.field->persistentObjects)
    {
      text += "field_persistent_object ";
      AppendQuoted(text, object.id.Value());
      text += object.solid ? " 1" : " 0";
      text += object.leftPlay ? " 1\n" : " 0\n";
    }
  }
  for (const Battle::BattleCampaignState::RosterEntry& entry : campaign.battle.roster)
  {
    text += "battle_roster ";
    AppendQuoted(text, entry.character.Canonical());
    text += " " + std::to_string(entry.experience) + " " + std::to_string(entry.level) + " " +
            std::to_string(entry.equipment.size());
    for (const Content::ContentID& equipment : entry.equipment)
    {
      text.push_back(' ');
      AppendQuoted(text, equipment.Canonical());
    }
    text.push_back('\n');
  }
  for (const std::string& token : campaign.battle.appliedOutcomes)
  {
    text += "battle_applied ";
    AppendQuoted(text, token);
    text.push_back('\n');
  }
  for (const auto& [id, total] : campaign.battle.counterTotals)
  {
    text += "battle_counter ";
    AppendQuoted(text, id.Canonical());
    text += " " + std::to_string(total) + "\n";
  }
  for (const auto& [id, value] : campaign.battle.flagValues)
  {
    text += "battle_flag ";
    AppendQuoted(text, id.Canonical());
    text += value ? " 1\n" : " 0\n";
  }
  AppendLine(text, std::string("event_runtime ") + (campaign.hasEventRuntime ? "1" : "0"));
  AppendLine(text, "event_next " + std::to_string(campaign.eventRuntime.nextContextID));
  for (const Scripting::EventContextSnapshot& entry : campaign.eventRuntime.contexts)
  {
    text += "event_context " + std::to_string(entry.id) + " ";
    AppendQuoted(text, Scripting::ToString(entry.state));
    text.push_back(' ');
    AppendQuoted(text, entry.eventID.Canonical());
    text.push_back(' ');
    AppendQuoted(text, entry.scriptID.Canonical());
    text.push_back(' ');
    AppendQuoted(text, entry.trigger);
    text += entry.hasActor ? " 1 " : " 0 ";
    AppendQuoted(text, entry.actorRecordIndex.has_value() ? std::to_string(*entry.actorRecordIndex) : std::string{});
    text += " " + std::to_string(entry.createdTick) + " " + std::to_string(entry.waitDeadline) + " " +
            std::to_string(entry.nestingDepth) + " " + std::to_string(entry.capabilities) + " " +
            std::to_string(entry.resumes) + " " + std::to_string(entry.safepointsTotal) + " " +
            std::to_string(entry.hostCalls) + " ";
    AppendQuoted(text, entry.diagnosticCode);
    text.push_back(' ');
    AppendQuoted(text, entry.diagnosticMessage);
    text += " " + std::to_string(entry.diagnosticLine) + " " + std::to_string(entry.ledgerHash) + "\n";
  }
  text += "presentation ";
  AppendQuoted(text, campaign.presentationShow.has_value() ? campaign.presentationShow->Canonical() : std::string{});
  text.push_back(' ');
  AppendQuoted(text, campaign.presentationLocale);
  text.push_back(' ');
  AppendQuoted(text, campaign.presentationFocus);
  text.push_back('\n');
  text += "field_interaction ";
  AppendQuoted(text, campaign.lastFieldInteraction.accepted ? "1" : "0");
  text.push_back(' ');
  AppendQuoted(text, campaign.lastFieldInteraction.reason);
  text += " " + std::to_string(campaign.lastFieldInteraction.context) + "\n";
  AppendLine(text, "end_campaign");
  for (const NamespaceSection& section : document.sections)
  {
    text += "namespace ";
    AppendQuoted(text, section.nameSpace.Value());
    text.push_back(' ');
    AppendQuoted(text, section.ownerPackage.Value());
    text += " " + std::to_string(section.schemaVersion) + " ";
    AppendQuoted(text, ToString(section.state));
    if (section.ownerPackageVersion.has_value())
    {
      text.push_back(' ');
      AppendQuoted(text, section.ownerPackageVersion->Canonical());
    }
    text.push_back('\n');
    for (const NamespaceField& field : section.fields)
      AppendFieldValue(text, field);
  }
  if (text.size() > limits.maxFileBytes)
    return LimitError("Serialized save exceeds configured file byte limit");
  const std::uint64_t integrity = Core::FNV1a64(text);
  std::string result = std::move(text);
  result += "integrity ";
  AppendQuoted(result, Core::HexU64(integrity));
  result.push_back('\n');
  if (result.size() > limits.maxFileBytes)
    return LimitError("Serialized save with integrity record exceeds configured file byte limit");
  out = std::move(result);
  return Core::Status::Ok();
}

Core::Status ParseSaveDocument(std::string_view text, SaveDocument& out, const SaveLimits& limits)
{
  if (text.size() > limits.maxFileBytes)
    return LimitError("Save file exceeds configured maximum byte length");
  if (!ValidUTF8(text))
    return MalformedError("save.malformed", "Save file contains malformed UTF-8");
  std::vector<std::string> lines;
  std::size_t lineStart = 0;
  for (std::size_t index = 0; index <= text.size(); ++index)
  {
    if (index < text.size())
    {
      const char character = text[index];
      const unsigned char value = static_cast<unsigned char>(character);
      if (character == '\r')
      {
        if (index + 1u >= text.size() || text[index + 1u] != '\n')
          return MalformedError("save.malformed", "Save file contains a lone carriage return");
        continue;
      }
      if (character != '\n' && (value < 0x20u || value == 0x7Fu))
        return MalformedError("save.malformed", "Save file contains a raw control byte");
      if (character != '\n')
        continue;
    }
    std::size_t end = index;
    if (end > lineStart && text[end - 1u] == '\r')
      --end;
    if (index == text.size() && lineStart == text.size())
      break;
    std::string_view raw = text.substr(lineStart, end - lineStart);
    if (raw.size() > limits.maxLineBytes)
      return LimitError("Save line exceeds configured maximum byte length");
    if (raw.empty())
      return MalformedError("save.malformed", "Save file contains an empty line");
    lines.emplace_back(raw);
    lineStart = index + 1u;
  }
  if (lines.empty())
    return MalformedError("save.malformed", "Save file is empty");
  if (lines.size() < 2u)
    return MalformedError("save.malformed", "Save file is missing integrity metadata");
  std::vector<ParseToken> tokens;
  if (Core::Status status = TokenizeSaveLine(lines.front(), limits, tokens); !status)
    return status;
  if (tokens.size() != 2u || tokens[0].text != "format" || tokens[0].quoted)
    return MalformedError("save.malformed", "Save file must begin with 'format ct-save-v1'");
  if (tokens[1].text != SaveFormatToken)
    return SaveError(Core::ErrorCategory::Unsupported, "save.unsupported_version",
                     "Unsupported save format token '" + tokens[1].text + "'");

  if (Core::Status status = TokenizeSaveLine(lines.back(), limits, tokens); !status)
    return status;
  if (tokens.size() != 2u || tokens[0].text != "integrity" || tokens[0].quoted)
    return MalformedError("save.integrity_mismatch", "Save file must end with an integrity record");
  std::uint64_t declaredIntegrity = 0;
  if (!ParseHexU64(tokens[1].text, declaredIntegrity))
    return MalformedError("save.integrity_mismatch", "Save integrity record is malformed");
  std::string body;
  body.reserve(text.size());
  for (std::size_t index = 0; index + 1u < lines.size(); ++index)
  {
    body += lines[index];
    body.push_back('\n');
  }
  if (Core::FNV1a64(body) != declaredIntegrity)
    return MalformedError("save.integrity_mismatch", "Save integrity check failed");

  SaveDocument document;
  bool hasSaveSchema = false, hasCampaignSchema = false, hasEngineVersion = false, hasCampaign = false;
  bool hasContentRevision = false, hasFingerprint = false, hasProfile = false, hasProfileVersion = false;
  bool hasGeneration = false, hasCampaignRecord = false, hasSimState = false, hasEventRuntimeFlag = false;
  bool hasEventNext = false;
  bool hasPresentation = false, hasFieldInteraction = false, hasEndCampaign = false;
  bool hasFieldWorld = false, hasFieldHeader = false;
  std::size_t currentSection = std::numeric_limits<std::size_t>::max();
  for (std::size_t lineIndex = 1u; lineIndex + 1u < lines.size(); ++lineIndex)
  {
    if (Core::Status status = TokenizeSaveLine(lines[lineIndex], limits, tokens); !status)
    {
      const Core::Diagnostic& diagnostic = status.Diagnostics().front();
      return SaveError(diagnostic.category, diagnostic.code,
                       "Save line " + std::to_string(lineIndex + 1u) + ": " + diagnostic.message);
    }
    if (tokens.empty() || tokens[0].quoted)
      return MalformedError("save.malformed", "Save line " + std::to_string(lineIndex + 1u) + " has no tag");
    const std::string& tag = tokens[0].text;
    const auto malformed = [&](std::string message)
    {
      return MalformedError("save.malformed",
                            "Save line " + std::to_string(lineIndex + 1u) + ": " + std::move(message));
    };
    const auto duplicate = [&](std::string_view tagName)
    {
      return SaveError(Core::ErrorCategory::MalformedInput, "save.duplicate_field",
                       "Save line " + std::to_string(lineIndex + 1u) + ": duplicate field '" + std::string(tagName) +
                         "'");
    };
    const auto limit = [&]() { return LimitError("Save line " + std::to_string(lineIndex + 1u) + " exceeds a limit"); };
    if (tag == "save_schema")
    {
      if (hasSaveSchema)
        return duplicate(tag);
      if (tokens.size() != 2u)
        return malformed("save_schema requires one value");
      if (Core::Status status = ParseNumberToken(tokens, 1, document.envelope.saveSchemaVersion, tag); !status)
        return status;
      hasSaveSchema = true;
    }
    else if (tag == "campaign_state_schema")
    {
      if (hasCampaignSchema)
        return duplicate(tag);
      if (tokens.size() != 2u)
        return malformed("campaign_state_schema requires one value");
      if (Core::Status status = ParseNumberToken(tokens, 1, document.envelope.campaignStateSchemaVersion, tag); !status)
        return status;
      hasCampaignSchema = true;
    }
    else if (tag == "engine_version")
    {
      if (hasEngineVersion)
        return duplicate(tag);
      if (tokens.size() != 2u)
        return malformed("engine_version requires one value");
      if (Core::Status status =
            ParseRequiredString(tokens, 1, document.envelope.engineVersion, limits.maxStringBytes, "engine_version");
          !status)
        return status;
      hasEngineVersion = true;
    }
    else if (tag == "campaign")
    {
      if (hasCampaign)
        return duplicate(tag);
      if (tokens.size() != 2u)
        return malformed("campaign requires one identity");
      if (Core::Status status = ParseContentIDToken(tokens, 1, document.envelope.campaignID, "campaign"); !status)
        return status;
      hasCampaign = true;
    }
    else if (tag == "content_revision")
    {
      if (hasContentRevision)
        return duplicate(tag);
      if (tokens.size() != 2u)
        return malformed("content_revision requires one value");
      if (Core::Status status = ParseRequiredString(tokens, 1, document.envelope.contentRevision, limits.maxStringBytes,
                                                    "content_revision");
          !status)
        return status;
      hasContentRevision = true;
    }
    else if (tag == "content_fingerprint")
    {
      if (hasFingerprint)
        return duplicate(tag);
      if (tokens.size() != 2u || !ParseHexU64(tokens[1].text, document.envelope.contentFingerprint))
        return malformed("content_fingerprint requires 16 hexadecimal digits");
      hasFingerprint = true;
    }
    else if (tag == "profile")
    {
      if (hasProfile)
        return duplicate(tag);
      if (tokens.size() != 2u)
        return malformed("profile requires one value");
      if (Core::Status status =
            ParseRequiredString(tokens, 1, document.envelope.profileName, limits.maxStringBytes, "profile");
          !status)
        return status;
      hasProfile = true;
    }
    else if (tag == "profile_version")
    {
      if (hasProfileVersion)
        return duplicate(tag);
      if (tokens.size() != 2u)
        return malformed("profile_version requires one value");
      if (Core::Status status = ParseNumberToken(tokens, 1, document.envelope.profileVersion, tag); !status)
        return status;
      hasProfileVersion = true;
    }
    else if (tag == "generation")
    {
      if (hasGeneration)
        return duplicate(tag);
      if (tokens.size() != 2u)
        return malformed("generation requires one value");
      if (Core::Status status = ParseNumberToken(tokens, 1, document.envelope.generation, tag); !status)
        return status;
      hasGeneration = true;
    }
    else if (tag == "package")
    {
      if (tokens.size() != 3u)
        return malformed("package requires identity and version");
      SavePackageRecord record;
      if (Core::Status status = ParsePackageIDToken(tokens, 1, record.id, "package"); !status)
        return status;
      if (Core::Status status = ParsePackageVersionToken(tokens, 2, record.version, "package"); !status)
        return status;
      if (document.envelope.packages.size() >= limits.maxPackages)
        return limit();
      document.envelope.packages.push_back(std::move(record));
    }
    else if (tag == "required_ref")
    {
      if (tokens.size() != 3u)
        return malformed("required_ref requires family and target identity");
      Content::ContentFamily family;
      if (Core::Status status = Content::ParseContentFamily(tokens[1].text, family); !status)
        return SaveError(Core::ErrorCategory::Validation, "save.invalid_reference",
                         "Invalid required reference family");
      Content::ContentID target;
      if (Core::Status status = ParseContentIDToken(tokens, 2, target, "required_ref"); !status)
        return status;
      if (document.envelope.requiredReferences.size() >= limits.maxReferences)
        return limit();
      document.envelope.requiredReferences.push_back(Content::ContentReference{family, target});
    }
    else if (tag == "campaign_record")
    {
      if (hasCampaignRecord)
        return duplicate(tag);
      if (tokens.size() != 7u)
        return malformed("campaign_record requires lifecycle, stage, outcome, success, transitions and seed");
      if (!ValidLifecycleToken(tokens[1].text, document.campaign.lifecycle))
        return SaveError(Core::ErrorCategory::Validation, "save.invalid_document", "Invalid campaign lifecycle token");
      if (Core::Status status = ParseContentIDToken(tokens, 2, document.campaign.currentStage, "campaign_record.stage");
          !status)
        return status;
      if (!tokens[3].text.empty())
      {
        Content::ContentID outcome;
        if (Core::Status status = ParseContentIDToken(tokens, 3, outcome, "campaign_record.outcome"); !status)
          return status;
        document.campaign.outcome = outcome;
      }
      bool outcomeSuccess = false;
      if (!ParseBoolToken(tokens[4].text, outcomeSuccess))
        return SaveError(Core::ErrorCategory::Validation, "save.invalid_boolean", "Invalid outcome success flag");
      if (document.campaign.outcome.has_value())
        document.campaign.outcomeSuccess = outcomeSuccess;
      if (Core::Status status = ParseNumberToken(tokens, 5, document.campaign.transitionCount, "transition_count");
          !status)
        return status;
      if (Core::Status status = ParseNumberToken(tokens, 6, document.campaign.seed, "seed"); !status)
        return status;
      hasCampaignRecord = true;
    }
    else if (tag == "counter")
    {
      if (!hasCampaignRecord || hasEndCampaign)
        return malformed("counter must appear inside campaign state");
      if (tokens.size() != 3u)
        return malformed("counter requires identity and value");
      Campaign::CampaignStateCounter entry;
      if (Core::Status status = ParseContentIDToken(tokens, 1, entry.id, "counter"); !status)
        return status;
      if (Core::Status status = ParseNumberToken(tokens, 2, entry.value, "counter.value"); !status)
        return status;
      document.campaign.counters.push_back(std::move(entry));
    }
    else if (tag == "flag")
    {
      if (!hasCampaignRecord || hasEndCampaign)
        return malformed("flag must appear inside campaign state");
      if (tokens.size() != 3u)
        return malformed("flag requires identity and value");
      Campaign::CampaignStateFlag entry;
      if (Core::Status status = ParseContentIDToken(tokens, 1, entry.id, "flag"); !status)
        return status;
      if (Core::Status status = ParseBoolTokenChecked(tokens, 2, entry.value, "flag.value"); !status)
        return status;
      document.campaign.flags.push_back(std::move(entry));
    }
    else if (tag == "sim_state")
    {
      if (hasSimState)
        return duplicate(tag);
      if (tokens.size() != 7u)
        return malformed("sim_state requires content revision, ticks, paused, synthetic state and trace sequence");
      if (Core::Status status = ParseRequiredString(tokens, 1, document.campaign.simulation.contentRevision,
                                                    limits.maxStringBytes, "sim_state.content_revision");
          !status)
        return status;
      if (Core::Status status =
            ParseNumberToken(tokens, 2, document.campaign.simulation.completedTicks, "sim_state.completed_ticks");
          !status)
        return status;
      if (Core::Status status =
            ParseBoolTokenChecked(tokens, 3, document.campaign.simulation.paused, "sim_state.paused");
          !status)
        return status;
      if (Core::Status status =
            ParseNumberToken(tokens, 4, document.campaign.simulation.state.counter, "sim_state.synthetic_counter");
          !status)
        return status;
      if (Core::Status status =
            ParseNumberToken(tokens, 5, document.campaign.simulation.state.updates, "sim_state.synthetic_updates");
          !status)
        return status;
      if (Core::Status status = ParseNumberToken(tokens, 6, document.campaign.simulation.nextTraceSequence,
                                                 "sim_state.next_trace_sequence");
          !status)
        return status;
      hasSimState = true;
    }
    else if (tag == "entity")
    {
      if (!hasSimState)
        return malformed("entity must follow sim_state");
      if (document.campaign.simulation.entities.records.size() >= limits.maxCollectionItems)
        return limit();
      Sim::EntitySnapshotRecord record;
      bool hasPayload = false;
      if (tokens.size() == 2u && ParseBoolToken(tokens[1].text, hasPayload))
      {
        if (hasPayload)
          return malformed("entity with payload requires tag and value");
      }
      else if (tokens.size() == 4u && tokens[1].text == "1")
      {
        Sim::EntityPayload payload;
        if (Core::Status status = ParseNumberToken(tokens, 2, payload.tag, "entity.tag"); !status)
          return status;
        if (Core::Status status = ParseNumberToken(tokens, 3, payload.value, "entity.value"); !status)
          return status;
        record.payload = payload;
      }
      else
        return malformed("entity requires '0' or '1 <tag> <value>'");
      document.campaign.simulation.entities.records.push_back(std::move(record));
    }
    else if (tag == "rng")
    {
      if (!hasSimState)
        return malformed("rng must follow sim_state");
      if (tokens.size() != 4u)
        return malformed("rng requires name, seed and state");
      Sim::RNGStreamSnapshot stream;
      if (Core::Status status = ParseRequiredString(tokens, 1, stream.name, limits.maxStringBytes, "rng.name"); !status)
        return status;
      if (Core::Status status = ParseNumberToken(tokens, 2, stream.seed, "rng.seed"); !status)
        return status;
      if (Core::Status status = ParseNumberToken(tokens, 3, stream.state, "rng.state"); !status)
        return status;
      document.campaign.simulation.rngStreams.push_back(std::move(stream));
    }
    else if (tag == "field_world")
    {
      if (hasFieldWorld)
        return duplicate(tag);
      if (tokens.size() != 2u || !hasSimState)
        return malformed("field_world requires one identity after sim_state");
      Content::ContentID world;
      if (Core::Status status = ParseContentIDToken(tokens, 1, world, "field_world"); !status)
        return status;
      document.campaign.fieldWorld = world;
      hasFieldWorld = true;
    }
    else if (tag == "field_header")
    {
      if (hasFieldHeader || !hasFieldWorld)
        return malformed("field_header requires field_world and may appear once");
      if (tokens.size() != 6u)
        return malformed("field_header requires place, x, y, facing and steps");
      Field::FieldSnapshot field;
      field.version = Field::FieldSnapshotVersion;
      if (Core::Status status = Field::FieldPlaceID::Parse(tokens[1].text, field.place); !status)
        return SaveError(Core::ErrorCategory::Validation, "save.invalid_document", "Invalid field place identity");
      if (Core::Status status = ParseNumberToken(tokens, 2, field.leader.x, "field.x"); !status)
        return status;
      if (Core::Status status = ParseNumberToken(tokens, 3, field.leader.y, "field.y"); !status)
        return status;
      const std::optional<Content::FieldDirection> facing = Content::FieldDirectionFromToken(tokens[4].text);
      if (!facing.has_value())
        return SaveError(Core::ErrorCategory::Validation, "save.invalid_document", "Invalid field facing");
      field.leader.facing = *facing;
      if (Core::Status status = ParseNumberToken(tokens, 5, field.leader.steps, "field.steps"); !status)
        return status;
      document.campaign.field = std::move(field);
      hasFieldHeader = true;
    }
    else if (tag == "field_actor")
    {
      if (!hasFieldHeader || !document.campaign.field.has_value() || tokens.size() != 6u)
        return malformed("field_actor requires place state and actor id, x, y, facing, steps");
      Field::FieldActorSnapshot actor;
      if (Core::Status status = Field::FieldActorID::Parse(tokens[1].text, actor.id); !status)
        return SaveError(Core::ErrorCategory::Validation, "save.invalid_document", "Invalid field actor identity");
      if (Core::Status status = ParseNumberToken(tokens, 2, actor.x, "field.x"); !status)
        return status;
      if (Core::Status status = ParseNumberToken(tokens, 3, actor.y, "field.y"); !status)
        return status;
      const std::optional<Content::FieldDirection> facing = Content::FieldDirectionFromToken(tokens[4].text);
      if (!facing.has_value())
        return SaveError(Core::ErrorCategory::Validation, "save.invalid_document", "Invalid field facing");
      actor.facing = *facing;
      if (Core::Status status = ParseNumberToken(tokens, 5, actor.steps, "field.steps"); !status)
        return status;
      if (document.campaign.field->actors.size() >= limits.maxCollectionItems)
        return limit();
      document.campaign.field->actors.push_back(std::move(actor));
    }
    else if (tag == "field_object")
    {
      if (!hasFieldHeader || !document.campaign.field.has_value() || tokens.size() != 5u)
        return malformed("field_object requires id, x, y and solid flag");
      Field::FieldObjectSnapshot object;
      if (Core::Status status = Field::FieldObjectID::Parse(tokens[1].text, object.id); !status)
        return SaveError(Core::ErrorCategory::Validation, "save.invalid_document", "Invalid field object identity");
      if (Core::Status status = ParseNumberToken(tokens, 2, object.x, "field.x"); !status)
        return status;
      if (Core::Status status = ParseNumberToken(tokens, 3, object.y, "field.y"); !status)
        return status;
      if (Core::Status status = ParseBoolTokenChecked(tokens, 4, object.solid, "field.solid"); !status)
        return status;
      if (document.campaign.field->objects.size() >= limits.maxCollectionItems)
        return limit();
      document.campaign.field->objects.push_back(std::move(object));
    }
    else if (tag == "field_persistent_actor")
    {
      if (!hasFieldHeader || !document.campaign.field.has_value() || tokens.size() != 3u)
        return malformed("field_persistent_actor requires id and left-play flag");
      Field::FieldPersistentActorSnapshot actor;
      if (Core::Status status = Field::FieldActorID::Parse(tokens[1].text, actor.id); !status)
        return SaveError(Core::ErrorCategory::Validation, "save.invalid_document", "Invalid field actor identity");
      if (Core::Status status = ParseBoolTokenChecked(tokens, 2, actor.leftPlay, "field.left_play"); !status)
        return status;
      if (document.campaign.field->persistentActors.size() >= limits.maxCollectionItems)
        return limit();
      document.campaign.field->persistentActors.push_back(std::move(actor));
    }
    else if (tag == "field_persistent_object")
    {
      if (!hasFieldHeader || !document.campaign.field.has_value() || tokens.size() != 4u)
        return malformed("field_persistent_object requires id, solid and left-play flags");
      Field::FieldPersistentObjectSnapshot object;
      if (Core::Status status = Field::FieldObjectID::Parse(tokens[1].text, object.id); !status)
        return SaveError(Core::ErrorCategory::Validation, "save.invalid_document", "Invalid field object identity");
      if (Core::Status status = ParseBoolTokenChecked(tokens, 2, object.solid, "field.solid"); !status)
        return status;
      if (Core::Status status = ParseBoolTokenChecked(tokens, 3, object.leftPlay, "field.left_play"); !status)
        return status;
      if (document.campaign.field->persistentObjects.size() >= limits.maxCollectionItems)
        return limit();
      document.campaign.field->persistentObjects.push_back(std::move(object));
    }
    else if (tag == "battle_roster")
    {
      if (!hasSimState || tokens.size() < 5u)
        return malformed("battle_roster requires character, experience, level, count and equipment");
      Battle::BattleCampaignState::RosterEntry entry;
      if (Core::Status status = ParseContentIDToken(tokens, 1, entry.character, "roster.character"); !status)
        return status;
      if (Core::Status status = ParseNumberToken(tokens, 2, entry.experience, "roster.experience"); !status)
        return status;
      if (Core::Status status = ParseNumberToken(tokens, 3, entry.level, "roster.level"); !status)
        return status;
      std::uint64_t count = 0;
      if (!ParseU64Token(tokens[4].text, count) || count > limits.maxCollectionItems || tokens.size() != 5u + count)
        return malformed("battle_roster equipment count does not match token count");
      for (std::uint64_t equipmentIndex = 0; equipmentIndex < count; ++equipmentIndex)
      {
        Content::ContentID equipment;
        if (Core::Status status =
              ParseContentIDToken(tokens, static_cast<std::size_t>(5u + equipmentIndex), equipment, "roster.equipment");
            !status)
          return status;
        entry.equipment.push_back(std::move(equipment));
      }
      if (document.campaign.battle.roster.size() >= limits.maxCollectionItems)
        return limit();
      document.campaign.battle.roster.push_back(std::move(entry));
    }
    else if (tag == "battle_applied")
    {
      if (!hasSimState || tokens.size() != 2u)
        return malformed("battle_applied requires one token");
      if (document.campaign.battle.appliedOutcomes.size() >= limits.maxCollectionItems)
        return limit();
      document.campaign.battle.appliedOutcomes.push_back(tokens[1].text);
    }
    else if (tag == "battle_counter")
    {
      if (!hasSimState || tokens.size() != 3u)
        return malformed("battle_counter requires identity and total");
      Content::ContentID id;
      if (Core::Status status = ParseContentIDToken(tokens, 1, id, "battle_counter"); !status)
        return status;
      std::int64_t total = 0;
      if (Core::Status status = ParseNumberToken(tokens, 2, total, "battle_counter.total"); !status)
        return status;
      if (document.campaign.battle.counterTotals.size() >= limits.maxCollectionItems)
        return limit();
      document.campaign.battle.counterTotals.emplace_back(std::move(id), total);
    }
    else if (tag == "battle_flag")
    {
      if (!hasSimState || tokens.size() != 3u)
        return malformed("battle_flag requires identity and value");
      Content::ContentID id;
      if (Core::Status status = ParseContentIDToken(tokens, 1, id, "battle_flag"); !status)
        return status;
      bool value = false;
      if (Core::Status status = ParseBoolTokenChecked(tokens, 2, value, "battle_flag.value"); !status)
        return status;
      if (document.campaign.battle.flagValues.size() >= limits.maxCollectionItems)
        return limit();
      document.campaign.battle.flagValues.emplace_back(std::move(id), value);
    }
    else if (tag == "event_runtime")
    {
      if (hasEventRuntimeFlag || tokens.size() != 2u)
        return malformed("event_runtime requires one boolean flag");
      if (Core::Status status = ParseBoolTokenChecked(tokens, 1, document.campaign.hasEventRuntime, "event_runtime");
          !status)
        return status;
      hasEventRuntimeFlag = true;
    }
    else if (tag == "event_next")
    {
      if (!hasEventRuntimeFlag || hasEventNext || tokens.size() != 2u)
        return malformed("event_next requires event_runtime and one identity");
      if (Core::Status status = ParseNumberToken(tokens, 1, document.campaign.eventRuntime.nextContextID, tag); !status)
        return status;
      hasEventNext = true;
    }
    else if (tag == "event_context")
    {
      if (!hasEventNext || tokens.size() != 19u)
        return malformed("event_context requires 18 fields after tag");
      if (document.campaign.eventRuntime.contexts.size() >= limits.maxEventContexts)
        return limit();
      Scripting::EventContextSnapshot entry;
      if (Core::Status status = ParseNumberToken(tokens, 1, entry.id, "event.id"); !status)
        return status;
      if (!ValidContextStateToken(tokens[2].text, entry.state))
        return SaveError(Core::ErrorCategory::Validation, "save.invalid_document", "Invalid event context state");
      if (Core::Status status = ParseContentIDToken(tokens, 3, entry.eventID, "event.event_id"); !status)
        return status;
      if (Core::Status status = ParseContentIDToken(tokens, 4, entry.scriptID, "event.script_id"); !status)
        return status;
      if (Core::Status status = ParseRequiredString(tokens, 5, entry.trigger, limits.maxStringBytes, "event.trigger");
          !status)
        return status;
      if (Core::Status status = ParseBoolTokenChecked(tokens, 6, entry.hasActor, "event.has_actor"); !status)
        return status;
      if (!tokens[7].text.empty())
      {
        std::uint64_t actorIndex = 0;
        if (!ParseU64Token(tokens[7].text, actorIndex))
          return SaveError(Core::ErrorCategory::Validation, "save.invalid_number", "Invalid event actor ordinal");
        entry.actorRecordIndex = actorIndex;
      }
      if (Core::Status status = ParseNumberToken(tokens, 8, entry.createdTick, "event.created_tick"); !status)
        return status;
      if (Core::Status status = ParseNumberToken(tokens, 9, entry.waitDeadline, "event.wait_deadline"); !status)
        return status;
      if (Core::Status status = ParseNumberToken(tokens, 10, entry.nestingDepth, "event.nesting_depth"); !status)
        return status;
      if (Core::Status status = ParseNumberToken(tokens, 11, entry.capabilities, "event.capabilities"); !status)
        return status;
      if (Core::Status status = ParseNumberToken(tokens, 12, entry.resumes, "event.resumes"); !status)
        return status;
      if (Core::Status status = ParseNumberToken(tokens, 13, entry.safepointsTotal, "event.safepoints"); !status)
        return status;
      if (Core::Status status = ParseNumberToken(tokens, 14, entry.hostCalls, "event.host_calls"); !status)
        return status;
      if (Core::Status status =
            ParseRequiredString(tokens, 15, entry.diagnosticCode, limits.maxStringBytes, "event.diagnostic_code");
          !status)
        return status;
      if (Core::Status status =
            ParseRequiredString(tokens, 16, entry.diagnosticMessage, limits.maxStringBytes, "event.diagnostic_message");
          !status)
        return status;
      if (Core::Status status = ParseNumberToken(tokens, 17, entry.diagnosticLine, "event.diagnostic_line"); !status)
        return status;
      if (Core::Status status = ParseNumberToken(tokens, 17 + 1u, entry.ledgerHash, "event.ledger_hash"); !status)
        return status;
      document.campaign.eventRuntime.contexts.push_back(std::move(entry));
    }
    else if (tag == "presentation")
    {
      if (hasPresentation || tokens.size() != 4u)
        return malformed("presentation requires show, locale and focus");
      if (!tokens[1].text.empty())
      {
        Content::ContentID show;
        if (Core::Status status = ParseContentIDToken(tokens, 1, show, "presentation.show"); !status)
          return status;
        document.campaign.presentationShow = show;
      }
      if (Core::Status status = ParseRequiredString(tokens, 2, document.campaign.presentationLocale,
                                                    limits.maxStringBytes, "presentation.locale");
          !status)
        return status;
      if (Core::Status status = ParseRequiredString(tokens, 3, document.campaign.presentationFocus,
                                                    limits.maxStringBytes, "presentation.focus");
          !status)
        return status;
      hasPresentation = true;
    }
    else if (tag == "field_interaction")
    {
      if (hasFieldInteraction || tokens.size() != 4u)
        return malformed("field_interaction requires accepted flag, reason and context");
      bool accepted = false;
      if (Core::Status status = ParseBoolTokenChecked(tokens, 1, accepted, "field_interaction.accepted"); !status)
        return status;
      document.campaign.lastFieldInteraction.accepted = accepted;
      if (Core::Status status = ParseRequiredString(tokens, 2, document.campaign.lastFieldInteraction.reason,
                                                    limits.maxStringBytes, "field_interaction.reason");
          !status)
        return status;
      if (Core::Status status =
            ParseNumberToken(tokens, 3, document.campaign.lastFieldInteraction.context, "field_interaction.context");
          !status)
        return status;
      hasFieldInteraction = true;
    }
    else if (tag == "end_campaign")
    {
      if (hasEndCampaign || tokens.size() != 1u)
        return malformed("end_campaign must appear once with no arguments");
      hasEndCampaign = true;
    }
    else if (tag == "namespace")
    {
      if (!hasEndCampaign || (tokens.size() != 5u && tokens.size() != 6u))
        return malformed(
          "namespace requires namespace, owner, schema version, state and optional owner version "
          "after end_campaign");
      NamespaceSection section;
      if (Core::Status status = ParseNamespaceToken(tokens, 1, section.nameSpace, "namespace"); !status)
        return status;
      if (Core::Status status = ParsePackageIDToken(tokens, 2, section.ownerPackage, "namespace.owner"); !status)
        return status;
      if (Core::Status status = ParseNumberToken(tokens, 3, section.schemaVersion, "namespace.schema_version"); !status)
        return status;
      if (!ValidSectionStateToken(tokens[4].text, section.state))
        return SaveError(Core::ErrorCategory::Validation, "save.invalid_document", "Invalid namespace section state");
      if (tokens.size() == 6u)
      {
        Content::PackageVersion version;
        if (Core::Status status = ParsePackageVersionToken(tokens, 5, version, "namespace.owner_version"); !status)
          return status;
        section.ownerPackageVersion = version;
      }
      if (document.sections.size() >= limits.maxSections)
        return limit();
      document.sections.push_back(std::move(section));
      currentSection = document.sections.size() - 1u;
    }
    else if (tag == "ns_field")
    {
      if (currentSection == std::numeric_limits<std::size_t>::max() || tokens.size() != 4u)
        return malformed("ns_field requires a preceding namespace and name, type, value");
      NamespaceSection& section = document.sections[currentSection];
      if (section.fields.size() >= limits.maxFieldsPerSection)
        return limit();
      NamespaceField field;
      if (Core::Status status =
            ParseRequiredString(tokens, 1, field.name, Content::PersistenceFieldNameLength, "ns_field.name");
          !status)
        return status;
      Content::PersistenceFieldType type = Content::PersistenceFieldType::Integer;
      if (!ValidFieldTypeToken(tokens[2].text, type))
        return SaveError(Core::ErrorCategory::Validation, "save.invalid_section_payload",
                         "Unknown namespaced field type token");
      switch (type)
      {
        case Content::PersistenceFieldType::Integer:
        {
          std::int64_t value = 0;
          if (Core::Status status = ParseNumberToken(tokens, 3, value, "ns_field.value"); !status)
            return status;
          field.value = value;
          break;
        }
        case Content::PersistenceFieldType::Boolean:
        {
          bool value = false;
          if (Core::Status status = ParseBoolTokenChecked(tokens, 3, value, "ns_field.value"); !status)
            return status;
          field.value = value;
          break;
        }
        case Content::PersistenceFieldType::Text:
        {
          std::string value;
          if (Core::Status status = ParseRequiredString(tokens, 3, value, limits.maxStringBytes, "ns_field.value");
              !status)
            return status;
          field.value = std::move(value);
          break;
        }
        case Content::PersistenceFieldType::Reference:
        {
          Content::ContentID value;
          if (Core::Status status = ParseContentIDToken(tokens, 3, value, "ns_field.value"); !status)
            return status;
          field.value = std::move(value);
          break;
        }
      }
      section.fields.push_back(std::move(field));
    }
    else
    {
      return MalformedError("save.unknown_tag",
                            "Save line " + std::to_string(lineIndex + 1u) + ": unknown tag '" + tag + "'");
    }
  }
  if (!hasSaveSchema || !hasCampaignSchema || !hasEngineVersion || !hasCampaign || !hasContentRevision ||
      !hasFingerprint || !hasProfile || !hasProfileVersion || !hasGeneration || !hasCampaignRecord || !hasSimState ||
      !hasEventRuntimeFlag || !hasEventNext || !hasPresentation || !hasFieldInteraction || !hasEndCampaign)
    return MalformedError("save.malformed", "Save file is missing one or more required envelope or campaign fields");
  if (hasFieldHeader != document.campaign.field.has_value() ||
      hasFieldWorld != document.campaign.fieldWorld.has_value())
    return MalformedError("save.malformed", "Save field state records are incomplete");
  if (!document.campaign.field.has_value() && (hasFieldWorld || hasFieldHeader))
    return MalformedError("save.malformed", "Save contains field records without field state");
  for (NamespaceSection& section : document.sections)
  {
    if (section.ownerPackageVersion.has_value())
      continue;
    for (const SavePackageRecord& record : document.envelope.packages)
      if (record.id == section.ownerPackage)
      {
        section.ownerPackageVersion = record.version;
        break;
      }
  }
  document.campaign.campaignID = document.envelope.campaignID;
  document.campaign.contentRevision = document.envelope.contentRevision;
  if (Core::Status status = ValidateSaveDocument(document, limits); !status)
    return status;
  out = std::move(document);
  return Core::Status::Ok();
}

Core::Status ValidateSectionAgainstSchema(const NamespaceSection& section,
                                          const Content::PersistenceSchemaDefinition& schema, const SaveLimits& limits)
{
  if (section.nameSpace != schema.nameSpace || section.schemaVersion != schema.version)
    return SaveError(Core::ErrorCategory::Validation, "save.invalid_section_payload",
                     "Namespaced section identity or version does not match schema");
  if (section.fields.size() != schema.fields.size())
    return SaveError(Core::ErrorCategory::Validation, "save.invalid_section_payload",
                     "Namespaced section field set does not match schema version " + std::to_string(schema.version));
  for (std::size_t index = 0; index < schema.fields.size(); ++index)
  {
    const Content::PersistenceFieldDefinition& definition = schema.fields[index];
    const NamespaceField& field = section.fields[index];
    if (field.name != definition.name)
      return SaveError(Core::ErrorCategory::Validation, "save.invalid_section_payload",
                       "Namespaced section field set does not match schema field '" + definition.name + "'");
    const auto typeError = [&]()
    {
      return SaveError(Core::ErrorCategory::Validation, "save.invalid_section_payload",
                       "Namespaced field '" + definition.name + "' has a type incompatible with its schema");
    };
    switch (definition.type)
    {
      case Content::PersistenceFieldType::Integer:
      {
        const auto* value = std::get_if<std::int64_t>(&field.value);
        if (value == nullptr)
          return typeError();
        if (*value < definition.minimum || *value > definition.maximum)
          return SaveError(Core::ErrorCategory::Validation, "save.invalid_section_payload",
                           "Namespaced integer field '" + definition.name + "' is outside schema bounds");
        break;
      }
      case Content::PersistenceFieldType::Boolean:
        if (!std::holds_alternative<bool>(field.value))
          return typeError();
        break;
      case Content::PersistenceFieldType::Text:
      {
        const auto* value = std::get_if<std::string>(&field.value);
        if (value == nullptr)
          return typeError();
        if (value->size() > definition.maxBytes || value->size() > limits.maxStringBytes)
          return LimitError("Namespaced text field '" + definition.name + "' exceeds byte limit");
        if (Core::Status status = ValidatePersistedString(*value, definition.maxBytes, definition.name); !status)
          return status;
        break;
      }
      case Content::PersistenceFieldType::Reference:
      {
        const auto* value = std::get_if<Content::ContentID>(&field.value);
        if (value == nullptr)
          return typeError();
        if (!value->Valid())
          return SaveError(Core::ErrorCategory::Validation, "save.invalid_reference",
                           "Namespaced reference field '" + definition.name + "' is invalid");
        if (value->Family() != definition.referenceFamily)
          return SaveError(Core::ErrorCategory::Validation, "save.incompatible_family",
                           "Namespaced reference field '" + definition.name + "' target family does not match schema");
        break;
      }
    }
  }
  return Core::Status::Ok();
}

Core::Status CreateNamespaceSection(const Content::ResolvedContent& resolved, const Content::PackageCatalog& catalog,
                                    const Content::PackageID& ownerPackage, const Content::ContentNamespace& nameSpace,
                                    std::vector<NamespaceField> fields, NamespaceSection& out, const SaveLimits& limits)
{
  const bool selected =
    std::any_of(resolved.Packages().begin(), resolved.Packages().end(),
                [&ownerPackage](const Content::ResolvedPackageRecord& record) { return record.id == ownerPackage; });
  const Content::ContentPackage* package = catalog.Find(ownerPackage);
  if (!selected || package == nullptr)
    return SaveError(Core::ErrorCategory::Validation, "save.namespace_not_owned",
                     "Package '" + ownerPackage.Value() + "' is not selected in resolved content");
  if (std::find(package->ownedNamespaces.begin(), package->ownedNamespaces.end(), nameSpace) ==
      package->ownedNamespaces.end())
    return SaveError(Core::ErrorCategory::Validation, "save.namespace_not_owned",
                     "Package '" + ownerPackage.Value() + "' does not own namespace '" + nameSpace.Value() + "'");
  const std::uint32_t latest = LatestSchemaVersion(*package, nameSpace);
  if (latest == 0u)
    return SaveError(Core::ErrorCategory::Validation, "save.missing_schema",
                     "Package '" + ownerPackage.Value() + "' declares no persistence schema for namespace '" +
                       nameSpace.Value() + "'");
  const Content::PersistenceSchemaDefinition* schema = FindSchema(*package, nameSpace, latest);
  if (schema == nullptr)
    return SaveError(Core::ErrorCategory::Validation, "save.missing_schema", "Destination schema is unavailable");
  std::sort(fields.begin(), fields.end(),
            [](const NamespaceField& first, const NamespaceField& second) { return first.name < second.name; });
  NamespaceSection section;
  section.nameSpace = nameSpace;
  section.ownerPackage = ownerPackage;
  section.ownerPackageVersion = package->version;
  section.schemaVersion = latest;
  section.state = NamespaceSectionState::Active;
  section.fields = std::move(fields);
  if (Core::Status status = ValidateSectionAgainstSchema(section, *schema, limits); !status)
    return status;
  out = std::move(section);
  return Core::Status::Ok();
}

namespace
{
bool NestedBattleReferenceExists(const Content::BattleProfileDefinition& profile, const Content::ContentID& target,
                                 std::string_view family)
{
  if (family == Content::BattleAttributeFamily)
    return std::any_of(profile.attributes.begin(), profile.attributes.end(),
                       [&target](const Content::BattleAttributeDefinition& entry) { return entry.id == target; });
  if (family == Content::BattleStatusFamily)
    return std::any_of(profile.statuses.begin(), profile.statuses.end(),
                       [&target](const Content::BattleStatusDefinition& entry) { return entry.id == target; });
  if (family == Content::BattleActionFamily)
    return std::any_of(profile.actions.begin(), profile.actions.end(),
                       [&target](const Content::BattleActionDefinition& entry) { return entry.id == target; });
  if (family == Content::BattleEquipmentFamily)
    return std::any_of(profile.equipment.begin(), profile.equipment.end(),
                       [&target](const Content::BattleEquipmentDefinition& entry) { return entry.id == target; });
  if (family == Content::BattleCharacterFamily)
    return std::any_of(profile.characters.begin(), profile.characters.end(),
                       [&target](const Content::BattleCharacterDefinition& entry) { return entry.id == target; });
  if (family == Content::BattleEncounterFamily)
    return std::any_of(profile.encounters.begin(), profile.encounters.end(),
                       [&target](const Content::BattleEncounterDefinition& entry) { return entry.id == target; });
  return false;
}
} // namespace

ReferenceAvailability CheckResolvedReference(const Content::ResolvedContent& resolved,
                                             const Content::ContentReference& reference) noexcept
{
  if (!reference.StructurallyValid() || reference.expectedFamily.Value() != reference.target.Family().Value())
    return ReferenceAvailability::Missing;
  if (const Content::ContentDefinition* definition = resolved.Find(reference.target))
    return Content::DefinitionFamilyName(*definition) == reference.expectedFamily.Value()
             ? ReferenceAvailability::Available
             : ReferenceAvailability::FamilyMismatch;
  for (const Content::ResolvedDefinition& entry : resolved.Definitions())
  {
    const Content::BattleProfileDefinition* profile = std::get_if<Content::BattleProfileDefinition>(&entry.definition);
    if (profile != nullptr && NestedBattleReferenceExists(*profile, reference.target, reference.expectedFamily.Value()))
      return ReferenceAvailability::Available;
  }
  return ReferenceAvailability::Missing;
}

Core::Status RecomputeRequiredReferences(const Campaign::CampaignPersistentState& campaign,
                                         const std::vector<NamespaceSection>& sections,
                                         const Content::ResolvedContent& resolved,
                                         const Content::PackageCatalog& catalog,
                                         std::vector<Content::ContentReference>& out, const SaveLimits& limits)
{
  std::vector<Content::ContentReference> references;
  AddReference(references, Content::CampaignDefinitionFamily, campaign.campaignID);
  AddReference(references, Content::CampaignStageFamily, campaign.currentStage);
  if (campaign.outcome.has_value())
    AddReference(references, Content::CampaignOutcomeFamily, *campaign.outcome);
  for (const Campaign::CampaignStateCounter& counter : campaign.counters)
    AddReference(references, Content::CampaignCounterFamily, counter.id);
  for (const Campaign::CampaignStateFlag& flag : campaign.flags)
    AddReference(references, Content::CampaignFlagFamily, flag.id);
  if (campaign.fieldWorld.has_value())
    AddReference(references, Content::FieldWorldFamily, *campaign.fieldWorld);
  if (campaign.presentationShow.has_value())
    AddReference(references, Content::PresentationShowFamily, *campaign.presentationShow);
  for (const Battle::BattleCampaignState::RosterEntry& entry : campaign.battle.roster)
  {
    AddReference(references, Content::BattleCharacterFamily, entry.character);
    for (const Content::ContentID& equipment : entry.equipment)
      AddReference(references, Content::BattleEquipmentFamily, equipment);
  }
  for (const auto& [id, total] : campaign.battle.counterTotals)
  {
    (void)total;
    AddReference(references, Content::CampaignCounterFamily, id);
  }
  for (const auto& [id, value] : campaign.battle.flagValues)
  {
    (void)value;
    AddReference(references, Content::CampaignFlagFamily, id);
  }
  for (const Scripting::EventContextSnapshot& entry : campaign.eventRuntime.contexts)
  {
    AddReference(references, Content::EventDefinitionFamily, entry.eventID);
    AddReference(references, Content::ScriptDefinitionFamily, entry.scriptID);
  }
  for (const NamespaceSection& section : sections)
  {
    if (section.state != NamespaceSectionState::Active)
      continue;
    const bool selected = std::any_of(resolved.Packages().begin(), resolved.Packages().end(),
                                      [&section](const Content::ResolvedPackageRecord& record)
                                      { return record.id == section.ownerPackage; });
    const Content::ContentPackage* package = catalog.Find(section.ownerPackage);
    if (!selected || package == nullptr)
      return SaveError(Core::ErrorCategory::Validation, "save.namespace_not_owned",
                       "Active namespaced section owner package is not selected in resolved content");
    if (std::find(package->ownedNamespaces.begin(), package->ownedNamespaces.end(), section.nameSpace) ==
        package->ownedNamespaces.end())
      return SaveError(Core::ErrorCategory::Validation, "save.namespace_not_owned",
                       "Active namespaced section namespace is not owned by its package");
    const Content::PersistenceSchemaDefinition* schema = FindSchema(*package, section.nameSpace, section.schemaVersion);
    if (schema == nullptr)
      return SaveError(Core::ErrorCategory::Validation, "save.invalid_section_payload",
                       "Active namespaced section has no matching schema declaration");
    if (Core::Status status = ValidateSectionAgainstSchema(section, *schema, limits); !status)
      return status;
    for (const NamespaceField& field : section.fields)
      if (const auto* reference = std::get_if<Content::ContentID>(&field.value))
      {
        const auto definition = std::find_if(schema->fields.begin(), schema->fields.end(),
                                             [&field](const Content::PersistenceFieldDefinition& candidate)
                                             { return candidate.name == field.name; });
        if (definition == schema->fields.end())
          return SaveError(Core::ErrorCategory::Validation, "save.invalid_section_payload",
                           "Namespaced reference field has no schema declaration");
        references.push_back(Content::ContentReference{definition->referenceFamily, *reference});
      }
  }
  std::sort(references.begin(), references.end(),
            [](const Content::ContentReference& first, const Content::ContentReference& second)
            { return std::tie(first.expectedFamily, first.target) < std::tie(second.expectedFamily, second.target); });
  references.erase(
    std::unique(references.begin(), references.end(),
                [](const Content::ContentReference& first, const Content::ContentReference& second)
                { return first.expectedFamily == second.expectedFamily && first.target == second.target; }),
    references.end());
  if (references.size() > limits.maxReferences)
    return LimitError("Required content references exceed configured limit");
  out = std::move(references);
  return Core::Status::Ok();
}

} // namespace CT::Persistence
