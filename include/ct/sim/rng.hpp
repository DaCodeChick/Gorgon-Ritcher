#pragma once

#include <ct/core/status.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

/// @brief Deterministic simulation services for Gorgon Ritcher.
namespace CT::Sim
{

/// @brief Single SplitMix64 deterministic generator state.
///
/// The state is a 64-bit value. `NextU64()` adds the SplitMix64 increment and mixes the
/// state with fixed odd multipliers; no host entropy or global state is used. Operations
/// are deterministic across supported platforms and are not thread-safe.
class RandomStream final
{
public:
  /// @brief Constructs a stream with an initial SplitMix64 state.
  /// @param seed Initial state value; `State()` returns this value before the first draw.
  explicit constexpr RandomStream(std::uint64_t seed = 0) noexcept : state_(seed) {}

  /// @brief Produces the next 64-bit value and advances the state.
  /// @return Deterministic SplitMix64 output.
  [[nodiscard]] constexpr std::uint64_t NextU64() noexcept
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
  /// @return Status::Ok(); validation/`rng.invalid_bound` when `bound == 0` with the state
  /// unchanged. `bound == 1` yields zero without advancing the state.
  [[nodiscard]] Core::Status NextBounded(std::uint64_t bound, std::uint64_t& out);

  /// @brief Returns the current internal generator state.
  [[nodiscard]] constexpr std::uint64_t State() const noexcept { return state_; }

  /// @brief Replaces the internal generator state verbatim.
  /// @param state State previously captured with `State()`; no validation is performed.
  constexpr void RestoreState(std::uint64_t state) noexcept { state_ = state; }

private:
  std::uint64_t state_{0};
};

/// @brief Captured named-stream seed and generator state for snapshots.
struct RNGStreamSnapshot
{
  /// Registered stream name.
  std::string name;
  /// Seed supplied to `RNGService::AddStream()`.
  std::uint64_t seed{0};
  /// Current SplitMix64 state.
  std::uint64_t state{0};

  friend bool operator==(const RNGStreamSnapshot&, const RNGStreamSnapshot&) = default;
};

/// @brief Owns named, independently stored deterministic random streams.
///
/// Streams are registered before simulation starts. Separately owned streams initialized
/// with identical seeds produce identical sequences; separate ownership is not evidence
/// of statistical independence. Snapshots are canonically sorted by stream name and are
/// compared deterministically. Operations are not thread-safe; name lookup is linear.
class RNGService final
{
public:
  /// @brief Registers a new named stream.
  /// @param name Non-empty unique stream name.
  /// @param seed Initial SplitMix64 state for the stream.
  /// @return Status::Ok(); validation/`rng.invalid_name` for an empty name;
  /// validation/`rng.duplicate_stream` when the name already exists.
  [[nodiscard]] Core::Status AddStream(std::string name, std::uint64_t seed);

  /// @brief Draws an unbounded 64-bit value from a named stream.
  /// @param name Stream to advance.
  /// @param out Receives the value; unchanged on error.
  /// @return Status::Ok(), or validation/`rng.unknown_stream`.
  [[nodiscard]] Core::Status NextU64(std::string_view name, std::uint64_t& out);

  /// @brief Draws a bounded value in `[0, bound)` from a named stream.
  /// @param name Stream to advance.
  /// @param bound Exclusive upper bound; must be at least one.
  /// @param out Receives the value; unchanged on error.
  /// @return Status::Ok(), validation/`rng.unknown_stream`, or
  /// validation/`rng.invalid_bound` (state unchanged for invalid bounds).
  [[nodiscard]] Core::Status NextBounded(std::string_view name, std::uint64_t bound, std::uint64_t& out);

  /// @brief Reads the current state of a named stream.
  /// @param name Stream to inspect.
  /// @param out Receives the state; unchanged on error.
  /// @return Status::Ok(), or validation/`rng.unknown_stream`.
  [[nodiscard]] Core::Status State(std::string_view name, std::uint64_t& out) const;

  /// @brief Replaces the raw state of a named stream.
  /// @param name Stream to modify.
  /// @param state State previously captured from that stream.
  /// @return Status::Ok(), or validation/`rng.unknown_stream`.
  [[nodiscard]] Core::Status RestoreState(std::string_view name, std::uint64_t state);

  /// @brief Captures all streams in canonical name-sorted order.
  /// @return Allocates and returns one snapshot record per stream.
  [[nodiscard]] std::vector<RNGStreamSnapshot> Capture() const;

  /// @brief Validates that a snapshot matches the registered stream set and canonical order.
  /// @param snapshot Candidate snapshot.
  /// @return Status::Ok(); validation/`rng.snapshot_mismatch` for a stream count/name/seed
  /// mismatch or non-canonical ordering.
  [[nodiscard]] Core::Status ValidateSnapshot(const std::vector<RNGStreamSnapshot>& snapshot) const;

  /// @brief Restores generator states from a validated snapshot.
  /// @param snapshot Snapshot previously validated with `ValidateSnapshot()`.
  /// @return Status::Ok(); validation/`rng.snapshot_mismatch` without mutation when
  /// validation fails.
  /// @note Validation completes before any stream state changes.
  [[nodiscard]] Core::Status Restore(const std::vector<RNGStreamSnapshot>& snapshot);

  /// @brief Returns the number of registered streams.
  [[nodiscard]] std::size_t StreamCount() const noexcept;

private:
  struct Stream
  {
    std::string name;
    std::uint64_t seed{0};
    RandomStream random;
  };

  [[nodiscard]] const Stream* Find(std::string_view name) const noexcept;
  [[nodiscard]] Stream* Find(std::string_view name) noexcept;

  std::vector<Stream> streams_;
};

} // namespace CT::Sim
