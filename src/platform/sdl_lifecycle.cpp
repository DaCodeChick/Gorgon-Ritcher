#include <ct/platform/sdl_lifecycle.hpp>

#include <SDL3/SDL.h>

namespace CT::Platform
{

SDLLifecycle::~SDLLifecycle()
{
  Shutdown();
}

Core::Status SDLLifecycle::Initialize()
{
  if (initialized_)
    return Core::Status::Error(Core::ErrorCategory::Refused, "platform.already_initialized",
                               "SDL3 lifecycle is already initialized");

  if (!SDL_Init(0))
  {
    const char* const error = SDL_GetError();
    const bool hasError = error != nullptr && error[0] != '\0';
    return Core::Status::Error(Core::ErrorCategory::Refused, "platform.sdl_init_failed",
                               hasError ? error : "SDL_Init failed without an error message");
  }

  initialized_ = true;
  return Core::Status::Ok();
}

void SDLLifecycle::Shutdown() noexcept
{
  if (!initialized_)
    return;

  SDL_Quit();
  initialized_ = false;
}

bool SDLLifecycle::IsInitialized() const noexcept
{
  return initialized_;
}

} // namespace CT::Platform
