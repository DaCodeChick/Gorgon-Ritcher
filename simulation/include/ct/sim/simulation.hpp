#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <ct/core/status.hpp>
#include <ct/sim/entity_store.hpp>
#include <ct/sim/logical_time.hpp>
#include <ct/sim/resolved_content.hpp>
#include <ct/sim/rng.hpp>
#include <ct/sim/simulation_state.hpp>
#include <ct/sim/trace.hpp>

namespace ct::sim
{

class Simulation;

class SimulationContext final
{
public:
  [[nodiscard]] Tick tick_index() const noexcept;
  [[nodiscard]] SimulationPhase phase() const noexcept;
  [[nodiscard]] EntityStore& entities() noexcept;
  [[nodiscard]] const EntityStore& entities() const noexcept;
  [[nodiscard]] SyntheticState& state() noexcept;
  [[nodiscard]] const SyntheticState& state() const noexcept;

  [[nodiscard]] core::Status draw_u64(std::string_view stream, std::uint64_t& out);
  [[nodiscard]] core::Status draw_bounded(std::string_view stream, std::uint64_t bound,
                                           std::uint64_t& out);
  [[nodiscard]] core::Status stage_handover(SyntheticHandover handover);
  [[nodiscard]] core::Status consume_handover(SyntheticHandover& out);
  void observe(std::string_view label, std::int64_t value);

private:
  SimulationContext(Simulation& simulation, Tick tick_index, SimulationPhase phase) noexcept;

  Simulation& simulation_;
  Tick tick_index_{0};
  SimulationPhase phase_{SimulationPhase::prepare};

  friend class Simulation;
};

struct SimulationSnapshot final
{
  std::string content_revision;
  Tick completed_ticks{0};
  bool paused{false};
  EntityStoreSnapshot entities{};
  std::vector<RngStreamSnapshot> rng_streams{};
  SyntheticStateSnapshot state{};
  // Diagnostic trace sequence retained so explicit snapshot restore can
  // reproduce following trace records. It is excluded from semantic state
  // fingerprints and is the only snapshot field that can differ when trace
  // configuration differs.
  std::uint64_t next_trace_sequence{0};

  friend bool operator==(const SimulationSnapshot&, const SimulationSnapshot&) = default;
};

class Simulation final
{
public:
  using SystemFn = std::function<core::Status(SimulationContext&)>;

  Simulation();
  ~Simulation();

  Simulation(const Simulation&) = delete;
  Simulation& operator=(const Simulation&) = delete;
  Simulation(Simulation&&) = delete;
  Simulation& operator=(Simulation&&) = delete;

  [[nodiscard]] core::Status register_system(SimulationPhase phase, std::string name,
                                             SystemFn system);
  [[nodiscard]] std::size_t registered_system_count() const noexcept;
  [[nodiscard]] core::Status add_rng_stream(std::string name, std::uint64_t seed);
  [[nodiscard]] core::Status initialize(const ResolvedContent& content);
  // Executes one logical tick without an implicit full-state snapshot or
  // rollback. Precondition validation errors do not mutate state. A returned
  // system/validation error stops the tick without advancing the clock while
  // retaining mutations already applied; thrown exceptions propagate with an
  // RAII-cleared execution guard. The simulation remains retryable after such
  // failures; callers requiring recovery use an explicit snapshot beforehand.
  // Allocation failure during an ordinary tick follows fail-stop semantics
  // (discard the affected simulation) rather than speculative recovery.
  [[nodiscard]] core::Status advance_tick();
  [[nodiscard]] core::Status pause();
  [[nodiscard]] core::Status resume();
  [[nodiscard]] core::Status shutdown();

  // Optional diagnostic tracing. Ordinary execution defaults to disabled.
  // configure_trace clears retained events and the dropped count; clear_trace
  // clears retained events and the dropped count without resetting the trace
  // sequence. Neither operation changes semantic state or RNG state.
  [[nodiscard]] core::Status configure_trace(TraceOptions options);
  [[nodiscard]] core::Status clear_trace();
  [[nodiscard]] const TraceOptions& trace_options() const noexcept;
  [[nodiscard]] std::size_t trace_dropped() const noexcept;

  [[nodiscard]] bool is_initialized() const noexcept;
  [[nodiscard]] bool is_paused() const noexcept;
  [[nodiscard]] bool is_stopped() const noexcept;
  [[nodiscard]] bool is_running() const noexcept;
  [[nodiscard]] Tick current_tick() const noexcept;
  [[nodiscard]] const ResolvedContent* resolved_content() const noexcept;
  [[nodiscard]] const EntityStore& entities() const noexcept;
  [[nodiscard]] const RngService& rng() const noexcept;
  [[nodiscard]] const SyntheticState& state() const noexcept;
  [[nodiscard]] const std::vector<TraceEvent>& trace() const noexcept;
  [[nodiscard]] std::string trace_text() const;
  [[nodiscard]] std::uint64_t trace_fingerprint() const;
  [[nodiscard]] std::uint64_t state_fingerprint() const;

  [[nodiscard]] core::Status snapshot(SimulationSnapshot& out) const;
  // Validates the complete snapshot before mutation. A successful entity
  // restore advances the entity-store restoration epoch, invalidating all
  // handles issued before the restore. Allocation failure while rebuilding
  // propagates as fail-stop partial state rather than a silent rollback.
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

  // RAII clears active tick execution and pending handover on every exit,
  // including returned failures and thrown exceptions.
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
  void push_trace_event(TraceEventKind kind, std::optional<SimulationPhase> phase,
                        std::string label, std::int64_t value);
  void append_trace_event(TraceEventKind kind, std::optional<SimulationPhase> phase,
                          std::string_view label, std::int64_t value);
  void append_trace_rng_draw(SimulationPhase phase, std::string_view stream,
                             std::optional<std::uint64_t> bound);
  void append_trace_handover(TraceEventKind kind, SimulationPhase phase,
                             const SyntheticHandover& handover);

  std::array<std::vector<SystemEntry>, kSimulationPhaseCount> systems_{};
  std::size_t system_count_{0};
  Lifecycle lifecycle_{Lifecycle::created};
  LogicalClock clock_{};
  RngService rng_{};
  EntityStore entities_{};
  SyntheticState state_{};
  std::optional<ResolvedContent> content_{};
  TraceOptions trace_options_{};
  std::vector<TraceEvent> trace_{};
  std::size_t trace_dropped_{0};
  std::uint64_t next_trace_sequence_{0};
  std::optional<SyntheticHandover> pending_handover_{};
  bool executing_tick_{false};

  friend class SimulationContext;
};

}  // namespace ct::sim
