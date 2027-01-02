#include <ct/core/fixed_width.hpp>
#include <ct/sim/simulation_state.hpp>

namespace CT::Sim
{

Core::Status SyntheticState::ApplyDelta(std::int64_t delta)
{
  std::int64_t nextCounter = 0;
  if (!Core::CheckedAddI64(counter_, delta, nextCounter))
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "state.overflow",
                               "synthetic state delta would overflow int64");
  }

  counter_ = nextCounter;
  ++updates_;
  return Core::Status::Ok();
}

} // namespace CT::Sim
