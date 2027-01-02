#pragma once

#include "test_check_support.hpp"

/// @brief Minimal test harness helpers without a third-party test framework.
namespace TestM2
{
using TestCheck::Check;
using TestCheck::CheckError;
using TestCheck::CheckOk;
} // namespace TestM2

#define TEST_CHECK(expression)                                                                                         \
  do                                                                                                                   \
  {                                                                                                                    \
    if (!::TestM2::Check(static_cast<bool>(expression), #expression, __FILE__, __LINE__))                              \
      return false;                                                                                                    \
  } while (false)

#define TEST_OK(expression)                                                                                            \
  do                                                                                                                   \
  {                                                                                                                    \
    if (!::TestM2::CheckOk((expression), #expression, __FILE__, __LINE__))                                             \
      return false;                                                                                                    \
  } while (false)

#define TEST_ERROR(expression, category, code)                                                                         \
  do                                                                                                                   \
  {                                                                                                                    \
    if (!::TestM2::CheckError((expression), (category), (code), #expression, __FILE__, __LINE__))                      \
      return false;                                                                                                    \
  } while (false)
