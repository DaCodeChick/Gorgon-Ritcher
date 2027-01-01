#pragma once

#include <cstdint>
#include <limits>

#include <gorgon/core/status.hpp>

namespace ct::core
{

constexpr std::uint32_t kMask24 = 0x00FFFFFFu;

[[nodiscard]] constexpr std::uint8_t wrap_add_u8(std::uint8_t a, std::uint8_t b) noexcept
{
  return static_cast<std::uint8_t>(static_cast<unsigned>(a) + static_cast<unsigned>(b));
}

[[nodiscard]] constexpr std::uint8_t wrap_sub_u8(std::uint8_t a, std::uint8_t b) noexcept
{
  return static_cast<std::uint8_t>(static_cast<unsigned>(a) - static_cast<unsigned>(b));
}

[[nodiscard]] constexpr std::uint8_t wrap_mul_u8(std::uint8_t a, std::uint8_t b) noexcept
{
  return static_cast<std::uint8_t>(static_cast<unsigned>(a) * static_cast<unsigned>(b));
}

[[nodiscard]] constexpr std::uint16_t wrap_add_u16(std::uint16_t a, std::uint16_t b) noexcept
{
  return static_cast<std::uint16_t>(static_cast<unsigned>(a) + static_cast<unsigned>(b));
}

[[nodiscard]] constexpr std::uint16_t wrap_sub_u16(std::uint16_t a, std::uint16_t b) noexcept
{
  return static_cast<std::uint16_t>(static_cast<unsigned>(a) - static_cast<unsigned>(b));
}

[[nodiscard]] constexpr std::uint16_t wrap_mul_u16(std::uint16_t a, std::uint16_t b) noexcept
{
  return static_cast<std::uint16_t>(static_cast<unsigned>(a) * static_cast<unsigned>(b));
}

[[nodiscard]] constexpr std::uint32_t wrap_add_u24(std::uint32_t a, std::uint32_t b) noexcept
{
  return ((a & kMask24) + (b & kMask24)) & kMask24;
}

[[nodiscard]] constexpr std::uint32_t wrap_sub_u24(std::uint32_t a, std::uint32_t b) noexcept
{
  return ((a & kMask24) - (b & kMask24)) & kMask24;
}

[[nodiscard]] constexpr std::uint32_t wrap_mul_u24(std::uint32_t a, std::uint32_t b) noexcept
{
  return static_cast<std::uint32_t>(
      (static_cast<std::uint64_t>(a & kMask24) * static_cast<std::uint64_t>(b & kMask24)) & kMask24);
}

[[nodiscard]] constexpr std::uint32_t wrap_add_u32(std::uint32_t a, std::uint32_t b) noexcept
{
  return a + b;
}

[[nodiscard]] constexpr std::uint32_t wrap_sub_u32(std::uint32_t a, std::uint32_t b) noexcept
{
  return a - b;
}

[[nodiscard]] constexpr std::uint32_t wrap_mul_u32(std::uint32_t a, std::uint32_t b) noexcept
{
  return a * b;
}

[[nodiscard]] constexpr std::uint64_t wrap_add_u64(std::uint64_t a, std::uint64_t b) noexcept
{
  return a + b;
}

[[nodiscard]] constexpr std::uint64_t wrap_sub_u64(std::uint64_t a, std::uint64_t b) noexcept
{
  return a - b;
}

[[nodiscard]] constexpr std::uint64_t wrap_mul_u64(std::uint64_t a, std::uint64_t b) noexcept
{
  return a * b;
}

[[nodiscard]] inline Status clamp_u32(std::uint32_t value, std::uint32_t low, std::uint32_t high,
                                      std::uint32_t& out)
{
  if (low > high)
    return Status::error(ErrorCategory::validation, "arithmetic.invalid_range",
                         "clamp lower bound exceeds upper bound");
  out = value < low ? low : (value > high ? high : value);
  return Status::ok();
}

[[nodiscard]] inline Status clamp_i32(std::int32_t value, std::int32_t low, std::int32_t high,
                                      std::int32_t& out)
{
  if (low > high)
    return Status::error(ErrorCategory::validation, "arithmetic.invalid_range",
                         "clamp lower bound exceeds upper bound");
  out = value < low ? low : (value > high ? high : value);
  return Status::ok();
}

[[nodiscard]] inline Status trunc_div_i32(std::int32_t numerator, std::int32_t denominator,
                                          std::int32_t& out)
{
  if (denominator == 0)
    return Status::error(ErrorCategory::validation, "arithmetic.division_by_zero",
                         "integer division by zero");
  if (numerator == std::numeric_limits<std::int32_t>::min() && denominator == -1)
    return Status::error(ErrorCategory::validation, "arithmetic.result_out_of_range",
                         "truncating division result does not fit int32");
  const std::int64_t result =
      static_cast<std::int64_t>(numerator) / static_cast<std::int64_t>(denominator);
  out = static_cast<std::int32_t>(result);
  return Status::ok();
}

[[nodiscard]] inline Status round_half_away_div_i32(std::int32_t numerator, std::int32_t denominator,
                                                     std::int32_t& out)
{
  if (denominator == 0)
    return Status::error(ErrorCategory::validation, "arithmetic.division_by_zero",
                         "integer division by zero");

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

  if (quotient < std::numeric_limits<std::int32_t>::min() ||
      quotient > std::numeric_limits<std::int32_t>::max())
    return Status::error(ErrorCategory::validation, "arithmetic.result_out_of_range",
                         "rounded division result does not fit int32");

  out = static_cast<std::int32_t>(quotient);
  return Status::ok();
}

}  // namespace ct::core
