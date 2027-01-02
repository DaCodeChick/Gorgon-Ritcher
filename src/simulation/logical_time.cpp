#include <ct/sim/logical_time.hpp>

namespace CT::Sim
{

const char* ToString(SimulationPhase phase) noexcept
{
  switch (phase)
  {
    case SimulationPhase::Prepare:
      return "prepare";
    case SimulationPhase::Simulate:
      return "simulate";
    case SimulationPhase::Finalize:
      return "finalize";
  }
  return "unknown";
}

Core::Status LogicalClock::Advance()
{
  if (tick_ == MaxTick)
    return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "time.tick_overflow",
                               "logical tick counter is exhausted");
  ++tick_;
  return Core::Status::Ok();
}

} // namespace CT::Sim
