#pragma once

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iterator>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

/// @brief Shared temporary-directory and authored-file helpers for first-party tests
/// and verification tools.
namespace TestSupport
{

/// @brief Scoped uniquely prefixed temporary directory removed on destruction.
struct TemporaryDirectory final
{
  /// Directory path owned for the scope of this object.
  std::filesystem::path path{};

  /// @brief Creates a fresh directory named `<prefix>_<name>` under the system temp dir.
  /// @param prefix Test/tool-specific prefix to avoid parallel CTest collisions.
  /// @param name Case-specific directory suffix.
  explicit TemporaryDirectory(std::string_view prefix, std::string_view name)
  {
    path = std::filesystem::temp_directory_path() / (std::string(prefix) + "_" + std::string(name));
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
    std::filesystem::create_directories(path, ec);
  }

  ~TemporaryDirectory()
  {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }

  TemporaryDirectory(const TemporaryDirectory&) = delete;
  TemporaryDirectory& operator=(const TemporaryDirectory&) = delete;
};

/// @brief Reads a binary file into memory; returns empty text when unreadable.
/// @param path File to read.
/// @return File bytes or an empty string.
inline std::string ReadText(const std::filesystem::path& path)
{
  std::ifstream stream(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
}

/// @brief Writes binary text, creating parent directories as needed.
/// @param path Destination file.
/// @param text Bytes to write.
inline void WriteText(const std::filesystem::path& path, std::string_view text)
{
  std::error_code ec;
  std::filesystem::create_directories(path.parent_path(), ec);
  std::ofstream stream(path, std::ios::binary | std::ios::trunc);
  stream.write(text.data(), static_cast<std::streamsize>(text.size()));
}

/// @brief Recursively copies a file or directory tree with overwrite enabled.
/// @param from Source path.
/// @param to Destination path.
inline void CopyTree(const std::filesystem::path& from, const std::filesystem::path& to)
{
  std::error_code ec;
  std::filesystem::create_directories(to, ec);
  std::filesystem::copy(
    from, to, std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing, ec);
}

/// @brief Replaces the first exact occurrence of a substring.
/// @param text Input text copied by value.
/// @param from Substring to find.
/// @param to Replacement text.
/// @return Modified text, or empty text when `from` was not found.
inline std::string ReplaceOnce(std::string text, std::string_view from, std::string_view to)
{
  const std::size_t position = text.find(from);
  if (position == std::string::npos)
    return {};
  text.replace(position, from.size(), to);
  return text;
}

} // namespace TestSupport
