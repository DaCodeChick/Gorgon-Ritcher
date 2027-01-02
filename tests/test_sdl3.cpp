#include <ct/platform/sdl_lifecycle.hpp>

#include <SDL3/SDL.h>

int main()
{
  static_assert(SDL_MAJOR_VERSION == 3, "M1 requires SDL3 headers");

  CT::Platform::SDLLifecycle lifecycle;
  CT::Core::Status status = lifecycle.Initialize();
  if (!status || !lifecycle.IsInitialized())
    return 1;

  const CT::Core::Status duplicate = lifecycle.Initialize();
  if (duplicate || duplicate.Diagnostics().empty() ||
      duplicate.Diagnostics().front().category != CT::Core::ErrorCategory::Refused)
    return 2;

  lifecycle.Shutdown();
  if (lifecycle.IsInitialized())
    return 3;

  status = lifecycle.Initialize();
  if (!status || !lifecycle.IsInitialized())
    return 4;

  lifecycle.Shutdown();
  return 0;
}
