#include "converter_internal.hpp"

#include <algorithm>
#include <iomanip>
#include <sstream>

namespace CT::Conversion
{

Core::Status Fail(Core::ErrorCategory category, std::string code, std::string message)
{
  return Core::Status::Error(category, std::move(code), std::move(message));
}

void InitializeCoverageRows(ConversionReport& report)
{
  if (!report.coverage.empty())
    return;
  const auto add = [&report](const char* family, const char* classification, const char* limitations)
  {
    CoverageRow row;
    row.family = family;
    row.classification = classification;
    row.limitations = limitations;
    report.coverage.push_back(std::move(row));
  };
  add("input_revision", "supported", "none");
  add("field_places", "partial", "coarse_cell_passability,exits_same_world_only");
  add("field_layouts", "partial", "coarse_grid_geometry,tiles_and_slopes_not_converted");
  add("field_exits", "partial", "same_world_single_cell_connections_only,facing_not_converted");
  add("field_chests", "partial", "position_and_persistence_only,rewards_not_mapped,aliased_lists_refused");
  add("dialogue_lists", "supported", "us_dialogue_tables_only");
  add("dialogue_texts", "partial", "plain_glyphs_and_newline_only,controls_pages_names_refused");
  add("field_event_scripts", "partial", "dialogue_presentation_subset_only");
  add("field_event_entries", "partial", "deduplicated_offsets,showing_functions_only,linear_control_flow_only");
  add("enemy_records", "partial", "core_attributes_only,modeled_profile_not_original_formula");
  add("enemy_loot", "refused", "reward_semantics_deferred");
  add("audio_songs", "partial", "metadata_only_no_playback_sequence");
  add("audio_effects", "partial", "metadata_only_no_playback_sequence");
  add("field_palettes", "partial", "palette_metadata_only_no_pixels_or_tiles");
  add("font_glyphs", "partial", "coverage_metadata_only_no_bitmaps");
  add("items", "deferred", "deferred_to_m11_and_evidence_obligations");
  add("techniques", "deferred", "deferred_to_m11_and_evidence_obligations");
  add("battle_formations", "deferred", "deferred_to_m11_and_evidence_obligations");
  add("world_maps", "deferred", "deferred_to_m11_and_evidence_obligations");
  add("menu_text", "deferred", "deferred_to_m11_and_evidence_obligations");
  add("help_text", "deferred", "deferred_to_m11_and_evidence_obligations");
  add("world_text", "deferred", "deferred_to_m11_and_evidence_obligations");
  add("progression_data", "deferred", "deferred_to_m11_and_evidence_obligations");
  add("original_runtime_behavior", "deferred", "runtime_equivalence_not_established");
}

CoverageRow* FindCoverageRow(ConversionReport& report, std::string_view family)
{
  for (CoverageRow& row : report.coverage)
    if (row.family == family)
      return &row;
  return nullptr;
}

void AddDiagnostic(ConversionReport& report, ConversionLimits limits, DiagnosticEntry entry)
{
  if (report.diagnostics.size() < limits.maxDiagnostics)
    report.diagnostics.push_back(std::move(entry));
  else
    report.diagnosticsLimitExceeded = true;
}

void AddProvenance(ConversionReport& report, ConversionLimits limits, ProvenanceEntry entry)
{
  if (report.provenance.size() < limits.maxProvenanceRecords)
    report.provenance.push_back(std::move(entry));
  else
    report.provenanceLimitExceeded = true;
}

ProvenanceEntry MakeSourceProvenance(std::string nativeID, std::string nativeFamily, std::string transformation,
                                     std::string component, std::string evidence, std::string family,
                                     std::string record, std::uint64_t offset, std::uint64_t size,
                                     std::string pointerTable, std::string compressedRange, std::string limitation)
{
  ProvenanceEntry entry;
  entry.nativeID = std::move(nativeID);
  entry.nativeFamily = std::move(nativeFamily);
  entry.origin = "source";
  entry.transformation = std::move(transformation);
  entry.component = std::move(component);
  entry.evidence = std::move(evidence);
  entry.limitation = std::move(limitation);
  entry.source.family = std::move(family);
  entry.source.record = std::move(record);
  entry.source.hasRange = true;
  entry.source.offset = offset;
  entry.source.size = size;
  entry.source.pointerTable = std::move(pointerTable);
  entry.source.compressedRange = std::move(compressedRange);
  return entry;
}

ProvenanceEntry MakeDerivedProvenance(std::string nativeID, std::string nativeFamily, std::string transformation,
                                      std::string component, std::string evidence, std::string family,
                                      std::string record, std::uint64_t offset, std::uint64_t size,
                                      std::string pointerTable, std::string compressedRange, std::string limitation)
{
  ProvenanceEntry entry =
    MakeSourceProvenance(std::move(nativeID), std::move(nativeFamily), std::move(transformation), std::move(component),
                         std::move(evidence), std::move(family), std::move(record), offset, size,
                         std::move(pointerTable), std::move(compressedRange), std::move(limitation));
  entry.origin = "derived";
  return entry;
}

ProvenanceEntry MakeDerivedUnrangedProvenance(std::string nativeID, std::string nativeFamily,
                                              std::string transformation, std::string component, std::string evidence,
                                              std::string family, std::string record, std::string limitation)
{
  ProvenanceEntry entry;
  entry.nativeID = std::move(nativeID);
  entry.nativeFamily = std::move(nativeFamily);
  entry.origin = "derived";
  entry.transformation = std::move(transformation);
  entry.component = std::move(component);
  entry.evidence = std::move(evidence);
  entry.limitation = std::move(limitation);
  entry.source.family = std::move(family);
  entry.source.record = std::move(record);
  return entry;
}

ProvenanceEntry MakeGeneratedProvenance(std::string nativeID, std::string nativeFamily, std::string transformation,
                                        std::string component, std::string evidence, std::string limitation)
{
  ProvenanceEntry entry;
  entry.nativeID = std::move(nativeID);
  entry.nativeFamily = std::move(nativeFamily);
  entry.origin = "generated";
  entry.transformation = std::move(transformation);
  entry.component = std::move(component);
  entry.evidence = std::move(evidence);
  entry.limitation = std::move(limitation);
  return entry;
}

std::string Hex4(std::uint32_t value)
{
  std::ostringstream stream;
  stream << std::uppercase << std::hex << std::setw(4) << std::setfill('0') << (value & 0xFFFFu);
  return stream.str();
}

std::string Hex6(std::uint32_t value)
{
  std::ostringstream stream;
  stream << std::uppercase << std::hex << std::setw(6) << std::setfill('0') << (value & 0xFFFFFFu);
  return stream.str();
}

std::string Number(std::uint64_t value)
{
  return std::to_string(value);
}

std::string PadNumber(std::uint64_t value, std::size_t width)
{
  std::string text = std::to_string(value);
  if (text.size() < width)
    text.insert(0, width - text.size(), '0');
  return text;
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

} // namespace CT::Conversion
