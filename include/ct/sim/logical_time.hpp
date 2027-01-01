#pragma once

#include <ct/core/status.hpp>

#include <cstddef>
#include <cstdint>
#include <limits>

/// @brief Deterministic simulation services for Gorgon Ritcher.
namespace ct::sim
{

/// @brief Unsigned logical tick counter value.
using Tick = std::uint64_t;

/// @brief Largest representable logical tick; advancing beyond it is refused.
constexpr Tick kMaxTick = std::numeric_limits<Tick>::max();

/// @brief Explicit execution phases visited in order during one logical tick.
enum class SimulationPhase : std::uint8_t
{
  /// Handover staging and preparation work.
  prepare = 0,
  /// State mutation, RNG draws and simulation work.
  simulate = 1,
  /// Read-only observation and completion work.
  finalize = 2,
};

/// @brief Number of entries in the phase order table.
constexpr std::size_t kSimulationPhaseCount = 3;

/// @brief Returns the stable lowercase name of a simulation phase.
/// @param phase Phase to name.
/// @return Static string such as `"prepare"`; never null.
[[nodiscard]] const char* to_string(SimulationPhase phase) noexcept;

/// @brief Converts a phase to its dense execution-order index.
/// @param phase Simulation phase.
/// @return Index in `[0, kSimulationPhaseCount)`.
[[nodiscard]] constexpr std::size_t phase_index(SimulationPhase phase) noexcept
{
  return static_cast<std::size_t>(phase);
}

/// @brief Monotonic counter of completed logical ticks.
///
/// The clock advances only on a successful tick. It has no relationship to wall time,
/// frame cadence or host timers. Operations are not thread-safe.
class LogicalClock final
{
public:
  /// @brief Constructs a clock at tick zero.
  constexpr LogicalClock() noexcept = default;

  /// @brief Returns the number of completed logical ticks.
  /// @return Current tick; zero before the first completed advance.
  [[nodiscard]] constexpr Tick current_tick() const noexcept { return tick_; }

  /// @brief Advances the clock by one completed tick.
  /// @return Status::ok() and increments the tick, or
  /// resource_exhausted/`time.tick_overflow` when the tick is already `kMaxTick`; on
  /// failure the tick is unchanged.
  [[nodiscard]] core::Status advance();

  /// @brief Sets the completed-tick counter to an explicit value.
  /// @param tick New tick value; may be `kMaxTick`.
  constexpr void restore(Tick tick) noexcept { tick_ = tick; }

private:
  Tick tick_{0};
};

} // namespace ct::sim
