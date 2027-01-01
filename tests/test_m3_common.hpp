#pragma once

#include <ct/core/status.hpp>

#include <iostream>
#include <string_view>

/// @brief Minimal M3 test harness helpers without a third-party test framework.
namespace test_m3
{

/// @brief Reports a failed boolean check on standard error.
inline bool check(bool condition, const char* expression, const char* file, int line)
{
  if (condition)
    return true;
  std::cerr << "FAIL " << file << ':' << line << ": " << expression << '\n';
  return false;
}

/// @brief Reports an unexpected non-ok status on standard error.
inline bool check_ok(const ct::core::Status& status, const char* expression, const char* file, int line)
{
  if (status)
    return true;
  const auto& diagnostic = status.diagnostics().front();
  std::cerr << "FAIL " << file << ':' << line << ": " << expression << " returned error "
            << ct::core::to_string(diagnostic.category) << '/' << diagnostic.code << ": " << diagnostic.message << '\n';
  return false;
}

/// @brief Verifies that a status carries an expected category and diagnostic code.
inline bool check_error(const ct::core::Status& status, ct::core::ErrorCategory category, std::string_view code,
                        const char* expression, const char* file, int line)
{
  if (status)
  {
    std::cerr << "FAIL " << file << ':' << line << ": " << expression << " expected error " << code
              << " but returned ok\n";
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
            << ct::core::to_string(category) << '/' << code << " but got " << ct::core::to_string(diagnostic.category)
            << '/' << diagnostic.code << ": " << diagnostic.message << '\n';
  return false;
}

/// @brief Verifies that a failure diagnostic message contains an expected substring.
inline bool check_message_contains(const ct::core::Status& status, std::string_view needle, const char* expression,
                                   const char* file, int line)
{
  if (status || status.diagnostics().empty())
  {
    std::cerr << "FAIL " << file << ':' << line << ": " << expression << " does not carry a diagnostic to inspect\n";
    return false;
  }
  const std::string& message = status.diagnostics().front().message;
  if (message.find(needle) != std::string::npos)
    return true;
  std::cerr << "FAIL " << file << ':' << line << ": " << expression << " diagnostic '" << message
            << "' does not contain '" << needle << "'\n";
  return false;
}

} // namespace test_m3

#define TEST_CHECK(expression)                                                                                         \
  do                                                                                                                   \
  {                                                                                                                    \
    if (!::test_m3::check(static_cast<bool>(expression), #expression, __FILE__, __LINE__))                             \
      return false;                                                                                                    \
  } while (false)

#define TEST_OK(expression)                                                                                            \
  do                                                                                                                   \
  {                                                                                                                    \
    if (!::test_m3::check_ok((expression), #expression, __FILE__, __LINE__))                                           \
      return false;                                                                                                    \
  } while (false)

#define TEST_ERROR(expression, category, code)                                                                         \
  do                                                                                                                   \
  {                                                                                                                    \
    if (!::test_m3::check_error((expression), (category), (code), #expression, __FILE__, __LINE__))                    \
      return false;                                                                                                    \
  } while (false)

#define TEST_ERROR_MESSAGE(expression, category, code, needle)                                                         \
  do                                                                                                                   \
  {                                                                                                                    \
    const ct::core::Status status_ = (expression);                                                                     \
    if (!::test_m3::check_error(status_, (category), (code), #expression, __FILE__, __LINE__) ||                       \
        !::test_m3::check_message_contains(status_, (needle), #expression, __FILE__, __LINE__))                        \
      return false;                                                                                                    \
  } while (false)
