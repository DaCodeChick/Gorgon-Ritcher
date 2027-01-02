#pragma once

#include <cstdint>
#include <string_view>

namespace CT::Core
{

/// @brief Initial 64-bit FNV-1a offset basis.
inline constexpr std::uint64_t FNV1a64OffsetBasis = 0xCBF29CE484222325ULL;
/// @brief 64-bit FNV-1a prime.
inline constexpr std::uint64_t FNV1a64Prime = 0x100000001B3ULL;

/// @brief Incremental 64-bit FNV-1a hashing over byte strings.
///
/// Each byte is XORed into the hash and then multiplied by `FNV1a64Prime`. Empty input
/// yields `FNV1a64OffsetBasis`. The hash is deterministic and is not a cryptographic
/// digest.
class FNV1a64Hasher final
{
public:
  /// @brief Constructs a hasher initialized with the FNV-1a offset basis.
  constexpr FNV1a64Hasher() noexcept = default;

  /// @brief Feeds bytes into the hash.
  /// @param text Bytes to incorporate in order.
  constexpr void Update(std::string_view text) noexcept
  {
    for (const char character : text)
    {
      value_ ^= static_cast<std::uint64_t>(static_cast<unsigned char>(character));
      value_ *= FNV1a64Prime;
    }
  }

  /// @brief Returns the current 64-bit hash value.
  [[nodiscard]] constexpr std::uint64_t Value() const noexcept { return value_; }

  /// @brief Restores a previously captured hash state value.
  /// @param value Captured value from `Value()`.
  /// @note Used only by explicit snapshot/restore contracts; ordinary hashing never needs it.
  constexpr void RestoreValue(std::uint64_t value) noexcept { value_ = value; }

private:
  std::uint64_t value_{FNV1a64OffsetBasis};
};

/// @brief Computes the 64-bit FNV-1a hash of contiguous bytes.
/// @param text Bytes to hash in order.
/// @return The deterministic 64-bit hash value.
[[nodiscard]] constexpr std::uint64_t FNV1a64(std::string_view text) noexcept
{
  FNV1a64Hasher hash;
  hash.Update(text);
  return hash.Value();
}

} // namespace CT::Core
