#include <ct/sim/trace.hpp>

namespace ct::sim
{

namespace
{

constexpr std::uint64_t kFnvOffsetBasis = 0xCBF29CE484222325ULL;
constexpr std::uint64_t kFnvPrime = 0x100000001B3ULL;

void append_escaped(std::string& out, std::string_view text)
{
  constexpr char digits[] = "0123456789ABCDEF";
  for (const char character : text)
  {
    const unsigned char value = static_cast<unsigned char>(character);
    switch (character)
    {
      case '\\':
        out += "\\\\";
        break;
      case '\n':
        out += "\\n";
        break;
      case '\r':
        out += "\\r";
        break;
      case '\t':
        out += "\\t";
        break;
      default:
        if (value < 0x20u || value == 0x7Fu)
        {
          out += "\\x";
          out += digits[static_cast<std::size_t>((value >> 4) & 0x0Fu)];
          out += digits[static_cast<std::size_t>(value & 0x0Fu)];
        }
        else
        {
          out += character;
        }
        break;
    }
  }
}

} // namespace

const char* to_string(TraceEventKind kind) noexcept
{
  switch (kind)
  {
    case TraceEventKind::tick_started:
      return "tick_started";
    case TraceEventKind::phase_started:
      return "phase_started";
    case TraceEventKind::system_executed:
      return "system_executed";
    case TraceEventKind::observation:
      return "observation";
    case TraceEventKind::rng_draw:
      return "rng_draw";
    case TraceEventKind::handover_staged:
      return "handover_staged";
    case TraceEventKind::handover_consumed:
      return "handover_consumed";
    case TraceEventKind::tick_completed:
      return "tick_completed";
    case TraceEventKind::context_created:
      return "context_created";
    case TraceEventKind::invocation_queued:
      return "invocation_queued";
    case TraceEventKind::context_resumed:
      return "context_resumed";
    case TraceEventKind::context_waiting:
      return "context_waiting";
    case TraceEventKind::host_operation:
      return "host_operation";
    case TraceEventKind::capability_denied:
      return "capability_denied";
    case TraceEventKind::budget_exhausted:
      return "budget_exhausted";
    case TraceEventKind::event_completed:
      return "event_completed";
    case TraceEventKind::event_cancelled:
      return "event_cancelled";
    case TraceEventKind::event_failed:
      return "event_failed";
    case TraceEventKind::context_invalidated:
      return "context_invalidated";
  }
  return "unknown";
}

std::string trace_event_text(const TraceEvent& event)
{
  std::string line;
  line += "seq=";
  line += std::to_string(event.sequence);
  line += " tick=";
  line += std::to_string(event.tick);
  line += " phase=";
  line += event.phase.has_value() ? to_string(*event.phase) : "tick";
  line += " kind=";
  line += to_string(event.kind);
  line += " label=";
  append_escaped(line, event.label);
  line += " value=";
  line += std::to_string(event.value);
  line += '\n';
  return line;
}

std::string trace_text(const std::vector<TraceEvent>& events)
{
  std::string text;
  for (const TraceEvent& event : events)
    text += trace_event_text(event);
  return text;
}

std::uint64_t trace_fingerprint(const std::vector<TraceEvent>& events)
{
  const std::string text = trace_text(events);
  std::uint64_t hash = kFnvOffsetBasis;
  for (const char character : text)
  {
    hash ^= static_cast<std::uint64_t>(static_cast<unsigned char>(character));
    hash *= kFnvPrime;
  }
  return hash;
}

std::string hex_u64(std::uint64_t value)
{
  constexpr char digits[] = "0123456789ABCDEF";
  std::string result(16, '0');
  for (std::size_t index = 0; index < 16; ++index)
  {
    const unsigned shift = static_cast<unsigned>(60u - (static_cast<unsigned>(index) * 4u));
    const std::size_t nibble = static_cast<std::size_t>((value >> shift) & 0x0FULL);
    result[index] = digits[nibble];
  }
  return result;
}

} // namespace ct::sim
