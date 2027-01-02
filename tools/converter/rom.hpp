#pragma once

#include "conversion_types.hpp"
#include "descriptor.hpp"

#include <ct/core/status.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

/// @brief Offline source identity, bounded binary reading, format compatibility and decompression.
namespace CT::Conversion
{

/// @brief Expected size of the authorized Revision US verification image in bytes.
inline constexpr std::size_t AuthorizedRevisionBytes = 4194304u;
/// @brief Expected SHA-256 fingerprint of the authorized Revision US verification image.
inline constexpr std::string_view AuthorizedRevisionSHA256 =
  "06d1c2b06b716052c5596aaa0c2e5632a027fee1a9a28439e509f813c30829a9";

/// @brief Optional known-source recognition independent of format compatibility.
enum class KnownSourceIdentity : std::uint8_t
{
  /// @brief Digest does not match a recognized verification reference.
  Unknown,
  /// @brief Exact digest and size match the authorized US retail verification reference.
  AuthorizedUSRetail,
};

/// @brief Returns the stable lowercase token for a known-source classification.
[[nodiscard]] const char* ToString(KnownSourceIdentity identity) noexcept;

/// @brief Structural compatibility classification independent of source digest.
enum class CompatibilityStatus : std::uint8_t
{
  /// @brief Structurally compatible and all examined content parsed.
  Compatible,
  /// @brief Compatible format with explicit unsupported semantic constructs.
  CompatibleWithUnsupportedConstructs,
  /// @brief Compatible format with partial conversion refusals.
  PartiallyCompatible,
  /// @brief Multiple candidate descriptors matched and no descriptor was selected.
  AmbiguousFormat,
  /// @brief Header or mapping does not match a supported convention.
  UnsupportedMapping,
  /// @brief Image size or format extension is outside the supported convention.
  UnsupportedFormat,
  /// @brief A leading 512-byte copier header is present and not supported.
  UnexpectedCopierHeader,
  /// @brief Header or required table structure is malformed.
  MalformedInput,
  /// @brief Input exceeds configured resource limits.
  ResourceLimitExceeded,
  /// @brief Input file could not be read.
  IOError,
};

/// @brief Returns the stable lowercase token for a compatibility status.
[[nodiscard]] const char* ToString(CompatibilityStatus status) noexcept;

/// @brief Exact source-image identity evidence retained independently of compatibility.
struct SourceIdentity final
{
  /// @brief Input byte size.
  std::uint64_t size{0};
  /// @brief SHA-256 digest hex string.
  std::string sha256{};
  /// @brief Legacy 160-bit digest hex string.
  std::string legacyDigest{};
  /// @brief CRC-32 digest of the image.
  std::uint32_t crc32{0};
  /// @brief Canonical internal map mode byte.
  std::uint8_t mapMode{0};
  /// @brief Canonical internal chip byte.
  std::uint8_t chipType{0};
  /// @brief Canonical internal mapping revision byte.
  std::uint8_t revision{0};
  /// @brief Canonical internal developer byte.
  std::uint8_t developer{0};
  /// @brief Stored internal complement word.
  std::uint16_t storedComplement{0};
  /// @brief Stored internal checksum word.
  std::uint16_t storedChecksum{0};
};

/// @brief Structural format compatibility result for one source image.
struct FormatCompatibility final
{
  /// @brief Structural or final compatibility classification.
  CompatibilityStatus status{CompatibilityStatus::MalformedInput};
  /// @brief Selected descriptor identifier, or empty when none was selected.
  std::string descriptorName{};
  /// @brief Selected descriptor format family, or empty when none was selected.
  std::string formatFamily{};
  /// @brief True when structural checks pass for the selected descriptor.
  bool structurallyCompatible{false};
  /// @brief Candidate descriptor names when identification is ambiguous.
  std::vector<std::string> candidates{};
  /// @brief Non-payload explanation token for the compatibility result.
  std::string detail{};
};

/// @brief Complete non-payload identification record separating identity from compatibility.
struct ROMIdentification final
{
  /// @brief Exact source-image identity evidence.
  SourceIdentity source{};
  /// @brief Optional known-source recognition result.
  KnownSourceIdentity knownIdentity{KnownSourceIdentity::Unknown};
  /// @brief Structural format compatibility result.
  FormatCompatibility compatibility{};
};

/// @brief Computes a lower-case SHA-256 digest hex string.
[[nodiscard]] std::string CalculateSHA256(std::span<const std::uint8_t> input);
/// @brief Computes a lower-case legacy 160-bit digest hex string.
[[nodiscard]] std::string CalculateLegacyDigest(std::span<const std::uint8_t> input);
/// @brief Computes the standard reflected CRC-32 value.
[[nodiscard]] std::uint32_t CalculateCRC32(std::span<const std::uint8_t> input);

/// @brief Selects and validates a descriptor against source bytes without needing a file name.
[[nodiscard]] Core::Status ResolveROMFormat(std::span<const std::uint8_t> input, ConversionLimits limits,
                                            const ConversionOptions& options, ROMIdentification& out,
                                            ConversionDescriptor* selected = nullptr);
/// @brief Identifies an in-memory source image with the built-in descriptor set.
[[nodiscard]] Core::Status IdentifyROMBytes(std::span<const std::uint8_t> input, ConversionLimits limits,
                                            ROMIdentification& out);
/// @brief Identifies an in-memory source image with explicit selection or additional descriptors.
[[nodiscard]] Core::Status IdentifyROMBytes(std::span<const std::uint8_t> input, ConversionLimits limits,
                                            const ConversionOptions& options, ROMIdentification& out);
/// @brief Identifies a local image read-only with explicit size bounds.
[[nodiscard]] Core::Status IdentifyROMPath(const std::filesystem::path& path, ConversionLimits limits,
                                           ROMIdentification& out);
/// @brief Identifies a local image with explicit selection or additional descriptors.
[[nodiscard]] Core::Status IdentifyROMPath(const std::filesystem::path& path, ConversionLimits limits,
                                           const ConversionOptions& options, ROMIdentification& out);

/// @brief Bounded binary reader over an in-memory source image and one mapping descriptor.
class ROMReader final
{
public:
  /// @brief Creates a reader using the default descriptor with a bounded owned copy.
  [[nodiscard]] static Core::Status Create(std::span<const std::uint8_t> bytes, ConversionLimits limits,
                                           ROMReader& out);
  /// @brief Creates a reader using an explicit descriptor with a bounded owned copy.
  [[nodiscard]] static Core::Status Create(std::span<const std::uint8_t> bytes, ConversionLimits limits,
                                           const ConversionDescriptor& descriptor, ROMReader& out);
  /// @brief Opens a local image read-only, resolves structural compatibility and returns a bounded reader.
  [[nodiscard]] static Core::Status Open(const std::filesystem::path& path, ConversionLimits limits,
                                         const ConversionOptions& options, ROMIdentification& identification,
                                         ROMReader& out);
  /// @brief Opens a local image read-only with automatic built-in descriptor selection.
  [[nodiscard]] static Core::Status Open(const std::filesystem::path& path, ConversionLimits limits,
                                         ROMIdentification& identification, ROMReader& out);

  /// @brief Returns the descriptor selected for this reader.
  [[nodiscard]] const ConversionDescriptor& Descriptor() const noexcept { return descriptor_; }
  /// @brief Returns the owned image size.
  [[nodiscard]] std::size_t Size() const noexcept { return bytes_.size(); }
  /// @brief Returns checked little-endian unsigned byte at a file offset.
  [[nodiscard]] Core::Status ReadU8(std::uint64_t offset, std::uint8_t& out) const;
  /// @brief Returns checked little-endian 16-bit value at a file offset.
  [[nodiscard]] Core::Status ReadU16LE(std::uint64_t offset, std::uint16_t& out) const;
  /// @brief Returns checked 24-bit value at a file offset.
  [[nodiscard]] Core::Status ReadU24LE(std::uint64_t offset, std::uint32_t& out) const;
  /// @brief Returns checked 32-bit value at a file offset.
  [[nodiscard]] Core::Status ReadU32LE(std::uint64_t offset, std::uint32_t& out) const;
  /// @brief Returns a bounded checked byte span at a file offset.
  [[nodiscard]] Core::Status ReadSpan(std::uint64_t offset, std::size_t length,
                                      std::span<const std::uint8_t>& out) const;
  /// @brief Returns checked slice of the image copied into an owned string.
  [[nodiscard]] Core::Status ReadText(std::uint64_t offset, std::size_t length, std::string& out) const;

  /// @brief Translates a mapped source address to a bounded file offset.
  [[nodiscard]] Core::Status TranslateAddress(std::uint32_t address, std::uint64_t& outOffset) const;
  /// @brief Reads one byte at a mapped source address.
  [[nodiscard]] Core::Status ReadAddressU8(std::uint32_t address, std::uint8_t& out) const;
  /// @brief Reads a little-endian 16-bit value at a mapped source address.
  [[nodiscard]] Core::Status ReadAddressU16LE(std::uint32_t address, std::uint16_t& out) const;
  /// @brief Reads a little-endian 24-bit value at a mapped source address.
  [[nodiscard]] Core::Status ReadAddressU24LE(std::uint32_t address, std::uint32_t& out) const;
  /// @brief Reads a little-endian 32-bit value at a mapped source address.
  [[nodiscard]] Core::Status ReadAddressU32LE(std::uint32_t address, std::uint32_t& out) const;
  /// @brief Reads a bounded span starting at a mapped source address.
  [[nodiscard]] Core::Status ReadAddressSpan(std::uint32_t address, std::size_t maxLength,
                                             std::span<const std::uint8_t>& out) const;
  /// @brief Reads one pointer-table entry from a mapped table address.
  [[nodiscard]] Core::Status ReadPointerTableEntry(std::uint32_t tableAddress, std::size_t entryIndex,
                                                   std::size_t maxEntries, std::uint32_t& out) const;
  /// @brief Reads a fixed-width table of 16-bit values with a count bound.
  [[nodiscard]] Core::Status ReadU16Table(std::uint32_t tableAddress, std::size_t count, std::size_t maxEntries,
                                          std::vector<std::uint16_t>& out) const;

private:
  std::vector<std::uint8_t> bytes_{};
  ConversionLimits limits_{};
  ConversionDescriptor descriptor_{};
};

/// @brief Bounded decoder for the recovered compressed block stream format.
///
/// Input is a compressed stream starting at the translated source address. The decoder
/// validates framing, item counts, back-reference distance, overlap-safe copying, part
/// monotonicity, input consumption and output allocation bounds before publication.
[[nodiscard]] Core::Status DecompressAt(const ROMReader& reader, std::uint32_t address, ConversionLimits limits,
                                        std::vector<std::uint8_t>& out, std::size_t& consumedBytes);

} // namespace CT::Conversion
