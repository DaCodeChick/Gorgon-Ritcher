#include <ct/sim/logical_time.hpp>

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

core::Status LogicalClock::advance()
{
  if (tick_ == kMaxTick)
    return core::Status::error(core::ErrorCategory::resource_exhausted, "time.tick_overflow",
                               "logical tick counter is exhausted");
  ++tick_;
  return core::Status::ok();
}

} // namespace ct::sim
