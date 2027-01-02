#pragma once

#include "test_check_support.hpp"

/// @brief Minimal test harness helpers without a third-party test framework.
namespace test_m3
{
using test_check::check;
using test_check::check_error;
using test_check::check_message_contains;
using test_check::check_ok;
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
