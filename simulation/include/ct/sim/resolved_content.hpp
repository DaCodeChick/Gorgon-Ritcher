#pragma once

#include <cstdint>
#include <string>
#include <utility>

/// @brief Deterministic simulation services for Gorgon Ritcher.
namespace ct::sim
{

/// @brief M2 synthetic immutable content boundary.
///
/// This is an M2 verification fixture holding only a revision string and synthetic
/// initial counter. M3 replaces this placeholder with the typed, namespaced semantic
/// content foundation, resolved-content graph and provenance model. This class is not a
/// production content schema, package or persistence format.
class ResolvedContent final
{
public:
  /// @brief Constructs synthetic resolved content.
  /// @param revision Non-empty content revision identifier.
  /// @param initial_counter Initial synthetic state counter.
  ResolvedContent(std::string revision, std::int64_t initial_counter)
      : revision_(std::move(revision)), initial_counter_(initial_counter)
  {
  }

  /// @brief Returns the content revision identifier.
  [[nodiscard]] const std::string& revision() const noexcept { return revision_; }
  /// @brief Returns the initial synthetic state counter supplied by this fixture.
  [[nodiscard]] std::int64_t initial_counter() const noexcept { return initial_counter_; }

  friend bool operator==(const ResolvedContent&, const ResolvedContent&) = default;

private:
  std::string revision_;
  std::int64_t initial_counter_{0};
};

}  // namespace ct::sim
