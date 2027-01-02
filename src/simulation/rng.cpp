#include <ct/sim/rng.hpp>

#include <algorithm>
#include <utility>

namespace CT::Sim
{

Core::Status RandomStream::NextBounded(std::uint64_t bound, std::uint64_t& out)
{
  if (bound == 0)
    return Core::Status::Error(Core::ErrorCategory::Validation, "rng.invalid_bound", "RNG bound must be at least one");
  if (bound == 1)
  {
    out = 0;
    return Core::Status::Ok();
  }

  const std::uint64_t threshold = (0ULL - bound) % bound;
  while (true)
  {
    const std::uint64_t candidate = NextU64();
    if (candidate >= threshold)
    {
      out = candidate % bound;
      return Core::Status::Ok();
    }
  }
}

Core::Status RNGService::AddStream(std::string name, std::uint64_t seed)
{
  if (name.empty())
    return Core::Status::Error(Core::ErrorCategory::Validation, "rng.invalid_name",
                               "RNG stream name must not be empty");
  if (Find(name) != nullptr)
    return Core::Status::Error(Core::ErrorCategory::Validation, "rng.duplicate_stream",
                               "RNG stream already exists: " + name);

  Stream stream;
  stream.name = std::move(name);
  stream.seed = seed;
  stream.random = RandomStream(seed);
  streams_.push_back(std::move(stream));
  return Core::Status::Ok();
}

Core::Status RNGService::NextU64(std::string_view name, std::uint64_t& out)
{
  Stream* stream = Find(name);
  if (stream == nullptr)
    return Core::Status::Error(Core::ErrorCategory::Validation, "rng.unknown_stream",
                               "Unknown RNG stream: " + std::string(name));
  out = stream->random.NextU64();
  return Core::Status::Ok();
}

Core::Status RNGService::NextBounded(std::string_view name, std::uint64_t bound, std::uint64_t& out)
{
  Stream* stream = Find(name);
  if (stream == nullptr)
    return Core::Status::Error(Core::ErrorCategory::Validation, "rng.unknown_stream",
                               "Unknown RNG stream: " + std::string(name));
  return stream->random.NextBounded(bound, out);
}

Core::Status RNGService::State(std::string_view name, std::uint64_t& out) const
{
  const Stream* stream = Find(name);
  if (stream == nullptr)
    return Core::Status::Error(Core::ErrorCategory::Validation, "rng.unknown_stream",
                               "Unknown RNG stream: " + std::string(name));
  out = stream->random.State();
  return Core::Status::Ok();
}

Core::Status RNGService::RestoreState(std::string_view name, std::uint64_t stateValue)
{
  Stream* stream = Find(name);
  if (stream == nullptr)
    return Core::Status::Error(Core::ErrorCategory::Validation, "rng.unknown_stream",
                               "Unknown RNG stream: " + std::string(name));
  stream->random.RestoreState(stateValue);
  return Core::Status::Ok();
}

std::vector<RNGStreamSnapshot> RNGService::Capture() const
{
  std::vector<RNGStreamSnapshot> snapshot;
  snapshot.reserve(streams_.size());
  for (const Stream& stream : streams_)
    snapshot.push_back(RNGStreamSnapshot{stream.name, stream.seed, stream.random.State()});

  std::sort(snapshot.begin(), snapshot.end(),
            [](const RNGStreamSnapshot& lhs, const RNGStreamSnapshot& rhs) { return lhs.name < rhs.name; });
  return snapshot;
}

Core::Status RNGService::ValidateSnapshot(const std::vector<RNGStreamSnapshot>& snapshot) const
{
  const std::vector<RNGStreamSnapshot> current = Capture();
  if (snapshot.size() != current.size())
    return Core::Status::Error(Core::ErrorCategory::Validation, "rng.snapshot_mismatch",
                               "RNG snapshot stream count does not match this simulation");
  for (std::size_t index = 0; index < snapshot.size(); ++index)
  {
    if (index > 0 && !(snapshot[index - 1].name < snapshot[index].name))
      return Core::Status::Error(Core::ErrorCategory::Validation, "rng.snapshot_mismatch",
                                 "RNG snapshot streams are not in canonical order");
    if (snapshot[index].name != current[index].name || snapshot[index].seed != current[index].seed)
      return Core::Status::Error(Core::ErrorCategory::Validation, "rng.snapshot_mismatch",
                                 "RNG snapshot streams or seeds do not match this simulation");
  }
  return Core::Status::Ok();
}

Core::Status RNGService::Restore(const std::vector<RNGStreamSnapshot>& snapshot)
{
  const Core::Status validation = ValidateSnapshot(snapshot);
  if (!validation)
    return validation;

  for (const RNGStreamSnapshot& entry : snapshot)
  {
    Stream* stream = Find(entry.name);
    if (stream == nullptr)
      return Core::Status::Error(Core::ErrorCategory::InternalDefect, "rng.snapshot_mismatch",
                                 "Validated RNG snapshot stream disappeared");
    stream->random.RestoreState(entry.state);
  }
  return Core::Status::Ok();
}

std::size_t RNGService::StreamCount() const noexcept
{
  return streams_.size();
}

const RNGService::Stream* RNGService::Find(std::string_view name) const noexcept
{
  for (const Stream& stream : streams_)
    if (stream.name == name)
      return &stream;
  return nullptr;
}

RNGService::Stream* RNGService::Find(std::string_view name) noexcept
{
  for (Stream& stream : streams_)
    if (stream.name == name)
      return &stream;
  return nullptr;
}

} // namespace CT::Sim
