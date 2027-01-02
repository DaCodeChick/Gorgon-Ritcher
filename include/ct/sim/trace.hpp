#pragma once

#include <ct/sim/logical_time.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

/// @brief Deterministic simulation services for Gorgon Ritcher.
namespace CT::Sim
{

/// @brief Kind of record in the diagnostic simulation trace.
enum class TraceEventKind : std::uint8_t
{
  TickStarted,        ///< A logical tick began.
  PhaseStarted,       ///< A simulation phase began.
  SystemExecuted,     ///< A registered system returned success.
  Observation,        ///< A system recorded an explicit label/value observation.
  RNGDraw,            ///< A named RNG stream draw completed.
  HandoverStaged,     ///< A synthetic handover was staged in `prepare`.
  HandoverConsumed,   ///< A synthetic handover was consumed in `simulate`.
  TickCompleted,      ///< A logical tick completed successfully.
  ContextCreated,     ///< A host-owned execution context was created.
  InvocationQueued,   ///< A host-managed event invocation was queued.
  ContextResumed,     ///< A host accepted and resumed an execution context.
  ContextWaiting,     ///< An execution context suspended on a host-owned wait.
  HostOperation,      ///< A capability-scoped host operation succeeded.
  CapabilityDenied,   ///< A host operation was refused for missing authority.
  BudgetExhausted,    ///< A configured execution, host or nesting budget was exhausted.
  EventCompleted,     ///< An event execution context completed successfully.
  EventCancelled,     ///< An event execution context was cancelled by the host.
  EventFailed,        ///< An event execution context failed and was isolated.
  ContextInvalidated, ///< An event execution context was invalidated by host lifetime changes.
};

/// @brief Returns the stable lowercase name of a trace event kind.
/// @param kind Event kind to name.
/// @return Static string such as `"tick_started"`; never null.
[[nodiscard]] const char* ToString(TraceEventKind kind) noexcept;

/// @brief Diagnostic trace configuration.
///
/// Tracing is disabled by default for ordinary gameplay. When enabled, a nonzero
/// `maxEvents` bounds retained events with drop-new behavior; zero means unlimited.
/// Trace configuration, retention and clearing never affect semantic state, RNG
/// progression or semantic state fingerprints.
struct TraceOptions final
{
  /// Enables trace event recording and trace label construction.
  bool enabled{false};
  /// Maximum retained events; `0` means unlimited. Drop-new when the bound is full.
  std::size_t maxEvents{1024};

  friend bool operator==(const TraceOptions&, const TraceOptions&) = default;
};

/// @brief One retained canonical diagnostic trace record.
struct TraceEvent final
{
  /// Monotonic sequence number of retained events; increments only for retained events.
  std::uint64_t sequence{0};
  /// Logical tick that was executing when the event was recorded.
  Tick tick{0};
  /// Executing phase, or empty for tick-level events.
  std::optional<SimulationPhase> phase{};
  /// Event classification.
  TraceEventKind kind{TraceEventKind::Observation};
  /// Event-specific canonical label (for example a stream name or observation label).
  std::string label;
  /// Event-specific signed value.
  std::int64_t value{0};

  friend bool operator==(const TraceEvent&, const TraceEvent&) = default;
};

/// @brief Formats one trace event as a canonical single-line text record ending in `\n`.
/// @param event Event to format.
/// @return Deterministic escaped text representation independent of platform locale.
[[nodiscard]] std::string TraceEventText(const TraceEvent& event);

/// @brief Concatenates canonical text for a sequence of retained events.
/// @param events Retained events in sequence order.
/// @return Deterministic concatenation of `TraceEventText()` records.
[[nodiscard]] std::string TraceText(const std::vector<TraceEvent>& events);

/// @brief Computes an FNV-1a 64-bit fingerprint over canonical trace text.
/// @param events Retained events in sequence order.
/// @return Trace fingerprint; an empty trace yields the FNV offset basis
/// `0xCBF29CE484222325`. This is distinct from the semantic state fingerprint.
[[nodiscard]] std::uint64_t TraceFingerprint(const std::vector<TraceEvent>& events);

/// @brief Formats a 64-bit value as exactly 16 uppercase hexadecimal digits.
/// @param value Value to format.
/// @return 16-character string using digits `0-9` and `A-F`.
[[nodiscard]] std::string HexU64(std::uint64_t value);

} // namespace CT::Sim
