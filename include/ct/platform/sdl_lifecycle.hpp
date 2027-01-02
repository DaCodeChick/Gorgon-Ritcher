#pragma once

#include <ct/core/status.hpp>

/// @brief SDL3 platform boundary for library lifecycle management.
namespace CT::Platform
{

/// @brief RAII owner of the SDL3 library lifecycle.
///
/// Initializes SDL with `SDL_Init(0)` (no window, renderer, audio device or display
/// initialization) and shuts it down with `SDL_Quit()`. The instance is move-disabled and
/// copy-disabled so SDL initialization has a single owner. Destruction calls `Shutdown()`.
/// Operations are not internally synchronized; use on one thread (normally the main thread).
class SDLLifecycle final
{
public:
  /// @brief Constructs an uninitialized lifecycle owner.
  SDLLifecycle() = default;

  /// @brief Shuts down SDL3 if this object is still initialized.
  ~SDLLifecycle();

  SDLLifecycle(const SDLLifecycle&) = delete;
  SDLLifecycle& operator=(const SDLLifecycle&) = delete;
  SDLLifecycle(SDLLifecycle&&) = delete;
  SDLLifecycle& operator=(SDLLifecycle&&) = delete;

  /// @brief Initializes SDL3 if it is not already initialized by this object.
  /// @return Status::Ok() on success; refused/`platform.already_initialized` when already
  /// initialized; refused/`platform.sdl_init_failed` with `SDL_GetError()` text when
  /// SDL3 initialization fails.
  /// @post On success `IsInitialized()` is true; on failure it remains unchanged.
  [[nodiscard]] Core::Status Initialize();

  /// @brief Shuts SDL3 down if this object is initialized.
  /// @post `IsInitialized()` is false; repeated calls are no-ops.
  /// @note Does not throw and does not report errors from `SDL_Quit()`, which returns void.
  void Shutdown() noexcept;

  /// @brief Reports whether this object currently holds SDL3 initialization.
  [[nodiscard]] bool IsInitialized() const noexcept;

private:
  bool initialized_{false};
};

} // namespace CT::Platform
