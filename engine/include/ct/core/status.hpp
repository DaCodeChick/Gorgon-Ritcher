#pragma once

#include <string>
#include <vector>

/// @brief Dependency-free core primitives shared by every first-party subsystem.
namespace ct::core
{

/// @brief Categorized failure classes carried by structured diagnostics.
enum class ErrorCategory
{
  /// Input or semantic validation failed; the requested operation was not applied.
  validation,
  /// The requested capability or operation is not supported.
  unsupported,
  /// A documented resource budget or capacity was exhausted.
  resource_exhausted,
  /// Input was structurally malformed and could not be interpreted safely.
  malformed_input,
  /// An internal invariant was violated, indicating an engine defect.
  internal_defect,
  /// The operation was refused because the current state or phase forbids it.
  refused,
};

/// @brief Returns the stable lowercase name of a diagnostic category.
/// @param category Category to name.
/// @return Static string such as `"validation"`; never null.
[[nodiscard]] const char* to_string(ErrorCategory category) noexcept;

/// @brief One structured error record with a category, stable code and message.
/// @note Codes are stable enough for tests and callers; message text is explanatory and
/// may include bounded context such as affected identities or contributors.
struct Diagnostic
{
  /// Failure classification.
  ErrorCategory category{ErrorCategory::internal_defect};
  /// Stable machine-readable code such as `"entity.stale_handle"`.
  std::string code;
  /// Human-readable diagnostic message.
  std::string message;
};

/// @brief Result of an operation: success with no diagnostics, or one diagnostic error.
///
/// A default-constructed `Status` is success. Error statuses produced by `error()` carry
/// exactly one `Diagnostic`. The class owns its diagnostic storage with value semantics.
/// A `Status` returned by value may be inspected while it lives; references from
/// `diagnostics()` are invalidated when that `Status` is destroyed or assigned.
class Status final
{
public:
  /// @brief Constructs a successful status with no diagnostics.
  Status() = default;

  /// @brief Constructs a successful status.
  /// @return Status whose `is_ok()` is true and whose diagnostics are empty.
  [[nodiscard]] static Status ok();

  /// @brief Constructs a failure status carrying one diagnostic.
  /// @param category Failure classification.
  /// @param code Stable machine-readable diagnostic code.
  /// @param message Human-readable explanation.
  /// @return Failure status with the supplied diagnostic.
  [[nodiscard]] static Status error(ErrorCategory category, std::string code, std::string message);

  /// @brief Reports whether the operation succeeded.
  /// @return True when no diagnostics are present.
  [[nodiscard]] bool is_ok() const noexcept;

  /// @brief Contextual boolean conversion; true means success.
  [[nodiscard]] explicit operator bool() const noexcept;

  /// @brief Returns the diagnostics owned by this status.
  /// @return Reference valid for the lifetime of this status object; empty on success.
  [[nodiscard]] const std::vector<Diagnostic>& diagnostics() const noexcept;

private:
  explicit Status(Diagnostic diagnostic);

  std::vector<Diagnostic> diagnostics_{};
};

}  // namespace ct::core
