#pragma once

#include "conversion_types.hpp"

#include <ct/core/status.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

/// @brief Offline input identity, bounded binary reading, source coordinates and decompression.
namespace CT::Conversion
{

/// @brief Expected size of the authorized Revision US image in bytes.
inline constexpr std::size_t AuthorizedRevisionBytes = 4194304u;
/// @brief Expected SHA-256 fingerprint of the authorized Revision US image.
inline constexpr std::string_view AuthorizedRevisionSHA256 =
  "06d1c2b06b716052c5596aaa0c2e5632a027fee1a9a28439e509f813c30829a9";

/// @brief One supported source revision identity specification.
struct ROMRevisionSpec final
{
  /// @brief Expected lower-case SHA-256 digest.
  std::string_view sha256{};
  /// @brief Expected internal map mode byte.
  std::uint8_t mapMode{0};
  /// @brief Expected internal chip byte.
  std::uint8_t chipType{0};
  /// @brief Expected internal developer byte.
  std::uint8_t developer{0};
  /// @brief Expected internal revision byte.
  std::uint8_t revision{0};
  /// @brief Expected stored internal checksum word.
  std::uint16_t checksum{0};
  /// @brief Expected stored internal complement word.
  std::uint16_t complement{0};
  /// @brief Expected file size in bytes.
  std::size_t size{0};
  /// @brief Non-payload detail token recorded on a supported match.
  std::string_view detail{};
};

/// @brief Returns the supported production revision catalog (authorized US revision only).
[[nodiscard]] std::span<const ROMRevisionSpec> SupportedRevisions() noexcept;

/// @brief Result classification of input revision identification.
enum class RevisionStatus : std::uint8_t
{
  Supported,
  UnsupportedRevision,
  UnknownRevision,
  InvalidImage,
  TruncatedImage,
  UnexpectedCopierHeader,
  HeaderInconsistency,
  UnsupportedMapping,
  IOError,
};

/// @brief Returns the stable lowercase token for a revision status.
[[nodiscard]] const char* ToString(RevisionStatus status) noexcept;

/// @brief Complete non-payload identity record for one candidate input image.
struct RevisionIdentification final
{
  /// @brief Identification classification.
  RevisionStatus status{RevisionStatus::InvalidImage};
  /// @brief True only for the single authorized US revision.
  bool supported{false};
  /// @brief Input byte size.
  std::uint64_t size{0};
  /// @brief SHA-256 digest hex string.
  std::string sha256{};
  /// @brief Legacy 160-bit digest hex string.
  std::string legacyDigest{};
  /// @brief CRC-32 digest of the image.
  std::uint32_t checksum{0};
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
  /// @brief Non-payload explanation token for failed identification.
  std::string detail{};
};

/// @brief Computes a lower-case SHA-256 digest hex string.
[[nodiscard]] std::string CalculateSHA256(std::span<const std::uint8_t> input);
/// @brief Computes a lower-case legacy 160-bit digest hex string.
[[nodiscard]] std::string CalculateLegacyDigest(std::span<const std::uint8_t> input);
/// @brief Computes the standard reflected CRC-32 value.
[[nodiscard]] std::uint32_t CalculateCRC32(std::span<const std::uint8_t> input);

/// @brief Identifies an image from bytes without trusting any file name.
[[nodiscard]] RevisionIdentification IdentifyROMBytes(std::span<const std::uint8_t> input);
/// @brief Identifies an image against an explicit revision catalog.
[[nodiscard]] RevisionIdentification IdentifyROMBytes(std::span<const std::uint8_t> input,
                                                      std::span<const ROMRevisionSpec> catalog);
/// @brief Identifies a local image read-only with explicit size bounds.
[[nodiscard]] Core::Status IdentifyROMPath(const std::filesystem::path& path, RevisionIdentification& out);
/// @brief Identifies a local image against an explicit revision catalog.
[[nodiscard]] Core::Status IdentifyROMPath(const std::filesystem::path& path, RevisionIdentification& out,
                                           std::span<const ROMRevisionSpec> catalog);

/// @brief Bounded binary reader over an in-memory source image.
///
/// Canonical source addresses are accepted only in the documented `0xC00000..0xFFFFFF`
/// domain and translate by subtracting `0xC00000`. No memory bus or mirroring is modeled.
class ROMReader final
{
public:
  /// @brief Creates a reader that borrows no memory and owns a bounded copy of the input.
  [[nodiscard]] static Core::Status Create(std::span<const std::uint8_t> bytes, ConversionLimits limits,
                                           ROMReader& out);
  /// @brief Opens and verifies the authorized input file read-only.
  [[nodiscard]] static Core::Status OpenAuthorized(const std::filesystem::path& path, ConversionLimits limits,
                                                   RevisionIdentification& identification, ROMReader& out);
  /// @brief Opens and verifies an input file read-only against an explicit revision catalog.
  [[nodiscard]] static Core::Status OpenAuthorized(const std::filesystem::path& path, ConversionLimits limits,
                                                   RevisionIdentification& identification, ROMReader& out,
                                                   std::span<const ROMRevisionSpec> catalog);

  /// @brief Returns the owned image size.
  [[nodiscard]] std::size_t Size() const noexcept { return bytes_.size(); }
  /// @brief Returns checked little-endian unsigned byte at a file offset.
  [[nodiscard]] Core::Status ReadU8(std::uint64_t offset, std::uint8_t& out) const;
  /// @brief Returns checked little-endian 16-bit value at a file offset.
  [[nodiscard]] Core::Status ReadU16LE(std::uint64_t offset, std::uint16_t& out) const;
  /// @brief Returns checked little-endian 24-bit value at a file offset.
  [[nodiscard]] Core::Status ReadU24LE(std::uint64_t offset, std::uint32_t& out) const;
  /// @brief Returns checked 32-bit value at a file offset.
  [[nodiscard]] Core::Status ReadU32LE(std::uint64_t offset, std::uint32_t& out) const;
  /// @brief Returns a bounded checked byte span at a file offset.
  [[nodiscard]] Core::Status ReadSpan(std::uint64_t offset, std::size_t length,
                                      std::span<const std::uint8_t>& out) const;
  /// @brief Returns checked slice of the image copied into an owned string.
  [[nodiscard]] Core::Status ReadText(std::uint64_t offset, std::size_t length, std::string& out) const;

  /// @brief Translates a canonical `0xC00000..0xFFFFFF` address to a file offset.
  [[nodiscard]] Core::Status TranslateAddress(std::uint32_t address, std::uint64_t& outOffset) const;
  /// @brief Reads one byte at a canonical source address.
  [[nodiscard]] Core::Status ReadAddressU8(std::uint32_t address, std::uint8_t& out) const;
  /// @brief Reads a little-endian 16-bit value at a canonical source address.
  [[nodiscard]] Core::Status ReadAddressU16LE(std::uint32_t address, std::uint16_t& out) const;
  /// @brief Reads a little-endian 24-bit value at a canonical source address.
  [[nodiscard]] Core::Status ReadAddressU24LE(std::uint32_t address, std::uint32_t& out) const;
  /// @brief Reads a little-endian 32-bit value at a canonical source address.
  [[nodiscard]] Core::Status ReadAddressU32LE(std::uint32_t address, std::uint32_t& out) const;
  /// @brief Reads a bounded span starting at a canonical source address.
  [[nodiscard]] Core::Status ReadAddressSpan(std::uint32_t address, std::size_t maxLength,
                                             std::span<const std::uint8_t>& out) const;
  /// @brief Reads one pointer-table entry from a canonical table address.
  [[nodiscard]] Core::Status ReadPointerTableEntry(std::uint32_t tableAddress, std::size_t entryIndex,
                                                   std::size_t maxEntries, std::uint32_t& out) const;
  /// @brief Reads a fixed-width table of 16-bit values with a count bound.
  [[nodiscard]] Core::Status ReadU16Table(std::uint32_t tableAddress, std::size_t count, std::size_t maxEntries,
                                          std::vector<std::uint16_t>& out) const;

private:
  std::vector<std::uint8_t> bytes_{};
  ConversionLimits limits_{};
};

/// @brief Bounded decoder for the recovered compressed block stream format.
///
/// Input is a compressed stream starting at the translated source address. The decoder
/// validates framing, item counts, back-reference distance, overlap-safe copying, part
/// monotonicity, input consumption and output allocation bounds before publication.
[[nodiscard]] Core::Status DecompressAt(const ROMReader& reader, std::uint32_t address, ConversionLimits limits,
                                        std::vector<std::uint8_t>& out, std::size_t& consumedBytes);

} // namespace CT::Conversion
