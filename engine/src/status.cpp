#include <gorgon/core/status.hpp>

#include <utility>

namespace gorgon::core
{

const char* to_string(ErrorCategory category) noexcept
{
  switch (category)
  {
    case ErrorCategory::validation:
      return "validation";
    case ErrorCategory::unsupported:
      return "unsupported";
    case ErrorCategory::resource_exhausted:
      return "resource_exhausted";
    case ErrorCategory::malformed_input:
      return "malformed_input";
    case ErrorCategory::internal_defect:
      return "internal_defect";
    case ErrorCategory::refused:
      return "refused";
  }
  return "internal_defect";
}

Status Status::ok()
{
  return Status{};
}

Status Status::error(ErrorCategory category, std::string code, std::string message)
{
  return Status{Diagnostic{category, std::move(code), std::move(message)}};
}

Status::Status(Diagnostic diagnostic)
{
  diagnostics_.push_back(std::move(diagnostic));
}

bool Status::is_ok() const noexcept
{
  return diagnostics_.empty();
}

Status::operator bool() const noexcept
{
  return is_ok();
}

const std::vector<Diagnostic>& Status::diagnostics() const noexcept
{
  return diagnostics_;
}

}  // namespace gorgon::core
