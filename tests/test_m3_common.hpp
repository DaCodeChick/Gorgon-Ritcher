#pragma once

#include "test_check_support.hpp"

/// @brief Minimal test harness helpers without a third-party test framework.
namespace TestM3
{
using TestCheck::Check;
using TestCheck::CheckError;
using TestCheck::CheckMessageContains;
using TestCheck::CheckOk;
} // namespace TestM3

#define TEST_CHECK(expression)                                                                                         \
  do                                                                                                                   \
  {                                                                                                                    \
    if (!::TestM3::Check(static_cast<bool>(expression), #expression, __FILE__, __LINE__))                              \
      return false;                                                                                                    \
  } while (false)

#define TEST_OK(expression)                                                                                            \
  do                                                                                                                   \
  {                                                                                                                    \
    if (!::TestM3::CheckOk((expression), #expression, __FILE__, __LINE__))                                             \
      return false;                                                                                                    \
  } while (false)

#define TEST_ERROR(expression, category, code)                                                                         \
  do                                                                                                                   \
  {                                                                                                                    \
    if (!::TestM3::CheckError((expression), (category), (code), #expression, __FILE__, __LINE__))                      \
      return false;                                                                                                    \
  } while (false)

#define TEST_ERROR_MESSAGE(expression, category, code, needle)                                                         \
  do                                                                                                                   \
  {                                                                                                                    \
    const CT::Core::Status evaluatedStatus = (expression);                                                             \
    if (!::TestM3::CheckError(evaluatedStatus, (category), (code), #expression, __FILE__, __LINE__) ||                 \
        !::TestM3::CheckMessageContains(evaluatedStatus, (needle), #expression, __FILE__, __LINE__))                   \
      return false;                                                                                                    \
  } while (false)
