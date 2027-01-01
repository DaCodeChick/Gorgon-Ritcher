#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <gorgon/core/status.hpp>
#include <gorgon/sim/entity_store.hpp>
#include <gorgon/sim/logical_time.hpp>
#include <gorgon/sim/resolved_content.hpp>
#include <gorgon/sim/rng.hpp>
#include <gorgon/sim/simulation_state.hpp>
#include <gorgon/sim/trace.hpp>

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
  void observe(std::string label, std::int64_t value);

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
  [[nodiscard]] core::Status advance_tick();
  [[nodiscard]] core::Status pause();
  [[nodiscard]] core::Status resume();
  [[nodiscard]] core::Status shutdown();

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

  void append_trace(TraceEventKind kind, std::optional<SimulationPhase> phase,
                    std::string label, std::int64_t value);

  std::array<std::vector<SystemEntry>, kSimulationPhaseCount> systems_{};
  std::size_t system_count_{0};
  Lifecycle lifecycle_{Lifecycle::created};
  LogicalClock clock_{};
  RngService rng_{};
  EntityStore entities_{};
  SyntheticState state_{};
  std::optional<ResolvedContent> content_{};
  std::vector<TraceEvent> trace_{};
  std::uint64_t next_trace_sequence_{0};
  std::optional<SyntheticHandover> pending_handover_{};
  bool executing_tick_{false};

  friend class SimulationContext;
};

}  // namespace ct::sim
