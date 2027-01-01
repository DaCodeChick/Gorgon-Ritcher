#include <gorgon/platform/sdl_lifecycle.hpp>

#include <SDL3/SDL.h>

namespace gorgon::platform
{

SdlLifecycle::~SdlLifecycle()
{
  shutdown();
}

core::Status SdlLifecycle::initialize()
{
  if (initialized_)
    return core::Status::error(core::ErrorCategory::refused, "platform.already_initialized",
                               "SDL3 lifecycle is already initialized");

  if (!SDL_Init(0))
  {
    const char* const error = SDL_GetError();
    const bool has_error = error != nullptr && error[0] != '\0';
    return core::Status::error(core::ErrorCategory::refused, "platform.sdl_init_failed",
                               has_error ? error : "SDL_Init failed without an error message");
  }

  initialized_ = true;
  return core::Status::ok();
}

void SdlLifecycle::shutdown() noexcept
{
  if (!initialized_)
    return;

  SDL_Quit();
  initialized_ = false;
}

bool SdlLifecycle::is_initialized() const noexcept
{
  return initialized_;
}

}  // namespace gorgon::platform
