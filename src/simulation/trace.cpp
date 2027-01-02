#include <ct/core/hash.hpp>
#include <ct/core/text.hpp>
#include <ct/sim/trace.hpp>

namespace CT::Sim
{

const char* ToString(TraceEventKind kind) noexcept
{
  switch (kind)
  {
    case TraceEventKind::TickStarted:
      return "tick_started";
    case TraceEventKind::PhaseStarted:
      return "phase_started";
    case TraceEventKind::SystemExecuted:
      return "system_executed";
    case TraceEventKind::Observation:
      return "observation";
    case TraceEventKind::RNGDraw:
      return "rng_draw";
    case TraceEventKind::HandoverStaged:
      return "handover_staged";
    case TraceEventKind::HandoverConsumed:
      return "handover_consumed";
    case TraceEventKind::TickCompleted:
      return "tick_completed";
    case TraceEventKind::ContextCreated:
      return "context_created";
    case TraceEventKind::InvocationQueued:
      return "invocation_queued";
    case TraceEventKind::ContextResumed:
      return "context_resumed";
    case TraceEventKind::ContextWaiting:
      return "context_waiting";
    case TraceEventKind::HostOperation:
      return "host_operation";
    case TraceEventKind::CapabilityDenied:
      return "capability_denied";
    case TraceEventKind::BudgetExhausted:
      return "budget_exhausted";
    case TraceEventKind::EventCompleted:
      return "event_completed";
    case TraceEventKind::EventCancelled:
      return "event_cancelled";
    case TraceEventKind::EventFailed:
      return "event_failed";
    case TraceEventKind::ContextInvalidated:
      return "context_invalidated";
  }
  return "unknown";
}

std::string TraceEventText(const TraceEvent& event)
{
  std::string line;
  line += "seq=";
  line += std::to_string(event.sequence);
  line += " tick=";
  line += std::to_string(event.tick);
  line += " phase=";
  line += event.phase.has_value() ? ToString(*event.phase) : "tick";
  line += " kind=";
  line += ToString(event.kind);
  line += " label=";
  Core::AppendCanonicalText(line, event.label);
  line += " value=";
  line += std::to_string(event.value);
  line += '\n';
  return line;
}

std::string TraceText(const std::vector<TraceEvent>& events)
{
  std::string text;
  for (const TraceEvent& event : events)
    text += TraceEventText(event);
  return text;
}

std::uint64_t TraceFingerprint(const std::vector<TraceEvent>& events)
{
  return Core::FNV1a64(TraceText(events));
}

std::string HexU64(std::uint64_t value)
{
  return Core::HexU64(value, true);
}

} // namespace CT::Sim
