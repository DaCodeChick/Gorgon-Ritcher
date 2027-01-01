#pragma once

#include <ct/content/resolved_content.hpp>
#include <ct/core/status.hpp>
#include <ct/sim/entity_store.hpp>
#include <ct/sim/logical_time.hpp>
#include <ct/sim/rng.hpp>
#include <ct/sim/simulation_state.hpp>
#include <ct/sim/trace.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/// @brief Deterministic simulation services for Gorgon Ritcher.
namespace ct::sim
{

class Simulation;

namespace detail
{
class SimulationAccess;
}

/// @brief Short-lived view passed to a registered simulation system during one phase.
///
/// The context references the owning `Simulation` and is valid only for the duration of
/// the system call; callers must not retain it, its entity/state references in a way that
/// outlives the call for mutation, or use it reentrantly. Systems execute in
/// `prepare`, `simulate`, `finalize` order and registration order. Not thread-safe.
class SimulationContext final
{
public:
  /// @brief Returns the logical tick currently being executed.
  /// @return Tick index being processed; the simulation clock itself has not advanced
  /// yet, so `Simulation::current_tick()` still reports the completed tick count.
  [[nodiscard]] Tick tick_index() const noexcept;
  /// @brief Returns the phase currently executing.
  [[nodiscard]] SimulationPhase phase() const noexcept;
  /// @brief Provides mutable access to the simulation entity store.
  /// @return Reference valid only during the system call.
  [[nodiscard]] EntityStore& entities() noexcept;
  /// @brief Provides read-only access to the simulation entity store.
  [[nodiscard]] const EntityStore& entities() const noexcept;
  /// @brief Provides mutable access to the synthetic state fixture.
  /// @return Reference valid only during the system call.
  [[nodiscard]] SyntheticState& state() noexcept;
  /// @brief Provides read-only access to the synthetic state fixture.
  [[nodiscard]] const SyntheticState& state() const noexcept;

  /// @brief Draws an unbounded 64-bit value from a named RNG stream.
  /// @param stream Registered stream name.
  /// @param out Receives the value; unchanged on error.
  /// @return RNG status; records a diagnostic trace event only when tracing is enabled.
  [[nodiscard]] core::Status draw_u64(std::string_view stream, std::uint64_t& out);
  /// @brief Draws a bounded value in `[0, bound)` from a named RNG stream.
  /// @param stream Registered stream name.
  /// @param bound Exclusive upper bound; must be at least one.
  /// @param out Receives the value; unchanged on error.
  /// @return RNG status; records a diagnostic trace event only when tracing is enabled.
  [[nodiscard]] core::Status draw_bounded(std::string_view stream, std::uint64_t bound, std::uint64_t& out);
  /// @brief Stages a handover for consumption later in the same tick.
  /// @param handover Must have `from_tick == tick_index()` and nonzero `sequence`.
  /// @return Status::ok(); refused/`state.handover_phase` outside `prepare`;
  /// validation/`state.handover_tick_mismatch` for a wrong tick;
  /// validation/`state.handover_invalid` for zero sequence;
  /// refused/`state.handover_pending` when another handover is pending.
  [[nodiscard]] core::Status stage_handover(SyntheticHandover handover);
  /// @brief Consumes the pending handover in the `simulate` phase.
  /// @param out Receives the handover and clears the pending state on success.
  /// @return Status::ok(); refused/`state.handover_phase` outside `simulate`;
  /// validation/`state.no_handover` when nothing is pending.
  [[nodiscard]] core::Status consume_handover(SyntheticHandover& out);
  /// @brief Records a diagnostic observation without semantic effect.
  /// @param label Observation label; copied only when tracing retains the event.
  /// @param value Signed observation value.
  /// @note Disabled tracing performs no label copy, formatting or allocation.
  void observe(std::string_view label, std::int64_t value);
  /// @brief Reports whether diagnostic trace retention is enabled.
  /// @return True when trace events are recorded; no label should be built otherwise.
  [[nodiscard]] bool tracing_enabled() const noexcept;
  /// @brief Records a typed diagnostic trace event without semantic effect.
  /// @param kind Event classification.
  /// @param label Event-specific label; copied only when tracing retains the event.
  /// @param value Signed event value.
  /// @note Can be called only while the owning system is executing.
  void record(TraceEventKind kind, std::string_view label, std::int64_t value = 0);

private:
  SimulationContext(Simulation& simulation, Tick tick_index, SimulationPhase phase) noexcept;

  Simulation& simulation_;
  Tick tick_index_{0};
  SimulationPhase phase_{SimulationPhase::prepare};

  friend class Simulation;
};

/// @brief Explicit semantic and diagnostic snapshot of a simulation.
///
/// Captures content revision, completed ticks, pause state, entity records, RNG streams,
/// synthetic state and the next trace sequence. Trace contents themselves are not
/// captured; restore clears the trace. `next_trace_sequence` is diagnostic bookkeeping
/// excluded from semantic state fingerprints and can differ when trace configuration
/// differs. Equality compares every field, including trace sequence.
struct SimulationSnapshot final
{
  /// Semantic revision of the resolved content bound at initialize.
  std::string content_revision;
  /// Number of completed logical ticks.
  Tick completed_ticks{0};
  /// Whether the simulation was paused when the snapshot was taken.
  bool paused{false};
  /// Canonical entity payload records in live order.
  EntityStoreSnapshot entities{};
  /// Canonical name-sorted RNG stream seeds and states.
  std::vector<RngStreamSnapshot> rng_streams{};
  /// Synthetic state counter and update count.
  SyntheticStateSnapshot state{};
  /// Diagnostic trace sequence retained so explicit restore can reproduce following
  /// trace records. Excluded from semantic state fingerprints and the only snapshot field
  /// that can differ when trace configuration differs.
  std::uint64_t next_trace_sequence{0};

  friend bool operator==(const SimulationSnapshot&, const SimulationSnapshot&) = default;
};

/// @brief Deterministic logical simulation owner for Gorgon Ritcher.
///
/// Executes registered systems in explicit `prepare`, `simulate` and `finalize` order,
/// with systems within each phase running in registration order. Ordinary successful
/// ticks perform no implicit full-state snapshot or rollback copy. The class is
/// non-copyable, non-movable, single-threaded and refuses reentrant mutation calls
/// during tick execution. Explicit snapshots provide recovery when callers need it.
class Simulation final
{
public:
  /// @brief Registered system callback receiving the current tick/phase context.
  using SystemFn = std::function<core::Status(SimulationContext&)>;

  Simulation();
  /// @brief Stops the simulation through `shutdown()` if it is not already stopped.
  ~Simulation();

  Simulation(const Simulation&) = delete;
  Simulation& operator=(const Simulation&) = delete;
  Simulation(Simulation&&) = delete;
  Simulation& operator=(Simulation&&) = delete;

  /// @brief Registers a named system in a phase before initialization.
  /// @param phase Phase in which to execute the system.
  /// @param name Unique non-empty system name across all phases.
  /// @param system Callable; must not be empty.
  /// @return Status::ok(); refused/`simulation.reentrant` during a tick;
  /// refused/`simulation.registration_closed` after initialization;
  /// validation/`simulation.invalid_system` for empty name/callable;
  /// validation/`simulation.duplicate_system` for a duplicate name.
  [[nodiscard]] core::Status register_system(SimulationPhase phase, std::string name, SystemFn system);
  /// @brief Returns the total number of registered systems across all phases.
  [[nodiscard]] std::size_t registered_system_count() const noexcept;
  /// @brief Registers a named RNG stream before initialization.
  /// @param name Non-empty unique stream name.
  /// @param seed Initial SplitMix64 state for the stream.
  /// @return Status::refused/`simulation.reentrant` during a tick;
  /// refused/`simulation.registration_closed` after initialization; otherwise the RNG
  /// registration status (`rng.invalid_name`, `rng.duplicate_stream`).
  [[nodiscard]] core::Status add_rng_stream(std::string name, std::uint64_t seed);
  /// @brief Binds immutable resolved content and starts the running lifecycle.
  /// @param content Shared immutable resolved content. Null is rejected; the simulation
  /// retains shared ownership, so releasing other owners cannot invalidate the pointer
  /// returned by `resolved_content()`. `ResolvedContent` guarantees a non-empty revision.
  /// @param initial_counter Initial value for the synthetic simulation state fixture;
  /// this is simulation test state, not content or persistence data.
  /// @return Status::ok(); refused/`simulation.reentrant` during a tick;
  /// refused/`simulation.stopped` after shutdown; refused/`simulation.already_initialized`
  /// when already initialized; validation/`content.missing` for null content (state
  /// unchanged, allowing retry); validation/`content.empty_revision` only if the resolved
  /// content invariant is violated.
  /// @post On success state is reset from `initial_counter`, the clock is zero, trace and
  /// handover state are cleared and the lifecycle is running.
  [[nodiscard]] core::Status initialize(std::shared_ptr<const content::ResolvedContent> content,
                                        std::int64_t initial_counter = 0);
  /// @brief Executes one logical tick without an implicit full-state snapshot or rollback.
  ///
  /// Precondition validation errors do not mutate state. A returned system/validation
  /// error stops the tick without advancing the clock while retaining semantic and trace
  /// mutations already applied; pending handover state is cleared by an RAII guard. Thrown
  /// exceptions propagate with the same partial-mutation guarantees and RAII cleanup. The
  /// simulation remains running and retryable after such failures; callers requiring
  /// recovery must take an explicit snapshot beforehand. Allocation failure during an
  /// ordinary tick follows fail-stop semantics (discard the affected simulation) rather
  /// than speculative recovery. An unconsumed staged handover returns
  /// validation/`state.handover_unconsumed`.
  /// @return Status::ok() and advances the logical clock, or a failure status.
  [[nodiscard]] core::Status advance_tick();
  /// @brief Pauses the running simulation.
  /// @return Status::ok(); refused/`simulation.reentrant` during a tick, or refused errors
  /// `simulation.not_initialized`, `simulation.stopped`, `simulation.already_paused`.
  [[nodiscard]] core::Status pause();
  /// @brief Resumes a paused simulation.
  /// @return Status::ok(); refused/`simulation.reentrant` during a tick, or refused errors
  /// `simulation.not_initialized`, `simulation.stopped`, `simulation.not_paused`.
  [[nodiscard]] core::Status resume();
  /// @brief Records a typed diagnostic trace event outside system execution.
  /// @param kind Event classification; intended for host lifecycle diagnostics.
  /// @param label Event-specific label; copied only when tracing retains the event.
  /// @param value Signed event value.
  /// @note Has no semantic effect and records no phase. Allowed at any lifecycle
  /// state; no label is built by callers when tracing is disabled.
  void record_trace_event(TraceEventKind kind, std::string_view label, std::int64_t value = 0);
  /// @brief Creates a live entity owned by this simulation.
  /// @param out Receives the handle only on success; unchanged on error.
  /// @return Status::ok(); refused/`simulation.reentrant` during a tick;
  /// refused/`simulation.not_initialized` or `simulation.stopped`; otherwise the
  /// entity store status.
  [[nodiscard]] core::Status create_entity(EntityId& out);
  /// @brief Destroys a live entity owned by this simulation.
  /// @param id Handle to destroy; must be live and owned by this simulation.
  /// @return Status::ok(); refused/`simulation.reentrant` during a tick or lifecycle
  /// refusals; otherwise the entity store handle validation status.
  [[nodiscard]] core::Status destroy_entity(EntityId id);
  /// @brief Sets the synthetic payload component of a live entity.
  /// @param id Live handle owned by this simulation.
  /// @param payload Payload value to store.
  /// @return Status::ok(); refused/`simulation.reentrant` during a tick or lifecycle
  /// refusals; otherwise the entity store status.
  [[nodiscard]] core::Status set_entity_payload(EntityId id, EntityPayload payload);
  /// @brief Stops the simulation and clears pending handover state.
  /// @return Status::ok(); refused/`simulation.reentrant` during a tick, or refused errors
  /// `simulation.not_initialized`, `simulation.stopped` if already stopped.
  [[nodiscard]] core::Status shutdown();

  /// @brief Reconfigures diagnostic tracing and clears retained events and dropped count.
  /// @param options New tracing options; trace sequence is not reset.
  /// @return Status::ok(); refused/`simulation.reentrant` during a tick.
  /// @note Does not change semantic state or RNG state.
  [[nodiscard]] core::Status configure_trace(TraceOptions options);
  /// @brief Clears retained trace events and the dropped count.
  /// @return Status::ok(); refused/`simulation.reentrant` during a tick.
  /// @note Preserves trace sequence numbers and trace options; no semantic effect.
  [[nodiscard]] core::Status clear_trace();
  /// @brief Returns the active trace configuration.
  [[nodiscard]] const TraceOptions& trace_options() const noexcept;
  /// @brief Returns the number of trace events dropped by the retention bound.
  [[nodiscard]] std::size_t trace_dropped() const noexcept;

  /// @brief Reports whether the simulation is running or paused (initialized).
  [[nodiscard]] bool is_initialized() const noexcept;
  /// @brief Reports whether the simulation is paused.
  [[nodiscard]] bool is_paused() const noexcept;
  /// @brief Reports whether the simulation has been stopped.
  [[nodiscard]] bool is_stopped() const noexcept;
  /// @brief Reports whether the simulation is initialized and running.
  [[nodiscard]] bool is_running() const noexcept;
  /// @brief Returns the number of completed logical ticks.
  /// @return Completed tick count; during a tick this still reports the prior count,
  /// while `SimulationContext::tick_index()` reports the tick being executed.
  [[nodiscard]] Tick current_tick() const noexcept;
  /// @return Bound immutable resolved content, or null before successful initialization.
  /// The pointer remains valid while the simulation owns its shared reference.
  [[nodiscard]] const content::ResolvedContent* resolved_content() const noexcept;
  /// @return Read-only simulation entity store; references remain owned by the simulation.
  [[nodiscard]] const EntityStore& entities() const noexcept;
  /// @return Read-only RNG service; valid for the simulation lifetime.
  [[nodiscard]] const RngService& rng() const noexcept;
  /// @return Read-only synthetic state; valid for the simulation lifetime.
  [[nodiscard]] const SyntheticState& state() const noexcept;
  /// @return Retained diagnostic trace events in sequence order.
  [[nodiscard]] const std::vector<TraceEvent>& trace() const noexcept;
  /// @brief Formats the retained trace as canonical text.
  /// @return Deterministic text; allocates proportional to retained trace size.
  [[nodiscard]] std::string trace_text() const;
  /// @brief Returns the FNV-1a 64 fingerprint of the retained trace text.
  /// @return Trace fingerprint distinct from `state_fingerprint()`.
  [[nodiscard]] std::uint64_t trace_fingerprint() const;
  /// @brief Computes the canonical semantic state fingerprint (`ct-state-v2`).
  ///
  /// Covers content revision, completed tick, lifecycle mode, canonical name-sorted RNG
  /// seed/state records, canonical entity snapshot version/count with ordered payload
  /// records, and synthetic state. Excludes trace data, trace configuration, runtime
  /// owner tokens, restoration epochs and EnTT runtime bits.
  /// @return FNV-1a 64 hash of canonical semantic text.
  [[nodiscard]] std::uint64_t state_fingerprint() const;

  /// @brief Captures an explicit semantic and diagnostic snapshot.
  /// @param out Receives the snapshot only on success; unchanged on error.
  /// @return Status::ok(); refused/`simulation.reentrant` during a tick, plus refused
  /// errors `simulation.not_initialized` or `simulation.stopped`.
  /// @note Allocates memory proportional to entities, streams and state.
  [[nodiscard]] core::Status snapshot(SimulationSnapshot& out) const;
  /// @brief Validates and restores a complete explicit snapshot.
  ///
  /// Validates content revision, RNG snapshot and entity snapshot completely before
  /// mutation. A successful entity restore advances the entity-store restoration epoch,
  /// invalidating all handles issued before the restore (including handles issued after
  /// the snapshot was taken). Allocation failure while rebuilding propagates as fail-stop
  /// partial state rather than a silent rollback. Invalid snapshots leave semantic state,
  /// trace and handles unchanged.
  /// @param snapshot Snapshot to restore; content revision must match the bound content.
  /// @return Status::ok(); refused/`simulation.reentrant` during a tick, plus refused
  /// errors `simulation.not_initialized` or `simulation.stopped`;
  /// validation/`snapshot.content_mismatch`; RNG/entity snapshot validation errors.
  /// @post On success trace is cleared, dropped count reset, pending handover cleared,
  /// clock/state/lifecycle and trace sequence restored.
  [[nodiscard]] core::Status restore(const SimulationSnapshot& snapshot);

private:
  enum class Lifecycle : std::uint8_t
  {
    created,
    running,
    paused,
    stopped,
  };

  struct SystemEntry final
  {
    SimulationPhase phase{SimulationPhase::prepare};
    std::string name;
    SystemFn system;
  };

  /// @brief RAII guard clearing active tick execution and pending handover on every exit,
  /// including returned failures and thrown exceptions.
  struct TickExecutionGuard final
  {
    Simulation& simulation;

    explicit TickExecutionGuard(Simulation& owner) noexcept : simulation(owner) {}
    ~TickExecutionGuard()
    {
      simulation.executing_tick_ = false;
      simulation.pending_handover_.reset();
    }
    TickExecutionGuard(const TickExecutionGuard&) = delete;
    TickExecutionGuard& operator=(const TickExecutionGuard&) = delete;
  };

  [[nodiscard]] bool trace_append_allowed() noexcept;
  void push_trace_event(TraceEventKind kind, std::optional<SimulationPhase> phase, std::string label,
                        std::int64_t value);
  void append_trace_event(TraceEventKind kind, std::optional<SimulationPhase> phase, std::string_view label,
                          std::int64_t value);
  void append_trace_rng_draw(SimulationPhase phase, std::string_view stream, std::optional<std::uint64_t> bound);
  void append_trace_handover(TraceEventKind kind, SimulationPhase phase, const SyntheticHandover& handover);

  std::array<std::vector<SystemEntry>, kSimulationPhaseCount> systems_{};
  std::size_t system_count_{0};
  Lifecycle lifecycle_{Lifecycle::created};
  LogicalClock clock_{};
  RngService rng_{};
  EntityStore entities_{};
  SyntheticState state_{};
  std::shared_ptr<const content::ResolvedContent> content_{};
  TraceOptions trace_options_{};
  std::vector<TraceEvent> trace_{};
  std::size_t trace_dropped_{0};
  std::uint64_t next_trace_sequence_{0};
  std::optional<SyntheticHandover> pending_handover_{};
  bool executing_tick_{false};

  friend class SimulationContext;
  friend class detail::SimulationAccess;
};

} // namespace ct::sim
