#include "provenance.hpp"

#include "converter_internal.hpp"
#include "rom.hpp"

#include <ct/content/identity.hpp>

#include <algorithm>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace CT::Conversion
{
namespace
{

std::string QuoteValue(std::string_view value)
{
  std::string out = "\"";
  for (const char character : value)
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
  return out;
}

std::string Field(std::string_view key, std::string_view value)
{
  return std::string(key) + "=" + QuoteValue(value);
}

std::string NumberField(std::string_view key, std::uint64_t value)
{
  return std::string(key) + "=" + std::to_string(value);
}

std::vector<std::string_view> SplitLines(std::string_view text)
{
  std::vector<std::string_view> lines;
  std::size_t start = 0;
  while (start <= text.size())
  {
    const std::size_t end = text.find('\n', start);
    const std::string_view line = end == std::string_view::npos ? text.substr(start) : text.substr(start, end - start);
    if (!line.empty() && line.back() == '\r')
      lines.push_back(line.substr(0, line.size() - 1u));
    else
      lines.push_back(line);
    if (end == std::string_view::npos)
      break;
    start = end + 1u;
  }
  return lines;
}

Core::Status ParseKeyValues(std::string_view line, std::map<std::string, std::string>& out)
{
  out.clear();
  std::size_t index = 0;
  while (index < line.size())
  {
    while (index < line.size() && line[index] == ' ')
      ++index;
    if (index >= line.size())
      break;
    const std::size_t keyStart = index;
    while (index < line.size() && line[index] != '=' && line[index] != ' ')
      ++index;
    if (index >= line.size() || line[index] != '=')
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.metadata_format", "metadata field is missing '='");
    const std::string key(line.substr(keyStart, index - keyStart));
    ++index;
    std::string value;
    if (index < line.size() && line[index] == '"')
    {
      ++index;
      bool closed = false;
      while (index < line.size())
      {
        const char character = line[index++];
        if (character == '\\')
        {
          if (index >= line.size())
            return Fail(Core::ErrorCategory::MalformedInput, "conversion.metadata_format",
                        "metadata field has an unterminated escape");
          const char escaped = line[index++];
          if (escaped == 'n')
            value.push_back('\n');
          else if (escaped == '\\' || escaped == '"')
            value.push_back(escaped);
          else
            return Fail(Core::ErrorCategory::MalformedInput, "conversion.metadata_format",
                        "metadata field has an invalid escape");
          continue;
        }
        if (character == '"')
        {
          closed = true;
          break;
        }
        value.push_back(character);
      }
      if (!closed)
        return Fail(Core::ErrorCategory::MalformedInput, "conversion.metadata_format",
                    "metadata field has an unterminated quoted value");
      if (index < line.size() && line[index] != ' ')
        return Fail(Core::ErrorCategory::MalformedInput, "conversion.metadata_format",
                    "metadata quoted value must be followed by a space");
    }
    else
    {
      const std::size_t valueStart = index;
      while (index < line.size() && line[index] != ' ')
        ++index;
      value = std::string(line.substr(valueStart, index - valueStart));
    }
    if (key.empty() || !out.emplace(key, value).second)
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.metadata_format",
                  "metadata field key is empty or duplicated");
    while (index < line.size() && line[index] == ' ')
      ++index;
  }
  return Core::Status::Ok();
}

bool ParseUnsigned(const std::map<std::string, std::string>& fields, std::string_view key, std::uint64_t& out)
{
  const auto iterator = fields.find(std::string(key));
  if (iterator == fields.end() || iterator->second.empty())
    return false;
  if (!std::all_of(iterator->second.begin(), iterator->second.end(),
                   [](char value) { return value >= '0' && value <= '9'; }))
    return false;
  std::uint64_t value = 0;
  for (const char character : iterator->second)
  {
    const std::uint64_t digit = static_cast<std::uint64_t>(character - '0');
    if (value > (std::numeric_limits<std::uint64_t>::max() - digit) / 10u)
      return false;
    value = value * 10u + digit;
  }
  out = value;
  return true;
}

std::string Get(const std::map<std::string, std::string>& fields, std::string_view key)
{
  const auto iterator = fields.find(std::string(key));
  return iterator == fields.end() ? std::string() : iterator->second;
}

bool HasOnlyKeys(const std::map<std::string, std::string>& fields, const std::set<std::string>& allowed,
                 std::string& badKey)
{
  for (const auto& [key, value] : fields)
  {
    static_cast<void>(value);
    if (allowed.count(key) == 0)
    {
      badKey = key;
      return false;
    }
  }
  return true;
}

bool SourceFamilyMatchesNative(std::string_view sourceFamily, std::string_view nativeFamily)
{
  if (sourceFamily == "field_place")
    return nativeFamily == "field.world";
  if (sourceFamily == "field_layout")
    return nativeFamily == "field.world";
  if (sourceFamily == "field_exit")
    return nativeFamily == "field.world";
  if (sourceFamily == "field_chest")
    return nativeFamily == "field.world";
  if (sourceFamily == "dialogue_text")
    return nativeFamily == "presentation.text";
  if (sourceFamily == "field_event_script")
    return nativeFamily == "script.definition" || nativeFamily == "event.definition";
  if (sourceFamily == "enemy_record")
    return nativeFamily == "battle.profile";
  if (sourceFamily == "audio_song" || sourceFamily == "audio_effect")
    return nativeFamily == "presentation.audio";
  if (sourceFamily == "field_palette")
    return nativeFamily == "presentation.visual";
  if (sourceFamily == "font_coverage")
    return nativeFamily == "presentation.font";
  return false;
}

const std::set<std::string>& ValidOrigins()
{
  static const std::set<std::string> Origins = {"source", "derived", "generated"};
  return Origins;
}

const std::set<std::string>& ValidTransformations()
{
  static const std::set<std::string> Transformations = {
    "place_map_v1",
    "layout_coarse_grid_v1",
    "exit_connection_v1",
    "chest_object_v1",
    "dialogue_text_v1",
    "event_function_luau_v1",
    "event_trigger_wrapper_v1",
    "enemy_core_attributes_v1",
    "enemy_profile_scaffold_v1",
    "audio_metadata_v1",
    "palette_visual_v1",
    "font_coverage_v1",
    "campaign_scaffold_v1",
    "presentation_scaffold_v1",
    "battle_rules_scaffold_v1",
  };
  return Transformations;
}

const std::set<std::string>& ValidComponents()
{
  static const std::set<std::string> Components = {
    "payload",          "geometry",        "placement",         "connection",           "text_content",
    "script_behavior",  "trigger_binding", "core_attributes",   "profile_scaffold",     "resource_metadata",
    "palette_metadata", "glyph_coverage",  "campaign_metadata", "presentation_binding", "rules_binding",
    "map_scaffold",
  };
  return Components;
}

} // namespace

Core::Status SerializeProvenance(const ConversionReport& report, std::string& out)
{
  std::string text;
  text += std::string(ProvenanceSchemaVersion) + "\n";
  text += "revision=" + QuoteValue(report.revisionSHA256) + "\n";
  text += "converter=" + QuoteValue(report.converterVersion) + "\n";
  for (const ProvenanceEntry& entry : report.provenance)
  {
    text +=
      "record " + Field("native", entry.nativeID) + " " + Field("native_family", entry.nativeFamily) + " " +
      Field("origin", entry.origin) + " " + Field("transformation", entry.transformation) + " " +
      Field("component", entry.component) + " " + Field("evidence", entry.evidence) + " " +
      Field("limitation", entry.limitation) + " " + Field("source_family", entry.source.family) + " " +
      Field("source_record", entry.source.record) + " " + NumberField("has_range", entry.source.hasRange ? 1u : 0u) +
      " " + NumberField("offset", entry.source.offset) + " " + NumberField("size", entry.source.size) + " " +
      Field("pointer", entry.source.pointerTable) + " " + Field("compressed", entry.source.compressedRange) + "\n";
  }
  out = std::move(text);
  return Core::Status::Ok();
}

Core::Status SerializeCoverage(const ConversionReport& report, std::string& out)
{
  std::string text;
  text += std::string(CoverageSchemaVersion) + "\n";
  for (const CoverageRow& row : report.coverage)
  {
    text += "family " + Field("name", row.family) + " " + NumberField("discovered", row.discovered) + " " +
            NumberField("examined", row.examined) + " " + NumberField("supported", row.supported) + " " +
            NumberField("converted", row.converted) + " " + NumberField("refused", row.refused) + " " +
            NumberField("unsupported", row.unsupported) + " " + NumberField("unexamined", row.unexamined) + " " +
            NumberField("native_records", row.nativeRecords) + " " +
            NumberField("provenance_covered", row.provenanceCovered) + " " + NumberField("validated", row.validated) +
            " " + Field("classification", row.classification) + " " + Field("limitations", row.limitations) + "\n";
  }
  out = std::move(text);
  return Core::Status::Ok();
}

Core::Status SerializeDiagnostics(const ConversionReport& report, std::string& out)
{
  std::string text;
  text += std::string(DiagnosticsSchemaVersion) + "\n";
  text += "revision=" + QuoteValue(report.revisionSHA256) + "\n";
  for (const DiagnosticEntry& entry : report.diagnostics)
  {
    text += "diagnostic " + Field("family", entry.family) + " " + Field("record", entry.record) + " " +
            NumberField("has_range", entry.hasRange ? 1u : 0u) + " " + NumberField("offset", entry.offset) + " " +
            NumberField("size", entry.size) + " " + Field("category", ToString(entry.category)) + " " +
            Field("stage", entry.stage) + " " + Field("native_id", entry.nativeID) + " " +
            NumberField("refused", entry.refused ? 1u : 0u) + " " + Field("detail", entry.detail) + " " +
            Field("limitation", entry.limitation) + "\n";
  }
  out = std::move(text);
  return Core::Status::Ok();
}

Core::Status ParseProvenance(std::string_view text, ConversionLimits limits, ConversionReport& out)
{
  const std::vector<std::string_view> lines = SplitLines(text);
  if (lines.empty() || lines[0] != ProvenanceSchemaVersion)
    return Fail(Core::ErrorCategory::MalformedInput, "conversion.provenance_format",
                "provenance header does not match the supported schema");
  if (lines.size() < 3)
    return Fail(Core::ErrorCategory::MalformedInput, "conversion.provenance_format", "provenance header is incomplete");
  std::map<std::string, std::string> fields;
  Core::Status status = ParseKeyValues(lines[1], fields);
  if (!status)
    return status;
  if (Get(fields, "revision").empty())
    return Fail(Core::ErrorCategory::MalformedInput, "conversion.provenance_format",
                "provenance revision identity is missing");
  const std::string revision = Get(fields, "revision");
  status = ParseKeyValues(lines[2], fields);
  if (!status)
    return status;
  if (Get(fields, "converter").empty())
    return Fail(Core::ErrorCategory::MalformedInput, "conversion.provenance_format",
                "provenance converter version is missing");
  const std::string converter = Get(fields, "converter");
  out.revisionSHA256 = revision;
  out.converterVersion = converter;
  std::vector<ProvenanceEntry> entries;
  for (std::size_t lineIndex = 3; lineIndex < lines.size(); ++lineIndex)
  {
    const std::string_view line = lines[lineIndex];
    if (line.empty())
      continue;
    if (line.size() < 7 || line.substr(0, 7) != "record ")
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.provenance_format",
                  "provenance line does not start with a record");
    status = ParseKeyValues(line.substr(7), fields);
    if (!status)
      return status;
    std::string badKey;
    static const std::set<std::string> Allowed = {
      "native",        "native_family", "origin",    "transformation", "component", "evidence", "limitation",
      "source_family", "source_record", "has_range", "offset",         "size",      "pointer",  "compressed"};
    if (!HasOnlyKeys(fields, Allowed, badKey))
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.provenance_format",
                  "provenance record has an unknown field");
    ProvenanceEntry entry;
    entry.nativeID = Get(fields, "native");
    entry.nativeFamily = Get(fields, "native_family");
    entry.origin = Get(fields, "origin");
    entry.transformation = Get(fields, "transformation");
    entry.component = Get(fields, "component");
    entry.evidence = Get(fields, "evidence");
    entry.limitation = Get(fields, "limitation");
    entry.source.family = Get(fields, "source_family");
    entry.source.record = Get(fields, "source_record");
    entry.source.pointerTable = Get(fields, "pointer");
    entry.source.compressedRange = Get(fields, "compressed");
    std::uint64_t rangeFlag = 0;
    std::uint64_t offset = 0;
    std::uint64_t size = 0;
    if (!ParseUnsigned(fields, "has_range", rangeFlag) || rangeFlag > 1u || !ParseUnsigned(fields, "offset", offset) ||
        !ParseUnsigned(fields, "size", size))
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.provenance_format",
                  "provenance source range fields are malformed");
    entry.source.hasRange = rangeFlag == 1u;
    entry.source.offset = offset;
    entry.source.size = size;
    entries.push_back(std::move(entry));
    if (entries.size() > limits.maxProvenanceRecords)
      return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.provenance_limit",
                  "provenance record count exceeds the configured limit");
  }
  out.provenance = std::move(entries);
  return Core::Status::Ok();
}

Core::Status ParseCoverage(std::string_view text, ConversionLimits limits, ConversionReport& out)
{
  const std::vector<std::string_view> lines = SplitLines(text);
  if (lines.empty() || lines[0] != CoverageSchemaVersion)
    return Fail(Core::ErrorCategory::MalformedInput, "conversion.coverage_format",
                "coverage header does not match the supported schema");
  std::vector<CoverageRow> rows;
  std::map<std::string, std::string> fields;
  for (std::size_t lineIndex = 1; lineIndex < lines.size(); ++lineIndex)
  {
    const std::string_view line = lines[lineIndex];
    if (line.empty())
      continue;
    if (line.size() < 7 || line.substr(0, 7) != "family ")
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.coverage_format",
                  "coverage line does not start with a family");
    Core::Status status = ParseKeyValues(line.substr(7), fields);
    if (!status)
      return status;
    std::string badKey;
    static const std::set<std::string> Allowed = {
      "name",       "discovered",     "examined",           "supported", "converted",      "refused",    "unsupported",
      "unexamined", "native_records", "provenance_covered", "validated", "classification", "limitations"};
    if (!HasOnlyKeys(fields, Allowed, badKey))
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.coverage_format",
                  "coverage row has an unknown field");
    CoverageRow row;
    row.family = Get(fields, "name");
    row.classification = Get(fields, "classification");
    row.limitations = Get(fields, "limitations");
    std::uint64_t values[10]{};
    const char* names[10] = {"discovered",  "examined",   "supported",      "converted",          "refused",
                             "unsupported", "unexamined", "native_records", "provenance_covered", "validated"};
    for (std::size_t index = 0; index < 10u; ++index)
      if (!ParseUnsigned(fields, names[index], values[index]))
        return Fail(Core::ErrorCategory::MalformedInput, "conversion.coverage_format",
                    "coverage count field is malformed");
    row.discovered = values[0];
    row.examined = values[1];
    row.supported = values[2];
    row.converted = values[3];
    row.refused = values[4];
    row.unsupported = values[5];
    row.unexamined = values[6];
    row.nativeRecords = values[7];
    row.provenanceCovered = values[8];
    row.validated = values[9];
    rows.push_back(std::move(row));
    if (rows.size() > limits.maxFamilyRecords)
      return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.coverage_limit",
                  "coverage row count exceeds the configured limit");
  }
  out.coverage = std::move(rows);
  return Core::Status::Ok();
}

Core::Status ParseDiagnostics(std::string_view text, ConversionLimits limits, ConversionReport& out)
{
  const std::vector<std::string_view> lines = SplitLines(text);
  if (lines.empty() || lines[0] != DiagnosticsSchemaVersion)
    return Fail(Core::ErrorCategory::MalformedInput, "conversion.diagnostics_format",
                "diagnostics header does not match the supported schema");
  if (lines.size() < 2)
    return Fail(Core::ErrorCategory::MalformedInput, "conversion.diagnostics_format",
                "diagnostics revision header is missing");
  std::map<std::string, std::string> fields;
  Core::Status status = ParseKeyValues(lines[1], fields);
  if (!status)
    return status;
  if (Get(fields, "revision").empty())
    return Fail(Core::ErrorCategory::MalformedInput, "conversion.diagnostics_format",
                "diagnostics revision identity is missing");
  out.revisionSHA256 = Get(fields, "revision");
  std::vector<DiagnosticEntry> entries;
  for (std::size_t lineIndex = 2; lineIndex < lines.size(); ++lineIndex)
  {
    const std::string_view line = lines[lineIndex];
    if (line.empty())
      continue;
    if (line.size() < 11 || line.substr(0, 11) != "diagnostic ")
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.diagnostics_format",
                  "diagnostic line does not start with a diagnostic");
    status = ParseKeyValues(line.substr(11), fields);
    if (!status)
      return status;
    std::string badKey;
    static const std::set<std::string> Allowed = {"family", "record",    "has_range", "offset", "size",      "category",
                                                  "stage",  "native_id", "refused",   "detail", "limitation"};
    if (!HasOnlyKeys(fields, Allowed, badKey))
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.diagnostics_format",
                  "diagnostic has an unknown field");
    DiagnosticEntry entry;
    entry.family = Get(fields, "family");
    entry.record = Get(fields, "record");
    entry.stage = Get(fields, "stage");
    entry.nativeID = Get(fields, "native_id");
    entry.detail = Get(fields, "detail");
    entry.limitation = Get(fields, "limitation");
    const std::string category = Get(fields, "category");
    bool matchedCategory = false;
    for (int value = 0; value <= static_cast<int>(DiagnosticCategory::InternalDefect); ++value)
    {
      const DiagnosticCategory candidate = static_cast<DiagnosticCategory>(value);
      if (category == ToString(candidate))
      {
        entry.category = candidate;
        matchedCategory = true;
        break;
      }
    }
    if (!matchedCategory)
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.diagnostics_format",
                  "diagnostic category token is unknown");
    std::uint64_t rangeFlag = 0;
    std::uint64_t offset = 0;
    std::uint64_t size = 0;
    std::uint64_t refused = 0;
    if (!ParseUnsigned(fields, "has_range", rangeFlag) || rangeFlag > 1u || !ParseUnsigned(fields, "offset", offset) ||
        !ParseUnsigned(fields, "size", size) || !ParseUnsigned(fields, "refused", refused) || refused > 1u)
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.diagnostics_format",
                  "diagnostic range or refusal field is malformed");
    entry.hasRange = rangeFlag == 1u;
    entry.offset = offset;
    entry.size = size;
    entry.refused = refused == 1u;
    entries.push_back(std::move(entry));
    if (entries.size() > limits.maxDiagnostics)
      return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.diagnostics_limit",
                  "diagnostic count exceeds the configured limit");
  }
  out.diagnostics = std::move(entries);
  return Core::Status::Ok();
}

Core::Status ValidateProvenanceCoverage(const ConversionReport& report, const std::set<std::string>& nativeIDs,
                                        ConversionLimits limits)
{
  if (report.revisionSHA256.size() != 64u ||
      !std::all_of(report.revisionSHA256.begin(), report.revisionSHA256.end(), [](char character)
                   { return (character >= '0' && character <= '9') || (character >= 'a' && character <= 'f'); }))
    return Fail(Core::ErrorCategory::Validation, "conversion.provenance_revision",
                "provenance revision identity is not a lower-case SHA-256 digest");
  if (report.converterVersion.empty())
    return Fail(Core::ErrorCategory::Validation, "conversion.provenance_converter",
                "provenance converter version is missing");
  if (report.provenance.size() > limits.maxProvenanceRecords)
    return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.provenance_limit",
                "provenance record count exceeds the configured limit");
  std::set<std::string> seenNative;
  std::set<std::string> coveredNative;
  std::map<std::string, std::uint64_t> sourceFamilyCounts;
  std::map<std::string, std::uint64_t> nativeFamilyCounts;
  for (const ProvenanceEntry& entry : report.provenance)
  {
    if (entry.nativeID.empty() || nativeIDs.count(entry.nativeID) == 0)
      return Fail(Core::ErrorCategory::Validation, "conversion.provenance_identity",
                  "provenance references an unresolved native identity");
    CT::Content::ContentID parsedID;
    if (Core::Status idStatus = CT::Content::ContentID::Parse(entry.nativeID, parsedID); !idStatus)
      return Fail(Core::ErrorCategory::Validation, "conversion.provenance_identity",
                  "provenance native identity is not canonical");
    if (parsedID.Family().Value() != entry.nativeFamily)
      return Fail(Core::ErrorCategory::Validation, "conversion.provenance_family",
                  "provenance native family does not match its native identity");
    if (entry.nativeFamily.empty() || entry.transformation.empty() || entry.component.empty() || entry.evidence.empty())
      return Fail(Core::ErrorCategory::Validation, "conversion.provenance_incomplete",
                  "provenance entry is missing required semantic fields");
    if (ValidOrigins().count(entry.origin) == 0)
      return Fail(Core::ErrorCategory::Validation, "conversion.provenance_origin",
                  "provenance origin classification is invalid");
    if (ValidTransformations().count(entry.transformation) == 0)
      return Fail(Core::ErrorCategory::Validation, "conversion.provenance_transformation",
                  "provenance transformation identity is invalid");
    if (ValidComponents().count(entry.component) == 0)
      return Fail(Core::ErrorCategory::Validation, "conversion.provenance_component",
                  "provenance semantic component is invalid");
    if (entry.origin == "generated")
    {
      if (entry.source.hasRange || !entry.source.family.empty() || !entry.source.record.empty())
        return Fail(Core::ErrorCategory::Validation, "conversion.provenance_generated_source",
                    "generated provenance must not claim an original source record or range");
    }
    else
    {
      if (entry.source.family.empty() || entry.source.record.empty())
        return Fail(Core::ErrorCategory::Validation, "conversion.provenance_source",
                    "source provenance must identify a source family and record");
      if (entry.origin == "source" && !entry.source.hasRange)
        return Fail(Core::ErrorCategory::Validation, "conversion.provenance_range",
                    "source provenance must carry a source byte range");
      if (entry.source.hasRange)
      {
        if (entry.source.size == 0 || entry.source.offset > AuthorizedRevisionBytes ||
            entry.source.size > AuthorizedRevisionBytes - entry.source.offset)
          return Fail(Core::ErrorCategory::Validation, "conversion.provenance_range",
                      "provenance source range is outside the identified image");
      }
      if (!SourceFamilyMatchesNative(entry.source.family, entry.nativeFamily))
        return Fail(Core::ErrorCategory::Validation, "conversion.provenance_family",
                    "source family and native family mapping are inconsistent");
      if (entry.origin == "derived" && entry.source.hasRange == false && entry.source.family != "font_coverage")
        return Fail(Core::ErrorCategory::Validation, "conversion.provenance_range",
                    "derived provenance without a source range is not allowed for this family");
    }
    seenNative.insert(entry.nativeID);
    coveredNative.insert(entry.nativeID);
    nativeFamilyCounts[entry.nativeFamily] += 1u;
    if (!entry.source.family.empty())
      sourceFamilyCounts[entry.source.family] += 1u;
  }
  for (const std::string& nativeID : nativeIDs)
    if (coveredNative.count(nativeID) == 0)
      return Fail(Core::ErrorCategory::Validation, "conversion.provenance_missing",
                  "native definition lacks required provenance: " + nativeID);
  if (report.coverage.empty())
    return Fail(Core::ErrorCategory::Validation, "conversion.coverage_missing", "coverage report has no family rows");
  std::set<std::string> families;
  for (const CoverageRow& row : report.coverage)
  {
    if (row.family.empty() || !families.insert(row.family).second)
      return Fail(Core::ErrorCategory::Validation, "conversion.coverage_format",
                  "coverage family names are empty or duplicated");
    if (row.examined > row.discovered || row.converted > row.supported || row.supported > row.examined ||
        row.converted + row.refused + row.unsupported > row.examined || row.examined + row.unexamined > row.discovered)
      return Fail(Core::ErrorCategory::Validation, "conversion.coverage_inconsistent",
                  "coverage counts are inconsistent for family '" + row.family + "'");
    if (row.provenanceCovered > row.nativeRecords || row.validated > row.nativeRecords)
      return Fail(Core::ErrorCategory::Validation, "conversion.coverage_inconsistent",
                  "coverage native provenance counts exceed native records for family '" + row.family + "'");
    if (row.classification.empty())
      return Fail(Core::ErrorCategory::Validation, "conversion.coverage_classification",
                  "coverage row classification is missing");
  }
  static const std::set<std::string> RequiredFamilies = {
    "input_revision",      "field_places",      "field_layouts",    "field_exits",
    "field_chests",        "dialogue_lists",    "dialogue_texts",   "field_event_scripts",
    "field_event_entries", "enemy_records",     "enemy_loot",       "audio_songs",
    "audio_effects",       "field_palettes",    "font_glyphs",      "items",
    "techniques",          "battle_formations", "world_maps",       "menu_text",
    "help_text",           "world_text",        "progression_data", "original_runtime_behavior",
  };
  for (const std::string& family : RequiredFamilies)
    if (families.count(family) == 0)
      return Fail(Core::ErrorCategory::Validation, "conversion.coverage_missing",
                  "coverage report omits required source family '" + family + "'");
  return Core::Status::Ok();
}

} // namespace CT::Conversion
