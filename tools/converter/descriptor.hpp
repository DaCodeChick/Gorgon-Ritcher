#pragma once

#include "conversion_types.hpp"

#include <ct/core/status.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/// @brief Bounded conversion-format descriptors, mapping conventions and explicit selection.
namespace CT::Conversion
{

/// @brief Supported bounded source-address mapping conventions.
enum class ImageMapping : std::uint8_t
{
  /// @brief Linear HiROM convention: `0xC00000..0xFFFFFF` maps to file offsets `0..0x3FFFFF`.
  LinearHiROM4M,
  /// @brief Expanded linear convention: first 4 MiB at `0xC00000..0xFFFFFF`; next region at
  /// `0x400000..0x7DFFFF` maps linearly to file offsets `0x400000..0x7DFFFF`.
  LinearExpanded8M,
};

/// @brief Returns the stable lowercase token for an image mapping convention.
[[nodiscard]] const char* ToString(ImageMapping mapping) noexcept;

/// @brief One dialogue pointer-table location and bounded entry count.
struct TextListSpec final
{
  /// @brief Canonical source address of the 16-bit pointer table.
  std::uint32_t address{0};
  /// @brief Maximum pointer entries in the table.
  std::uint16_t count{0};
};

/// @brief Bounded description of one supported source data-format convention.
///
/// A descriptor names a format, never an approved ROM image. It carries mapping,
/// image-size constraints, table locations, counts, widths, header interpretation,
/// native package namespace and documented format limitations.
struct ConversionDescriptor final
{
  /// @brief Stable descriptor identifier used by explicit selection and diagnostics.
  std::string name{};
  /// @brief Format family token recorded with compatibility results.
  std::string formatFamily{};
  /// @brief Native package namespace root, validated under the Chrono Trigger `ct` namespace.
  std::string nativeNamespace{};
  /// @brief Supported source-address mapping convention.
  ImageMapping mapping{ImageMapping::LinearHiROM4M};
  /// @brief Minimum accepted payload byte size.
  std::size_t minImageBytes{0};
  /// @brief Maximum accepted payload byte size.
  std::size_t maxImageBytes{0};
  /// @brief Canonical SNES header file offset.
  std::size_t headerOffset{0xFFC0u};
  /// @brief Required internal map-mode byte at `headerOffset + 0x15`.
  std::uint8_t headerMapMode{0x31u};
  /// @brief Source address of the fixed-width place table.
  std::uint32_t placeTableAddress{0xF60000u};
  /// @brief Place record count.
  std::size_t placeCount{512u};
  /// @brief Place record width in bytes.
  std::size_t placeRecordBytes{14u};
  /// @brief Source address of the 16-bit place exit index table.
  std::uint32_t exitIndexAddress{0xE50000u};
  /// @brief Source address of the place exit data region.
  std::uint32_t exitDataAddress{0xE50000u};
  /// @brief Source address of the 16-bit chest index table.
  std::uint32_t chestIndexAddress{0xF5F000u};
  /// @brief Source address of the chest data region.
  std::uint32_t chestDataAddress{0xF50000u};
  /// @brief Source address of the 24-bit layout pointer table.
  std::uint32_t layoutPointerTableAddress{0xF61E00u};
  /// @brief Layout pointer-table entry count.
  std::size_t layoutCount{201u};
  /// @brief Source address of the fixed-width palette table.
  std::uint32_t paletteTableAddress{0xF624C0u};
  /// @brief Palette record width in bytes.
  std::size_t paletteBytes{210u};
  /// @brief Source address of the 24-bit script pointer table.
  std::uint32_t scriptPointerTableAddress{0xFCF9F0u};
  /// @brief Script pointer-table entry count.
  std::size_t scriptCount{513u};
  /// @brief Source address of the fixed-width enemy table.
  std::uint32_t enemyTableAddress{0xCC4700u};
  /// @brief Enemy record count.
  std::size_t enemyCount{256u};
  /// @brief Enemy record width in bytes.
  std::size_t enemyRecordBytes{23u};
  /// @brief Source address of the enemy loot table.
  std::uint32_t lootTableAddress{0xCC5E00u};
  /// @brief Enemy loot record width in bytes.
  std::size_t lootRecordBytes{7u};
  /// @brief Source address of the one-byte song count.
  std::uint32_t songCountAddress{0xC70AE9u};
  /// @brief Source address of the 24-bit song pointer table.
  std::uint32_t songPointerTableAddress{0xC70D18u};
  /// @brief Source address of the effect set metadata block.
  std::uint32_t effectSetAddress{0xC74309u};
  /// @brief Source address of the common-word pointer table.
  std::uint32_t commonWordTableAddress{0xDEFA00u};
  /// @brief Maximum common-word table entries.
  std::size_t commonWordLimit{256u};
  /// @brief Dialogue pointer-table locations and entry counts.
  std::array<TextListSpec, 26> textLists{};
  /// @brief Bounded comma-separated supported format extension tokens.
  std::string formatExtensions{};
  /// @brief Explicit semantic limitations of the described format convention.
  std::string limitations{};
};

/// @brief Bounded conversion invocation policy and descriptor selection inputs.
struct ConversionOptions final
{
  /// @brief Explicit descriptor; when set, automatic discovery is not used.
  std::optional<ConversionDescriptor> descriptor{};
  /// @brief Additional candidate descriptors considered during automatic discovery.
  std::vector<ConversionDescriptor> additionalDescriptors{};
  /// @brief When false, any refused or unsupported content constructs fail conversion.
  bool allowPartialConversion{true};
};

/// @brief Returns the built-in bounded format descriptors.
[[nodiscard]] std::span<const ConversionDescriptor> BuiltinDescriptors() noexcept;

/// @brief Returns the default US retail-format descriptor (`ct-us-retail-v1`).
[[nodiscard]] const ConversionDescriptor& DefaultDescriptor() noexcept;

/// @brief Validates descriptor fields, namespace, table ranges and configured limits.
[[nodiscard]] Core::Status ValidateDescriptor(const ConversionDescriptor& descriptor, ConversionLimits limits);

/// @brief Parses one bounded `ct-conversion-descriptor-v1` configuration document.
[[nodiscard]] Core::Status ParseDescriptorConfig(std::string_view text, ConversionLimits limits,
                                                 ConversionDescriptor& out);
/// @brief Loads and parses a bounded descriptor configuration file.
[[nodiscard]] Core::Status LoadDescriptorConfig(const std::filesystem::path& path, ConversionLimits limits,
                                                ConversionDescriptor& out);

/// @brief Translates a mapped source address to a bounded file offset within `imageBytes`.
[[nodiscard]] Core::Status TranslateImageAddress(const ConversionDescriptor& descriptor, std::uint32_t address,
                                                 std::uint64_t imageBytes, std::uint64_t& outOffset);
/// @brief Translates a mapped source address to a file offset without an image-size bound.
[[nodiscard]] Core::Status FileOffsetForAddress(const ConversionDescriptor& descriptor, std::uint32_t address,
                                                std::uint64_t& outOffset);

/// @brief Returns the package-name prefix derived from the descriptor native namespace.
[[nodiscard]] std::string NativeNamespaceToken(const ConversionDescriptor& descriptor);

} // namespace CT::Conversion
