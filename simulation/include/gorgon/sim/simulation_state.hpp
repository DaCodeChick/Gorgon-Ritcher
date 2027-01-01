#pragma once

#include <cstdint>

#include <gorgon/core/status.hpp>
#include <gorgon/sim/logical_time.hpp>

namespace ct::sim
{

struct SyntheticHandover final
{
  Tick from_tick{0};
  std::uint64_t sequence{0};
  std::int64_t value{0};

  friend bool operator==(const SyntheticHandover&, const SyntheticHandover&) = default;
};

struct SyntheticStateSnapshot final
{
  std::int64_t counter{0};
  std::uint64_t updates{0};

  friend bool operator==(const SyntheticStateSnapshot&, const SyntheticStateSnapshot&) = default;
};

class SyntheticState final
{
public:
  explicit SyntheticState(std::int64_t initial_counter = 0) noexcept;

  [[nodiscard]] std::int64_t counter() const noexcept;
  [[nodiscard]] std::uint64_t updates() const noexcept;
  [[nodiscard]] core::Status apply_delta(std::int64_t delta);
  [[nodiscard]] SyntheticStateSnapshot capture() const noexcept;
  void restore(const SyntheticStateSnapshot& snapshot) noexcept;

private:
  std::int64_t counter_{0};
  std::uint64_t updates_{0};
};

}  // namespace ct::sim
