#pragma once

#include "converter.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace CT::ConversionTest
{

/// @brief Independently authored synthetic ROM image and expected identity fields.
struct SyntheticImage final
{
  /// @brief Complete synthetic image bytes.
  std::vector<std::uint8_t> bytes{};
  /// @brief Expected lowercase SHA-256 digest.
  std::string digest{};
  /// @brief Stored header checksum.
  std::uint16_t checksum{0xEDCBu};
  /// @brief Stored header checksum complement.
  std::uint16_t complement{0x1234u};
};

inline void WriteU16(std::vector<std::uint8_t>& bytes, std::size_t offset, std::uint16_t value)
{
  bytes[offset] = static_cast<std::uint8_t>(value & 0xFFu);
  bytes[offset + 1u] = static_cast<std::uint8_t>((value >> 8u) & 0xFFu);
}

inline void WriteU24(std::vector<std::uint8_t>& bytes, std::size_t offset, std::uint32_t value)
{
  bytes[offset] = static_cast<std::uint8_t>(value & 0xFFu);
  bytes[offset + 1u] = static_cast<std::uint8_t>((value >> 8u) & 0xFFu);
  bytes[offset + 2u] = static_cast<std::uint8_t>((value >> 16u) & 0xFFu);
}

inline void WriteLiteralStream(std::vector<std::uint8_t>& bytes, std::size_t offset, std::vector<std::uint8_t> payload)
{
  const std::size_t fullGroups = payload.size() / 8u;
  const std::size_t remainder = payload.size() % 8u;
  if (remainder == 0u)
  {
    const std::size_t segmentSize = payload.size() + fullGroups;
    WriteU16(bytes, offset, static_cast<std::uint16_t>(segmentSize));
    std::size_t cursor = offset + 2u;
    for (std::size_t group = 0; group < fullGroups; ++group)
    {
      bytes[cursor++] = 0u;
      for (std::size_t item = 0; item < 8u; ++item)
        bytes[cursor++] = payload[group * 8u + item];
    }
    bytes[offset + 2u + segmentSize] = 0u;
    return;
  }
  if (fullGroups == 0u)
  {
    while ((payload.size() % 8u) != 0u)
      payload.push_back(0u);
    const std::size_t groupCount = payload.size() / 8u;
    const std::size_t segmentSize = payload.size() + groupCount;
    WriteU16(bytes, offset, static_cast<std::uint16_t>(segmentSize));
    std::size_t cursor = offset + 2u;
    for (std::size_t group = 0; group < groupCount; ++group)
    {
      bytes[cursor++] = 0u;
      for (std::size_t item = 0; item < 8u; ++item)
        bytes[cursor++] = payload[group * 8u + item];
    }
    bytes[offset + 2u + segmentSize] = 0u;
    return;
  }
  const std::size_t part1Size = fullGroups * 9u;
  WriteU16(bytes, offset, static_cast<std::uint16_t>(part1Size));
  std::size_t cursor = offset + 2u;
  for (std::size_t group = 0; group < fullGroups; ++group)
  {
    bytes[cursor++] = 0u;
    for (std::size_t item = 0; item < 8u; ++item)
      bytes[cursor++] = payload[group * 8u + item];
  }
  const std::size_t firstEndRelative = 2u + part1Size;
  bytes[offset + firstEndRelative] = static_cast<std::uint8_t>(remainder);
  const std::size_t nextEndRelative = firstEndRelative + 4u + remainder;
  WriteU16(bytes, offset + firstEndRelative + 1u, static_cast<std::uint16_t>(nextEndRelative));
  cursor = offset + firstEndRelative + 3u;
  bytes[cursor++] = 0u;
  for (std::size_t item = 0; item < remainder; ++item)
    bytes[cursor++] = payload[fullGroups * 8u + item];
  bytes[offset + nextEndRelative] = 0u;
}

inline SyntheticImage MakeSyntheticImage()
{
  SyntheticImage image;
  image.bytes.assign(CT::Conversion::AuthorizedRevisionBytes, 0u);
  std::vector<std::uint8_t>& bytes = image.bytes;

  constexpr std::size_t HeaderOffset = 0xFFC0u;
  bytes[HeaderOffset + 0x15u] = 0x31u;
  bytes[HeaderOffset + 0x16u] = 0x02u;
  bytes[HeaderOffset + 0x1Au] = 0x33u;
  bytes[HeaderOffset + 0x1Bu] = 0x00u;
  WriteU16(bytes, HeaderOffset + 0x1Cu, image.complement);
  WriteU16(bytes, HeaderOffset + 0x1Eu, image.checksum);

  // Synthetic 16x16 layout with two tile layers and fully passable ground properties.
  std::vector<std::uint8_t> layout(6u + 512u + 256u * 3u, 0u);
  layout[0] = 0u;
  layout[1] = 0u;
  for (std::size_t cell = 0; cell < 256u; ++cell)
  {
    const std::size_t at = 6u + 512u + cell * 3u;
    layout[at] = 0u;
    layout[at + 1u] = 0u;
    layout[at + 2u] = 1u;
  }
  WriteLiteralStream(bytes, 0x300000u, layout);
  WriteU24(bytes, 0x361E00u, 0xF00000u);

  // Place records all reference layout 0 and script 0.
  for (std::size_t place = 0; place < 512u; ++place)
  {
    const std::size_t at = 0x360000u + place * 14u;
    WriteU16(bytes, at + 4u, 0u);
    WriteU16(bytes, at + 8u, 0u);
  }

  // One synthetic exit in place 0 to place 1.
  std::vector<std::uint16_t> exitStarts(513u, 0x0807u);
  exitStarts[0] = 0x0800u;
  for (std::size_t index = 0; index < exitStarts.size(); ++index)
    WriteU16(bytes, 0x250000u + index * 2u, exitStarts[index]);
  const std::size_t exitAt = 0x250000u + 0x0800u;
  bytes[exitAt] = 5u;
  bytes[exitAt + 1u] = 6u;
  bytes[exitAt + 2u] = 0u;
  bytes[exitAt + 3u] = 1u;
  bytes[exitAt + 4u] = 0u;
  bytes[exitAt + 5u] = 1u;
  bytes[exitAt + 6u] = 2u;

  // One synthetic chest in place 0.
  std::vector<std::uint16_t> chestStarts(513u, 4u);
  chestStarts[0] = 0u;
  chestStarts[1] = 4u;
  for (std::size_t index = 0; index < chestStarts.size(); ++index)
    WriteU16(bytes, 0x35F000u + index * 2u, chestStarts[index]);
  bytes[0x350000u] = 2u;
  bytes[0x350001u] = 3u;
  bytes[0x350002u] = 1u;
  bytes[0x350003u] = 0x80u;

  // One synthetic enemy record.
  const std::size_t enemyAt = 0x0C4700u;
  WriteU16(bytes, enemyAt, 120u);
  bytes[enemyAt + 2u] = 7u;
  bytes[enemyAt + 8u] = 4u;
  bytes[enemyAt + 9u] = 6u;
  bytes[enemyAt + 10u] = 8u;
  bytes[enemyAt + 11u] = 9u;
  bytes[enemyAt + 12u] = 10u;
  bytes[enemyAt + 13u] = 11u;
  bytes[enemyAt + 14u] = 12u;
  bytes[enemyAt + 15u] = 13u;

  // One synthetic music metadata block and one effect metadata entry.
  bytes[0x70AE9u] = 1u;
  WriteU24(bytes, 0x70D18u, 0xF90000u);
  const std::size_t songAt = 0x390000u;
  WriteU16(bytes, songAt, 36u);
  WriteU16(bytes, songAt + 2u + 2u + 4u, 0x1111u);
  WriteU16(bytes, songAt + 2u + 2u + 6u, 0x2222u);
  WriteU16(bytes, 0x74309u, 1024u);
  bytes[0x7430Bu] = 0x11u;
  bytes[0x7430Cu] = 0x01u;

  // One synthetic palette.
  for (std::size_t entry = 0; entry < 15u; ++entry)
  {
    const std::uint16_t colour = static_cast<std::uint16_t>(0x001Fu * (entry + 1u));
    WriteU16(bytes, 0x3624C0u + entry * 2u, colour);
  }

  // Dialogue lists point to a refused control marker, except list 0 entry 0.
  struct ListAddress final
  {
    std::uint32_t address;
    std::uint16_t count;
  };
  static constexpr std::array<ListAddress, 26> Lists = {{
    {0xD8D000u, 78u},  {0xD8DD80u, 254u}, {0xDEC000u, 187u}, {0xDEE300u, 145u}, {0xF6A000u, 106u}, {0xF6B230u, 144u},
    {0xF70000u, 217u}, {0xF701B2u, 110u}, {0xF70290u, 128u}, {0xF74900u, 240u}, {0xF74AE0u, 178u}, {0xF74C44u, 179u},
    {0xF74DAAu, 187u}, {0xF74F20u, 244u}, {0xF75108u, 175u}, {0xF84650u, 247u}, {0xF84850u, 256u}, {0xF84A50u, 166u},
    {0xF9B000u, 197u}, {0xF9B18Au, 247u}, {0xFCBA00u, 203u}, {0xFCBB96u, 196u}, {0xFF4460u, 81u},  {0xFF5860u, 85u},
    {0xFF6B00u, 186u}, {0xFF8400u, 39u},
  }};
  for (const ListAddress& list : Lists)
  {
    const std::size_t table = list.address - 0xC00000u;
    for (std::size_t entry = 0; entry < list.count; ++entry)
      WriteU16(bytes, table + entry * 2u, 0x8000u);
    const std::uint32_t markerAddress = (list.address & 0xFF0000u) | 0x8000u;
    const std::size_t marker = markerAddress - 0xC00000u;
    bytes[marker] = 1u;
    bytes[marker + 1u] = 0u;
    bytes[marker + 2u] = 0u;
  }
  WriteU16(bytes, 0xD8D000u - 0xC00000u, 0x8100u);
  bytes[0xD88100u - 0xC00000u] = 0xA0u;
  bytes[0xD88100u - 0xC00000u + 1u] = 0x06u;
  bytes[0xD88100u - 0xC00000u + 2u] = 0xA1u;
  bytes[0xD88100u - 0xC00000u + 3u] = 0x00u;

  // One synthetic supported script function showing dialogue list 0 entry 0.
  std::vector<std::uint8_t> script(40u, 0u);
  script[0] = 1u;
  WriteU16(script, 1u, 32u);
  script[33u] = 0xB8u;
  script[34u] = 0x00u;
  script[35u] = 0xD0u;
  script[36u] = 0xD8u;
  script[37u] = 0xBBu;
  script[38u] = 0x00u;
  script[39u] = 0x00u;
  WriteLiteralStream(bytes, 0x380000u, script);
  WriteU24(bytes, 0x3CF9F0u, 0xF80000u);

  image.digest = CT::Conversion::CalculateSHA256(bytes);
  return image;
}

inline SyntheticImage MakeSyntheticImageWithLayout(const std::vector<std::uint8_t>& layout)
{
  SyntheticImage image = MakeSyntheticImage();
  WriteLiteralStream(image.bytes, 0x300000u, layout);
  image.digest = CT::Conversion::CalculateSHA256(image.bytes);
  return image;
}

inline CT::Conversion::ROMRevisionSpec MakeSyntheticSpec(const SyntheticImage& image)
{
  return CT::Conversion::ROMRevisionSpec{image.digest,
                                         0x31u,
                                         0x02u,
                                         0x33u,
                                         0x00u,
                                         image.checksum,
                                         image.complement,
                                         CT::Conversion::AuthorizedRevisionBytes,
                                         "synthetic supported revision"};
}

inline bool WriteFile(const std::filesystem::path& path, std::span<const std::uint8_t> bytes)
{
  std::ofstream output(path, std::ios::binary | std::ios::trunc);
  if (!output)
    return false;
  output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  output.flush();
  return output.good();
}

inline bool WriteTextFile(const std::filesystem::path& path, std::string_view text)
{
  std::ofstream output(path, std::ios::binary | std::ios::trunc);
  if (!output)
    return false;
  output.write(text.data(), static_cast<std::streamsize>(text.size()));
  output.flush();
  return output.good();
}

inline std::string ReadTextFile(const std::filesystem::path& path)
{
  std::ifstream input(path, std::ios::binary);
  if (!input)
    return {};
  return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
}

} // namespace CT::ConversionTest
