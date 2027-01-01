#pragma once

#include <cstdint>

#include <ct/core/status.hpp>
#include <ct/sim/logical_time.hpp>

/// @brief Deterministic simulation services for Gorgon Ritcher.
namespace ct::sim
{

/// @brief Synthetic handover staged in `prepare` and consumed in `simulate`.
/// @note This is an M2 verification fixture, not a gameplay or persistence schema.
struct SyntheticHandover final
{
  /// Tick that staged the handover; must equal the executing tick when staged.
  Tick from_tick{0};
  /// Handover sequence identity; must be nonzero.
  std::uint64_t sequence{0};
  /// Signed value carried from `prepare` to `simulate`.
  std::int64_t value{0};

  friend bool operator==(const SyntheticHandover&, const SyntheticHandover&) = default;
};

/// @brief Captured values of the synthetic simulation state.
struct SyntheticStateSnapshot final
{
  /// Signed synthetic counter value.
  std::int64_t counter{0};
  /// Number of successful delta applications.
  std::uint64_t updates{0};

  friend bool operator==(const SyntheticStateSnapshot&, const SyntheticStateSnapshot&) = default;
};

/// @brief Small checked signed state used only by M2 synthetic verification scenarios.
///
/// The counter is `std::int64_t`; `apply_delta()` rejects overflow without mutation.
/// This class is a synthetic test fixture, not a production gameplay state schema.
class SyntheticState final
{
public:
  /// @brief Constructs state with an initial counter and zero update count.
  /// @param initial_counter Starting counter value.
  explicit SyntheticState(std::int64_t initial_counter = 0) noexcept;

  /// @brief Returns the current signed counter.
  [[nodiscard]] std::int64_t counter() const noexcept;

  /// @brief Returns the number of successful delta applications.
  [[nodiscard]] std::uint64_t updates() const noexcept;

  /// @brief Applies a signed delta with overflow checking.
  /// @param delta Amount to add.
  /// @return Status::ok() and updates counter/update count; validation/`state.overflow`
  /// when the result would leave the `int64` range, leaving both values unchanged.
  [[nodiscard]] core::Status apply_delta(std::int64_t delta);

  /// @brief Captures the current counter and update count by value.
  [[nodiscard]] SyntheticStateSnapshot capture() const noexcept;

  /// @brief Restores counter and update count from a snapshot.
  /// @param snapshot Values to restore verbatim.
  void restore(const SyntheticStateSnapshot& snapshot) noexcept;

private:
  std::int64_t counter_{0};
  std::uint64_t updates_{0};
};

}  // namespace ct::sim
