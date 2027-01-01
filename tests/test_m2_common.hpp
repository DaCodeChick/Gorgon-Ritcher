#pragma once

#include <ct/core/status.hpp>

#include <iostream>
#include <string_view>

/// @brief Minimal M2 test harness helpers without a third-party test framework.
namespace test_m2
{

/// @brief Reports a failed boolean check on standard error.
/// @param condition Evaluated condition.
/// @param expression Stringized expression for the failure message.
/// @param file Source file name.
/// @param line Source line number.
/// @return True when the condition holds.
inline bool check(bool condition, const char* expression, const char* file, int line)
{
  if (condition)
    return true;
  std::cerr << "FAIL " << file << ':' << line << ": " << expression << '\n';
  return false;
}

/// @brief Reports an unexpected non-ok status on standard error.
/// @param status Status to inspect.
/// @param expression Stringized expression for the failure message.
/// @param file Source file name.
/// @param line Source line number.
/// @return True when the status is ok.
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
/// @param status Status to inspect.
/// @param category Expected diagnostic category.
/// @param code Expected stable diagnostic code.
/// @param expression Stringized expression for the failure message.
/// @param file Source file name.
/// @param line Source line number.
/// @return True when the status is an error with the expected category and code.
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

} // namespace test_m2

#define TEST_CHECK(expression)                                                                                         \
  do                                                                                                                   \
  {                                                                                                                    \
    if (!::test_m2::check(static_cast<bool>(expression), #expression, __FILE__, __LINE__))                             \
      return false;                                                                                                    \
  } while (false)

#define TEST_OK(expression)                                                                                            \
  do                                                                                                                   \
  {                                                                                                                    \
    if (!::test_m2::check_ok((expression), #expression, __FILE__, __LINE__))                                           \
      return false;                                                                                                    \
  } while (false)

#define TEST_ERROR(expression, category, code)                                                                         \
  do                                                                                                                   \
  {                                                                                                                    \
    if (!::test_m2::check_error((expression), (category), (code), #expression, __FILE__, __LINE__))                    \
      return false;                                                                                                    \
  } while (false)
