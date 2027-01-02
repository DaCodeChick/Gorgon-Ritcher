#include "rom.hpp"

#include "converter_internal.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <limits>
#include <string_view>

namespace CT::Conversion
{
namespace
{

constexpr std::size_t HeaderOffset = 0xFFC0u;

bool AddChecked(std::uint64_t left, std::uint64_t right, std::uint64_t& out) noexcept
{
  if (right > std::numeric_limits<std::uint64_t>::max() - left)
    return false;
  out = left + right;
  return true;
}

bool MultiplyChecked(std::uint64_t left, std::uint64_t right, std::uint64_t& out) noexcept
{
  if (left != 0 && right > std::numeric_limits<std::uint64_t>::max() / left)
    return false;
  out = left * right;
  return true;
}

std::uint32_t RotateLeft(std::uint32_t value, unsigned count) noexcept
{
  return (value << count) | (value >> (32u - count));
}

std::uint32_t RotateRight(std::uint32_t value, unsigned count) noexcept
{
  return (value >> count) | (value << (32u - count));
}

std::uint8_t ReadByteAt(std::span<const std::uint8_t> input, std::size_t offset) noexcept
{
  return input[offset];
}

std::uint16_t ReadWordAt(std::span<const std::uint8_t> input, std::size_t offset) noexcept
{
  return static_cast<std::uint16_t>(static_cast<std::uint16_t>(input[offset]) |
                                    static_cast<std::uint16_t>(static_cast<std::uint16_t>(input[offset + 1u]) << 8u));
}

std::string EncodeHex(std::span<const std::uint8_t> bytes)
{
  static constexpr char Digits[] = "0123456789abcdef";
  std::string out;
  out.resize(bytes.size() * 2u);
  for (std::size_t index = 0; index < bytes.size(); ++index)
  {
    out[index * 2u] = Digits[(bytes[index] >> 4u) & 0x0Fu];
    out[index * 2u + 1u] = Digits[bytes[index] & 0x0Fu];
  }
  return out;
}

constexpr std::array<ROMRevisionSpec, 1> ProductionRevisions = {{
  ROMRevisionSpec{AuthorizedRevisionSHA256, 0x31u, 0x02u, 0x33u, 0x00u, 0x788Cu, 0x8773u, AuthorizedRevisionBytes,
                  "authorized US revision identified"},
}};

} // namespace

std::span<const ROMRevisionSpec> SupportedRevisions() noexcept
{
  return std::span<const ROMRevisionSpec>(ProductionRevisions.data(), ProductionRevisions.size());
}

const char* ToString(RevisionStatus status) noexcept
{
  switch (status)
  {
    case RevisionStatus::Supported:
      return "supported";
    case RevisionStatus::UnsupportedRevision:
      return "unsupported_revision";
    case RevisionStatus::UnknownRevision:
      return "unknown_revision";
    case RevisionStatus::InvalidImage:
      return "invalid_image";
    case RevisionStatus::TruncatedImage:
      return "truncated_image";
    case RevisionStatus::UnexpectedCopierHeader:
      return "unexpected_copier_header";
    case RevisionStatus::HeaderInconsistency:
      return "header_inconsistency";
    case RevisionStatus::UnsupportedMapping:
      return "unsupported_mapping";
    case RevisionStatus::IOError:
      return "io_error";
  }
  return "invalid_image";
}

std::string CalculateSHA256(std::span<const std::uint8_t> input)
{
  static constexpr std::array<std::uint32_t, 64> Constants = {
    0x428A2F98u, 0x71374491u, 0xB5C0FBCFu, 0xE9B5DBA5u, 0x3956C25Bu, 0x59F111F1u, 0x923F82A4u, 0xAB1C5ED5u,
    0xD807AA98u, 0x12835B01u, 0x243185BEu, 0x550C7DC3u, 0x72BE5D74u, 0x80DEB1FEu, 0x9BDC06A7u, 0xC19BF174u,
    0xE49B69C1u, 0xEFBE4786u, 0x0FC19DC6u, 0x240CA1CCu, 0x2DE92C6Fu, 0x4A7484AAu, 0x5CB0A9DCu, 0x76F988DAu,
    0x983E5152u, 0xA831C66Du, 0xB00327C8u, 0xBF597FC7u, 0xC6E00BF3u, 0xD5A79147u, 0x06CA6351u, 0x14292967u,
    0x27B70A85u, 0x2E1B2138u, 0x4D2C6DFCu, 0x53380D13u, 0x650A7354u, 0x766A0ABBu, 0x81C2C92Eu, 0x92722C85u,
    0xA2BFE8A1u, 0xA81A664Bu, 0xC24B8B70u, 0xC76C51A3u, 0xD192E819u, 0xD6990624u, 0xF40E3585u, 0x106AA070u,
    0x19A4C116u, 0x1E376C08u, 0x2748774Cu, 0x34B0BCB5u, 0x391C0CB3u, 0x4ED8AA4Au, 0x5B9CCA4Fu, 0x682E6FF3u,
    0x748F82EEu, 0x78A5636Fu, 0x84C87814u, 0x8CC70208u, 0x90BEFFFAu, 0xA4506CEBu, 0xBEF9A3F7u, 0xC67178F2u};

  std::array<std::uint32_t, 8> state = {0x6A09E667u, 0xBB67AE85u, 0x3C6EF372u, 0xA54FF53Au,
                                        0x510E527Fu, 0x9B05688Cu, 0x1F83D9ABu, 0x5BE0CD19u};
  std::vector<std::uint8_t> data(input.begin(), input.end());
  const std::uint64_t bitLength = static_cast<std::uint64_t>(input.size()) * 8u;
  data.push_back(0x80u);
  while ((data.size() % 64u) != 56u)
    data.push_back(0u);
  for (int shift = 56; shift >= 0; shift -= 8)
    data.push_back(static_cast<std::uint8_t>((bitLength >> static_cast<unsigned>(shift)) & 0xFFu));

  std::array<std::uint32_t, 64> words{};
  for (std::size_t block = 0; block < data.size(); block += 64u)
  {
    for (std::size_t index = 0; index < 16u; ++index)
    {
      const std::size_t offset = block + index * 4u;
      words[index] =
        (static_cast<std::uint32_t>(data[offset]) << 24u) | (static_cast<std::uint32_t>(data[offset + 1u]) << 16u) |
        (static_cast<std::uint32_t>(data[offset + 2u]) << 8u) | static_cast<std::uint32_t>(data[offset + 3u]);
    }
    for (std::size_t index = 16u; index < 64u; ++index)
    {
      const std::uint32_t first = words[index - 15u];
      const std::uint32_t second = words[index - 2u];
      const std::uint32_t sigma0 = RotateRight(first, 7u) ^ RotateRight(first, 18u) ^ (first >> 3u);
      const std::uint32_t sigma1 = RotateRight(second, 17u) ^ RotateRight(second, 19u) ^ (second >> 10u);
      words[index] = words[index - 16u] + sigma0 + words[index - 7u] + sigma1;
    }

    std::uint32_t a = state[0];
    std::uint32_t b = state[1];
    std::uint32_t c = state[2];
    std::uint32_t d = state[3];
    std::uint32_t e = state[4];
    std::uint32_t f = state[5];
    std::uint32_t g = state[6];
    std::uint32_t h = state[7];
    for (std::size_t index = 0; index < 64u; ++index)
    {
      const std::uint32_t sum1 = RotateRight(e, 6u) ^ RotateRight(e, 11u) ^ RotateRight(e, 25u);
      const std::uint32_t choose = (e & f) ^ (~e & g);
      const std::uint32_t temp1 = h + sum1 + choose + Constants[index] + words[index];
      const std::uint32_t sum0 = RotateRight(a, 2u) ^ RotateRight(a, 13u) ^ RotateRight(a, 22u);
      const std::uint32_t majority = (a & b) ^ (a & c) ^ (b & c);
      const std::uint32_t temp2 = sum0 + majority;
      h = g;
      g = f;
      f = e;
      e = d + temp1;
      d = c;
      c = b;
      b = a;
      a = temp1 + temp2;
    }
    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
    state[5] += f;
    state[6] += g;
    state[7] += h;
  }

  std::array<std::uint8_t, 32> digest{};
  for (std::size_t index = 0; index < state.size(); ++index)
  {
    digest[index * 4u] = static_cast<std::uint8_t>((state[index] >> 24u) & 0xFFu);
    digest[index * 4u + 1u] = static_cast<std::uint8_t>((state[index] >> 16u) & 0xFFu);
    digest[index * 4u + 2u] = static_cast<std::uint8_t>((state[index] >> 8u) & 0xFFu);
    digest[index * 4u + 3u] = static_cast<std::uint8_t>(state[index] & 0xFFu);
  }
  return EncodeHex(digest);
}

std::string CalculateLegacyDigest(std::span<const std::uint8_t> input)
{
  std::array<std::uint32_t, 5> state = {0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u};
  std::vector<std::uint8_t> data(input.begin(), input.end());
  const std::uint64_t bitLength = static_cast<std::uint64_t>(input.size()) * 8u;
  data.push_back(0x80u);
  while ((data.size() % 64u) != 56u)
    data.push_back(0u);
  for (int shift = 56; shift >= 0; shift -= 8)
    data.push_back(static_cast<std::uint8_t>((bitLength >> static_cast<unsigned>(shift)) & 0xFFu));

  for (std::size_t block = 0; block < data.size(); block += 64u)
  {
    std::array<std::uint32_t, 80> words{};
    for (std::size_t index = 0; index < 16u; ++index)
    {
      const std::size_t offset = block + index * 4u;
      words[index] =
        (static_cast<std::uint32_t>(data[offset]) << 24u) | (static_cast<std::uint32_t>(data[offset + 1u]) << 16u) |
        (static_cast<std::uint32_t>(data[offset + 2u]) << 8u) | static_cast<std::uint32_t>(data[offset + 3u]);
    }
    for (std::size_t index = 16u; index < 80u; ++index)
      words[index] = RotateLeft(words[index - 3u] ^ words[index - 8u] ^ words[index - 14u] ^ words[index - 16u], 1u);

    std::uint32_t a = state[0];
    std::uint32_t b = state[1];
    std::uint32_t c = state[2];
    std::uint32_t d = state[3];
    std::uint32_t e = state[4];
    for (std::size_t index = 0; index < 80u; ++index)
    {
      std::uint32_t function = 0;
      std::uint32_t constant = 0;
      if (index < 20u)
      {
        function = (b & c) | (~b & d);
        constant = 0x5A827999u;
      }
      else if (index < 40u)
      {
        function = b ^ c ^ d;
        constant = 0x6ED9EBA1u;
      }
      else if (index < 60u)
      {
        function = (b & c) | (b & d) | (c & d);
        constant = 0x8F1BBCDCu;
      }
      else
      {
        function = b ^ c ^ d;
        constant = 0xCA62C1D6u;
      }
      const std::uint32_t temp = RotateLeft(a, 5u) + function + e + constant + words[index];
      e = d;
      d = c;
      c = RotateLeft(b, 30u);
      b = a;
      a = temp;
    }
    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
  }

  std::array<std::uint8_t, 20> digest{};
  for (std::size_t index = 0; index < state.size(); ++index)
  {
    digest[index * 4u] = static_cast<std::uint8_t>((state[index] >> 24u) & 0xFFu);
    digest[index * 4u + 1u] = static_cast<std::uint8_t>((state[index] >> 16u) & 0xFFu);
    digest[index * 4u + 2u] = static_cast<std::uint8_t>((state[index] >> 8u) & 0xFFu);
    digest[index * 4u + 3u] = static_cast<std::uint8_t>(state[index] & 0xFFu);
  }
  return EncodeHex(digest);
}

std::uint32_t CalculateCRC32(std::span<const std::uint8_t> input)
{
  std::uint32_t crc = 0xFFFFFFFFu;
  for (const std::uint8_t byte : input)
  {
    crc ^= byte;
    for (int bit = 0; bit < 8; ++bit)
    {
      const std::uint32_t mask = static_cast<std::uint32_t>(-(static_cast<std::int32_t>(crc & 1u)));
      crc = (crc >> 1u) ^ (0xEDB88320u & mask);
    }
  }
  return ~crc;
}

RevisionIdentification IdentifyROMBytes(std::span<const std::uint8_t> input)
{
  return IdentifyROMBytes(input, SupportedRevisions());
}

RevisionIdentification IdentifyROMBytes(std::span<const std::uint8_t> input, std::span<const ROMRevisionSpec> catalog)
{
  RevisionIdentification result;
  result.size = static_cast<std::uint64_t>(input.size());
  result.sha256 = CalculateSHA256(input);
  result.legacyDigest = CalculateLegacyDigest(input);
  result.checksum = CalculateCRC32(input);
  const std::size_t expectedSize = catalog.empty() ? AuthorizedRevisionBytes : catalog.front().size;
  if (input.size() == expectedSize + 512u)
  {
    result.status = RevisionStatus::UnexpectedCopierHeader;
    result.detail = "input has an unexpected leading copier header";
    return result;
  }
  if (input.size() < expectedSize)
  {
    result.status = RevisionStatus::TruncatedImage;
    result.detail = "input is shorter than the expected image size";
    return result;
  }
  if (input.size() > expectedSize)
  {
    result.status = RevisionStatus::InvalidImage;
    result.detail = "input is larger than the expected image size";
    return result;
  }

  result.mapMode = ReadByteAt(input, HeaderOffset + 0x15u);
  result.chipType = ReadByteAt(input, HeaderOffset + 0x16u);
  result.developer = ReadByteAt(input, HeaderOffset + 0x1Au);
  result.revision = ReadByteAt(input, HeaderOffset + 0x1Bu);
  result.storedComplement = ReadWordAt(input, HeaderOffset + 0x1Cu);
  result.storedChecksum = ReadWordAt(input, HeaderOffset + 0x1Eu);

  if (result.mapMode != 0x31u)
  {
    result.status = RevisionStatus::UnsupportedMapping;
    result.detail = "internal map mode is not the supported HiROM mode";
    return result;
  }
  if ((result.storedComplement ^ 0xFFFFu) != result.storedChecksum)
  {
    result.status = RevisionStatus::HeaderInconsistency;
    result.detail = "internal checksum complement is not the inverse of the checksum";
    return result;
  }
  for (const ROMRevisionSpec& spec : catalog)
  {
    if (result.sha256 == spec.sha256)
    {
      if (result.mapMode != spec.mapMode || result.chipType != spec.chipType || result.developer != spec.developer ||
          result.revision != spec.revision || result.storedChecksum != spec.checksum ||
          result.storedComplement != spec.complement)
      {
        result.status = RevisionStatus::HeaderInconsistency;
        result.detail = "matching digest has inconsistent expected header fields";
        return result;
      }
      result.status = RevisionStatus::Supported;
      result.supported = true;
      result.detail = std::string(spec.detail);
      return result;
    }
  }
  const ROMRevisionSpec* expected = catalog.empty() ? nullptr : &catalog.front();
  const std::uint8_t expectedChip = expected == nullptr ? 0x02u : expected->chipType;
  const std::uint8_t expectedDeveloper = expected == nullptr ? 0x33u : expected->developer;
  const std::uint8_t expectedRevision = expected == nullptr ? 0x00u : expected->revision;
  if (result.chipType != expectedChip || result.developer != expectedDeveloper)
  {
    result.status = RevisionStatus::UnknownRevision;
    result.detail = "image header does not identify the supported revision family";
    return result;
  }
  if (result.revision != expectedRevision)
  {
    result.status = RevisionStatus::UnsupportedRevision;
    result.detail = "image identifies a different revision that is not authorized";
    return result;
  }
  result.status = RevisionStatus::UnknownRevision;
  result.detail = "image digest is not a supported revision";
  return result;
}

Core::Status IdentifyROMPath(const std::filesystem::path& path, RevisionIdentification& out)
{
  return IdentifyROMPath(path, out, SupportedRevisions());
}

Core::Status IdentifyROMPath(const std::filesystem::path& path, RevisionIdentification& out,
                             std::span<const ROMRevisionSpec> catalog)
{
  out = RevisionIdentification{};
  if (path.empty())
    return Fail(Core::ErrorCategory::Validation, "conversion.invalid_input_path", "input path must not be empty");
  std::error_code ec;
  const std::filesystem::file_status status = std::filesystem::status(path, ec);
  if (ec || !std::filesystem::exists(status))
  {
    out.status = RevisionStatus::IOError;
    out.detail = "input file is missing or unreadable";
    return Fail(Core::ErrorCategory::Validation, "conversion.input_io", out.detail);
  }
  if (!std::filesystem::is_regular_file(status))
  {
    out.status = RevisionStatus::IOError;
    out.detail = "input path is not a regular file";
    return Fail(Core::ErrorCategory::Validation, "conversion.input_io", out.detail);
  }
  const std::uintmax_t size = std::filesystem::file_size(path, ec);
  if (ec)
  {
    out.status = RevisionStatus::IOError;
    out.detail = "input size cannot be read";
    return Fail(Core::ErrorCategory::Validation, "conversion.input_io", out.detail);
  }
  constexpr std::uintmax_t ReadBound = static_cast<std::uintmax_t>(AuthorizedRevisionBytes) + 513u;
  if (size > ReadBound)
  {
    out.status = RevisionStatus::InvalidImage;
    out.size = static_cast<std::uint64_t>(size);
    out.detail = "input is larger than the bounded identification window";
    return Core::Status::Ok();
  }
  std::ifstream stream(path, std::ios::binary);
  if (!stream)
  {
    out.status = RevisionStatus::IOError;
    out.detail = "input file cannot be opened";
    return Fail(Core::ErrorCategory::Validation, "conversion.input_io", out.detail);
  }
  std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
  if (!bytes.empty())
  {
    stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (stream.gcount() != static_cast<std::streamsize>(bytes.size()) || stream.bad())
    {
      out.status = RevisionStatus::IOError;
      out.detail = "input file read did not complete";
      return Fail(Core::ErrorCategory::Validation, "conversion.input_io", out.detail);
    }
  }
  out = IdentifyROMBytes(bytes, catalog);
  return Core::Status::Ok();
}

Core::Status ROMReader::Create(std::span<const std::uint8_t> bytes, ConversionLimits limits, ROMReader& out)
{
  if (bytes.size() > limits.maxInputBytes)
    return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.input_limit",
                "input image exceeds the configured input byte limit");
  ROMReader result;
  result.bytes_.assign(bytes.begin(), bytes.end());
  result.limits_ = limits;
  out = std::move(result);
  return Core::Status::Ok();
}

Core::Status ROMReader::OpenAuthorized(const std::filesystem::path& path, ConversionLimits limits,
                                       RevisionIdentification& identification, ROMReader& out)
{
  return OpenAuthorized(path, limits, identification, out, SupportedRevisions());
}

Core::Status ROMReader::OpenAuthorized(const std::filesystem::path& path, ConversionLimits limits,
                                       RevisionIdentification& identification, ROMReader& out,
                                       std::span<const ROMRevisionSpec> catalog)
{
  Core::Status status = IdentifyROMPath(path, identification, catalog);
  if (!status)
    return status;
  if (!identification.supported)
    return Fail(Core::ErrorCategory::Validation, "conversion.revision_unsupported",
                std::string("input revision refused: ") + ToString(identification.status));
  std::ifstream stream(path, std::ios::binary);
  if (!stream)
    return Fail(Core::ErrorCategory::Validation, "conversion.input_io", "input file cannot be opened");
  std::vector<std::uint8_t> bytes(static_cast<std::size_t>(identification.size));
  stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  if (stream.gcount() != static_cast<std::streamsize>(bytes.size()) || stream.bad())
    return Fail(Core::ErrorCategory::Validation, "conversion.input_io", "input file read did not complete");
  return Create(bytes, limits, out);
}

Core::Status ROMReader::ReadSpan(std::uint64_t offset, std::size_t length, std::span<const std::uint8_t>& out) const
{
  if (offset > static_cast<std::uint64_t>(bytes_.size()))
    return Fail(Core::ErrorCategory::MalformedInput, "conversion.read_out_of_range",
                "read offset is outside the source image");
  const std::uint64_t remaining = static_cast<std::uint64_t>(bytes_.size()) - offset;
  if (static_cast<std::uint64_t>(length) > remaining)
    return Fail(Core::ErrorCategory::MalformedInput, "conversion.read_out_of_range",
                "read length crosses the source image boundary");
  out = std::span<const std::uint8_t>(bytes_.data() + static_cast<std::size_t>(offset), length);
  return Core::Status::Ok();
}

Core::Status ROMReader::ReadU8(std::uint64_t offset, std::uint8_t& out) const
{
  std::span<const std::uint8_t> span;
  Core::Status status = ReadSpan(offset, 1u, span);
  if (!status)
    return status;
  out = span[0];
  return Core::Status::Ok();
}

Core::Status ROMReader::ReadU16LE(std::uint64_t offset, std::uint16_t& out) const
{
  std::span<const std::uint8_t> span;
  Core::Status status = ReadSpan(offset, 2u, span);
  if (!status)
    return status;
  out = static_cast<std::uint16_t>(static_cast<std::uint16_t>(span[0]) |
                                   static_cast<std::uint16_t>(static_cast<std::uint16_t>(span[1]) << 8u));
  return Core::Status::Ok();
}

Core::Status ROMReader::ReadU24LE(std::uint64_t offset, std::uint32_t& out) const
{
  std::span<const std::uint8_t> span;
  Core::Status status = ReadSpan(offset, 3u, span);
  if (!status)
    return status;
  out = static_cast<std::uint32_t>(span[0]) | (static_cast<std::uint32_t>(span[1]) << 8u) |
        (static_cast<std::uint32_t>(span[2]) << 16u);
  return Core::Status::Ok();
}

Core::Status ROMReader::ReadU32LE(std::uint64_t offset, std::uint32_t& out) const
{
  std::span<const std::uint8_t> span;
  Core::Status status = ReadSpan(offset, 4u, span);
  if (!status)
    return status;
  out = static_cast<std::uint32_t>(span[0]) | (static_cast<std::uint32_t>(span[1]) << 8u) |
        (static_cast<std::uint32_t>(span[2]) << 16u) | (static_cast<std::uint32_t>(span[3]) << 24u);
  return Core::Status::Ok();
}

Core::Status ROMReader::ReadText(std::uint64_t offset, std::size_t length, std::string& out) const
{
  std::span<const std::uint8_t> span;
  Core::Status status = ReadSpan(offset, length, span);
  if (!status)
    return status;
  out.assign(reinterpret_cast<const char*>(span.data()), span.size());
  return Core::Status::Ok();
}

Core::Status ROMReader::TranslateAddress(std::uint32_t address, std::uint64_t& outOffset) const
{
  if (address < 0xC00000u || address > 0xFFFFFFu)
    return Fail(Core::ErrorCategory::Validation, "conversion.invalid_address",
                "source address is outside the supported canonical bank range");
  const std::uint64_t offset = static_cast<std::uint64_t>(address - 0xC00000u);
  if (offset >= static_cast<std::uint64_t>(bytes_.size()))
    return Fail(Core::ErrorCategory::MalformedInput, "conversion.address_out_of_range",
                "source address is outside the identified image");
  outOffset = offset;
  return Core::Status::Ok();
}

Core::Status ROMReader::ReadAddressU8(std::uint32_t address, std::uint8_t& out) const
{
  std::uint64_t offset = 0;
  Core::Status status = TranslateAddress(address, offset);
  if (!status)
    return status;
  return ReadU8(offset, out);
}

Core::Status ROMReader::ReadAddressU16LE(std::uint32_t address, std::uint16_t& out) const
{
  std::uint64_t offset = 0;
  Core::Status status = TranslateAddress(address, offset);
  if (!status)
    return status;
  return ReadU16LE(offset, out);
}

Core::Status ROMReader::ReadAddressU24LE(std::uint32_t address, std::uint32_t& out) const
{
  std::uint64_t offset = 0;
  Core::Status status = TranslateAddress(address, offset);
  if (!status)
    return status;
  return ReadU24LE(offset, out);
}

Core::Status ROMReader::ReadAddressU32LE(std::uint32_t address, std::uint32_t& out) const
{
  std::uint64_t offset = 0;
  Core::Status status = TranslateAddress(address, offset);
  if (!status)
    return status;
  return ReadU32LE(offset, out);
}

Core::Status ROMReader::ReadAddressSpan(std::uint32_t address, std::size_t maxLength,
                                        std::span<const std::uint8_t>& out) const
{
  std::uint64_t offset = 0;
  Core::Status status = TranslateAddress(address, offset);
  if (!status)
    return status;
  const std::uint64_t remaining = static_cast<std::uint64_t>(bytes_.size()) - offset;
  const std::size_t length =
    static_cast<std::size_t>(std::min<std::uint64_t>(static_cast<std::uint64_t>(maxLength), remaining));
  return ReadSpan(offset, length, out);
}

Core::Status ROMReader::ReadPointerTableEntry(std::uint32_t tableAddress, std::size_t entryIndex,
                                              std::size_t maxEntries, std::uint32_t& out) const
{
  if (maxEntries > limits_.maxPointerEntries)
    return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.limit_exceeded",
                "pointer table entry bound exceeds the configured limit");
  if (entryIndex >= maxEntries)
    return Fail(Core::ErrorCategory::MalformedInput, "conversion.pointer_index",
                "pointer table index is outside the declared entry count");
  std::uint64_t byteOffset = 0;
  if (!MultiplyChecked(static_cast<std::uint64_t>(entryIndex), 3u, byteOffset))
    return Fail(Core::ErrorCategory::MalformedInput, "conversion.checked_arithmetic",
                "pointer table index arithmetic overflow");
  std::uint64_t entryAddress = 0;
  if (!AddChecked(tableAddress, byteOffset, entryAddress) || entryAddress > std::numeric_limits<std::uint32_t>::max())
    return Fail(Core::ErrorCategory::MalformedInput, "conversion.checked_arithmetic",
                "pointer table address arithmetic overflow");
  return ReadAddressU24LE(static_cast<std::uint32_t>(entryAddress), out);
}

Core::Status ROMReader::ReadU16Table(std::uint32_t tableAddress, std::size_t count, std::size_t maxEntries,
                                     std::vector<std::uint16_t>& out) const
{
  if (maxEntries > limits_.maxPointerEntries || count > maxEntries)
    return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.limit_exceeded",
                "16-bit table count exceeds the configured limit");
  std::vector<std::uint16_t> values;
  values.reserve(count);
  for (std::size_t index = 0; index < count; ++index)
  {
    std::uint64_t offset = 0;
    if (!MultiplyChecked(static_cast<std::uint64_t>(index), 2u, offset))
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.checked_arithmetic",
                  "table index arithmetic overflow");
    std::uint64_t entryAddress = 0;
    if (!AddChecked(tableAddress, offset, entryAddress) || entryAddress > std::numeric_limits<std::uint32_t>::max())
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.checked_arithmetic",
                  "table address arithmetic overflow");
    std::uint16_t value = 0;
    Core::Status status = ReadAddressU16LE(static_cast<std::uint32_t>(entryAddress), value);
    if (!status)
      return status;
    values.push_back(value);
  }
  out = std::move(values);
  return Core::Status::Ok();
}

Core::Status DecompressAt(const ROMReader& reader, std::uint32_t address, ConversionLimits limits,
                          std::vector<std::uint8_t>& out, std::size_t& consumedBytes)
{
  out.clear();
  consumedBytes = 0;
  if (limits.maxCompressedInputBytes < 4u || limits.maxDecompressedBytes == 0 || limits.maxCompressedParts == 0)
    return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.limit_exceeded",
                "decompression limits are not usable");
  std::span<const std::uint8_t> input;
  Core::Status status = reader.ReadAddressSpan(address, limits.maxCompressedInputBytes, input);
  if (!status)
    return status;
  if (input.size() < 4u)
    return Fail(Core::ErrorCategory::MalformedInput, "conversion.compressed_truncated",
                "compressed stream is too short for its framing word");
  std::uint64_t firstEnd = 0;
  if (!AddChecked(2u, ReadWordAt(input, 0u), firstEnd) || firstEnd <= 2u ||
      firstEnd >= static_cast<std::uint64_t>(input.size()))
    return Fail(Core::ErrorCategory::MalformedInput, "conversion.compressed_boundary",
                "first compressed part boundary is outside the input");
  const bool wide = (input[static_cast<std::size_t>(firstEnd)] & 0xC0u) != 0;
  const std::uint16_t distanceMask = wide ? 0x07FFu : 0x0FFFu;
  const unsigned lengthShift = wide ? 11u : 12u;
  std::size_t cursor = 2u;
  std::size_t end = static_cast<std::size_t>(firstEnd);
  std::size_t itemsLeft = 8u;
  std::size_t parts = 0;
  std::vector<std::uint8_t> produced;
  produced.reserve(std::min<std::size_t>(4096u, limits.maxDecompressedBytes));
  while (true)
  {
    ++parts;
    if (parts > limits.maxCompressedParts)
      return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.compressed_part_limit",
                  "compressed stream exceeds the configured part limit");
    while (cursor != end)
    {
      if (cursor > end || cursor >= input.size())
        return Fail(Core::ErrorCategory::MalformedInput, "conversion.compressed_truncated",
                    "compressed group does not align with its part boundary");
      const std::uint8_t flags = input[cursor++];
      const std::size_t items = itemsLeft;
      itemsLeft = 8u;
      for (std::size_t bit = 0; bit < items; ++bit)
      {
        if ((flags & (1u << bit)) != 0)
        {
          if (cursor > input.size() || input.size() - cursor < 2u)
            return Fail(Core::ErrorCategory::MalformedInput, "conversion.compressed_truncated",
                        "compressed back-reference operand crosses the input boundary");
          const std::uint16_t word = ReadWordAt(input, cursor);
          cursor += 2u;
          const std::size_t distance = static_cast<std::size_t>(word & distanceMask);
          const std::size_t length = static_cast<std::size_t>((word >> lengthShift) + 3u);
          if (distance == 0 || distance > produced.size())
            return Fail(Core::ErrorCategory::MalformedInput, "conversion.compressed_back_reference",
                        "compressed back-reference distance is invalid");
          for (std::size_t index = 0; index < length; ++index)
          {
            if (produced.size() >= limits.maxDecompressedBytes)
              return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.decompressed_limit",
                          "decompressed output exceeds the configured byte limit");
            produced.push_back(produced[produced.size() - distance]);
          }
        }
        else
        {
          if (cursor >= input.size())
            return Fail(Core::ErrorCategory::MalformedInput, "conversion.compressed_truncated",
                        "compressed literal crosses the input boundary");
          if (produced.size() >= limits.maxDecompressedBytes)
            return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.decompressed_limit",
                        "decompressed output exceeds the configured byte limit");
          produced.push_back(input[cursor++]);
        }
      }
    }
    if (end >= input.size())
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.compressed_truncated",
                  "compressed part boundary crosses the input boundary");
    const std::size_t nextItems = static_cast<std::size_t>(input[end] & 0x3Fu);
    if (nextItems == 0)
    {
      consumedBytes = end + 1u;
      out = std::move(produced);
      return Core::Status::Ok();
    }
    if (input.size() - end < 3u)
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.compressed_truncated",
                  "compressed continuation word crosses the input boundary");
    std::uint64_t nextEnd = ReadWordAt(input, end + 1u);
    if (nextEnd <= static_cast<std::uint64_t>(end) || nextEnd >= static_cast<std::uint64_t>(input.size()))
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.compressed_boundary",
                  "compressed part boundary is not strictly increasing inside the input");
    itemsLeft = nextItems;
    cursor = end + 3u;
    end = static_cast<std::size_t>(nextEnd);
  }
}

} // namespace CT::Conversion
