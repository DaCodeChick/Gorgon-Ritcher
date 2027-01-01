#include <gorgon/sim/rng.hpp>

#include <algorithm>
#include <utility>

namespace ct::sim
{

namespace
{

constexpr std::uint64_t kSplitMixIncrement = 0x9E3779B97F4A7C15ULL;
constexpr std::uint64_t kSplitMixMultiplier1 = 0xBF58476D1CE4E5B9ULL;
constexpr std::uint64_t kSplitMixMultiplier2 = 0x94D049BB133111EBULL;

}  // namespace

RandomStream::RandomStream(std::uint64_t seed) noexcept : state_(seed)
{
}

std::uint64_t RandomStream::next_u64() noexcept
{
  state_ += kSplitMixIncrement;
  std::uint64_t z = state_;
  z = (z ^ (z >> 30)) * kSplitMixMultiplier1;
  z = (z ^ (z >> 27)) * kSplitMixMultiplier2;
  return z ^ (z >> 31);
}

core::Status RandomStream::next_bounded(std::uint64_t bound, std::uint64_t& out)
{
  if (bound == 0)
    return core::Status::error(core::ErrorCategory::validation, "rng.invalid_bound",
                               "RNG bound must be at least one");
  if (bound == 1)
  {
    out = 0;
    return core::Status::ok();
  }

  const std::uint64_t threshold = (0ULL - bound) % bound;
  while (true)
  {
    const std::uint64_t candidate = next_u64();
    if (candidate >= threshold)
    {
      out = candidate % bound;
      return core::Status::ok();
    }
  }
}

std::uint64_t RandomStream::state() const noexcept
{
  return state_;
}

void RandomStream::restore_state(std::uint64_t state) noexcept
{
  state_ = state;
}

core::Status RngService::add_stream(std::string name, std::uint64_t seed)
{
  if (name.empty())
    return core::Status::error(core::ErrorCategory::validation, "rng.invalid_name",
                               "RNG stream name must not be empty");
  if (find(name) != nullptr)
    return core::Status::error(core::ErrorCategory::validation, "rng.duplicate_stream",
                               "RNG stream already exists: " + name);

  Stream stream;
  stream.name = std::move(name);
  stream.seed = seed;
  stream.random = RandomStream(seed);
  streams_.push_back(std::move(stream));
  return core::Status::ok();
}

core::Status RngService::next_u64(std::string_view name, std::uint64_t& out)
{
  Stream* stream = find(name);
  if (stream == nullptr)
    return core::Status::error(core::ErrorCategory::validation, "rng.unknown_stream",
                               "Unknown RNG stream: " + std::string(name));
  out = stream->random.next_u64();
  return core::Status::ok();
}

core::Status RngService::next_bounded(std::string_view name, std::uint64_t bound,
                                      std::uint64_t& out)
{
  Stream* stream = find(name);
  if (stream == nullptr)
    return core::Status::error(core::ErrorCategory::validation, "rng.unknown_stream",
                               "Unknown RNG stream: " + std::string(name));
  return stream->random.next_bounded(bound, out);
}

core::Status RngService::state(std::string_view name, std::uint64_t& out) const
{
  const Stream* stream = find(name);
  if (stream == nullptr)
    return core::Status::error(core::ErrorCategory::validation, "rng.unknown_stream",
                               "Unknown RNG stream: " + std::string(name));
  out = stream->random.state();
  return core::Status::ok();
}

core::Status RngService::restore_state(std::string_view name, std::uint64_t state_value)
{
  Stream* stream = find(name);
  if (stream == nullptr)
    return core::Status::error(core::ErrorCategory::validation, "rng.unknown_stream",
                               "Unknown RNG stream: " + std::string(name));
  stream->random.restore_state(state_value);
  return core::Status::ok();
}

std::vector<RngStreamSnapshot> RngService::capture() const
{
  std::vector<RngStreamSnapshot> snapshot;
  snapshot.reserve(streams_.size());
  for (const Stream& stream : streams_)
    snapshot.push_back(RngStreamSnapshot{stream.name, stream.seed, stream.random.state()});

  std::sort(snapshot.begin(), snapshot.end(),
            [](const RngStreamSnapshot& lhs, const RngStreamSnapshot& rhs)
            { return lhs.name < rhs.name; });
  return snapshot;
}

core::Status RngService::validate_snapshot(const std::vector<RngStreamSnapshot>& snapshot) const
{
  const std::vector<RngStreamSnapshot> current = capture();
  if (snapshot.size() != current.size())
    return core::Status::error(core::ErrorCategory::validation, "rng.snapshot_mismatch",
                               "RNG snapshot stream count does not match this simulation");
  for (std::size_t index = 0; index < snapshot.size(); ++index)
  {
    if (index > 0 && !(snapshot[index - 1].name < snapshot[index].name))
      return core::Status::error(core::ErrorCategory::validation, "rng.snapshot_mismatch",
                                 "RNG snapshot streams are not in canonical order");
    if (snapshot[index].name != current[index].name ||
        snapshot[index].seed != current[index].seed)
      return core::Status::error(core::ErrorCategory::validation, "rng.snapshot_mismatch",
                                 "RNG snapshot streams or seeds do not match this simulation");
  }
  return core::Status::ok();
}

core::Status RngService::restore(const std::vector<RngStreamSnapshot>& snapshot)
{
  const core::Status validation = validate_snapshot(snapshot);
  if (!validation)
    return validation;

  for (const RngStreamSnapshot& entry : snapshot)
  {
    Stream* stream = find(entry.name);
    if (stream == nullptr)
      return core::Status::error(core::ErrorCategory::internal_defect, "rng.snapshot_mismatch",
                                 "Validated RNG snapshot stream disappeared");
    stream->random.restore_state(entry.state);
  }
  return core::Status::ok();
}

std::size_t RngService::stream_count() const noexcept
{
  return streams_.size();
}

const RngService::Stream* RngService::find(std::string_view name) const noexcept
{
  for (const Stream& stream : streams_)
  {
    if (stream.name == name)
      return &stream;
  }
  return nullptr;
}

RngService::Stream* RngService::find(std::string_view name) noexcept
{
  for (Stream& stream : streams_)
  {
    if (stream.name == name)
      return &stream;
  }
  return nullptr;
}

}  // namespace ct::sim
