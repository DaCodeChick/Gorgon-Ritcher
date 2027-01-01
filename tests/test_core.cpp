#include <gorgon/core/assert.hpp>
#include <gorgon/core/status.hpp>

#include <string_view>

int main()
{
  using gorgon::core::ErrorCategory;
  using gorgon::core::Status;

  const Status ok = Status::ok();
  if (!ok.is_ok() || !ok || !ok.diagnostics().empty())
    return 1;

  const Status error = Status::error(ErrorCategory::validation, "test.invalid", "invalid test input");
  if (error.is_ok() || error)
    return 2;
  if (error.diagnostics().size() != 1)
    return 3;
  const auto& diagnostic = error.diagnostics().front();
  if (diagnostic.category != ErrorCategory::validation || diagnostic.code != "test.invalid" ||
      diagnostic.message != "invalid test input")
    return 4;
  if (std::string_view(gorgon::core::to_string(ErrorCategory::refused)) != "refused")
    return 5;

  GORGON_ASSERT(ok.is_ok());
  return 0;
}
