#include "converter.hpp"
#include "converter_internal.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace CT::Conversion
{
namespace
{

constexpr std::array<std::string_view, 84> GlyphMap = {
  "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N", "O", "P", "Q", "R", "S", "T", "U",
  "V", "W", "X", "Y", "Z", "a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m", "n", "o", "p",
  "q", "r", "s", "t", "u", "v", "w", "x", "y", "z", "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "!",
  "?", "/", "“", "”", ":", "&", "(", ")", "’", ".", ",", "=", "-", "+", "%", "♪", " ", "♡", "…", "∞", "#",
};

bool IsResourceExhausted(const Core::Status& status)
{
  for (const Core::Diagnostic& diagnostic : status.Diagnostics())
    if (diagnostic.category == Core::ErrorCategory::ResourceExhausted)
      return true;
  return false;
}

bool IsOperandControl(std::uint8_t code) noexcept
{
  return code == 1u || code == 2u || code == 3u || code == 0x12u;
}

Core::Status ReadTextBytes(const ROMReader& reader, std::uint32_t address, std::size_t maxBytes,
                           std::vector<std::uint8_t>& out, std::uint64_t& outOffset)
{
  out.clear();
  std::uint64_t offset = 0;
  if (Core::Status status = reader.TranslateAddress(address, offset); !status)
    return status;
  outOffset = offset;
  std::uint32_t current = address;
  while (true)
  {
    if (out.size() >= maxBytes)
      return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.text_length_limit",
                  "dialogue text exceeds the configured byte limit");
    std::uint8_t code = 0;
    if (Core::Status status = reader.ReadAddressU8(current, code); !status)
      return status;
    out.push_back(code);
    ++current;
    if (code == 0u)
      return Core::Status::Ok();
    if (IsOperandControl(code))
    {
      if (out.size() >= maxBytes)
        return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.text_length_limit",
                    "dialogue text control operand exceeds the configured byte limit");
      std::uint8_t operand = 0;
      if (Core::Status status = reader.ReadAddressU8(current, operand); !status)
        return status;
      out.push_back(operand);
      ++current;
    }
  }
}

bool DecodePlainText(const std::vector<std::uint8_t>& raw, const std::vector<std::vector<std::uint8_t>>& commonWords,
                     std::string& out, std::size_t& budget, unsigned depth, bool requireTerminator, std::string& reason)
{
  if (depth > 8u)
  {
    reason = "nested common-word expansion depth exceeds the supported bound";
    return false;
  }
  std::size_t index = 0;
  bool terminated = false;
  while (index < raw.size())
  {
    const std::uint8_t code = raw[index++];
    if (code == 0u)
    {
      terminated = true;
      break;
    }
    if (IsOperandControl(code))
    {
      reason = "unsupported text control code 0x" + Hex4(code);
      return false;
    }
    if (code == 6u)
    {
      if (budget == 0)
      {
        reason = "decoded text exceeds the configured byte limit";
        return false;
      }
      out.push_back('\n');
      --budget;
      continue;
    }
    if (code >= 0xA0u)
    {
      const std::uint32_t glyph = static_cast<std::uint32_t>(code - 0xA0u);
      if (glyph >= GlyphMap.size())
      {
        reason = "unknown glyph code 0x" + Hex4(code);
        return false;
      }
      const std::string_view value = GlyphMap[glyph];
      if (value.size() > budget)
      {
        reason = "decoded text exceeds the configured byte limit";
        return false;
      }
      out.append(value);
      budget -= value.size();
      continue;
    }
    if (code >= 0x21u)
    {
      const std::size_t wordIndex = static_cast<std::size_t>(code - 0x21u);
      if (wordIndex >= commonWords.size())
      {
        reason = "common-word reference " + Number(wordIndex) + " is outside the recovered table";
        return false;
      }
      if (!DecodePlainText(commonWords[wordIndex], commonWords, out, budget, depth + 1u, false, reason))
        return false;
      continue;
    }
    reason = "unsupported text control code 0x" + Hex4(code);
    return false;
  }
  if (requireTerminator && !terminated)
  {
    reason = "dialogue text has no valid terminator before the scan limit";
    return false;
  }
  return true;
}

Core::Status ReadCommonWords(const ROMReader& reader, ConversionLimits limits,
                             std::vector<std::vector<std::uint8_t>>& out)
{
  out.clear();
  const ConversionDescriptor& descriptor = reader.Descriptor();
  const std::uint32_t commonWordTable = descriptor.commonWordTableAddress;
  const std::uint32_t bank = commonWordTable & 0xFF0000u;
  std::uint32_t first = 0x10000u;
  const std::size_t maxEntries =
    std::min<std::size_t>({limits.maxPointerEntries, limits.maxFamilyRecords, descriptor.commonWordLimit});
  for (std::size_t index = 0; index < maxEntries; ++index)
  {
    const std::uint32_t tableOffset = (commonWordTable & 0xFFFFu) + static_cast<std::uint32_t>(index * 2u);
    if (tableOffset >= first)
      break;
    std::uint16_t pointer = 0;
    if (Core::Status status =
          reader.ReadAddressU16LE(commonWordTable + static_cast<std::uint32_t>(index * 2u), pointer);
        !status)
      return status;
    if (pointer < first)
      first = pointer;
    const std::uint32_t wordAddress = bank | pointer;
    std::uint8_t letterCount = 0;
    if (Core::Status status = reader.ReadAddressU8(wordAddress, letterCount); !status)
      return status;
    std::vector<std::uint8_t> bytes;
    std::uint32_t at = wordAddress + 1u;
    for (std::uint32_t letter = 0; letter < letterCount; ++letter)
    {
      std::uint8_t code = 0;
      if (Core::Status status = reader.ReadAddressU8(at, code); !status)
        return status;
      bytes.push_back(code);
      ++at;
      if (IsOperandControl(code))
      {
        std::uint8_t operand = 0;
        if (Core::Status status = reader.ReadAddressU8(at, operand); !status)
          return status;
        bytes.push_back(operand);
        ++at;
      }
      if (bytes.size() > limits.maxTextBytes)
        return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.common_word_limit",
                    "common-word entry exceeds the configured byte limit");
    }
    out.push_back(std::move(bytes));
  }
  return Core::Status::Ok();
}

std::string_view LayoutLimitationToken(std::string_view code) noexcept
{
  if (code == "conversion.layout_header")
    return "layout_header";
  if (code == "conversion.layout_dimensions")
    return "layout_dimensions";
  if (code == "conversion.layout_layers")
    return "layout_layers";
  if (code == "conversion.layout_ground_truncated")
    return "layout_ground_truncated";
  if (code == "conversion.layout_ground_overlong")
    return "layout_ground_overlong";
  if (code == "conversion.layout_ground_incomplete")
    return "layout_ground_incomplete";
  if (code == "conversion.layout_ground_trailing")
    return "layout_ground_trailing";
  if (code == "conversion.layout_ground_encoding")
    return "layout_ground_encoding";
  if (code == "conversion.checked_arithmetic")
    return "layout_arithmetic";
  return "layout_structure";
}

Core::Status DecodeLayout(const std::vector<std::uint8_t>& data, std::uint16_t index, LayoutModel& out)
{
  out.index = index;
  out.valid = false;
  if (data.size() < 6u)
    return Fail(Core::ErrorCategory::MalformedInput, "conversion.layout_header",
                "layout block is shorter than its settings header");
  const std::uint8_t sizes = data[0];
  const std::uint8_t switches = data[1];
  const std::uint32_t width = ((static_cast<std::uint32_t>(sizes) & 3u) + 1u) * 16u;
  const std::uint32_t height = (((static_cast<std::uint32_t>(sizes) >> 2u) & 3u) + 1u) * 16u;
  const std::uint32_t width2 = (((static_cast<std::uint32_t>(sizes) >> 4u) & 3u) + 1u) * 16u;
  const std::uint32_t height2 = (((static_cast<std::uint32_t>(sizes) >> 6u) & 3u) + 1u) * 16u;
  const bool hasThird = (switches & 0x80u) != 0u;
  const std::uint32_t width3 = ((static_cast<std::uint32_t>(switches) & 3u) + 1u) * 16u;
  const std::uint32_t height3 = (((static_cast<std::uint32_t>(switches) >> 2u) & 3u) + 1u) * 16u;
  if (width == 0u || height == 0u || width > 64u || height > 64u || width2 > 64u || height2 > 64u || width3 > 64u ||
      height3 > 64u)
    return Fail(Core::ErrorCategory::MalformedInput, "conversion.layout_dimensions",
                "layout dimensions are outside the recovered bounded grid");
  std::uint64_t at = 6u;
  const std::uint32_t layerWidths[3] = {width, width2, hasThird ? width3 : 0u};
  const std::uint32_t layerHeights[3] = {height, height2, hasThird ? height3 : 0u};
  for (std::size_t layer = 0; layer < 3u; ++layer)
  {
    std::uint64_t cells = 0;
    std::uint64_t next = 0;
    if (!MultiplyChecked(layerWidths[layer], layerHeights[layer], cells) || !AddChecked(at, cells, next))
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.checked_arithmetic",
                  "layout layer size arithmetic overflowed");
    if (next > static_cast<std::uint64_t>(data.size()))
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.layout_layers",
                  "layout layer tile data is truncated");
    at = next;
  }
  std::uint64_t cellCount = 0;
  if (!MultiplyChecked(width, height, cellCount) || cellCount > std::numeric_limits<std::size_t>::max())
    return Fail(Core::ErrorCategory::MalformedInput, "conversion.checked_arithmetic",
                "layout cell count arithmetic overflowed");
  const std::size_t tileCount = static_cast<std::size_t>(cellCount);
  std::vector<std::array<std::uint8_t, 3>> properties;
  properties.reserve(tileCount);
  while (properties.size() < tileCount)
  {
    if (at == static_cast<std::uint64_t>(data.size()))
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.layout_ground_incomplete",
                  "layout ground property stream ends before all logical cells");
    if (at > static_cast<std::uint64_t>(data.size()) || static_cast<std::uint64_t>(data.size()) - at < 3u)
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.layout_ground_truncated",
                  "layout ground property triple is truncated");
    const std::array<std::uint8_t, 3> triple = {data[static_cast<std::size_t>(at)],
                                                data[static_cast<std::size_t>(at + 1u)],
                                                data[static_cast<std::size_t>(at + 2u)]};
    at += 3u;
    std::uint64_t run = 1u;
    if ((triple[0] & 0x80u) != 0u)
    {
      if (at >= static_cast<std::uint64_t>(data.size()))
        return Fail(Core::ErrorCategory::MalformedInput, "conversion.layout_ground_truncated",
                    "layout ground run length is truncated");
      const std::uint8_t count = data[static_cast<std::size_t>(at)];
      ++at;
      run = count == 0u ? 256u : static_cast<std::uint64_t>(count);
    }
    if (run == 0u)
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.layout_ground_encoding",
                  "layout ground run length is zero");
    const std::uint64_t remaining = cellCount - properties.size();
    if (run > remaining)
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.layout_ground_overlong",
                  "layout ground property run exceeds the remaining logical cells");
    properties.insert(properties.end(), static_cast<std::size_t>(run), triple);
  }
  if (at != static_cast<std::uint64_t>(data.size()))
    return Fail(Core::ErrorCategory::MalformedInput, "conversion.layout_ground_trailing",
                "layout ground property stream has unexpected trailing data");
  out.width = width;
  out.height = height;
  out.rows.assign(height, std::string(width, '#'));
  out.groundProperties = std::move(properties);
  out.unsupportedGroundCells = 0;
  for (std::uint32_t row = 0; row < height; ++row)
  {
    for (std::uint32_t column = 0; column < width; ++column)
    {
      const std::array<std::uint8_t, 3>& triple = out.groundProperties[static_cast<std::size_t>(row) * width + column];
      const std::uint8_t shape = static_cast<std::uint8_t>((triple[0] & 0x7Fu) >> 2u);
      const std::uint8_t first = triple[1];
      const std::uint8_t second = triple[2];
      const std::uint8_t pushKind = (first >> 2u) & 3u;
      const bool door = (first & 0x10u) != 0u;
      const std::uint8_t heightFirst = second & 3u;
      const bool apartFirst = (second & 0x04u) != 0u;
      const bool supported =
        (shape == 0u || shape == 1u) && heightFirst != 0u && !apartFirst && pushKind == 0u && !door;
      if (supported)
        out.rows[row][column] = '.';
      else
        ++out.unsupportedGroundCells;
    }
  }
  out.valid = true;
  return Core::Status::Ok();
}

void AddFieldDiagnostic(ConversionReport& report, ConversionLimits limits, std::string family, std::string record,
                        bool hasRange, std::uint64_t offset, std::uint64_t size, DiagnosticCategory category,
                        std::string stage, std::string detail, std::string limitation)
{
  DiagnosticEntry entry;
  entry.family = std::move(family);
  entry.record = std::move(record);
  entry.hasRange = hasRange;
  entry.offset = offset;
  entry.size = size;
  entry.category = category;
  entry.stage = std::move(stage);
  entry.refused = true;
  entry.detail = std::move(detail);
  entry.limitation = std::move(limitation);
  AddDiagnostic(report, limits, std::move(entry));
}

Core::Status ExtractTexts(const ROMReader& reader, ConversionLimits limits, SemanticModel& model,
                          ConversionReport& report)
{
  std::vector<std::vector<std::uint8_t>> commonWords;
  if (Core::Status status = ReadCommonWords(reader, limits, commonWords); !status)
    return status;
  const ConversionDescriptor& descriptor = reader.Descriptor();
  const auto& textLists = descriptor.textLists;
  CoverageRow* listsRow = FindCoverageRow(report, "dialogue_lists");
  CoverageRow* textsRow = FindCoverageRow(report, "dialogue_texts");
  std::uint32_t examined = 0;
  std::uint32_t converted = 0;
  std::uint32_t refused = 0;
  std::uint32_t unsupported = 0;
  for (std::size_t listIndex = 0; listIndex < textLists.size(); ++listIndex)
  {
    const TextListSpec list = textLists[listIndex];
    std::vector<std::uint16_t> pointers;
    if (Core::Status status = reader.ReadU16Table(list.address, list.count, limits.maxPointerEntries, pointers);
        !status)
      return status;
    ++examined;
    if (listsRow != nullptr)
    {
      listsRow->discovered = textLists.size();
      listsRow->examined = examined;
      listsRow->supported = examined;
      listsRow->converted = examined;
      listsRow->refused = 0;
      listsRow->unsupported = 0;
      listsRow->unexamined = 0;
    }
    const std::uint32_t bank = list.address & 0xFF0000u;
    for (std::size_t entryIndex = 0; entryIndex < pointers.size(); ++entryIndex)
    {
      ++model.dialogueTextDiscovered;
      ++model.dialogueTextExamined;
      if (model.texts.size() >= limits.maxFamilyRecords)
        return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.text_record_limit",
                    "dialogue text record count exceeds the configured limit");
      TextModel text;
      text.listIndex = static_cast<std::uint8_t>(listIndex);
      text.entryIndex = static_cast<std::uint16_t>(entryIndex);
      const std::uint32_t address = bank | pointers[entryIndex];
      std::vector<std::uint8_t> raw;
      std::uint64_t sourceOffset = 0;
      const std::string record = "list_" + std::string(2, '0') + (listIndex < 10u ? "0" : "") + Number(listIndex) +
                                 "_entry_" + std::string(4 - std::min<std::size_t>(4, Number(entryIndex).size()), '0') +
                                 Number(entryIndex);
      Core::Status readStatus = ReadTextBytes(reader, address, limits.maxTextBytes, raw, sourceOffset);
      if (!readStatus)
      {
        if (IsResourceExhausted(readStatus))
        {
          ++refused;
          AddFieldDiagnostic(report, limits, "dialogue_texts", record, true, 0, 0,
                             DiagnosticCategory::ResourceExhausted, "text_decode",
                             "dialogue text exceeds the configured byte limit", "text_length_limit");
          continue;
        }
        ++refused;
        AddFieldDiagnostic(report, limits, "dialogue_texts", record, true, 0, 0, DiagnosticCategory::MalformedInput,
                           "text_decode", "dialogue text bytes cannot be read within the identified image",
                           "source_bounds");
        continue;
      }
      std::size_t budget = limits.maxTextBytes;
      std::string reason;
      if (DecodePlainText(raw, commonWords, text.text, budget, 0u, true, reason))
      {
        text.sourceOffset = sourceOffset;
        text.sourceSize = static_cast<std::uint32_t>(raw.size());
        text.converted = true;
        ++converted;
      }
      else
      {
        ++unsupported;
        AddFieldDiagnostic(report, limits, "dialogue_texts", record, true, sourceOffset, raw.size(),
                           DiagnosticCategory::KnownUnsupportedConstruct, "text_decode", reason, "plain_text_subset");
      }
      model.texts.push_back(std::move(text));
      if (model.dialogueTextDiscovered > limits.maxFamilyRecords)
        return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.text_record_limit",
                    "dialogue text record count exceeds the configured limit");
    }
  }
  if (textsRow != nullptr)
  {
    textsRow->discovered = model.dialogueTextDiscovered;
    textsRow->examined = model.dialogueTextExamined;
    textsRow->supported = converted;
    textsRow->converted = converted;
    textsRow->refused = refused;
    textsRow->unsupported = unsupported;
    textsRow->unexamined = 0;
  }
  return Core::Status::Ok();
}

Core::Status ExtractField(const ROMReader& reader, ConversionLimits limits, SemanticModel& model,
                          ConversionReport& report)
{
  const ConversionDescriptor& descriptor = reader.Descriptor();
  const std::size_t placeCount = descriptor.placeCount;
  const std::size_t placeRecordBytes = descriptor.placeRecordBytes;
  const std::size_t layoutCount = descriptor.layoutCount;
  std::uint64_t placeTableFileOffset = 0;
  if (Core::Status status = reader.TranslateAddress(descriptor.placeTableAddress, placeTableFileOffset); !status)
    return status;
  std::uint64_t exitDataFileOffset = 0;
  if (Core::Status status = reader.TranslateAddress(descriptor.exitDataAddress, exitDataFileOffset); !status)
    return status;
  std::uint64_t chestDataFileOffset = 0;
  if (Core::Status status = reader.TranslateAddress(descriptor.chestDataAddress, chestDataFileOffset); !status)
    return status;
  std::span<const std::uint8_t> placeSpan;
  if (Core::Status status = reader.ReadSpan(placeTableFileOffset, placeCount * placeRecordBytes, placeSpan); !status)
    return status;
  model.places.resize(placeCount);
  for (std::size_t index = 0; index < placeCount; ++index)
  {
    const std::uint8_t* record = placeSpan.data() + index * placeRecordBytes;
    PlaceModel& place = model.places[index];
    place.index = static_cast<std::uint16_t>(index);
    place.extra = record[0];
    place.groundSet = record[1];
    place.overSet = record[2];
    place.colours = record[3];
    place.layoutIndex = static_cast<std::uint16_t>(record[4] | (static_cast<std::uint16_t>(record[5]) << 8u));
    place.scriptNumber = static_cast<std::uint16_t>(record[8] | (static_cast<std::uint16_t>(record[9]) << 8u));
    place.left = record[10] & 0x7Fu;
    place.noLimits = (record[10] & 0x80u) != 0u;
    place.right = record[11];
    place.top = record[12];
    place.bottom = record[13];
    place.valid = false;
    place.passable = false;
    model.placesDiscovered += 1;
    if (place.layoutIndex >= layoutCount)
      AddFieldDiagnostic(
        report, limits, "field_places",
        "place_" + std::string(3 - std::min<std::size_t>(3, Number(index).size()), '0') + Number(index), true,
        placeTableFileOffset + index * placeRecordBytes, placeRecordBytes, DiagnosticCategory::UnresolvedReference,
        "field_extract", "place references a layout index outside the recovered layout table",
        "layout_reference_bounds");
  }
  std::set<std::uint16_t> usedLayouts;
  for (const PlaceModel& place : model.places)
    if (place.layoutIndex < layoutCount)
      usedLayouts.insert(place.layoutIndex);
  model.layouts.resize(layoutCount);
  CoverageRow* layoutsRow = FindCoverageRow(report, "field_layouts");
  std::uint32_t layoutSupported = 0;
  std::uint32_t layoutRefused = 0;
  for (std::uint16_t layoutIndex : usedLayouts)
  {
    LayoutModel& layout = model.layouts[layoutIndex];
    layout.index = layoutIndex;
    layout.valid = false;
    const std::string recordName =
      "layout_" + std::string(3 - std::min<std::size_t>(3, Number(layoutIndex).size()), '0') + Number(layoutIndex);
    std::uint32_t pointer = 0;
    const std::size_t maxEntries = std::min<std::size_t>(layoutCount, limits.maxPointerEntries);
    Core::Status status =
      reader.ReadPointerTableEntry(descriptor.layoutPointerTableAddress, layoutIndex, maxEntries, pointer);
    if (!status)
    {
      if (IsResourceExhausted(status))
        return status;
      ++layoutRefused;
      AddFieldDiagnostic(report, limits, "field_layouts", recordName, false, 0, 0, DiagnosticCategory::MalformedInput,
                         "field_extract", "layout pointer table entry is invalid", "layout_pointer_bounds");
      continue;
    }
    std::vector<std::uint8_t> data;
    std::size_t consumed = 0;
    status = DecompressAt(reader, pointer, limits, data, consumed);
    if (!status)
    {
      if (IsResourceExhausted(status))
        return status;
      ++layoutRefused;
      AddFieldDiagnostic(report, limits, "field_layouts", recordName, false, 0, 0, DiagnosticCategory::MalformedInput,
                         "field_extract", "layout compressed stream is malformed", "layout_compression");
      continue;
    }
    status = DecodeLayout(data, layoutIndex, layout);
    if (!status)
    {
      if (IsResourceExhausted(status))
        return status;
      ++layoutRefused;
      std::string detail = "layout decoded structure is invalid";
      std::string limitation = "layout_structure";
      if (!status.Diagnostics().empty())
      {
        detail = status.Diagnostics().front().message;
        limitation = std::string(LayoutLimitationToken(status.Diagnostics().front().code));
      }
      AddFieldDiagnostic(report, limits, "field_layouts", recordName, false, 0, 0, DiagnosticCategory::MalformedInput,
                         "field_extract", std::move(detail), std::move(limitation));
      continue;
    }
    ++layoutSupported;
  }
  std::uint32_t placeSupported = 0;
  std::uint32_t placeUnsupported = 0;
  for (PlaceModel& place : model.places)
  {
    if (place.layoutIndex < layoutCount && model.layouts[place.layoutIndex].valid)
    {
      place.valid = true;
      place.passable = model.layouts[place.layoutIndex].unsupportedGroundCells <
                       model.layouts[place.layoutIndex].width * model.layouts[place.layoutIndex].height;
      ++placeSupported;
    }
    else
    {
      ++placeUnsupported;
    }
  }
  if (layoutsRow != nullptr)
  {
    layoutsRow->discovered = usedLayouts.size();
    layoutsRow->examined = usedLayouts.size();
    layoutsRow->supported = layoutSupported;
    layoutsRow->converted = layoutSupported;
    layoutsRow->refused = layoutRefused;
    layoutsRow->unsupported = 0;
    layoutsRow->unexamined = 0;
  }
  CoverageRow* placesRow = FindCoverageRow(report, "field_places");
  if (placesRow != nullptr)
  {
    placesRow->discovered = placeCount;
    placesRow->examined = placeCount;
    placesRow->supported = placeSupported;
    placesRow->converted = 0;
    placesRow->refused = 0;
    placesRow->unsupported = placeUnsupported;
    placesRow->unexamined = 0;
  }

  CoverageRow* exitsRow = FindCoverageRow(report, "field_exits");
  std::vector<std::uint16_t> exitStarts;
  if (Core::Status status =
        reader.ReadU16Table(descriptor.exitIndexAddress, placeCount + 1u, limits.maxPointerEntries, exitStarts);
      !status)
    return status;
  std::uint32_t exitDiscovered = 0;
  std::uint32_t exitRefused = 0;
  for (std::size_t placeIndex = 0; placeIndex < placeCount; ++placeIndex)
  {
    const std::uint32_t start = exitStarts[placeIndex];
    const std::uint32_t end = exitStarts[placeIndex + 1u];
    if (start > end || end > 0xFFFFu)
    {
      ++exitRefused;
      AddFieldDiagnostic(report, limits, "field_exits", "place_" + Number(placeIndex), false, 0, 0,
                         DiagnosticCategory::MalformedInput, "field_extract",
                         "exit offset range is inverted or outside the source table", "exit_table_bounds");
      continue;
    }
    for (std::uint32_t at = start; at < end;)
    {
      if (static_cast<std::uint32_t>(end - at) < 7u)
      {
        ++exitRefused;
        AddFieldDiagnostic(report, limits, "field_exits", "place_" + Number(placeIndex), true, exitDataFileOffset + at,
                           end - at, DiagnosticCategory::MalformedInput, "field_extract", "exit record is truncated",
                           "exit_record_bounds");
        break;
      }
      if (exitDiscovered >= limits.maxFamilyRecords)
        return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.exit_record_limit",
                    "exit record count exceeds the configured limit");
      std::span<const std::uint8_t> bytes;
      if (Core::Status status = reader.ReadSpan(exitDataFileOffset + at, 7u, bytes); !status)
        return status;
      ExitModel exit;
      exit.sourceOffset = exitDataFileOffset + at;
      exit.placeIndex = static_cast<std::uint16_t>(placeIndex);
      exit.recordIndex = static_cast<std::uint16_t>(exitDiscovered);
      exit.column = bytes[0];
      exit.row = bytes[1];
      exit.length = static_cast<std::uint8_t>((bytes[2] & 0x7Fu) + 1u);
      exit.down = (bytes[2] & 0x80u) != 0u;
      exit.targetPlace = static_cast<std::uint16_t>(bytes[3] | ((bytes[4] & 1u) << 8u));
      exit.toColumn = bytes[5];
      exit.toRow = bytes[6];
      exit.facing = static_cast<std::uint8_t>((bytes[4] >> 1u) & 0x0Fu);
      exit.valid = true;
      model.exits.push_back(exit);
      ++exitDiscovered;
      at += 7u;
    }
  }
  if (exitsRow != nullptr)
  {
    exitsRow->discovered = exitDiscovered + exitRefused;
    exitsRow->examined = exitsRow->discovered;
    exitsRow->supported = exitDiscovered;
    exitsRow->converted = 0;
    exitsRow->refused = exitRefused;
    exitsRow->unsupported = 0;
    exitsRow->unexamined = 0;
  }

  CoverageRow* chestsRow = FindCoverageRow(report, "field_chests");
  std::vector<std::uint16_t> chestStarts;
  if (Core::Status status =
        reader.ReadU16Table(descriptor.chestIndexAddress, placeCount + 1u, limits.maxPointerEntries, chestStarts);
      !status)
    return status;
  std::uint32_t chestDiscovered = 0;
  std::uint32_t chestUnsupported = 0;
  std::uint32_t chestRefused = 0;
  for (std::size_t placeIndex = 0; placeIndex < placeCount; ++placeIndex)
  {
    std::uint32_t start = chestStarts[placeIndex];
    const std::uint32_t end = chestStarts[placeIndex + 1u];
    if (start > end)
    {
      ++chestRefused;
      AddFieldDiagnostic(report, limits, "field_chests", "place_" + Number(placeIndex), false, 0, 0,
                         DiagnosticCategory::MalformedInput, "field_extract", "chest offset range is inverted",
                         "chest_table_bounds");
      continue;
    }
    if (start == end)
      continue;
    std::span<const std::uint8_t> firstRecord;
    if (Core::Status status = reader.ReadSpan(chestDataFileOffset + start, 4u, firstRecord); !status)
    {
      ++chestRefused;
      AddFieldDiagnostic(report, limits, "field_chests", "place_" + Number(placeIndex), false, 0, 0,
                         DiagnosticCategory::MalformedInput, "field_extract",
                         "chest list start record is outside the source table", "chest_table_bounds");
      continue;
    }
    const std::uint16_t firstPosition =
      static_cast<std::uint16_t>(firstRecord[0] | (static_cast<std::uint16_t>(firstRecord[1]) << 8u));
    if (firstPosition == 0u)
    {
      ++chestDiscovered;
      ++chestUnsupported;
      AddFieldDiagnostic(report, limits, "field_chests", "alias_place_" + Number(placeIndex), true,
                         chestDataFileOffset + start, 4u, DiagnosticCategory::KnownUnsupportedConstruct,
                         "field_extract", "aliased chest list is refused instead of duplicated", "chest_alias_refused");
      continue;
    }
    for (std::uint32_t at = start; at < end;)
    {
      if (static_cast<std::uint32_t>(end - at) < 4u)
      {
        ++chestRefused;
        AddFieldDiagnostic(report, limits, "field_chests", "place_" + Number(placeIndex), true,
                           chestDataFileOffset + at, end - at, DiagnosticCategory::MalformedInput, "field_extract",
                           "chest record is truncated", "chest_record_bounds");
        break;
      }
      if (chestDiscovered >= limits.maxFamilyRecords)
        return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.chest_record_limit",
                    "chest record count exceeds the configured limit");
      std::span<const std::uint8_t> bytes;
      if (Core::Status status = reader.ReadSpan(chestDataFileOffset + at, 4u, bytes); !status)
        return status;
      const std::uint16_t position =
        static_cast<std::uint16_t>(bytes[0] | (static_cast<std::uint16_t>(bytes[1]) << 8u));
      const std::uint16_t holds = static_cast<std::uint16_t>(bytes[2] | (static_cast<std::uint16_t>(bytes[3]) << 8u));
      if (position == 0u)
      {
        ++chestDiscovered;
        ++chestUnsupported;
        AddFieldDiagnostic(report, limits, "field_chests", "alias_place_" + Number(placeIndex), true,
                           chestDataFileOffset + at, 4u, DiagnosticCategory::KnownUnsupportedConstruct, "field_extract",
                           "mid-list chest alias marker is refused", "chest_alias_refused");
        break;
      }
      ChestModel chest;
      chest.sourceOffset = chestDataFileOffset + at;
      chest.placeIndex = static_cast<std::uint16_t>(placeIndex);
      chest.column = static_cast<std::uint8_t>(position & 0xFFu);
      chest.row = static_cast<std::uint8_t>(position >> 8u);
      if ((holds & 0x8000u) != 0u)
      {
        chest.holdsKind = "item";
        chest.what = static_cast<std::uint16_t>((holds & 0x7FFFu) * 2u);
      }
      else if ((holds & 0x4000u) != 0u)
      {
        chest.holdsKind = "money";
        chest.what = 0;
      }
      else
      {
        chest.holdsKind = "item";
        chest.what = static_cast<std::uint16_t>(holds & 0x01FFu);
      }
      chest.number = static_cast<std::uint16_t>(model.chests.size());
      chest.alias = false;
      model.chests.push_back(chest);
      ++model.chestsDiscovered;
      ++chestDiscovered;
      at += 4u;
    }
  }
  if (chestsRow != nullptr)
  {
    chestsRow->discovered = chestDiscovered;
    chestsRow->examined = chestDiscovered;
    chestsRow->supported = model.chests.size();
    chestsRow->converted = 0;
    chestsRow->refused = chestRefused;
    chestsRow->unsupported = chestUnsupported;
    chestsRow->unexamined = 0;
  }
  return Core::Status::Ok();
}

void RefuseScriptOperation(ConversionReport& report, ConversionLimits limits, const std::string& record,
                           std::uint64_t offset, std::uint64_t size, DiagnosticCategory category,
                           const std::string& detail, const std::string& limitation, bool& functionRefused)
{
  functionRefused = true;
  AddFieldDiagnostic(report, limits, "field_event_entries", record, true, offset, size, category, "event_analysis",
                     detail, limitation);
}

Core::Status ExtractScripts(const ROMReader& reader, ConversionLimits limits, SemanticModel& model,
                            ConversionReport& report)
{
  const ConversionDescriptor& descriptor = reader.Descriptor();
  const std::size_t scriptCount = descriptor.scriptCount;
  const auto& textLists = descriptor.textLists;
  std::vector<std::uint32_t> pointers;
  pointers.reserve(scriptCount);
  const std::size_t pointerBound = std::min<std::size_t>(scriptCount, limits.maxPointerEntries);
  for (std::size_t index = 0; index < scriptCount; ++index)
  {
    std::uint32_t pointer = 0;
    if (Core::Status status =
          reader.ReadPointerTableEntry(descriptor.scriptPointerTableAddress, index, pointerBound, pointer);
        !status)
      return status;
    pointers.push_back(pointer);
  }
  model.scriptPointerCount = static_cast<std::uint32_t>(scriptCount);
  std::set<std::uint16_t> usedScripts;
  for (const PlaceModel& place : model.places)
    usedScripts.insert(place.scriptNumber);
  static const std::set<std::uint16_t> Skipped = {231u, 232u, 233u, 234u, 235u, 320u, 321u, 322u};
  std::vector<std::uint16_t> candidates;
  for (const std::uint16_t scriptNumber : usedScripts)
  {
    if (Skipped.count(scriptNumber) != 0u)
      continue;
    if (scriptNumber >= scriptCount)
    {
      AddFieldDiagnostic(report, limits, "field_event_scripts",
                         "script_" + std::string(3 - std::min<std::size_t>(3, Number(scriptNumber).size()), '0') +
                           Number(scriptNumber),
                         false, 0, 0, DiagnosticCategory::UnresolvedReference, "event_analysis",
                         "place record script number is outside the script pointer table", "script_reference_bounds");
      continue;
    }
    candidates.push_back(scriptNumber);
  }
  model.scriptCandidateCount = static_cast<std::uint32_t>(candidates.size());
  CoverageRow* scriptsRow = FindCoverageRow(report, "field_event_scripts");
  CoverageRow* entriesRow = FindCoverageRow(report, "field_event_entries");
  std::uint32_t scriptsConverted = 0;
  std::uint32_t scriptsRefused = 0;
  std::uint64_t rawSlotsDiscovered = 0;
  std::uint64_t rawSlotsConverted = 0;
  std::uint64_t rawSlotsRefused = 0;
  std::uint64_t rawSlotsUnsupported = 0;
  std::uint32_t uniqueConverted = 0;

  for (const std::uint16_t scriptNumber : candidates)
  {
    const std::string scriptRecord =
      "script_" + std::string(3 - std::min<std::size_t>(3, Number(scriptNumber).size()), '0') + Number(scriptNumber);
    const std::uint32_t pointer = pointers[scriptNumber];
    std::vector<std::uint8_t> scriptData;
    std::size_t consumed = 0;
    Core::Status status = DecompressAt(reader, pointer, limits, scriptData, consumed);
    if (!status)
    {
      ++scriptsRefused;
      AddFieldDiagnostic(report, limits, "field_event_scripts", scriptRecord, false, 0, 0,
                         IsResourceExhausted(status) ? DiagnosticCategory::ResourceExhausted
                                                     : DiagnosticCategory::MalformedInput,
                         "script_decompression", "script compressed stream could not be decoded", "script_compression");
      continue;
    }
    if (scriptData.empty())
    {
      ++scriptsRefused;
      AddFieldDiagnostic(report, limits, "field_event_scripts", scriptRecord, false, 0, 0,
                         DiagnosticCategory::MalformedInput, "script_analysis", "script block has no object header",
                         "script_structure");
      continue;
    }
    const std::uint8_t objects = scriptData[0];
    const std::size_t viewSize = scriptData.size() - 1u;
    const std::size_t headerBytes = static_cast<std::size_t>(objects) * 32u;
    if (headerBytes > viewSize)
    {
      ++scriptsRefused;
      AddFieldDiagnostic(report, limits, "field_event_scripts", scriptRecord, false, 0, 0,
                         DiagnosticCategory::MalformedInput, "script_analysis", "script entry header is truncated",
                         "script_structure");
      continue;
    }
    const std::size_t rawEntryCount = static_cast<std::size_t>(objects) * 16u;
    if (rawEntryCount > limits.maxControlFlowNodes)
    {
      ++scriptsRefused;
      AddFieldDiagnostic(report, limits, "field_event_scripts", scriptRecord, false, 0, 0,
                         DiagnosticCategory::ResourceExhausted, "script_analysis",
                         "script entry count exceeds the configured control-flow bound", "script_entry_limit");
      continue;
    }
    std::set<std::uint8_t> scriptTextLists;
    for (std::size_t scan = 0; scan + 3u < scriptData.size(); ++scan)
    {
      if (scriptData[scan] != 0xB8u)
        continue;
      const std::uint32_t listAddress = static_cast<std::uint32_t>(scriptData[scan + 1u]) |
                                        (static_cast<std::uint32_t>(scriptData[scan + 2u]) << 8u) |
                                        (static_cast<std::uint32_t>(scriptData[scan + 3u]) << 16u);
      for (std::size_t index = 0; index < textLists.size(); ++index)
        if (textLists[index].address == listAddress)
        {
          scriptTextLists.insert(static_cast<std::uint8_t>(index));
          break;
        }
    }
    const bool hasScriptTextList = scriptTextLists.size() == 1u;
    const std::uint8_t scriptTextList = hasScriptTextList ? *scriptTextLists.begin() : 0u;
    std::map<std::uint16_t, std::vector<std::uint16_t>> offsetsToSlots;
    std::uint64_t invalidSlots = 0;
    for (std::size_t slot = 0; slot < rawEntryCount; ++slot)
    {
      const std::size_t at = 1u + slot * 2u;
      const std::uint16_t entryOffset =
        static_cast<std::uint16_t>(scriptData[at] | (static_cast<std::uint16_t>(scriptData[at + 1u]) << 8u));
      if (entryOffset == 0u)
        continue;
      ++rawSlotsDiscovered;
      if (entryOffset < headerBytes || entryOffset >= viewSize)
      {
        ++rawSlotsRefused;
        ++invalidSlots;
        AddFieldDiagnostic(report, limits, "field_event_entries",
                           scriptRecord + "_slot_" + Hex4(static_cast<std::uint32_t>(slot)), false, 0, 0,
                           DiagnosticCategory::UnresolvedReference, "event_analysis",
                           "script entry offset is outside the code region", "entry_target_bounds");
        continue;
      }
      offsetsToSlots[entryOffset].push_back(static_cast<std::uint16_t>(slot));
    }
    if (invalidSlots > 0u && offsetsToSlots.empty())
    {
      ++scriptsRefused;
      continue;
    }
    bool scriptHasConverted = false;
    std::size_t unsupportedBeforeShow = 0;
    std::size_t unresolvedListBeforeShow = 0;
    std::string unsupportedDetail;
    std::string unresolvedDetail;
    for (const auto& [entryOffset, slots] : offsetsToSlots)
    {
      ++model.scriptFunctionDiscovered;
      bool refused = false;
      bool unsupported = false;
      std::vector<ScriptOperation> operations;
      std::uint8_t currentList = scriptTextList;
      bool hasList = hasScriptTextList;
      bool hasShow = false;
      bool stayHere = false;
      std::size_t position = 1u + static_cast<std::size_t>(entryOffset);
      std::size_t steps = 0;
      bool finished = false;
      const std::string functionRecord = scriptRecord + "_entry_" + Hex4(entryOffset);
      while (!finished)
      {
        if (steps >= limits.maxScriptInstructions)
        {
          RefuseScriptOperation(report, limits, functionRecord, 0, 0, DiagnosticCategory::ResourceExhausted,
                                "event function exceeds the configured instruction bound", "script_instruction_limit",
                                refused);
          break;
        }
        ++steps;
        if (position >= scriptData.size())
        {
          RefuseScriptOperation(report, limits, functionRecord, 0, 0, DiagnosticCategory::MalformedInput,
                                "event function does not end with a return operation", "linear_control_flow", refused);
          break;
        }
        const std::uint8_t command = scriptData[position];
        if (command == 0x00u)
        {
          finished = true;
          break;
        }
        if (command == 0xB8u)
        {
          if (position + 4u > scriptData.size())
          {
            RefuseScriptOperation(report, limits, functionRecord, 0, 0, DiagnosticCategory::MalformedInput,
                                  "text-list set operation has a truncated operand", "operand_bounds", refused);
            break;
          }
          const std::uint32_t listAddress = static_cast<std::uint32_t>(scriptData[position + 1u]) |
                                            (static_cast<std::uint32_t>(scriptData[position + 2u]) << 8u) |
                                            (static_cast<std::uint32_t>(scriptData[position + 3u]) << 16u);
          std::optional<std::uint8_t> foundList;
          for (std::size_t index = 0; index < textLists.size(); ++index)
            if (textLists[index].address == listAddress)
            {
              foundList = static_cast<std::uint8_t>(index);
              break;
            }
          if (!foundList.has_value())
          {
            if (hasShow)
              RefuseScriptOperation(report, limits, functionRecord, 0, 0, DiagnosticCategory::UnresolvedReference,
                                    "text-list address does not match a recovered dialogue list", "text_list_reference",
                                    refused);
            else
            {
              ++unresolvedListBeforeShow;
              unresolvedDetail = "text-list address does not match a recovered dialogue list";
              unsupported = true;
            }
            break;
          }
          currentList = *foundList;
          hasList = true;
          position += 4u;
          continue;
        }
        if (command == 0xBBu || command == 0xC1u || command == 0xC2u)
        {
          if (position + 2u > scriptData.size())
          {
            RefuseScriptOperation(report, limits, functionRecord, 0, 0, DiagnosticCategory::MalformedInput,
                                  "text display operation has a truncated operand", "operand_bounds", refused);
            break;
          }
          if (!hasList || currentList >= textLists.size())
          {
            RefuseScriptOperation(report, limits, functionRecord, 0, 0, DiagnosticCategory::UnresolvedReference,
                                  "text display operation has no preceding text-list selection", "text_list_reference",
                                  refused);
            break;
          }
          const std::uint8_t textIndex = scriptData[position + 1u];
          if (textIndex >= textLists[currentList].count)
          {
            RefuseScriptOperation(report, limits, functionRecord, 0, 0, DiagnosticCategory::UnresolvedReference,
                                  "text display index is outside the selected dialogue list", "text_index_reference",
                                  refused);
            break;
          }
          bool textConverted = false;
          for (const TextModel& text : model.texts)
            if (text.listIndex == currentList && text.entryIndex == textIndex && text.converted)
            {
              textConverted = true;
              break;
            }
          if (!textConverted)
          {
            RefuseScriptOperation(report, limits, functionRecord, 0, 0, DiagnosticCategory::UnresolvedReference,
                                  "text display references a dialogue entry outside the converted text subset",
                                  "text_entry_not_converted", refused);
            break;
          }
          ScriptOperation operation;
          operation.kind = command == 0xBBu   ? ScriptOperationKind::ShowDialogue
                           : command == 0xC1u ? ScriptOperationKind::ShowDialogueTop
                                              : ScriptOperationKind::ShowDialogueBottom;
          operation.textList = currentList;
          operation.textIndex = textIndex;
          operations.push_back(operation);
          hasShow = true;
          position += 2u;
          continue;
        }
        if (command == 0xB2u)
        {
          if (position + 1u < scriptData.size() && scriptData[position + 1u] != 0x00u)
          {
            if (hasShow)
              RefuseScriptOperation(report, limits, functionRecord, 0, 0, DiagnosticCategory::KnownUnsupportedConstruct,
                                    "stay-forever operation is followed by unsupported continuation",
                                    "stay_forever_subset", refused);
            unsupported = true;
            break;
          }
          stayHere = true;
          finished = true;
          break;
        }
        if (hasShow || command == 0x00u)
        {
          std::string detail = "unsupported event command 0x" + Hex4(command);
          RefuseScriptOperation(report, limits, functionRecord, 0, 0, DiagnosticCategory::KnownUnsupportedConstruct,
                                detail, "supported_dialogue_ops_only", refused);
        }
        else
        {
          ++unsupportedBeforeShow;
          unsupportedDetail = "unsupported event command 0x" + Hex4(command);
          unsupported = true;
        }
        break;
      }
      if (refused)
      {
        rawSlotsRefused += slots.size();
        continue;
      }
      if (unsupported)
      {
        rawSlotsUnsupported += slots.size();
        continue;
      }
      if (!hasShow)
      {
        rawSlotsUnsupported += slots.size();
        continue;
      }
      if (model.scriptFunctions.size() >= 64u)
      {
        RefuseScriptOperation(report, limits, functionRecord, 0, 0, DiagnosticCategory::ResourceExhausted,
                              "converted event function count exceeds the native runtime script reference bound",
                              "script_function_budget", refused);
        if (refused)
        {
          rawSlotsRefused += slots.size();
          continue;
        }
      }
      ++uniqueConverted;
      rawSlotsConverted += slots.size();
      ++model.scriptFunctionExamined;
      ScriptFunctionModel function;
      function.scriptNumber = scriptNumber;
      function.entryOffset = entryOffset;
      function.entrySlots = slots;
      function.operations = std::move(operations);
      function.usesStayHere = stayHere;
      model.scriptFunctions.push_back(std::move(function));
      scriptHasConverted = true;
    }
    if (unresolvedListBeforeShow > 0u)
      AddFieldDiagnostic(report, limits, "field_event_entries", scriptRecord, false, 0, 0,
                         DiagnosticCategory::UnresolvedReference, "event_analysis",
                         unresolvedDetail + " in " + Number(unresolvedListBeforeShow) + " event entries",
                         "text_list_reference");
    if (unsupportedBeforeShow > 0u)
      AddFieldDiagnostic(report, limits, "field_event_entries", scriptRecord, false, 0, 0,
                         DiagnosticCategory::KnownUnsupportedConstruct, "event_analysis",
                         unsupportedDetail + " in " + Number(unsupportedBeforeShow) + " event entries",
                         "supported_dialogue_ops_only");
    if (scriptHasConverted)
      ++scriptsConverted;
  }
  if (scriptsRow != nullptr)
  {
    scriptsRow->discovered = candidates.size();
    scriptsRow->examined = candidates.size();
    scriptsRow->supported = scriptsConverted;
    scriptsRow->converted = scriptsConverted;
    scriptsRow->refused = scriptsRefused;
    scriptsRow->unsupported = candidates.size() - scriptsConverted - scriptsRefused;
    scriptsRow->unexamined = 0;
  }
  if (entriesRow != nullptr)
  {
    entriesRow->discovered = rawSlotsDiscovered;
    entriesRow->examined = rawSlotsDiscovered;
    entriesRow->supported = rawSlotsConverted;
    entriesRow->converted = rawSlotsConverted;
    entriesRow->refused = rawSlotsRefused;
    entriesRow->unsupported = rawSlotsUnsupported;
    entriesRow->unexamined = 0;
  }
  (void)uniqueConverted;
  return Core::Status::Ok();
}

Core::Status ExtractBattle(const ROMReader& reader, ConversionLimits limits, SemanticModel& model,
                           ConversionReport& report)
{
  const ConversionDescriptor& descriptor = reader.Descriptor();
  const std::size_t enemyCount = descriptor.enemyCount;
  const std::size_t enemyRecordBytes = descriptor.enemyRecordBytes;
  const std::size_t lootRecordBytes = descriptor.lootRecordBytes;
  std::uint64_t enemyTableFileOffset = 0;
  if (Core::Status status = reader.TranslateAddress(descriptor.enemyTableAddress, enemyTableFileOffset); !status)
    return status;
  std::uint64_t lootTableFileOffset = 0;
  if (Core::Status status = reader.TranslateAddress(descriptor.lootTableAddress, lootTableFileOffset); !status)
    return status;
  CoverageRow* enemiesRow = FindCoverageRow(report, "enemy_records");
  CoverageRow* lootRow = FindCoverageRow(report, "enemy_loot");
  std::span<const std::uint8_t> span;
  if (Core::Status status = reader.ReadSpan(enemyTableFileOffset, enemyCount * enemyRecordBytes, span); !status)
    return status;
  for (std::size_t index = 0; index < enemyCount; ++index)
  {
    const std::uint8_t* record = span.data() + index * enemyRecordBytes;
    EnemyModel enemy;
    enemy.index = static_cast<std::uint16_t>(index);
    enemy.hitPoints = static_cast<std::uint16_t>(record[0] | (static_cast<std::uint16_t>(record[1]) << 8u));
    enemy.level = record[2];
    enemy.stamina = record[8];
    enemy.speed = record[9];
    enemy.magic = record[10];
    enemy.accuracy = record[11];
    enemy.evasion = record[12];
    enemy.magicDefence = record[13];
    enemy.attack = record[14];
    enemy.defence = record[15];
    model.enemies.push_back(enemy);
  }
  std::span<const std::uint8_t> lootSpan;
  if (Core::Status status = reader.ReadSpan(lootTableFileOffset, enemyCount * lootRecordBytes, lootSpan); !status)
    return status;
  if (enemiesRow != nullptr)
  {
    enemiesRow->discovered = enemyCount;
    enemiesRow->examined = enemyCount;
    enemiesRow->supported = enemyCount;
    enemiesRow->converted = enemyCount;
    enemiesRow->refused = 0;
    enemiesRow->unsupported = 0;
    enemiesRow->unexamined = 0;
  }
  if (lootRow != nullptr)
  {
    lootRow->discovered = enemyCount;
    lootRow->examined = enemyCount;
    lootRow->supported = 0;
    lootRow->converted = 0;
    lootRow->refused = 0;
    lootRow->unsupported = enemyCount;
    lootRow->unexamined = 0;
  }
  AddFieldDiagnostic(report, limits, "enemy_loot", "loot_table", true, lootTableFileOffset,
                     enemyCount * lootRecordBytes, DiagnosticCategory::KnownUnsupportedConstruct, "battle_extract",
                     "reward fields are structurally bounded but their semantics remain unmapped",
                     "loot_rewards_deferred");
  return Core::Status::Ok();
}

Core::Status ExtractAudio(const ROMReader& reader, ConversionLimits limits, SemanticModel& model,
                          ConversionReport& report)
{
  const ConversionDescriptor& descriptor = reader.Descriptor();
  std::uint64_t songCountOffset = 0;
  if (Core::Status status = reader.TranslateAddress(descriptor.songCountAddress, songCountOffset); !status)
    return status;
  std::uint8_t songCountByte = 0;
  if (Core::Status status = reader.ReadU8(songCountOffset, songCountByte); !status)
    return status;
  const std::size_t songCount = songCountByte;
  if (songCount > limits.maxFamilyRecords || songCount > limits.maxPointerEntries)
    return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.audio_song_limit",
                "song count exceeds the configured record or pointer limit");
  model.songCount = static_cast<std::uint32_t>(songCount);
  CoverageRow* songsRow = FindCoverageRow(report, "audio_songs");
  std::uint32_t songsConverted = 0;
  std::uint32_t songsRefused = 0;
  for (std::size_t index = 0; index < songCount; ++index)
  {
    std::uint32_t pointer = 0;
    Core::Status status = reader.ReadPointerTableEntry(
      descriptor.songPointerTableAddress, index, std::min<std::size_t>(songCount, limits.maxPointerEntries), pointer);
    if (!status)
    {
      if (IsResourceExhausted(status))
        return status;
      ++songsRefused;
      AddFieldDiagnostic(report, limits, "audio_songs", "song_" + Number(index), false, 0, 0,
                         DiagnosticCategory::MalformedInput, "audio_extract", "song pointer is invalid",
                         "audio_pointer_bounds");
      continue;
    }
    std::uint64_t blockOffset = 0;
    if (Core::Status translate = reader.TranslateAddress(pointer, blockOffset); !translate)
    {
      ++songsRefused;
      AddFieldDiagnostic(report, limits, "audio_songs", "song_" + Number(index), false, 0, 0,
                         DiagnosticCategory::MalformedInput, "audio_extract", "song block address is invalid",
                         "audio_pointer_bounds");
      continue;
    }
    std::uint16_t length = 0;
    if (Core::Status read = reader.ReadU16LE(blockOffset, length);
        !read || length < 36u || length > limits.maxDecompressedBytes)
    {
      ++songsRefused;
      AddFieldDiagnostic(report, limits, "audio_songs", "song_" + Number(index), true, blockOffset, 2u,
                         DiagnosticCategory::MalformedInput, "audio_extract",
                         "song metadata header length is outside the supported bounds", "audio_block_bounds");
      continue;
    }
    std::span<const std::uint8_t> block;
    if (Core::Status read = reader.ReadSpan(blockOffset + 2u, length, block); !read)
      return read;
    const std::uint16_t none = static_cast<std::uint16_t>(block[2] | (static_cast<std::uint16_t>(block[3]) << 8u));
    std::uint8_t trackCount = 0;
    for (std::size_t track = 0; track < 16u; ++track)
    {
      const std::uint16_t address = static_cast<std::uint16_t>(
        block[4u + track * 2u] | (static_cast<std::uint16_t>(block[4u + track * 2u + 1u]) << 8u));
      if (address != none)
        ++trackCount;
    }
    AudioSongModel song;
    song.sourceOffset = blockOffset;
    song.sourceSize = static_cast<std::uint32_t>(length) + 2u;
    song.index = static_cast<std::uint8_t>(index);
    song.trackCount = trackCount;
    model.songs.push_back(song);
    ++songsConverted;
    (void)blockOffset;
  }
  if (songsRow != nullptr)
  {
    songsRow->discovered = songCount;
    songsRow->examined = songCount;
    songsRow->supported = songsConverted;
    songsRow->converted = songsConverted;
    songsRow->refused = songsRefused;
    songsRow->unsupported = 0;
    songsRow->unexamined = 0;
  }

  CoverageRow* effectsRow = FindCoverageRow(report, "audio_effects");
  std::uint64_t effectPointerOffset = 0;
  if (Core::Status status = reader.TranslateAddress(descriptor.effectSetAddress, effectPointerOffset); !status)
    return status;
  std::uint16_t effectLength = 0;
  if (Core::Status status = reader.ReadU16LE(effectPointerOffset, effectLength); !status)
    return status;
  if (effectLength < 256u * 4u || effectLength > limits.maxDecompressedBytes)
  {
    if (effectsRow != nullptr)
    {
      effectsRow->discovered = 256;
      effectsRow->examined = 256;
      effectsRow->supported = 0;
      effectsRow->converted = 0;
      effectsRow->refused = 256;
      effectsRow->unsupported = 0;
      effectsRow->unexamined = 0;
    }
    AddFieldDiagnostic(report, limits, "audio_effects", "effect_set", true, effectPointerOffset, 2u,
                       DiagnosticCategory::MalformedInput, "audio_extract",
                       "effect set metadata block length is outside the supported bounds", "audio_block_bounds");
    return Core::Status::Ok();
  }
  std::span<const std::uint8_t> effectData;
  if (Core::Status status = reader.ReadSpan(effectPointerOffset + 2u, 256u * 4u, effectData); !status)
    return status;
  for (std::size_t index = 0; index < 256u; ++index)
  {
    AudioEffectModel effect;
    effect.sourceOffset = effectPointerOffset + 2u + index * 4u;
    effect.sourceSize = 4u;
    effect.index = static_cast<std::uint16_t>(index);
    std::uint8_t tracks = 0;
    for (std::size_t part = 0; part < 2u; ++part)
    {
      const std::size_t at = index * 4u + part * 2u;
      const std::uint16_t address =
        static_cast<std::uint16_t>(effectData[at] | (static_cast<std::uint16_t>(effectData[at + 1u]) << 8u));
      if ((address >> 8u) != 0u)
        ++tracks;
    }
    effect.trackCount = tracks;
    model.effects.push_back(effect);
  }
  model.effectCount = 256u;
  if (effectsRow != nullptr)
  {
    effectsRow->discovered = 256;
    effectsRow->examined = 256;
    effectsRow->supported = 256;
    effectsRow->converted = 256;
    effectsRow->refused = 0;
    effectsRow->unsupported = 0;
    effectsRow->unexamined = 0;
  }
  return Core::Status::Ok();
}

Core::Status ExtractPalettes(const ROMReader& reader, ConversionLimits limits, SemanticModel& model,
                             ConversionReport& report)
{
  std::uint16_t maxColours = 0u;
  bool anyColours = false;
  for (const PlaceModel& place : model.places)
    if (place.colours != 0xFFu && (!anyColours || place.colours > maxColours))
    {
      maxColours = place.colours;
      anyColours = true;
    }
  const ConversionDescriptor& descriptor = reader.Descriptor();
  const std::size_t paletteCount = anyColours ? static_cast<std::size_t>(maxColours) + 1u : 0u;
  if (paletteCount > limits.maxFamilyRecords)
    return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.palette_limit",
                "palette set count exceeds the configured record limit");
  std::uint64_t paletteTableFileOffset = 0;
  if (Core::Status status = reader.TranslateAddress(descriptor.paletteTableAddress, paletteTableFileOffset); !status)
    return status;
  model.palettesCount = static_cast<std::uint32_t>(paletteCount);
  CoverageRow* row = FindCoverageRow(report, "field_palettes");
  std::uint32_t converted = 0;
  for (std::size_t index = 0; index < paletteCount; ++index)
  {
    const std::uint64_t offset = paletteTableFileOffset + index * descriptor.paletteBytes;
    std::span<const std::uint8_t> bytes;
    if (Core::Status status = reader.ReadSpan(offset, descriptor.paletteBytes, bytes); !status)
      return status;
    VisualPaletteModel palette;
    palette.coloursIndex = static_cast<std::uint8_t>(index);
    palette.width = 16;
    palette.height = 16;
    for (const PlaceModel& place : model.places)
    {
      if (place.colours == index && place.layoutIndex < descriptor.layoutCount &&
          model.layouts[place.layoutIndex].valid)
      {
        palette.width = model.layouts[place.layoutIndex].width * 16u;
        palette.height = model.layouts[place.layoutIndex].height * 16u;
        break;
      }
    }
    for (std::size_t entry = 0; entry < 15u; ++entry)
    {
      const std::uint16_t value =
        static_cast<std::uint16_t>(bytes[entry * 2u] | (static_cast<std::uint16_t>(bytes[entry * 2u + 1u]) << 8u));
      const std::uint32_t red = value & 31u;
      const std::uint32_t green = (value >> 5u) & 31u;
      const std::uint32_t blue = (value >> 10u) & 31u;
      static constexpr char Digits[] = "0123456789abcdef";
      std::string colour = "      ";
      const std::uint32_t components[3] = {(red * 255u + 15u) / 31u, (green * 255u + 15u) / 31u,
                                           (blue * 255u + 15u) / 31u};
      for (std::size_t component = 0; component < 3u; ++component)
      {
        colour[component * 2u] = Digits[(components[component] >> 4u) & 0x0Fu];
        colour[component * 2u + 1u] = Digits[components[component] & 0x0Fu];
      }
      palette.palette.push_back(std::move(colour));
    }
    palette.converted = true;
    ++converted;
    model.palettes.push_back(std::move(palette));
  }
  if (row != nullptr)
  {
    row->discovered = paletteCount;
    row->examined = paletteCount;
    row->supported = converted;
    row->converted = converted;
    row->refused = 0;
    row->unsupported = 0;
    row->unexamined = 0;
  }
  return Core::Status::Ok();
}

} // namespace

Core::Status ExtractSemantics(const ROMReader& reader, ConversionLimits limits, SemanticModel& out,
                              ConversionReport& report)
{
  out = SemanticModel{};
  InitializeCoverageRows(report);
  report.provenance.clear();
  report.diagnostics.clear();
  report.provenanceLimitExceeded = false;
  report.diagnosticsLimitExceeded = false;
  if (Core::Status status = ExtractTexts(reader, limits, out, report); !status)
    return status;
  if (Core::Status status = ExtractField(reader, limits, out, report); !status)
    return status;
  if (Core::Status status = ExtractScripts(reader, limits, out, report); !status)
    return status;
  if (Core::Status status = ExtractBattle(reader, limits, out, report); !status)
    return status;
  if (Core::Status status = ExtractAudio(reader, limits, out, report); !status)
    return status;
  if (Core::Status status = ExtractPalettes(reader, limits, out, report); !status)
    return status;
  if (CoverageRow* row = FindCoverageRow(report, "input_revision"); row != nullptr)
  {
    row->discovered = 1;
    row->examined = 1;
    row->supported = 1;
    row->converted = 1;
  }
  if (report.diagnosticsLimitExceeded || report.diagnostics.size() > limits.maxDiagnostics)
    return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.diagnostic_limit",
                "diagnostic count exceeds the configured limit");
  if (report.provenanceLimitExceeded || report.provenance.size() > limits.maxProvenanceRecords)
    return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.provenance_limit",
                "provenance record count exceeds the configured limit");
  if (report.coverage.empty())
    return Fail(Core::ErrorCategory::InternalDefect, "conversion.coverage_missing", "coverage initialization failed");
  return Core::Status::Ok();
}

} // namespace CT::Conversion
