#pragma once

#include <ct/core/status.hpp>

#include <iostream>
#include <string_view>

/// @brief Shared assertion helpers for minimal first-party test harnesses.
namespace TestCheck
{

/// @brief Reports a failed boolean check on standard error.
/// @param condition Evaluated condition.
/// @param expression Stringized expression for the failure message.
/// @param file Source file name.
/// @param line Source line number.
/// @return True when the condition holds.
inline bool Check(bool condition, const char* expression, const char* file, int line)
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
inline bool CheckOk(const CT::Core::Status& status, const char* expression, const char* file, int line)
{
  if (status)
    return true;
  const auto& diagnostic = status.Diagnostics().front();
  std::cerr << "FAIL " << file << ':' << line << ": " << expression << " returned error "
            << CT::Core::ToString(diagnostic.category) << '/' << diagnostic.code << ": " << diagnostic.message << '\n';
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
inline bool CheckError(const CT::Core::Status& status, CT::Core::ErrorCategory category, std::string_view code,
                       const char* expression, const char* file, int line)
{
  if (status)
  {
    std::cerr << "FAIL " << file << ':' << line << ": " << expression << " expected error " << code
              << " but returned ok\n";
    return false;
  }
  if (status.Diagnostics().empty())
  {
    std::cerr << "FAIL " << file << ':' << line << ": " << expression
              << " returned an error status without a diagnostic\n";
    return false;
  }
  const auto& diagnostic = status.Diagnostics().front();
  if (diagnostic.category == category && diagnostic.code == code)
    return true;
  std::cerr << "FAIL " << file << ':' << line << ": " << expression << " expected error "
            << CT::Core::ToString(category) << '/' << code << " but got " << CT::Core::ToString(diagnostic.category)
            << '/' << diagnostic.code << ": " << diagnostic.message << '\n';
  return false;
}

/// @brief Verifies that a failure diagnostic message contains an expected substring.
/// @param status Status to inspect.
/// @param needle Expected substring.
/// @param expression Stringized expression for the failure message.
/// @param file Source file name.
/// @param line Source line number.
/// @return True when the diagnostic message contains `needle`.
inline bool CheckMessageContains(const CT::Core::Status& status, std::string_view needle, const char* expression,
                                 const char* file, int line)
{
  if (status || status.Diagnostics().empty())
  {
    std::cerr << "FAIL " << file << ':' << line << ": " << expression << " does not carry a diagnostic to inspect\n";
    return false;
  }
  const std::string& message = status.Diagnostics().front().message;
  if (message.find(needle) != std::string::npos)
    return true;
  std::cerr << "FAIL " << file << ':' << line << ": " << expression << " diagnostic '" << message
            << "' does not contain '" << needle << "'\n";
  return false;
}

} // namespace TestCheck
