#pragma once

#include <ct/core/ascii.hpp>

#include <cstddef>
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

} // namespace ct::core
