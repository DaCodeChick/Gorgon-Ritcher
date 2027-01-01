#pragma once

#include <gorgon/core/status.hpp>

namespace gorgon::platform
{

class SdlLifecycle final
{
public:
  SdlLifecycle() = default;
  ~SdlLifecycle();

  SdlLifecycle(const SdlLifecycle&) = delete;
  SdlLifecycle& operator=(const SdlLifecycle&) = delete;
  SdlLifecycle(SdlLifecycle&&) = delete;
  SdlLifecycle& operator=(SdlLifecycle&&) = delete;

  [[nodiscard]] core::Status initialize();
  void shutdown() noexcept;
  [[nodiscard]] bool is_initialized() const noexcept;

private:
  bool initialized_{false};
};

}  // namespace gorgon::platform
