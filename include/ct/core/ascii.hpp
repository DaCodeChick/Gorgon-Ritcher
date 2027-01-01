#pragma once

/// @brief Locale-independent ASCII character classification predicates.
namespace ct::core
{

/// @brief Reports whether a byte is an ASCII lowercase letter.
/// @param value Byte to classify.
/// @return True for `'a'` through `'z'`; false for every other byte.
/// @note Locale-independent and safe for signed `char` values.
[[nodiscard]] constexpr bool is_ascii_lower(char value) noexcept
{
  return value >= 'a' && value <= 'z';
}

/// @brief Reports whether a byte is an ASCII uppercase letter.
/// @param value Byte to classify.
/// @return True for `'A'` through `'Z'`; false for every other byte.
/// @note Locale-independent and safe for signed `char` values.
[[nodiscard]] constexpr bool is_ascii_upper(char value) noexcept
{
  return value >= 'A' && value <= 'Z';
}

/// @brief Reports whether a byte is an ASCII decimal digit.
/// @param value Byte to classify.
/// @return True for `'0'` through `'9'`; false for every other byte.
/// @note Locale-independent and safe for signed `char` values.
[[nodiscard]] constexpr bool is_ascii_digit(char value) noexcept
{
  return value >= '0' && value <= '9';
}

/// @brief Reports whether a byte is an ASCII letter.
/// @param value Byte to classify.
/// @return True for `'A'` through `'Z'` or `'a'` through `'z'`.
[[nodiscard]] constexpr bool is_ascii_alpha(char value) noexcept
{
  return is_ascii_lower(value) || is_ascii_upper(value);
}

/// @brief Reports whether a byte is an ASCII control byte or delete byte.
/// @param value Byte value to classify.
/// @return True for bytes below `0x20` and for `0x7F`; false otherwise.
[[nodiscard]] constexpr bool is_ascii_control(unsigned char value) noexcept
{
  return value < 0x20u || value == 0x7Fu;
}

/// @brief Reports whether a byte is printable ASCII.
/// @param value Byte value to classify.
/// @return True for bytes from `0x20` through `0x7E`; false otherwise.
[[nodiscard]] constexpr bool is_ascii_printable(unsigned char value) noexcept
{
  return value >= 0x20u && value <= 0x7Eu;
}

} // namespace ct::core
