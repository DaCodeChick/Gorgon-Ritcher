#pragma once

#include <ct/content/definition.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

/// @brief Explicit typed composition operations for synthetic content.
namespace ct::content
{

/// @brief Full replacement payload for a synthetic trait definition.
///
/// The operation target identity and family are unchanged; replacement supplies only the
/// typed payload fields. A replacement variant whose family differs from the target
/// definition is rejected, never coerced.
struct SyntheticTraitReplacement final
{
  /// Replacement label.
  std::string label{};
  /// Replacement magnitude.
  std::int64_t magnitude{0};

  friend bool operator==(const SyntheticTraitReplacement&, const SyntheticTraitReplacement&) = default;
};

/// @brief Full replacement payload for a synthetic option definition.
struct SyntheticOptionReplacement final
{
  /// Replacement label.
  std::string label{};
  /// Replacement value.
  std::int64_t value{0};
  /// Replacement optional trait reference.
  std::optional<ContentReference> trait{};

  friend bool operator==(const SyntheticOptionReplacement&, const SyntheticOptionReplacement&) = default;
};

/// @brief Explicit partial overlay for a synthetic trait definition.
///
/// At least one field must be present. Fields that are absent keep the current resolved
/// value. Overlays are applied only in dependency-established order and never by package
/// enumeration order.
struct SyntheticTraitOverlay final
{
  /// When present, replaces the label.
  std::optional<std::string> label{};
  /// When present, replaces the magnitude.
  std::optional<std::int64_t> magnitude{};

  friend bool operator==(const SyntheticTraitOverlay&, const SyntheticTraitOverlay&) = default;
};

/// @brief Explicit partial overlay for a synthetic option definition.
///
/// At least one change must be present. The trait reference can be kept, replaced or
/// cleared explicitly; setting and clearing simultaneously is invalid.
struct SyntheticOptionOverlay final
{
  /// When present, replaces the label.
  std::optional<std::string> label{};
  /// When present, replaces the value.
  std::optional<std::int64_t> value{};
  /// When present, replaces the trait reference.
  std::optional<ContentReference> set_trait{};
  /// When true, clears the trait reference; cannot be combined with `set_trait`.
  bool clear_trait{false};

  friend bool operator==(const SyntheticOptionOverlay&, const SyntheticOptionOverlay&) = default;
};

/// @brief Explicitly disables a visible target definition.
///
/// A disabled definition is absent from resolved content. References to it fail with
/// `content.reference_disabled`, and later composition operations targeting it are
/// refused.
struct DisableOperation final
{
  friend bool operator==(const DisableOperation&, const DisableOperation&) = default;
};

/// @brief Explicitly removes a visible target definition.
///
/// A removed definition is absent from resolved content. References to it fail with
/// `content.reference_removed`, and later composition operations targeting it are
/// refused.
struct RemoveOperation final
{
  friend bool operator==(const RemoveOperation&, const RemoveOperation&) = default;
};

/// @brief Discriminated sorted composition operation kinds used in provenance history.
enum class CompositionOperationKind : std::uint8_t
{
  /// Explicit full replacement.
  replace,
  /// Explicit typed partial overlay.
  overlay,
  /// Explicit disable.
  disable,
  /// Explicit remove.
  remove,
};

/// @brief Returns the canonical lowercase operation name.
/// @param kind Operation kind.
/// @return Static string such as `"replace"`.
[[nodiscard]] const char* to_string(CompositionOperationKind kind) noexcept;

/// @brief Typed composition action variant.
using CompositionAction = std::variant<SyntheticTraitReplacement, SyntheticOptionReplacement, SyntheticTraitOverlay,
                                       SyntheticOptionOverlay, DisableOperation, RemoveOperation>;

/// @brief One explicit composition operation from a package against a visible target.
///
/// `target` is the public semantic content identity and is never reinterpreted as a
/// runtime handle. At most one operation per target may appear in one package. Multiple
/// packages may modify the same target only when their packages are pairwise ordered by
/// explicit dependency reachability; independent overlapping modifications are rejected
/// as conflicts with contributor attribution.
struct ContentOperation final
{
  /// Visible base definition targeted by this operation.
  ContentId target{};
  /// Typed payload or availability action.
  CompositionAction action{};

  friend bool operator==(const ContentOperation&, const ContentOperation&) = default;
};

/// @brief Returns the operation kind represented by a composition action.
[[nodiscard]] CompositionOperationKind operation_kind(const CompositionAction& action) noexcept;

/// @brief Validates the structural shape of a composition operation.
/// @param operation Operation to validate.
/// @param limits Structural and reference limits.
/// @return Status::ok(); validation/`content.invalid_operation` for malformed payloads
/// (empty overlay, combined set/clear trait, invalid label), validation/
/// `content.invalid_reference` for a structurally invalid reference, or
/// validation/`content.invalid_identity` for an invalid target identity.
[[nodiscard]] core::Status validate_operation_shape(const ContentOperation& operation,
                                                    const ContentLimits& limits = {});

} // namespace ct::content
