#pragma once

#include <cstdint>
#include <string_view>

namespace ct::core
{

/// @brief Initial 64-bit FNV-1a offset basis.
inline constexpr std::uint64_t kFnv1a64OffsetBasis = 0xCBF29CE484222325ULL;
/// @brief 64-bit FNV-1a prime.
inline constexpr std::uint64_t kFnv1a64Prime = 0x100000001B3ULL;

/// @brief Incremental 64-bit FNV-1a hashing over byte strings.
///
/// Each byte is XORed into the hash and then multiplied by `kFnv1a64Prime`. Empty input
/// yields `kFnv1a64OffsetBasis`. The hash is deterministic and is not a cryptographic
/// digest.
class Fnv1a64 final
{
public:
  /// @brief Constructs a hasher initialized with the FNV-1a offset basis.
  constexpr Fnv1a64() noexcept = default;

  /// @brief Feeds bytes into the hash.
  /// @param text Bytes to incorporate in order.
  constexpr void update(std::string_view text) noexcept
  {
    for (const char character : text)
    {
      value_ ^= static_cast<std::uint64_t>(static_cast<unsigned char>(character));
      value_ *= kFnv1a64Prime;
    }
  }

  /// @brief Returns the current 64-bit hash value.
  [[nodiscard]] constexpr std::uint64_t value() const noexcept { return value_; }

private:
  std::uint64_t value_{kFnv1a64OffsetBasis};
};

/// @brief Computes the 64-bit FNV-1a hash of contiguous bytes.
/// @param text Bytes to hash in order.
/// @return The deterministic 64-bit hash value.
[[nodiscard]] constexpr std::uint64_t fnv1a64(std::string_view text) noexcept
{
  Fnv1a64 hash;
  hash.update(text);
  return hash.value();
}

} // namespace ct::core
