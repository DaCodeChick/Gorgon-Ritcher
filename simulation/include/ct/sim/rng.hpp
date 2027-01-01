#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include <ct/core/status.hpp>

namespace ct::sim
{

class RandomStream final
{
public:
  explicit RandomStream(std::uint64_t seed = 0) noexcept;

  [[nodiscard]] std::uint64_t next_u64() noexcept;
  [[nodiscard]] core::Status next_bounded(std::uint64_t bound, std::uint64_t& out);
  [[nodiscard]] std::uint64_t state() const noexcept;
  void restore_state(std::uint64_t state) noexcept;

private:
  std::uint64_t state_{0};
};

struct RngStreamSnapshot
{
  std::string name;
  std::uint64_t seed{0};
  std::uint64_t state{0};

  friend bool operator==(const RngStreamSnapshot&, const RngStreamSnapshot&) = default;
};

// Named streams are independently owned deterministic SplitMix64 sequences.
// Separately owned streams initialized with identical seeds produce identical
// sequences; separate ownership is not evidence of statistical independence.
class RngService final
{
public:
  [[nodiscard]] core::Status add_stream(std::string name, std::uint64_t seed);
  [[nodiscard]] core::Status next_u64(std::string_view name, std::uint64_t& out);
  [[nodiscard]] core::Status next_bounded(std::string_view name, std::uint64_t bound,
                                           std::uint64_t& out);
  [[nodiscard]] core::Status state(std::string_view name, std::uint64_t& out) const;
  [[nodiscard]] core::Status restore_state(std::string_view name, std::uint64_t state);
  [[nodiscard]] std::vector<RngStreamSnapshot> capture() const;
  [[nodiscard]] core::Status validate_snapshot(
      const std::vector<RngStreamSnapshot>& snapshot) const;
  [[nodiscard]] core::Status restore(const std::vector<RngStreamSnapshot>& snapshot);
  [[nodiscard]] std::size_t stream_count() const noexcept;

private:
  struct Stream
  {
    std::string name;
    std::uint64_t seed{0};
    RandomStream random;
  };

  [[nodiscard]] const Stream* find(std::string_view name) const noexcept;
  [[nodiscard]] Stream* find(std::string_view name) noexcept;

  std::vector<Stream> streams_;
};

}  // namespace ct::sim
