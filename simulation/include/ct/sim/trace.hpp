#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <ct/sim/logical_time.hpp>

namespace ct::sim
{

enum class TraceEventKind : std::uint8_t
{
  tick_started,
  phase_started,
  system_executed,
  observation,
  rng_draw,
  handover_staged,
  handover_consumed,
  tick_completed,
};

[[nodiscard]] const char* to_string(TraceEventKind kind) noexcept;

// Diagnostic trace configuration. Tracing is disabled by default for ordinary
// gameplay. A nonzero max_events bounds retained events with drop-new
// behavior; zero means unlimited. Trace configuration/retention never affects
// semantic state, RNG progression or semantic state fingerprints.
struct TraceOptions final
{
  bool enabled{false};
  std::size_t max_events{1024};

  friend bool operator==(const TraceOptions&, const TraceOptions&) = default;
};

struct TraceEvent final
{
  std::uint64_t sequence{0};
  Tick tick{0};
  std::optional<SimulationPhase> phase{};
  TraceEventKind kind{TraceEventKind::observation};
  std::string label;
  std::int64_t value{0};

  friend bool operator==(const TraceEvent&, const TraceEvent&) = default;
};

[[nodiscard]] std::string trace_event_text(const TraceEvent& event);
[[nodiscard]] std::string trace_text(const std::vector<TraceEvent>& events);
[[nodiscard]] std::uint64_t trace_fingerprint(const std::vector<TraceEvent>& events);
[[nodiscard]] std::string hex_u64(std::uint64_t value);

}  // namespace ct::sim
