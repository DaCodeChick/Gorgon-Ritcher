#pragma once

#include "test_check_support.hpp"

/// @brief Minimal test harness helpers without a third-party test framework.
namespace test_m2
{
using test_check::check;
using test_check::check_error;
using test_check::check_ok;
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
