#pragma once

#include <ct/core/ascii.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace ct::core
{

/// @brief Appends text using canonical single-line escaping.
/// @param out Destination string; existing contents are preserved.
/// @param text Bytes to escape.
///
/// Backslash, newline, carriage return and tab become `\\`, `\n`, `\r` and `\t`.
/// Other bytes below 0x20 and byte 0x7F become `\xHH` with uppercase hexadecimal
/// digits. All remaining bytes are copied unchanged, preserving UTF-8 sequences.
constexpr void append_canonical_text(std::string& out, std::string_view text)
{
  constexpr char digits[] = "0123456789ABCDEF";
  for (const char character : text)
  {
    const unsigned char value = static_cast<unsigned char>(character);
    switch (character)
    {
      case '\\':
        out += "\\\\";
        break;
      case '\n':
        out += "\\n";
        break;
      case '\r':
        out += "\\r";
        break;
      case '\t':
        out += "\\t";
        break;
      default:
        if (core::is_ascii_control(value))
        {
          out += "\\x";
          out += digits[static_cast<std::size_t>((value >> 4u) & 0x0Fu)];
          out += digits[static_cast<std::size_t>(value & 0x0Fu)];
        }
        else
        {
          out += character;
        }
        break;
    }
  }
}

/// @brief Returns one uppercase or lowercase hexadecimal digit for a nibble.
/// @param value Low four bits select the digit.
/// @param uppercase Select `A`-`F` when true, `a`-`f` otherwise.
/// @return Hexadecimal character.
[[nodiscard]] constexpr char hex_digit(unsigned value, bool uppercase = true) noexcept
{
  constexpr char upper_digits[] = "0123456789ABCDEF";
  constexpr char lower_digits[] = "0123456789abcdef";
  return (uppercase ? upper_digits : lower_digits)[value & 0x0Fu];
}

/// @brief Appends a 64-bit value as exactly 16 hexadecimal digits.
/// @param out Destination string; existing contents are preserved.
/// @param value Value to format.
/// @param uppercase Select uppercase digits when true, lowercase otherwise.
constexpr void append_hex_u64(std::string& out, std::uint64_t value, bool uppercase = true)
{
  for (int shift = 60; shift >= 0; shift -= 4)
    out.push_back(hex_digit(static_cast<unsigned>((value >> static_cast<unsigned>(shift)) & 0x0Fu), uppercase));
}

/// @brief Formats a 64-bit value as exactly 16 hexadecimal digits.
/// @param value Value to format.
/// @param uppercase Select uppercase digits when true, lowercase otherwise.
/// @return Fixed-width hexadecimal string.
[[nodiscard]] inline std::string hex_u64(std::uint64_t value, bool uppercase = true)
{
  std::string result;
  result.reserve(16u);
  append_hex_u64(result, value, uppercase);
  return result;
}

} // namespace ct::core
