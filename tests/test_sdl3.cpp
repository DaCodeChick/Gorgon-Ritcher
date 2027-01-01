#include <gorgon/platform/sdl_lifecycle.hpp>

#include <SDL3/SDL.h>

int main()
{
  static_assert(SDL_MAJOR_VERSION == 3, "M1 requires SDL3 headers");

  gorgon::platform::SdlLifecycle lifecycle;
  gorgon::core::Status status = lifecycle.initialize();
  if (!status || !lifecycle.is_initialized())
    return 1;

  const gorgon::core::Status duplicate = lifecycle.initialize();
  if (duplicate || duplicate.diagnostics().empty() ||
      duplicate.diagnostics().front().category != gorgon::core::ErrorCategory::refused)
    return 2;

  lifecycle.shutdown();
  if (lifecycle.is_initialized())
    return 3;

  status = lifecycle.initialize();
  if (!status || !lifecycle.is_initialized())
    return 4;

  lifecycle.shutdown();
  return 0;
}
