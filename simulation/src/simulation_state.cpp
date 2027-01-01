#include <ct/core/fixed_width.hpp>
#include <ct/sim/simulation_state.hpp>

namespace ct::sim
{

SyntheticState::SyntheticState(std::int64_t initial_counter) noexcept : counter_(initial_counter) {}

std::int64_t SyntheticState::counter() const noexcept
{
  return counter_;
}

std::uint64_t SyntheticState::updates() const noexcept
{
  return updates_;
}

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

SyntheticStateSnapshot SyntheticState::capture() const noexcept
{
  return SyntheticStateSnapshot{counter_, updates_};
}

void SyntheticState::restore(const SyntheticStateSnapshot& snapshot) noexcept
{
  counter_ = snapshot.counter;
  updates_ = snapshot.updates;
}

} // namespace ct::sim
