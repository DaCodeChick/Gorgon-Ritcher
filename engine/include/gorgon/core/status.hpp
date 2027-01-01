#pragma once

#include <string>
#include <vector>

namespace gorgon::core
{

enum class ErrorCategory
{
  validation,
  unsupported,
  resource_exhausted,
  malformed_input,
  internal_defect,
  refused,
};

[[nodiscard]] const char* to_string(ErrorCategory category) noexcept;

struct Diagnostic
{
  ErrorCategory category{ErrorCategory::internal_defect};
  std::string code;
  std::string message;
};

class Status final
{
public:
  Status() = default;

  [[nodiscard]] static Status ok();
  [[nodiscard]] static Status error(ErrorCategory category, std::string code, std::string message);

  [[nodiscard]] bool is_ok() const noexcept;
  [[nodiscard]] explicit operator bool() const noexcept;
  [[nodiscard]] const std::vector<Diagnostic>& diagnostics() const noexcept;

private:
  explicit Status(Diagnostic diagnostic);

  std::vector<Diagnostic> diagnostics_{};
};

}  // namespace gorgon::core
