#include <ct/core/fixed_width.hpp>
#include <ct/sim/simulation_state.hpp>

namespace ct::sim
{

core::Status SyntheticState::apply_delta(std::int64_t delta)
{
  std::int64_t next_counter = 0;
  if (!core::checked_add_i64(counter_, delta, next_counter))
  {
    return core::Status::error(core::ErrorCategory::validation, "state.overflow",
                               "synthetic state delta would overflow int64");
  }

  counter_ = next_counter;
  ++updates_;
  return core::Status::ok();
}

} // namespace ct::sim
