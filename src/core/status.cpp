#include <ct/core/status.hpp>

#include <utility>

namespace CT::Core
{

const char* ToString(ErrorCategory category) noexcept
{
  switch (category)
  {
    case ErrorCategory::Validation:
      return "validation";
    case ErrorCategory::Unsupported:
      return "unsupported";
    case ErrorCategory::ResourceExhausted:
      return "resource_exhausted";
    case ErrorCategory::MalformedInput:
      return "malformed_input";
    case ErrorCategory::InternalDefect:
      return "internal_defect";
    case ErrorCategory::Refused:
      return "refused";
  }
  return "internal_defect";
}

Status Status::Ok()
{
  return Status{};
}

Status Status::Error(ErrorCategory category, std::string code, std::string message)
{
  return Status{Diagnostic{category, std::move(code), std::move(message)}};
}

Status::Status(Diagnostic diagnostic)
{
  diagnostics_.push_back(std::move(diagnostic));
}

bool Status::IsOk() const noexcept
{
  return diagnostics_.empty();
}

Status::operator bool() const noexcept
{
  return IsOk();
}

const std::vector<Diagnostic>& Status::Diagnostics() const noexcept
{
  return diagnostics_;
}

} // namespace CT::Core
