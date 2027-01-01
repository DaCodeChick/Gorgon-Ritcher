#include <gorgon/sim/logical_time.hpp>

namespace ct::sim
{

const char* to_string(SimulationPhase phase) noexcept
{
  switch (phase)
  {
    case SimulationPhase::prepare:
      return "prepare";
    case SimulationPhase::simulate:
      return "simulate";
    case SimulationPhase::finalize:
      return "finalize";
  }
  return "unknown";
}

Tick LogicalClock::current_tick() const noexcept
{
  return tick_;
}

core::Status LogicalClock::advance()
{
  if (tick_ == kMaxTick)
    return core::Status::error(core::ErrorCategory::resource_exhausted, "time.tick_overflow",
                               "logical tick counter is exhausted");
  ++tick_;
  return core::Status::ok();
}

void LogicalClock::restore(Tick tick) noexcept
{
  tick_ = tick;
}

}  // namespace ct::sim
