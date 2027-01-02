#include <ct/core/assert.hpp>
#include <ct/core/status.hpp>

#include <string_view>

int main()
{
  using CT::Core::ErrorCategory;
  using CT::Core::Status;

  const Status ok = Status::Ok();
  if (!ok.IsOk() || !ok || !ok.Diagnostics().empty())
    return 1;

  const Status error = Status::Error(ErrorCategory::Validation, "test.invalid", "invalid test input");
  if (error.IsOk() || error)
    return 2;
  if (error.Diagnostics().size() != 1)
    return 3;
  const auto& diagnostic = error.Diagnostics().front();
  if (diagnostic.category != ErrorCategory::Validation || diagnostic.code != "test.invalid" ||
      diagnostic.message != "invalid test input")
    return 4;
  if (std::string_view(CT::Core::ToString(ErrorCategory::Refused)) != "refused")
    return 5;

  CT_ASSERT(ok.IsOk());
  return 0;
}
