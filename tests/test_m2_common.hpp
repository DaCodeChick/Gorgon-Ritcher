#pragma once

#include <gorgon/core/status.hpp>

#include <iostream>
#include <string_view>

namespace test_m2
{

inline bool check(bool condition, const char* expression, const char* file, int line)
{
  if (condition)
    return true;
  std::cerr << "FAIL " << file << ':' << line << ": " << expression << '\n';
  return false;
}

inline bool check_ok(const ct::core::Status& status, const char* expression, const char* file,
                     int line)
{
  if (status)
    return true;
  const auto& diagnostic = status.diagnostics().front();
  std::cerr << "FAIL " << file << ':' << line << ": " << expression << " returned error "
            << ct::core::to_string(diagnostic.category) << '/' << diagnostic.code << ": "
            << diagnostic.message << '\n';
  return false;
}

inline bool check_error(const ct::core::Status& status, ct::core::ErrorCategory category,
                        std::string_view code, const char* expression, const char* file, int line)
{
  if (status)
  {
    std::cerr << "FAIL " << file << ':' << line << ": " << expression
              << " expected error " << code << " but returned ok\n";
    return false;
  }
  if (status.diagnostics().empty())
  {
    std::cerr << "FAIL " << file << ':' << line << ": " << expression
              << " returned an error status without a diagnostic\n";
    return false;
  }
  const auto& diagnostic = status.diagnostics().front();
  if (diagnostic.category == category && diagnostic.code == code)
    return true;
  std::cerr << "FAIL " << file << ':' << line << ": " << expression << " expected error "
            << ct::core::to_string(category) << '/' << code << " but got "
            << ct::core::to_string(diagnostic.category) << '/' << diagnostic.code << ": "
            << diagnostic.message << '\n';
  return false;
}

}  // namespace test_m2

#define TEST_CHECK(expression)                                                                   \
  do                                                                                             \
  {                                                                                              \
    if (!::test_m2::check(static_cast<bool>(expression), #expression, __FILE__, __LINE__))      \
      return false;                                                                              \
  } while (false)

#define TEST_OK(expression)                                                                      \
  do                                                                                             \
  {                                                                                              \
    if (!::test_m2::check_ok((expression), #expression, __FILE__, __LINE__))                     \
      return false;                                                                              \
  } while (false)

#define TEST_ERROR(expression, category, code)                                                   \
  do                                                                                             \
  {                                                                                              \
    if (!::test_m2::check_error((expression), (category), (code), #expression, __FILE__,         \
                                __LINE__))                                                       \
      return false;                                                                              \
  } while (false)
