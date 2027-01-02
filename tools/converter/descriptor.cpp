#include "descriptor.hpp"

#include "converter_internal.hpp"

#include <ct/content/identity.hpp>

#include <algorithm>
#include <charconv>
#include <fstream>
#include <limits>
#include <map>
#include <set>
#include <utility>
#include <vector>

namespace CT::Conversion
{
namespace
{

constexpr std::array<TextListSpec, 26> RetailTextLists = {{
  {0xD8D000u, 78u},  {0xD8DD80u, 254u}, {0xDEC000u, 187u}, {0xDEE300u, 145u}, {0xF6A000u, 106u}, {0xF6B230u, 144u},
  {0xF70000u, 217u}, {0xF701B2u, 110u}, {0xF70290u, 128u}, {0xF74900u, 240u}, {0xF74AE0u, 178u}, {0xF74C44u, 179u},
  {0xF74DAAu, 187u}, {0xF74F20u, 244u}, {0xF75108u, 175u}, {0xF84650u, 247u}, {0xF84850u, 256u}, {0xF84A50u, 166u},
  {0xF9B000u, 197u}, {0xF9B18Au, 247u}, {0xFCBA00u, 203u}, {0xFCBB96u, 196u}, {0xFF4460u, 81u},  {0xFF5860u, 85u},
  {0xFF6B00u, 186u}, {0xFF8400u, 39u},
}};

ConversionDescriptor MakeRetailDescriptor()
{
  ConversionDescriptor descriptor;
  descriptor.name = "ct-us-retail-v1";
  descriptor.formatFamily = "ct.snes-hirom";
  descriptor.nativeNamespace = "ct.us";
  descriptor.mapping = ImageMapping::LinearHiROM4M;
  descriptor.minImageBytes = 4u * 1024u * 1024u;
  descriptor.maxImageBytes = 4u * 1024u * 1024u;
  descriptor.textLists = RetailTextLists;
  descriptor.formatExtensions = "bounded_hirom_tables,plain_text_subset,overlapping_lz_stream";
  descriptor.limitations = "executable_behavior_unmodeled,expanded_mappings_require_descriptor";
  return descriptor;
}

ConversionDescriptor MakeExpandedDescriptor()
{
  ConversionDescriptor descriptor = MakeRetailDescriptor();
  descriptor.name = "ct-us-expanded-v1";
  descriptor.mapping = ImageMapping::LinearExpanded8M;
  descriptor.minImageBytes = 8u * 1024u * 1024u;
  descriptor.maxImageBytes = 8u * 1024u * 1024u;
  descriptor.formatExtensions = "bounded_hirom_tables,plain_text_subset,overlapping_lz_stream,linear_expanded_mapping";
  descriptor.limitations = "extended_mapping_not_hardware_bus,executable_behavior_unmodeled";
  return descriptor;
}

std::string Trim(std::string_view value)
{
  while (!value.empty() && (value.front() == ' ' || value.front() == '\t' || value.front() == '\r'))
    value.remove_prefix(1u);
  while (!value.empty() && (value.back() == ' ' || value.back() == '\t' || value.back() == '\r'))
    value.remove_suffix(1u);
  return std::string(value);
}

bool IsSafeToken(std::string_view value, bool allowDot) noexcept
{
  if (value.empty())
    return false;
  for (const char character : value)
  {
    const bool alpha = character >= 'a' && character <= 'z';
    const bool digit = character >= '0' && character <= '9';
    if (!alpha && !digit && character != '_' && character != '-' && !(allowDot && character == '.'))
      return false;
  }
  return true;
}

Core::Status ParseUnsignedValue(std::string_view text, std::uint64_t& out)
{
  if (text.empty())
    return Fail(Core::ErrorCategory::Validation, "conversion.descriptor_value", "descriptor numeric value is empty");
  int base = 10;
  if (text.size() > 2u && text[0] == '0' && (text[1] == 'x' || text[1] == 'X'))
  {
    base = 16;
    text.remove_prefix(2u);
  }
  if (text.empty())
    return Fail(Core::ErrorCategory::Validation, "conversion.descriptor_value", "descriptor numeric value is empty");
  std::uint64_t value = 0;
  const auto result = std::from_chars(text.data(), text.data() + text.size(), value, base);
  if (result.ec != std::errc{} || result.ptr != text.data() + text.size())
    return Fail(Core::ErrorCategory::Validation, "conversion.descriptor_value",
                "descriptor numeric value is malformed or out of range");
  out = value;
  return Core::Status::Ok();
}

Core::Status AssignSize(const std::map<std::string, std::string>& fields, std::string_view key, std::size_t& out)
{
  const auto iterator = fields.find(std::string(key));
  if (iterator == fields.end())
    return Core::Status::Ok();
  std::uint64_t value = 0;
  if (Core::Status status = ParseUnsignedValue(iterator->second, value); !status)
    return status;
  out = static_cast<std::size_t>(value);
  return Core::Status::Ok();
}

Core::Status AssignU32(const std::map<std::string, std::string>& fields, std::string_view key, std::uint32_t& out)
{
  std::uint64_t value = 0;
  if (Core::Status status = ParseUnsignedValue(fields.at(std::string(key)), value); !status)
    return status;
  if (value > 0xFFFFFFFFu)
    return Fail(Core::ErrorCategory::Validation, "conversion.descriptor_value",
                "descriptor address does not fit in 32 bits");
  out = static_cast<std::uint32_t>(value);
  return Core::Status::Ok();
}

Core::Status CheckTableRange(const ConversionDescriptor& descriptor, std::uint32_t address, std::uint64_t length,
                             const char* label)
{
  if (length == 0u)
    return Fail(Core::ErrorCategory::Validation, "conversion.descriptor_table",
                std::string(label) + " table length must be positive");
  std::uint64_t offset = 0;
  if (Core::Status status = FileOffsetForAddress(descriptor, address, offset); !status)
    return Fail(Core::ErrorCategory::Validation, "conversion.descriptor_table",
                std::string(label) + " table address is outside the descriptor mapping");
  const std::uint64_t maxBytes = static_cast<std::uint64_t>(descriptor.maxImageBytes);
  if (offset > maxBytes || length > maxBytes - offset)
    return Fail(Core::ErrorCategory::Validation, "conversion.descriptor_table",
                std::string(label) + " table crosses the descriptor maximum image size");
  if (address > std::numeric_limits<std::uint32_t>::max() - length)
    return Fail(Core::ErrorCategory::Validation, "conversion.descriptor_table",
                std::string(label) + " table address arithmetic overflow");
  std::uint64_t endOffset = 0;
  if (Core::Status status = FileOffsetForAddress(descriptor, address + static_cast<std::uint32_t>(length), endOffset);
      !status)
    return Fail(Core::ErrorCategory::Validation, "conversion.descriptor_table",
                std::string(label) + " table end is outside the descriptor mapping");
  if (endOffset != offset + length)
    return Fail(Core::ErrorCategory::Validation, "conversion.descriptor_table",
                std::string(label) + " table is not contiguous under the descriptor mapping");
  return Core::Status::Ok();
}

} // namespace

const char* ToString(ImageMapping mapping) noexcept
{
  switch (mapping)
  {
    case ImageMapping::LinearHiROM4M:
      return "linear_hirom4m";
    case ImageMapping::LinearExpanded8M:
      return "linear_expanded8m";
  }
  return "linear_hirom4m";
}

std::span<const ConversionDescriptor> BuiltinDescriptors() noexcept
{
  static const std::array<ConversionDescriptor, 2> Descriptors = {MakeRetailDescriptor(), MakeExpandedDescriptor()};
  return std::span<const ConversionDescriptor>(Descriptors.data(), Descriptors.size());
}

const ConversionDescriptor& DefaultDescriptor() noexcept
{
  return BuiltinDescriptors().front();
}

Core::Status ValidateDescriptor(const ConversionDescriptor& descriptor, ConversionLimits limits)
{
  if (!IsSafeToken(descriptor.name, false) || descriptor.name.size() > 64u)
    return Fail(Core::ErrorCategory::Validation, "conversion.descriptor_name",
                "descriptor name must be a bounded lowercase token");
  if (!IsSafeToken(descriptor.formatFamily, true) || descriptor.formatFamily.size() > 64u)
    return Fail(Core::ErrorCategory::Validation, "conversion.descriptor_name",
                "descriptor format family must be a bounded token");
  if (descriptor.nativeNamespace != "ct" && descriptor.nativeNamespace.rfind("ct.", 0u) != 0u)
    return Fail(Core::ErrorCategory::Validation, "conversion.descriptor_namespace",
                "descriptor native namespace must belong to the ct namespace");
  CT::Content::ContentNamespace parsedNamespace;
  if (Core::Status status =
        CT::Content::ParseContentNamespace(descriptor.nativeNamespace, parsedNamespace, CT::Content::ContentLimits{});
      !status)
    return status;
  if (descriptor.minImageBytes < descriptor.headerOffset + 0x20u || descriptor.minImageBytes > descriptor.maxImageBytes)
    return Fail(Core::ErrorCategory::Validation, "conversion.descriptor_size",
                "descriptor image-size constraints are invalid");
  if (descriptor.maxImageBytes > limits.maxInputBytes)
    return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.descriptor_size",
                "descriptor maximum image size exceeds the configured input limit");
  if (descriptor.mapping != ImageMapping::LinearHiROM4M && descriptor.mapping != ImageMapping::LinearExpanded8M)
    return Fail(Core::ErrorCategory::Validation, "conversion.descriptor_mapping", "descriptor mapping is unsupported");
  if (descriptor.placeCount == 0u || descriptor.placeRecordBytes == 0u || descriptor.layoutCount == 0u ||
      descriptor.scriptCount == 0u || descriptor.enemyCount == 0u || descriptor.enemyRecordBytes == 0u ||
      descriptor.lootRecordBytes == 0u || descriptor.paletteBytes < 30u || descriptor.commonWordLimit == 0u)
    return Fail(Core::ErrorCategory::Validation, "conversion.descriptor_table",
                "descriptor table counts or widths must be positive and usable");
  if (descriptor.placeCount > limits.maxFamilyRecords || descriptor.placeCount + 1u > limits.maxPointerEntries ||
      descriptor.layoutCount > limits.maxPointerEntries || descriptor.scriptCount > limits.maxPointerEntries ||
      descriptor.enemyCount > limits.maxFamilyRecords || descriptor.commonWordLimit > limits.maxPointerEntries)
    return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.descriptor_limit",
                "descriptor table count exceeds converter resource limits");
  std::uint64_t totalTextEntries = 0;
  for (std::size_t index = 0; index < descriptor.textLists.size(); ++index)
  {
    const TextListSpec& list = descriptor.textLists[index];
    if (list.count == 0u || list.count > limits.maxPointerEntries)
      return Fail(Core::ErrorCategory::Validation, "conversion.descriptor_text_table",
                  "descriptor dialogue table count is invalid");
    totalTextEntries += list.count;
    if (totalTextEntries > limits.maxFamilyRecords)
      return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.descriptor_limit",
                  "descriptor dialogue entry total exceeds the configured limit");
  }
  if (Core::Status status =
        CheckTableRange(descriptor, descriptor.placeTableAddress,
                        static_cast<std::uint64_t>(descriptor.placeCount) * descriptor.placeRecordBytes, "place");
      !status)
    return status;
  if (Core::Status status = CheckTableRange(descriptor, descriptor.exitIndexAddress,
                                            static_cast<std::uint64_t>(descriptor.placeCount + 1u) * 2u, "exit index");
      !status)
    return status;
  if (Core::Status status = CheckTableRange(descriptor, descriptor.chestIndexAddress,
                                            static_cast<std::uint64_t>(descriptor.placeCount + 1u) * 2u, "chest index");
      !status)
    return status;
  if (Core::Status status = CheckTableRange(descriptor, descriptor.layoutPointerTableAddress,
                                            static_cast<std::uint64_t>(descriptor.layoutCount) * 3u, "layout pointer");
      !status)
    return status;
  if (Core::Status status = CheckTableRange(descriptor, descriptor.scriptPointerTableAddress,
                                            static_cast<std::uint64_t>(descriptor.scriptCount) * 3u, "script pointer");
      !status)
    return status;
  if (Core::Status status =
        CheckTableRange(descriptor, descriptor.enemyTableAddress,
                        static_cast<std::uint64_t>(descriptor.enemyCount) * descriptor.enemyRecordBytes, "enemy");
      !status)
    return status;
  if (Core::Status status =
        CheckTableRange(descriptor, descriptor.lootTableAddress,
                        static_cast<std::uint64_t>(descriptor.enemyCount) * descriptor.lootRecordBytes, "loot");
      !status)
    return status;
  if (Core::Status status = CheckTableRange(descriptor, descriptor.commonWordTableAddress,
                                            static_cast<std::uint64_t>(descriptor.commonWordLimit) * 2u, "common word");
      !status)
    return status;
  for (std::size_t index = 0; index < descriptor.textLists.size(); ++index)
  {
    const TextListSpec& list = descriptor.textLists[index];
    if (Core::Status status =
          CheckTableRange(descriptor, list.address, static_cast<std::uint64_t>(list.count) * 2u, "text list");
        !status)
      return status;
  }
  std::uint64_t ignored = 0;
  if (Core::Status status = FileOffsetForAddress(descriptor, descriptor.songCountAddress, ignored); !status)
    return Fail(Core::ErrorCategory::Validation, "conversion.descriptor_table",
                "song count address is outside the descriptor mapping");
  if (Core::Status status = FileOffsetForAddress(descriptor, descriptor.songPointerTableAddress, ignored); !status)
    return Fail(Core::ErrorCategory::Validation, "conversion.descriptor_table",
                "song pointer table address is outside the descriptor mapping");
  if (Core::Status status = FileOffsetForAddress(descriptor, descriptor.effectSetAddress, ignored); !status)
    return Fail(Core::ErrorCategory::Validation, "conversion.descriptor_table",
                "effect set address is outside the descriptor mapping");
  if (Core::Status status = FileOffsetForAddress(descriptor, descriptor.exitDataAddress, ignored); !status)
    return Fail(Core::ErrorCategory::Validation, "conversion.descriptor_table",
                "exit data address is outside the descriptor mapping");
  if (Core::Status status = FileOffsetForAddress(descriptor, descriptor.chestDataAddress, ignored); !status)
    return Fail(Core::ErrorCategory::Validation, "conversion.descriptor_table",
                "chest data address is outside the descriptor mapping");
  if (Core::Status status = FileOffsetForAddress(descriptor, descriptor.paletteTableAddress, ignored); !status)
    return Fail(Core::ErrorCategory::Validation, "conversion.descriptor_table",
                "palette table address is outside the descriptor mapping");
  return Core::Status::Ok();
}

Core::Status ParseDescriptorConfig(std::string_view text, ConversionLimits limits, ConversionDescriptor& out)
{
  const std::vector<std::string_view> lines = SplitLines(text);
  if (lines.empty() || lines[0] != "ct-conversion-descriptor-v1")
    return Fail(Core::ErrorCategory::MalformedInput, "conversion.descriptor_format",
                "descriptor configuration header does not match the supported schema");
  ConversionDescriptor descriptor = DefaultDescriptor();
  descriptor.name.clear();
  std::map<std::string, std::string> fields;
  for (std::size_t index = 1u; index < lines.size(); ++index)
  {
    std::string line = Trim(lines[index]);
    if (line.empty() || line.front() == '#')
      continue;
    if (line.size() > 512u)
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.descriptor_format",
                  "descriptor configuration line exceeds the byte bound");
    const std::size_t equals = line.find('=');
    if (equals == std::string::npos || equals == 0u)
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.descriptor_format",
                  "descriptor configuration field is missing '='");
    const std::string key = Trim(std::string_view(line).substr(0u, equals));
    const std::string value = Trim(std::string_view(line).substr(equals + 1u));
    if (!fields.emplace(key, value).second)
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.descriptor_format",
                  "descriptor configuration field is duplicated");
    if (fields.size() > 128u)
      return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.descriptor_limit",
                  "descriptor configuration field count exceeds the supported bound");
  }
  const std::set<std::string> Allowed = {
    "name",
    "format_family",
    "native_namespace",
    "mapping",
    "min_image_bytes",
    "max_image_bytes",
    "header_offset",
    "header_map_mode",
    "place_table_address",
    "place_count",
    "place_record_bytes",
    "exit_index_address",
    "exit_data_address",
    "chest_index_address",
    "chest_data_address",
    "layout_pointer_table_address",
    "layout_count",
    "palette_table_address",
    "palette_bytes",
    "script_pointer_table_address",
    "script_count",
    "enemy_table_address",
    "enemy_count",
    "enemy_record_bytes",
    "loot_table_address",
    "loot_record_bytes",
    "song_count_address",
    "song_pointer_table_address",
    "effect_set_address",
    "common_word_table_address",
    "common_word_limit",
  };
  for (const auto& [key, value] : fields)
  {
    if (Allowed.count(key) == 0u && key.rfind("text_list_", 0u) != 0u)
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.descriptor_format",
                  "descriptor configuration field key is unknown");
    (void)value;
  }
  const auto requiredString = [&](std::string_view key, std::string& target) -> Core::Status
  {
    const auto iterator = fields.find(std::string(key));
    if (iterator == fields.end() || iterator->second.empty())
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.descriptor_format",
                  "descriptor configuration is missing a required field");
    target = iterator->second;
    return Core::Status::Ok();
  };
  if (Core::Status status = requiredString("name", descriptor.name); !status)
    return status;
  if (const auto iterator = fields.find("format_family"); iterator != fields.end())
    descriptor.formatFamily = iterator->second;
  if (const auto iterator = fields.find("native_namespace"); iterator != fields.end())
    descriptor.nativeNamespace = iterator->second;
  if (const auto iterator = fields.find("mapping"); iterator != fields.end())
  {
    if (iterator->second == "linear_hirom4m")
      descriptor.mapping = ImageMapping::LinearHiROM4M;
    else if (iterator->second == "linear_expanded8m")
      descriptor.mapping = ImageMapping::LinearExpanded8M;
    else
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.descriptor_mapping",
                  "descriptor mapping token is unknown");
  }
  if (Core::Status status = AssignSize(fields, "min_image_bytes", descriptor.minImageBytes); !status)
    return status;
  if (Core::Status status = AssignSize(fields, "max_image_bytes", descriptor.maxImageBytes); !status)
    return status;
  if (Core::Status status = AssignSize(fields, "header_offset", descriptor.headerOffset); !status)
    return status;
  if (const auto iterator = fields.find("header_map_mode"); iterator != fields.end())
  {
    std::uint64_t value = 0;
    if (Core::Status status = ParseUnsignedValue(iterator->second, value); !status)
      return status;
    if (value > 0xFFu)
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.descriptor_value",
                  "descriptor header map mode does not fit in one byte");
    descriptor.headerMapMode = static_cast<std::uint8_t>(value);
  }
  const auto assignU32 = [&](std::string_view key, std::uint32_t& target) -> Core::Status
  {
    if (fields.find(std::string(key)) == fields.end())
      return Core::Status::Ok();
    return AssignU32(fields, key, target);
  };
  const auto assignSize = [&](std::string_view key, std::size_t& target) -> Core::Status
  { return AssignSize(fields, key, target); };
  if (Core::Status status = assignU32("place_table_address", descriptor.placeTableAddress); !status)
    return status;
  if (Core::Status status = assignSize("place_count", descriptor.placeCount); !status)
    return status;
  if (Core::Status status = assignSize("place_record_bytes", descriptor.placeRecordBytes); !status)
    return status;
  if (Core::Status status = assignU32("exit_index_address", descriptor.exitIndexAddress); !status)
    return status;
  if (Core::Status status = assignU32("exit_data_address", descriptor.exitDataAddress); !status)
    return status;
  if (Core::Status status = assignU32("chest_index_address", descriptor.chestIndexAddress); !status)
    return status;
  if (Core::Status status = assignU32("chest_data_address", descriptor.chestDataAddress); !status)
    return status;
  if (Core::Status status = assignU32("layout_pointer_table_address", descriptor.layoutPointerTableAddress); !status)
    return status;
  if (Core::Status status = assignSize("layout_count", descriptor.layoutCount); !status)
    return status;
  if (Core::Status status = assignU32("palette_table_address", descriptor.paletteTableAddress); !status)
    return status;
  if (Core::Status status = assignSize("palette_bytes", descriptor.paletteBytes); !status)
    return status;
  if (Core::Status status = assignU32("script_pointer_table_address", descriptor.scriptPointerTableAddress); !status)
    return status;
  if (Core::Status status = assignSize("script_count", descriptor.scriptCount); !status)
    return status;
  if (Core::Status status = assignU32("enemy_table_address", descriptor.enemyTableAddress); !status)
    return status;
  if (Core::Status status = assignSize("enemy_count", descriptor.enemyCount); !status)
    return status;
  if (Core::Status status = assignSize("enemy_record_bytes", descriptor.enemyRecordBytes); !status)
    return status;
  if (Core::Status status = assignU32("loot_table_address", descriptor.lootTableAddress); !status)
    return status;
  if (Core::Status status = assignSize("loot_record_bytes", descriptor.lootRecordBytes); !status)
    return status;
  if (Core::Status status = assignU32("song_count_address", descriptor.songCountAddress); !status)
    return status;
  if (Core::Status status = assignU32("song_pointer_table_address", descriptor.songPointerTableAddress); !status)
    return status;
  if (Core::Status status = assignU32("effect_set_address", descriptor.effectSetAddress); !status)
    return status;
  if (Core::Status status = assignU32("common_word_table_address", descriptor.commonWordTableAddress); !status)
    return status;
  if (Core::Status status = assignSize("common_word_limit", descriptor.commonWordLimit); !status)
    return status;
  for (std::size_t index = 0; index < descriptor.textLists.size(); ++index)
  {
    const std::string key = "text_list_" + (index < 10u ? std::string("0") : std::string()) + std::to_string(index);
    const auto iterator = fields.find(key);
    if (iterator == fields.end())
      continue;
    const std::size_t separator = iterator->second.find(':');
    if (separator == std::string::npos)
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.descriptor_format",
                  "descriptor dialogue table override must use ADDRESS:COUNT");
    std::uint64_t address = 0;
    std::uint64_t count = 0;
    if (Core::Status status = ParseUnsignedValue(std::string_view(iterator->second).substr(0u, separator), address);
        !status)
      return status;
    if (Core::Status status = ParseUnsignedValue(std::string_view(iterator->second).substr(separator + 1u), count);
        !status)
      return status;
    if (address > 0xFFFFFFFFu || count == 0u || count > 0xFFFFu)
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.descriptor_value",
                  "descriptor dialogue table override is out of range");
    descriptor.textLists[index] = TextListSpec{static_cast<std::uint32_t>(address), static_cast<std::uint16_t>(count)};
  }
  if (Core::Status status = ValidateDescriptor(descriptor, limits); !status)
    return status;
  out = std::move(descriptor);
  return Core::Status::Ok();
}

Core::Status LoadDescriptorConfig(const std::filesystem::path& path, ConversionLimits limits, ConversionDescriptor& out)
{
  if (path.empty())
    return Fail(Core::ErrorCategory::Validation, "conversion.descriptor_path",
                "descriptor configuration path is empty");
  std::error_code error;
  const std::filesystem::file_status status = std::filesystem::symlink_status(path, error);
  if (error || !std::filesystem::exists(status))
    return Fail(Core::ErrorCategory::Validation, "conversion.descriptor_io",
                "descriptor configuration file is missing");
  if (std::filesystem::is_symlink(status) || !std::filesystem::is_regular_file(status))
    return Fail(Core::ErrorCategory::Validation, "conversion.descriptor_io",
                "descriptor configuration path is not a regular file");
  const std::uintmax_t size = std::filesystem::file_size(path, error);
  if (error || size > 64u * 1024u)
    return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.descriptor_limit",
                "descriptor configuration file exceeds the byte bound");
  std::ifstream input(path, std::ios::binary);
  if (!input)
    return Fail(Core::ErrorCategory::Validation, "conversion.descriptor_io",
                "descriptor configuration file cannot be opened");
  std::string text(static_cast<std::size_t>(size), '\0');
  input.read(text.data(), static_cast<std::streamsize>(text.size()));
  if (!input || input.gcount() != static_cast<std::streamsize>(text.size()))
    return Fail(Core::ErrorCategory::Validation, "conversion.descriptor_io",
                "descriptor configuration file cannot be read");
  return ParseDescriptorConfig(text, limits, out);
}

Core::Status FileOffsetForAddress(const ConversionDescriptor& descriptor, std::uint32_t address,
                                  std::uint64_t& outOffset)
{
  if (address >= 0xC00000u && address <= 0xFFFFFFu)
  {
    outOffset = static_cast<std::uint64_t>(address - 0xC00000u);
    return Core::Status::Ok();
  }
  if (descriptor.mapping == ImageMapping::LinearExpanded8M && address >= 0x400000u && address <= 0x7DFFFFu)
  {
    outOffset = static_cast<std::uint64_t>(address);
    return Core::Status::Ok();
  }
  return Fail(Core::ErrorCategory::Validation, "conversion.invalid_address",
              "source address is outside the descriptor mapping");
}

Core::Status TranslateImageAddress(const ConversionDescriptor& descriptor, std::uint32_t address,
                                   std::uint64_t imageBytes, std::uint64_t& outOffset)
{
  if (address >= 0xC00000u && address <= 0xFFFFFFu)
  {
    const std::uint64_t offset = static_cast<std::uint64_t>(address - 0xC00000u);
    if (offset >= imageBytes)
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.address_out_of_range",
                  "source address is outside the identified image");
    outOffset = offset;
    return Core::Status::Ok();
  }
  if (descriptor.mapping == ImageMapping::LinearExpanded8M && address >= 0x400000u && address <= 0x7DFFFFu)
  {
    const std::uint64_t offset = static_cast<std::uint64_t>(address);
    if (offset >= imageBytes)
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.address_out_of_range",
                  "source address is outside the identified image");
    outOffset = offset;
    return Core::Status::Ok();
  }
  return Fail(Core::ErrorCategory::Validation, "conversion.invalid_address",
              "source address is outside the descriptor mapping");
}

std::string NativeNamespaceToken(const ConversionDescriptor& descriptor)
{
  std::string token = descriptor.nativeNamespace;
  std::replace(token.begin(), token.end(), '.', '_');
  return token;
}

} // namespace CT::Conversion
