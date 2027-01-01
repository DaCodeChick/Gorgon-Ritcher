#pragma once

#include <cassert>

/// @brief Evaluates a first-party internal invariant in debug builds.
/// @param condition Boolean expression that must hold.
/// @warning A failed assertion aborts the process through `assert`; never use this macro
/// for untrusted input validation or expected runtime errors.
#define CT_ASSERT(condition) assert(condition)
