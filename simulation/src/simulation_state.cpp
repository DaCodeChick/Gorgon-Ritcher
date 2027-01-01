#include <gorgon/sim/simulation_state.hpp>

#include <limits>

namespace ct::sim
{

SyntheticState::SyntheticState(std::int64_t initial_counter) noexcept
    : counter_(initial_counter)
{
}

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
  constexpr std::int64_t minimum = std::numeric_limits<std::int64_t>::min();
  constexpr std::int64_t maximum = std::numeric_limits<std::int64_t>::max();
  if ((delta > 0 && counter_ > maximum - delta) ||
      (delta < 0 && counter_ < minimum - delta))
  {
    return core::Status::error(core::ErrorCategory::validation, "state.overflow",
                               "synthetic state delta would overflow int64");
  }

  counter_ += delta;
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

}  // namespace ct::sim
