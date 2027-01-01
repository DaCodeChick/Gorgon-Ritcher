#pragma once

#include <ct/core/status.hpp>

#include <cstdint>
#include <limits>

/// @brief Dependency-free core primitives shared by every first-party subsystem.
namespace ct::core
{

/// @brief Mask selecting the low 24 bits of a 32-bit value.
constexpr std::uint32_t kMask24 = 0x00FFFFFFu;

/// @brief Adds two unsigned 8-bit values modulo 256.
/// @param a First operand.
/// @param b Second operand.
/// @return Wrapped 8-bit sum, using defined unsigned arithmetic.
[[nodiscard]] constexpr std::uint8_t wrap_add_u8(std::uint8_t a, std::uint8_t b) noexcept
{
  return static_cast<std::uint8_t>(static_cast<unsigned>(a) + static_cast<unsigned>(b));
}

/// @brief Subtracts two unsigned 8-bit values modulo 256.
/// @param a Minuend.
/// @param b Subtrahend.
/// @return Wrapped 8-bit difference, using defined unsigned arithmetic.
[[nodiscard]] constexpr std::uint8_t wrap_sub_u8(std::uint8_t a, std::uint8_t b) noexcept
{
  return static_cast<std::uint8_t>(static_cast<unsigned>(a) - static_cast<unsigned>(b));
}

/// @brief Multiplies two unsigned 8-bit values modulo 256.
/// @param a First operand.
/// @param b Second operand.
/// @return Wrapped 8-bit product, using defined unsigned arithmetic.
[[nodiscard]] constexpr std::uint8_t wrap_mul_u8(std::uint8_t a, std::uint8_t b) noexcept
{
  return static_cast<std::uint8_t>(static_cast<unsigned>(a) * static_cast<unsigned>(b));
}

/// @brief Adds two unsigned 16-bit values modulo 65,536.
/// @param a First operand.
/// @param b Second operand.
/// @return Wrapped 16-bit sum, using defined unsigned arithmetic.
[[nodiscard]] constexpr std::uint16_t wrap_add_u16(std::uint16_t a, std::uint16_t b) noexcept
{
  return static_cast<std::uint16_t>(static_cast<unsigned>(a) + static_cast<unsigned>(b));
}

/// @brief Subtracts two unsigned 16-bit values modulo 65,536.
/// @param a Minuend.
/// @param b Subtrahend.
/// @return Wrapped 16-bit difference, using defined unsigned arithmetic.
[[nodiscard]] constexpr std::uint16_t wrap_sub_u16(std::uint16_t a, std::uint16_t b) noexcept
{
  return static_cast<std::uint16_t>(static_cast<unsigned>(a) - static_cast<unsigned>(b));
}

/// @brief Multiplies two unsigned 16-bit values modulo 65,536.
/// @param a First operand.
/// @param b Second operand.
/// @return Wrapped 16-bit product, using defined unsigned arithmetic.
[[nodiscard]] constexpr std::uint16_t wrap_mul_u16(std::uint16_t a, std::uint16_t b) noexcept
{
  return static_cast<std::uint16_t>(static_cast<unsigned>(a) * static_cast<unsigned>(b));
}

/// @brief Adds two masked 24-bit values modulo 2^24.
/// @param a First operand; bits above bit 23 are ignored.
/// @param b Second operand; bits above bit 23 are ignored.
/// @return Wrapped 24-bit sum in the low 24 bits; upper bits are zero.
[[nodiscard]] constexpr std::uint32_t wrap_add_u24(std::uint32_t a, std::uint32_t b) noexcept
{
  return ((a & kMask24) + (b & kMask24)) & kMask24;
}

/// @brief Subtracts two masked 24-bit values modulo 2^24.
/// @param a Minuend; bits above bit 23 are ignored.
/// @param b Subtrahend; bits above bit 23 are ignored.
/// @return Wrapped 24-bit difference in the low 24 bits; upper bits are zero.
[[nodiscard]] constexpr std::uint32_t wrap_sub_u24(std::uint32_t a, std::uint32_t b) noexcept
{
  return ((a & kMask24) - (b & kMask24)) & kMask24;
}

/// @brief Multiplies two masked 24-bit values modulo 2^24.
/// @param a First operand; bits above bit 23 are ignored.
/// @param b Second operand; bits above bit 23 are ignored.
/// @return Wrapped 24-bit product in the low 24 bits; upper bits are zero.
[[nodiscard]] constexpr std::uint32_t wrap_mul_u24(std::uint32_t a, std::uint32_t b) noexcept
{
  return static_cast<std::uint32_t>(
    (static_cast<std::uint64_t>(a & kMask24) * static_cast<std::uint64_t>(b & kMask24)) & kMask24);
}

/// @brief Adds two unsigned 32-bit values modulo 2^32.
/// @param a First operand.
/// @param b Second operand.
/// @return Wrapped 32-bit sum.
[[nodiscard]] constexpr std::uint32_t wrap_add_u32(std::uint32_t a, std::uint32_t b) noexcept
{
  return a + b;
}

/// @brief Subtracts two unsigned 32-bit values modulo 2^32.
/// @param a Minuend.
/// @param b Subtrahend.
/// @return Wrapped 32-bit difference.
[[nodiscard]] constexpr std::uint32_t wrap_sub_u32(std::uint32_t a, std::uint32_t b) noexcept
{
  return a - b;
}

/// @brief Multiplies two unsigned 32-bit values modulo 2^32.
/// @param a First operand.
/// @param b Second operand.
/// @return Wrapped 32-bit product.
[[nodiscard]] constexpr std::uint32_t wrap_mul_u32(std::uint32_t a, std::uint32_t b) noexcept
{
  return a * b;
}

/// @brief Adds two unsigned 64-bit values modulo 2^64.
/// @param a First operand.
/// @param b Second operand.
/// @return Wrapped 64-bit sum.
[[nodiscard]] constexpr std::uint64_t wrap_add_u64(std::uint64_t a, std::uint64_t b) noexcept
{
  return a + b;
}

/// @brief Subtracts two unsigned 64-bit values modulo 2^64.
/// @param a Minuend.
/// @param b Subtrahend.
/// @return Wrapped 64-bit difference.
[[nodiscard]] constexpr std::uint64_t wrap_sub_u64(std::uint64_t a, std::uint64_t b) noexcept
{
  return a - b;
}

/// @brief Multiplies two unsigned 64-bit values modulo 2^64.
/// @param a First operand.
/// @param b Second operand.
/// @return Wrapped 64-bit product.
[[nodiscard]] constexpr std::uint64_t wrap_mul_u64(std::uint64_t a, std::uint64_t b) noexcept
{
  return a * b;
}

/// @brief Clamps an unsigned 32-bit value to an inclusive range.
/// @param value Value to clamp.
/// @param low Inclusive lower bound.
/// @param high Inclusive upper bound; must not be less than `low`.
/// @param out Receives the clamped value; unchanged on error.
/// @return Status::ok() on success, or validation/`arithmetic.invalid_range` when `low > high`.
[[nodiscard]] inline Status clamp_u32(std::uint32_t value, std::uint32_t low, std::uint32_t high, std::uint32_t& out)
{
  if (low > high)
    return Status::error(ErrorCategory::validation, "arithmetic.invalid_range",
                         "clamp lower bound exceeds upper bound");
  out = value < low ? low : (value > high ? high : value);
  return Status::ok();
}

/// @brief Adds two signed 64-bit integers with overflow detection.
/// @param lhs First addend.
/// @param rhs Second addend.
/// @param out Receives the sum; unchanged when the result overflows.
/// @return True when the exact sum fits in `int64`; false otherwise.
[[nodiscard]] inline bool checked_add_i64(std::int64_t lhs, std::int64_t rhs, std::int64_t& out) noexcept
{
  if ((rhs > 0 && lhs > std::numeric_limits<std::int64_t>::max() - rhs) ||
      (rhs < 0 && lhs < std::numeric_limits<std::int64_t>::min() - rhs))
  {
    return false;
  }
  out = lhs + rhs;
  return true;
}

/// @brief Clamps a signed 32-bit value to an inclusive range.
/// @param value Value to clamp.
/// @param low Inclusive lower bound.
/// @param high Inclusive upper bound; must not be less than `low`.
/// @param out Receives the clamped value; unchanged on error.
/// @return Status::ok() on success, or validation/`arithmetic.invalid_range` when `low > high`.
[[nodiscard]] inline Status clamp_i32(std::int32_t value, std::int32_t low, std::int32_t high, std::int32_t& out)
{
  if (low > high)
    return Status::error(ErrorCategory::validation, "arithmetic.invalid_range",
                         "clamp lower bound exceeds upper bound");
  out = value < low ? low : (value > high ? high : value);
  return Status::ok();
}

/// @brief Divides two signed 32-bit integers, truncating toward zero.
/// @param numerator Dividend.
/// @param denominator Divisor; must not be zero.
/// @param out Receives the quotient; unchanged on error.
/// @return Status::ok() on success, validation/`arithmetic.division_by_zero` for a zero divisor,
/// or validation/`arithmetic.result_out_of_range` for `INT32_MIN / -1`.
/// @note The result is computed in 64-bit arithmetic before range validation.
[[nodiscard]] inline Status trunc_div_i32(std::int32_t numerator, std::int32_t denominator, std::int32_t& out)
{
  if (denominator == 0)
    return Status::error(ErrorCategory::validation, "arithmetic.division_by_zero", "integer division by zero");
  if (numerator == std::numeric_limits<std::int32_t>::min() && denominator == -1)
    return Status::error(ErrorCategory::validation, "arithmetic.result_out_of_range",
                         "truncating division result does not fit int32");
  const std::int64_t result = static_cast<std::int64_t>(numerator) / static_cast<std::int64_t>(denominator);
  out = static_cast<std::int32_t>(result);
  return Status::ok();
}

/// @brief Divides two signed 32-bit integers, rounding half away from zero.
/// @param numerator Dividend.
/// @param denominator Divisor; must not be zero.
/// @param out Receives the rounded quotient; unchanged on error.
/// @return Status::ok() on success, validation/`arithmetic.division_by_zero` for a zero divisor,
/// or validation/`arithmetic.result_out_of_range` when the rounded result does not fit `int32`.
/// @note Ties such as `5 / 2` and `-5 / 2` round away from zero to `3` and `-3`.
[[nodiscard]] inline Status round_half_away_div_i32(std::int32_t numerator, std::int32_t denominator, std::int32_t& out)
{
  if (denominator == 0)
    return Status::error(ErrorCategory::validation, "arithmetic.division_by_zero", "integer division by zero");

  const std::int64_t n = numerator;
  const std::int64_t d = denominator;
  std::int64_t quotient = n / d;
  const std::int64_t remainder = n % d;
  if (remainder != 0)
  {
    const std::int64_t abs_remainder = remainder < 0 ? -remainder : remainder;
    const std::int64_t abs_denominator = d < 0 ? -d : d;
    if (abs_remainder * 2 >= abs_denominator)
      quotient += ((n < 0) != (d < 0)) ? -1 : 1;
  }

  if (quotient < std::numeric_limits<std::int32_t>::min() || quotient > std::numeric_limits<std::int32_t>::max())
    return Status::error(ErrorCategory::validation, "arithmetic.result_out_of_range",
                         "rounded division result does not fit int32");

  out = static_cast<std::int32_t>(quotient);
  return Status::ok();
}

} // namespace ct::core
