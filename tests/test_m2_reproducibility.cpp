#include "test_m2_common.hpp"
#include "test_m3_support.hpp"

#include <ct/content/resolved_content.hpp>
#include <ct/sim/entity_store.hpp>
#include <ct/sim/simulation.hpp>
#include <ct/sim/trace.hpp>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace
{

using ct::core::ErrorCategory;
using ct::core::Status;
using ct::sim::EntityId;
using ct::sim::EntityPayload;
using ct::sim::Simulation;
using ct::sim::SimulationContext;
using ct::sim::SimulationPhase;
using ct::sim::SimulationSnapshot;
using ct::sim::SyntheticHandover;
using ct::sim::TraceEvent;
using ct::sim::TraceEventKind;
using ct::sim::TraceOptions;

Status configure_scenario(Simulation& simulation, std::uint64_t seed)
{
  Status status = simulation.add_rng_stream("field", seed);
  if (!status)
    return status;
  status = simulation.add_rng_stream("battle", seed ^ 0xA5A5A5A5A5A5A5A5ULL);
  if (!status)
    return status;

  status = simulation.register_system(SimulationPhase::prepare, "stage",
                                      [](SimulationContext& context) -> Status
                                      {
                                        const std::uint64_t tick = context.tick_index();
                                        const std::int64_t delta = (tick % 3u == 0u) ? 4 : ((tick % 3u == 1u) ? -1 : 2);
                                        return context.stage_handover(SyntheticHandover{tick, tick + 1u, delta});
                                      });
  if (!status)
    return status;

  status = simulation.register_system(
    SimulationPhase::simulate, "apply",
    [](SimulationContext& context) -> Status
    {
      SyntheticHandover handover;
      Status step = context.consume_handover(handover);
      if (!step)
        return step;
      step = context.state().apply_delta(handover.value);
      if (!step)
        return step;

      std::uint64_t field_draw = 0;
      step = context.draw_bounded("field", 6, field_draw);
      if (!step)
        return step;
      std::uint64_t battle_draw = 0;
      step = context.draw_bounded("battle", 4, battle_draw);
      if (!step)
        return step;
      step =
        context.state().apply_delta(static_cast<std::int64_t>(field_draw) - static_cast<std::int64_t>(battle_draw));
      if (!step)
        return step;

      const std::uint64_t tick = context.tick_index();
      if (tick % 3u == 2u)
      {
        const auto alive = context.entities().alive_entities();
        if (!alive.empty())
        {
          step = context.entities().destroy(alive.back());
          if (!step)
            return step;
        }
      }
      else
      {
        EntityId created;
        step = context.entities().create(created);
        if (!step)
          return step;
        const EntityPayload payload{handover.sequence, static_cast<std::int64_t>(field_draw) * 10 +
                                                         static_cast<std::int64_t>(battle_draw)};
        step = context.entities().set_payload(created, payload);
        if (!step)
          return step;
      }

      context.observe("counter", context.state().counter());
      context.observe("alive", static_cast<std::int64_t>(context.entities().alive_count()));
      context.observe("field_draw", static_cast<std::int64_t>(field_draw));
      context.observe("battle_draw", static_cast<std::int64_t>(battle_draw));
      return Status::ok();
    });
  if (!status)
    return status;

  return simulation.register_system(
    SimulationPhase::finalize, "observe",
    [](SimulationContext& context) -> Status
    {
      context.observe("state_counter", context.state().counter());
      context.observe("state_updates", static_cast<std::int64_t>(context.state().updates()));
      context.observe("entity_count", static_cast<std::int64_t>(context.entities().alive_count()));
      return Status::ok();
    });
}

Status prepare_simulation(Simulation& simulation, std::uint64_t seed,
                          TraceOptions trace_options = TraceOptions{true, 0})
{
  const Status configured = simulation.configure_trace(trace_options);
  if (!configured)
    return configured;
  const Status status = configure_scenario(simulation, seed);
  if (!status)
    return status;
  return simulation.initialize(test_m3_support::make_fixture_content("synthetic_m2_repro_v1"), 10);
}

Status run_ticks(Simulation& simulation, std::uint64_t ticks)
{
  for (std::uint64_t index = 0; index < ticks; ++index)
  {
    const Status status = simulation.advance_tick();
    if (!status)
      return status;
  }
  return Status::ok();
}

bool test_repeatability_and_fingerprints()
{
  Simulation first;
  Simulation second;
  TEST_OK(prepare_simulation(first, 123));
  TEST_OK(prepare_simulation(second, 123));
  TEST_OK(run_ticks(first, 6));
  TEST_OK(run_ticks(second, 6));

  TEST_CHECK(first.current_tick() == 6);
  TEST_CHECK(second.current_tick() == 6);
  TEST_CHECK(first.trace() == second.trace());
  TEST_CHECK(first.trace_text() == second.trace_text());
  TEST_CHECK(first.trace_fingerprint() == second.trace_fingerprint());
  TEST_CHECK(first.state_fingerprint() == second.state_fingerprint());
  TEST_CHECK(first.state().counter() == second.state().counter());
  TEST_CHECK(first.state().updates() == second.state().updates());
  TEST_CHECK(first.entities().capture() == second.entities().capture());

  // Runtime owner tokens differ between stores even when canonical state matches.
  const EntityId first_handle = first.entities().alive_entities().front();
  TEST_CHECK(first.entities().is_alive(first_handle));
  TEST_CHECK(!second.entities().is_alive(first_handle));

  SimulationSnapshot first_snapshot;
  SimulationSnapshot second_snapshot;
  TEST_OK(first.snapshot(first_snapshot));
  TEST_OK(second.snapshot(second_snapshot));
  TEST_CHECK(first_snapshot == second_snapshot);

  bool saw_field_draw = false;
  bool saw_battle_draw = false;
  bool saw_handover = false;
  for (const TraceEvent& event : first.trace())
  {
    if (event.kind == TraceEventKind::rng_draw && event.label == "field:bounded:6")
      saw_field_draw = true;
    if (event.kind == TraceEventKind::rng_draw && event.label == "battle:bounded:4")
      saw_battle_draw = true;
    if (event.kind == TraceEventKind::handover_consumed)
      saw_handover = true;
  }
  TEST_CHECK(saw_field_draw);
  TEST_CHECK(saw_battle_draw);
  TEST_CHECK(saw_handover);

  Simulation different_seed;
  TEST_OK(prepare_simulation(different_seed, 124));
  TEST_OK(run_ticks(different_seed, 6));
  TEST_CHECK(different_seed.state_fingerprint() != first.state_fingerprint());
  TEST_CHECK(different_seed.trace() != first.trace());
  return true;
}

bool test_pause_invariance()
{
  Simulation baseline;
  TEST_OK(prepare_simulation(baseline, 42));
  TEST_OK(run_ticks(baseline, 4));
  SimulationSnapshot baseline_snapshot;
  TEST_OK(baseline.snapshot(baseline_snapshot));
  const std::vector<TraceEvent> baseline_trace = baseline.trace();
  const std::uint64_t baseline_fingerprint = baseline.state_fingerprint();

  Simulation paused;
  TEST_OK(prepare_simulation(paused, 42));
  TEST_OK(run_ticks(paused, 2));
  TEST_OK(paused.pause());
  const std::size_t paused_trace_size = paused.trace().size();
  const std::uint64_t paused_fingerprint = paused.state_fingerprint();
  TEST_ERROR(paused.advance_tick(), ErrorCategory::refused, "simulation.paused");
  TEST_CHECK(paused.current_tick() == 2);
  TEST_CHECK(paused.trace().size() == paused_trace_size);
  TEST_CHECK(paused.state_fingerprint() == paused_fingerprint);
  TEST_OK(paused.resume());
  TEST_OK(run_ticks(paused, 2));

  SimulationSnapshot paused_snapshot;
  TEST_OK(paused.snapshot(paused_snapshot));
  TEST_CHECK(paused_snapshot == baseline_snapshot);
  TEST_CHECK(paused.trace() == baseline_trace);
  TEST_CHECK(paused.state_fingerprint() == baseline_fingerprint);
  return true;
}

bool test_snapshot_replay_and_restore_boundaries()
{
  Simulation simulation;
  TEST_OK(prepare_simulation(simulation, 777));
  TEST_OK(run_ticks(simulation, 3));
  SimulationSnapshot snapshot_at_three;
  TEST_OK(simulation.snapshot(snapshot_at_three));
  const std::uint64_t fingerprint_at_three = simulation.state_fingerprint();
  const std::uint64_t next_sequence = snapshot_at_three.next_trace_sequence;
  TEST_CHECK(simulation.entities().alive_count() > 0u);
  const EntityId handle_at_three = simulation.entities().alive_entities().front();
  TEST_CHECK(simulation.entities().is_alive(handle_at_three));

  TEST_OK(run_ticks(simulation, 2));
  SimulationSnapshot snapshot_at_five;
  TEST_OK(simulation.snapshot(snapshot_at_five));
  std::vector<TraceEvent> continuation;
  for (const TraceEvent& event : simulation.trace())
    if (event.sequence >= next_sequence)
      continuation.push_back(event);
  TEST_CHECK(!continuation.empty());
  TEST_CHECK(simulation.state_fingerprint() != fingerprint_at_three);
  const EntityId future_handle = simulation.entities().alive_entities().back();
  TEST_CHECK(simulation.entities().is_alive(future_handle));

  // Restoring an earlier snapshot invalidates every handle issued before the
  // restore, including handles issued after the snapshot was captured.
  TEST_OK(simulation.restore(snapshot_at_three));
  TEST_CHECK(simulation.current_tick() == 3);
  TEST_CHECK(simulation.trace().empty());
  SimulationSnapshot restored_snapshot;
  TEST_OK(simulation.snapshot(restored_snapshot));
  TEST_CHECK(restored_snapshot == snapshot_at_three);
  TEST_CHECK(simulation.state_fingerprint() == fingerprint_at_three);
  TEST_CHECK(simulation.entities().capture() == snapshot_at_three.entities);
  TEST_CHECK(!simulation.entities().is_alive(handle_at_three));
  TEST_CHECK(!simulation.entities().is_alive(future_handle));
  TEST_CHECK(simulation.entities().alive_count() > 0u);
  const EntityId restored_handle = simulation.entities().alive_entities().front();
  TEST_CHECK(simulation.entities().is_alive(restored_handle));
  TEST_CHECK(restored_handle != handle_at_three);

  TEST_OK(run_ticks(simulation, 2));
  TEST_CHECK(simulation.trace() == continuation);
  SimulationSnapshot replay_snapshot;
  TEST_OK(simulation.snapshot(replay_snapshot));
  TEST_CHECK(replay_snapshot == snapshot_at_five);
  TEST_CHECK(!simulation.entities().is_alive(handle_at_three));
  TEST_CHECK(!simulation.entities().is_alive(future_handle));

  const std::uint64_t fingerprint_before = simulation.state_fingerprint();
  const std::vector<TraceEvent> trace_before = simulation.trace();
  const EntityId current_handle = simulation.entities().alive_entities().front();
  SimulationSnapshot bad = snapshot_at_five;
  bad.content_revision = "different-content";
  TEST_ERROR(simulation.restore(bad), ErrorCategory::validation, "snapshot.content_mismatch");
  TEST_CHECK(simulation.state_fingerprint() == fingerprint_before);
  TEST_CHECK(simulation.trace() == trace_before);
  TEST_CHECK(simulation.entities().is_alive(current_handle));

  bad = snapshot_at_five;
  bad.rng_streams[0].seed ^= 1u;
  TEST_ERROR(simulation.restore(bad), ErrorCategory::validation, "rng.snapshot_mismatch");
  TEST_CHECK(simulation.state_fingerprint() == fingerprint_before);
  TEST_CHECK(simulation.trace() == trace_before);
  TEST_CHECK(simulation.entities().is_alive(current_handle));

  bad = snapshot_at_five;
  bad.entities.version = ct::sim::kEntitySnapshotVersion + 1u;
  TEST_ERROR(simulation.restore(bad), ErrorCategory::validation, "entity.invalid_snapshot");
  TEST_CHECK(simulation.state_fingerprint() == fingerprint_before);
  TEST_CHECK(simulation.trace() == trace_before);
  TEST_CHECK(simulation.entities().is_alive(current_handle));

  TEST_OK(simulation.restore(snapshot_at_five));
  TEST_CHECK(simulation.trace().empty());
  TEST_CHECK(simulation.state_fingerprint() == fingerprint_before);
  TEST_CHECK(!simulation.entities().is_alive(current_handle));

  Simulation base_two;
  TEST_OK(prepare_simulation(base_two, 5));
  TEST_OK(run_ticks(base_two, 2));
  SimulationSnapshot base_two_snapshot;
  TEST_OK(base_two.snapshot(base_two_snapshot));

  Simulation paused;
  TEST_OK(prepare_simulation(paused, 5));
  TEST_OK(run_ticks(paused, 1));
  TEST_OK(paused.pause());
  SimulationSnapshot paused_snapshot;
  TEST_OK(paused.snapshot(paused_snapshot));
  TEST_CHECK(paused_snapshot.paused);
  TEST_ERROR(paused.advance_tick(), ErrorCategory::refused, "simulation.paused");
  TEST_OK(paused.restore(paused_snapshot));
  TEST_CHECK(paused.is_paused());
  TEST_ERROR(paused.advance_tick(), ErrorCategory::refused, "simulation.paused");
  TEST_OK(paused.resume());
  TEST_OK(run_ticks(paused, 1));
  SimulationSnapshot paused_final;
  TEST_OK(paused.snapshot(paused_final));
  TEST_CHECK(paused_final == base_two_snapshot);
  return true;
}

bool test_trace_enabled_disabled_semantic_equivalence()
{
  Simulation enabled;
  Simulation disabled;
  Simulation bounded;
  TEST_OK(prepare_simulation(enabled, 31, TraceOptions{true, 0}));
  TEST_OK(prepare_simulation(disabled, 31, TraceOptions{false, 1024}));
  TEST_OK(prepare_simulation(bounded, 31, TraceOptions{true, 2}));
  TEST_OK(run_ticks(enabled, 6));
  TEST_OK(run_ticks(disabled, 6));
  TEST_OK(run_ticks(bounded, 6));

  TEST_CHECK(!disabled.trace_options().enabled);
  TEST_CHECK(disabled.trace().empty());
  TEST_CHECK(disabled.trace_dropped() == 0u);
  TEST_CHECK(disabled.trace_fingerprint() == 0xCBF29CE484222325ULL);
  TEST_CHECK(!enabled.trace().empty());
  TEST_CHECK(enabled.trace_dropped() == 0u);
  TEST_CHECK(bounded.trace().size() == 2u);
  TEST_CHECK(bounded.trace_dropped() > 0u);
  TEST_CHECK(bounded.trace()[0].sequence == 0u);
  TEST_CHECK(bounded.trace()[1].sequence == 1u);

  // Trace configuration and bounded retention must not alter semantic state,
  // entity records, RNG progression or semantic state fingerprints.
  TEST_CHECK(enabled.state_fingerprint() == disabled.state_fingerprint());
  TEST_CHECK(enabled.state_fingerprint() == bounded.state_fingerprint());
  TEST_CHECK(enabled.entities().capture() == disabled.entities().capture());
  TEST_CHECK(enabled.entities().capture() == bounded.entities().capture());
  TEST_CHECK(enabled.rng().capture() == disabled.rng().capture());
  TEST_CHECK(enabled.rng().capture() == bounded.rng().capture());
  TEST_CHECK(enabled.state().capture() == disabled.state().capture());
  TEST_CHECK(enabled.trace_fingerprint() != disabled.trace_fingerprint());

  SimulationSnapshot enabled_snapshot;
  SimulationSnapshot disabled_snapshot;
  SimulationSnapshot bounded_snapshot;
  TEST_OK(enabled.snapshot(enabled_snapshot));
  TEST_OK(disabled.snapshot(disabled_snapshot));
  TEST_OK(bounded.snapshot(bounded_snapshot));
  TEST_CHECK(enabled_snapshot.content_revision == disabled_snapshot.content_revision);
  TEST_CHECK(enabled_snapshot.completed_ticks == disabled_snapshot.completed_ticks);
  TEST_CHECK(enabled_snapshot.paused == disabled_snapshot.paused);
  TEST_CHECK(enabled_snapshot.entities == disabled_snapshot.entities);
  TEST_CHECK(enabled_snapshot.rng_streams == disabled_snapshot.rng_streams);
  TEST_CHECK(enabled_snapshot.state == disabled_snapshot.state);
  TEST_CHECK(enabled_snapshot.content_revision == bounded_snapshot.content_revision);
  TEST_CHECK(enabled_snapshot.completed_ticks == bounded_snapshot.completed_ticks);
  TEST_CHECK(enabled_snapshot.entities == bounded_snapshot.entities);
  TEST_CHECK(enabled_snapshot.rng_streams == bounded_snapshot.rng_streams);
  TEST_CHECK(enabled_snapshot.state == bounded_snapshot.state);
  TEST_CHECK(disabled_snapshot.next_trace_sequence == 0u);
  TEST_CHECK(enabled_snapshot.next_trace_sequence == static_cast<std::uint64_t>(enabled.trace().size()));
  TEST_CHECK(bounded_snapshot.next_trace_sequence == 2u);
  return true;
}

} // namespace

int main()
{
  if (!test_repeatability_and_fingerprints())
    return 1;
  if (!test_pause_invariance())
    return 2;
  if (!test_snapshot_replay_and_restore_boundaries())
    return 3;
  if (!test_trace_enabled_disabled_semantic_equivalence())
    return 4;
  return 0;
}
