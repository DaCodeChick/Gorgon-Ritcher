#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>

#include <gorgon/core/status.hpp>

namespace ct::sim
{

using Tick = std::uint64_t;

constexpr Tick kMaxTick = std::numeric_limits<Tick>::max();

enum class SimulationPhase : std::uint8_t
{
  prepare = 0,
  simulate = 1,
  finalize = 2,
};

constexpr std::size_t kSimulationPhaseCount = 3;

[[nodiscard]] const char* to_string(SimulationPhase phase) noexcept;
[[nodiscard]] constexpr std::size_t phase_index(SimulationPhase phase) noexcept
{
  return static_cast<std::size_t>(phase);
}

class LogicalClock final
{
public:
  LogicalClock() noexcept = default;

  [[nodiscard]] Tick current_tick() const noexcept;
  [[nodiscard]] core::Status advance();
  void restore(Tick tick) noexcept;

private:
  Tick tick_{0};
};

}  // namespace ct::sim
