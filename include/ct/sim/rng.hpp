#pragma once

#include <ct/core/status.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

/// @brief Deterministic simulation services for Gorgon Ritcher.
namespace ct::sim
{

/// @brief Single SplitMix64 deterministic generator state.
///
/// The state is a 64-bit value. `next_u64()` adds the SplitMix64 increment and mixes the
/// state with fixed odd multipliers; no host entropy or global state is used. Operations
/// are deterministic across supported platforms and are not thread-safe.
class RandomStream final
{
public:
  /// @brief Constructs a stream with an initial SplitMix64 state.
  /// @param seed Initial state value; `state()` returns this value before the first draw.
  explicit constexpr RandomStream(std::uint64_t seed = 0) noexcept : state_(seed) {}

  /// @brief Produces the next 64-bit value and advances the state.
  /// @return Deterministic SplitMix64 output.
  [[nodiscard]] constexpr std::uint64_t next_u64() noexcept
  {
    state_ += 0x9E3779B97F4A7C15ULL;
    std::uint64_t z = state_;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
  }

  /// @brief Produces a uniform value in `[0, bound)` using rejection sampling.
  /// @param bound Exclusive upper bound; must be at least one.
  /// @param out Receives the drawn value; unchanged on error.
  /// @return Status::ok(); validation/`rng.invalid_bound` when `bound == 0` with the state
  /// unchanged. `bound == 1` yields zero without advancing the state.
  [[nodiscard]] core::Status next_bounded(std::uint64_t bound, std::uint64_t& out);

  /// @brief Returns the current internal generator state.
  [[nodiscard]] constexpr std::uint64_t state() const noexcept { return state_; }

  /// @brief Replaces the internal generator state verbatim.
  /// @param state State previously captured with `state()`; no validation is performed.
  constexpr void restore_state(std::uint64_t state) noexcept { state_ = state; }

private:
  std::uint64_t state_{0};
};

/// @brief Captured named-stream seed and generator state for snapshots.
struct RngStreamSnapshot
{
  /// Registered stream name.
  std::string name;
  /// Seed supplied to `RngService::add_stream()`.
  std::uint64_t seed{0};
  /// Current SplitMix64 state.
  std::uint64_t state{0};

  friend bool operator==(const RngStreamSnapshot&, const RngStreamSnapshot&) = default;
};

/// @brief Owns named, independently stored deterministic random streams.
///
/// Streams are registered before simulation starts. Separately owned streams initialized
/// with identical seeds produce identical sequences; separate ownership is not evidence
/// of statistical independence. Snapshots are canonically sorted by stream name and are
/// compared deterministically. Operations are not thread-safe; name lookup is linear.
class RngService final
{
public:
  /// @brief Registers a new named stream.
  /// @param name Non-empty unique stream name.
  /// @param seed Initial SplitMix64 state for the stream.
  /// @return Status::ok(); validation/`rng.invalid_name` for an empty name;
  /// validation/`rng.duplicate_stream` when the name already exists.
  [[nodiscard]] core::Status add_stream(std::string name, std::uint64_t seed);

  /// @brief Draws an unbounded 64-bit value from a named stream.
  /// @param name Stream to advance.
  /// @param out Receives the value; unchanged on error.
  /// @return Status::ok(), or validation/`rng.unknown_stream`.
  [[nodiscard]] core::Status next_u64(std::string_view name, std::uint64_t& out);

  /// @brief Draws a bounded value in `[0, bound)` from a named stream.
  /// @param name Stream to advance.
  /// @param bound Exclusive upper bound; must be at least one.
  /// @param out Receives the value; unchanged on error.
  /// @return Status::ok(), validation/`rng.unknown_stream`, or
  /// validation/`rng.invalid_bound` (state unchanged for invalid bounds).
  [[nodiscard]] core::Status next_bounded(std::string_view name, std::uint64_t bound, std::uint64_t& out);

  /// @brief Reads the current state of a named stream.
  /// @param name Stream to inspect.
  /// @param out Receives the state; unchanged on error.
  /// @return Status::ok(), or validation/`rng.unknown_stream`.
  [[nodiscard]] core::Status state(std::string_view name, std::uint64_t& out) const;

  /// @brief Replaces the raw state of a named stream.
  /// @param name Stream to modify.
  /// @param state State previously captured from that stream.
  /// @return Status::ok(), or validation/`rng.unknown_stream`.
  [[nodiscard]] core::Status restore_state(std::string_view name, std::uint64_t state);

  /// @brief Captures all streams in canonical name-sorted order.
  /// @return Allocates and returns one snapshot record per stream.
  [[nodiscard]] std::vector<RngStreamSnapshot> capture() const;

  /// @brief Validates that a snapshot matches the registered stream set and canonical order.
  /// @param snapshot Candidate snapshot.
  /// @return Status::ok(); validation/`rng.snapshot_mismatch` for a stream count/name/seed
  /// mismatch or non-canonical ordering.
  [[nodiscard]] core::Status validate_snapshot(const std::vector<RngStreamSnapshot>& snapshot) const;

  /// @brief Restores generator states from a validated snapshot.
  /// @param snapshot Snapshot previously validated with `validate_snapshot()`.
  /// @return Status::ok(); validation/`rng.snapshot_mismatch` without mutation when
  /// validation fails.
  /// @note Validation completes before any stream state changes.
  [[nodiscard]] core::Status restore(const std::vector<RngStreamSnapshot>& snapshot);

  /// @brief Returns the number of registered streams.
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

} // namespace ct::sim
