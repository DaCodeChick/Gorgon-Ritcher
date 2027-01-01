#include "test_m2_common.hpp"

#include <gorgon/sim/logical_time.hpp>
#include <gorgon/sim/resolved_content.hpp>
#include <gorgon/sim/simulation.hpp>
#include <gorgon/sim/trace.hpp>

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{

using ct::core::ErrorCategory;
using ct::core::Status;
using ct::sim::EntityId;
using ct::sim::EntityPayload;
using ct::sim::LogicalClock;
using ct::sim::ResolvedContent;
using ct::sim::Simulation;
using ct::sim::SimulationContext;
using ct::sim::SimulationPhase;
using ct::sim::SimulationSnapshot;
using ct::sim::SyntheticHandover;
using ct::sim::Tick;
using ct::sim::TraceEventKind;

bool expect_tick_failure(SimulationPhase phase, Simulation::SystemFn system,
                         ErrorCategory category, std::string_view code)
{
  Simulation simulation;
  TEST_OK(simulation.register_system(phase, "probe", std::move(system)));
  TEST_OK(simulation.initialize(ResolvedContent("handover-probe", 0)));
  const Status status = simulation.advance_tick();
  TEST_ERROR(status, category, code);
  TEST_CHECK(simulation.current_tick() == 0);
  TEST_CHECK(simulation.trace().empty());
  TEST_CHECK(simulation.state().counter() == 0);
  TEST_CHECK(simulation.state().updates() == 0);
  TEST_CHECK(simulation.entities().alive_count() == 0);
  return true;
}

bool test_logical_clock_and_lifecycle()
{
  LogicalClock clock;
  TEST_CHECK(clock.current_tick() == 0);
  TEST_OK(clock.advance());
  TEST_CHECK(clock.current_tick() == 1);
  TEST_OK(clock.advance());
  TEST_CHECK(clock.current_tick() == 2);
  clock.restore(ct::sim::kMaxTick);
  TEST_ERROR(clock.advance(), ErrorCategory::resource_exhausted, "time.tick_overflow");
  TEST_CHECK(clock.current_tick() == ct::sim::kMaxTick);

  Simulation simulation;
  SimulationSnapshot snapshot;
  TEST_CHECK(!simulation.is_initialized());
  TEST_CHECK(!simulation.is_running());
  TEST_CHECK(!simulation.is_paused());
  TEST_CHECK(!simulation.is_stopped());
  TEST_ERROR(simulation.advance_tick(), ErrorCategory::refused, "simulation.not_initialized");
  TEST_ERROR(simulation.pause(), ErrorCategory::refused, "simulation.not_initialized");
  TEST_ERROR(simulation.resume(), ErrorCategory::refused, "simulation.not_initialized");
  TEST_ERROR(simulation.shutdown(), ErrorCategory::refused, "simulation.not_initialized");
  TEST_ERROR(simulation.snapshot(snapshot), ErrorCategory::refused, "simulation.not_initialized");
  TEST_ERROR(simulation.restore(snapshot), ErrorCategory::refused, "simulation.not_initialized");

  const ResolvedContent content("lifecycle-rev", 3);
  TEST_OK(simulation.initialize(content));
  TEST_CHECK(simulation.is_initialized());
  TEST_CHECK(simulation.is_running());
  TEST_CHECK(simulation.current_tick() == 0);
  TEST_CHECK(simulation.state().counter() == 3);
  TEST_CHECK(simulation.resolved_content() != nullptr);
  TEST_CHECK(simulation.resolved_content()->revision() == "lifecycle-rev");

  TEST_ERROR(simulation.initialize(content), ErrorCategory::refused,
             "simulation.already_initialized");
  TEST_ERROR(simulation.register_system(SimulationPhase::prepare, "late",
                                        [](SimulationContext&) { return Status::ok(); }),
             ErrorCategory::refused, "simulation.registration_closed");
  TEST_ERROR(simulation.add_rng_stream("late", 1), ErrorCategory::refused,
             "simulation.registration_closed");
  TEST_ERROR(simulation.resume(), ErrorCategory::refused, "simulation.not_paused");

  TEST_OK(simulation.advance_tick());
  TEST_CHECK(simulation.current_tick() == 1);
  TEST_OK(simulation.pause());
  TEST_CHECK(simulation.is_paused());
  TEST_CHECK(simulation.is_initialized());
  TEST_ERROR(simulation.pause(), ErrorCategory::refused, "simulation.already_paused");
  const std::size_t paused_trace_size = simulation.trace().size();
  TEST_ERROR(simulation.advance_tick(), ErrorCategory::refused, "simulation.paused");
  TEST_CHECK(simulation.current_tick() == 1);
  TEST_CHECK(simulation.trace().size() == paused_trace_size);
  TEST_OK(simulation.resume());
  TEST_OK(simulation.advance_tick());
  TEST_CHECK(simulation.current_tick() == 2);
  TEST_OK(simulation.shutdown());
  TEST_CHECK(simulation.is_stopped());
  TEST_CHECK(!simulation.is_initialized());
  TEST_ERROR(simulation.shutdown(), ErrorCategory::refused, "simulation.stopped");
  TEST_ERROR(simulation.advance_tick(), ErrorCategory::refused, "simulation.stopped");
  TEST_ERROR(simulation.pause(), ErrorCategory::refused, "simulation.stopped");
  TEST_ERROR(simulation.resume(), ErrorCategory::refused, "simulation.stopped");
  TEST_ERROR(simulation.snapshot(snapshot), ErrorCategory::refused, "simulation.stopped");
  TEST_ERROR(simulation.restore(snapshot), ErrorCategory::refused, "simulation.stopped");
  TEST_ERROR(simulation.initialize(content), ErrorCategory::refused, "simulation.stopped");
  return true;
}

bool test_registration_and_phase_order()
{
  Simulation simulation;
  TEST_ERROR(simulation.register_system(SimulationPhase::prepare, "",
                                        [](SimulationContext&) { return Status::ok(); }),
             ErrorCategory::validation, "simulation.invalid_system");
  TEST_ERROR(simulation.register_system(SimulationPhase::prepare, "empty", Simulation::SystemFn{}),
             ErrorCategory::validation, "simulation.invalid_system");
  TEST_CHECK(simulation.registered_system_count() == 0);

  auto add = [&simulation](SimulationPhase phase, std::string name,
                           std::int64_t value) -> Status
  {
    return simulation.register_system(
        phase, std::move(name),
        [value](SimulationContext& context)
        {
          context.observe("order", value);
          return Status::ok();
        });
  };

  TEST_OK(add(SimulationPhase::finalize, "finalize-a", 4));
  TEST_OK(add(SimulationPhase::prepare, "prepare-a", 1));
  TEST_OK(add(SimulationPhase::simulate, "simulate-a", 3));
  TEST_OK(add(SimulationPhase::prepare, "prepare-b", 2));
  TEST_CHECK(simulation.registered_system_count() == 4);
  TEST_ERROR(add(SimulationPhase::simulate, "prepare-a", 9), ErrorCategory::validation,
             "simulation.duplicate_system");
  TEST_CHECK(simulation.registered_system_count() == 4);

  TEST_OK(simulation.initialize(ResolvedContent("order-rev", 0)));
  TEST_OK(simulation.advance_tick());
  TEST_CHECK(simulation.current_tick() == 1);

  const auto& trace = simulation.trace();
  TEST_CHECK(trace.size() == 13);
  TEST_CHECK(trace[0].kind == TraceEventKind::tick_started);
  TEST_CHECK(!trace[0].phase.has_value());
  TEST_CHECK(trace[1].kind == TraceEventKind::phase_started);
  TEST_CHECK(trace[1].phase == SimulationPhase::prepare);
  TEST_CHECK(trace[2].kind == TraceEventKind::observation);
  TEST_CHECK(trace[2].label == "order");
  TEST_CHECK(trace[2].value == 1);
  TEST_CHECK(trace[3].kind == TraceEventKind::system_executed);
  TEST_CHECK(trace[3].label == "prepare-a");
  TEST_CHECK(trace[4].kind == TraceEventKind::observation);
  TEST_CHECK(trace[4].value == 2);
  TEST_CHECK(trace[5].kind == TraceEventKind::system_executed);
  TEST_CHECK(trace[5].label == "prepare-b");
  TEST_CHECK(trace[6].kind == TraceEventKind::phase_started);
  TEST_CHECK(trace[6].phase == SimulationPhase::simulate);
  TEST_CHECK(trace[7].kind == TraceEventKind::observation);
  TEST_CHECK(trace[7].value == 3);
  TEST_CHECK(trace[8].kind == TraceEventKind::system_executed);
  TEST_CHECK(trace[8].label == "simulate-a");
  TEST_CHECK(trace[9].kind == TraceEventKind::phase_started);
  TEST_CHECK(trace[9].phase == SimulationPhase::finalize);
  TEST_CHECK(trace[10].kind == TraceEventKind::observation);
  TEST_CHECK(trace[10].value == 4);
  TEST_CHECK(trace[11].kind == TraceEventKind::system_executed);
  TEST_CHECK(trace[11].label == "finalize-a");
  TEST_CHECK(trace[12].kind == TraceEventKind::tick_completed);
  for (std::size_t index = 0; index < trace.size(); ++index)
  {
    TEST_CHECK(trace[index].sequence == index);
    TEST_CHECK(trace[index].tick == 0);
  }

  TEST_OK(simulation.advance_tick());
  TEST_CHECK(simulation.current_tick() == 2);
  TEST_CHECK(simulation.trace().size() == 26);
  TEST_CHECK(simulation.trace()[13].sequence == 13);
  TEST_CHECK(simulation.trace()[13].tick == 1);
  TEST_CHECK(simulation.trace()[13].kind == TraceEventKind::tick_started);
  TEST_CHECK(simulation.trace()[25].kind == TraceEventKind::tick_completed);
  return true;
}

bool test_handover_contract()
{
  Simulation simulation;
  TEST_OK(simulation.add_rng_stream("unused", 1));
  TEST_OK(simulation.register_system(
      SimulationPhase::prepare, "stage",
      [](SimulationContext& context) -> Status
      {
        const Tick tick = context.tick_index();
        const Status staged = context.stage_handover(
            SyntheticHandover{tick, tick + 1, static_cast<std::int64_t>(tick * 10u + 7u)});
        if (!staged)
          return staged;
        return context.state().apply_delta(100);
      }));
  TEST_OK(simulation.register_system(
      SimulationPhase::simulate, "consume",
      [](SimulationContext& context) -> Status
      {
        SyntheticHandover handover;
        const Status consumed = context.consume_handover(handover);
        if (!consumed)
          return consumed;
        context.observe("handover", handover.value);
        return context.state().apply_delta(handover.value);
      }));
  TEST_OK(simulation.register_system(
      SimulationPhase::finalize, "observe",
      [](SimulationContext& context)
      {
        context.observe("state_counter", context.state().counter());
        return Status::ok();
      }));
  TEST_OK(simulation.initialize(ResolvedContent("handover-rev", 0)));
  TEST_OK(simulation.advance_tick());
  TEST_OK(simulation.advance_tick());
  TEST_CHECK(simulation.current_tick() == 2);
  TEST_CHECK(simulation.state().counter() == 224);
  TEST_CHECK(simulation.state().updates() == 4);

  bool saw_stage_zero = false;
  bool saw_consume_zero = false;
  bool saw_stage_one = false;
  bool saw_consume_one = false;
  for (const auto& event : simulation.trace())
  {
    if (event.kind == TraceEventKind::handover_staged && event.label == "0:1" && event.value == 7)
      saw_stage_zero = true;
    if (event.kind == TraceEventKind::handover_consumed && event.label == "0:1" &&
        event.value == 7)
      saw_consume_zero = true;
    if (event.kind == TraceEventKind::handover_staged && event.label == "1:2" && event.value == 17)
      saw_stage_one = true;
    if (event.kind == TraceEventKind::handover_consumed && event.label == "1:2" &&
        event.value == 17)
      saw_consume_one = true;
  }
  TEST_CHECK(saw_stage_zero);
  TEST_CHECK(saw_consume_zero);
  TEST_CHECK(saw_stage_one);
  TEST_CHECK(saw_consume_one);

  TEST_CHECK(expect_tick_failure(
      SimulationPhase::simulate,
      [](SimulationContext& context) -> Status
      {
        return context.stage_handover(SyntheticHandover{context.tick_index(), 1, 5});
      },
      ErrorCategory::refused, "state.handover_phase"));

  TEST_CHECK(expect_tick_failure(
      SimulationPhase::prepare,
      [](SimulationContext& context) -> Status
      {
        return context.stage_handover(SyntheticHandover{context.tick_index() + 1, 1, 5});
      },
      ErrorCategory::validation, "state.handover_tick_mismatch"));

  TEST_CHECK(expect_tick_failure(
      SimulationPhase::prepare,
      [](SimulationContext& context) -> Status
      {
        return context.stage_handover(SyntheticHandover{context.tick_index(), 0, 5});
      },
      ErrorCategory::validation, "state.handover_invalid"));

  TEST_CHECK(expect_tick_failure(
      SimulationPhase::prepare,
      [](SimulationContext& context) -> Status
      {
        const SyntheticHandover handover{context.tick_index(), 1, 5};
        const Status first = context.stage_handover(handover);
        if (!first)
          return first;
        return context.stage_handover(SyntheticHandover{context.tick_index(), 2, 6});
      },
      ErrorCategory::refused, "state.handover_pending"));

  TEST_CHECK(expect_tick_failure(
      SimulationPhase::prepare,
      [](SimulationContext& context) -> Status
      {
        SyntheticHandover handover;
        return context.consume_handover(handover);
      },
      ErrorCategory::refused, "state.handover_phase"));

  TEST_CHECK(expect_tick_failure(
      SimulationPhase::simulate,
      [](SimulationContext& context) -> Status
      {
        SyntheticHandover handover;
        return context.consume_handover(handover);
      },
      ErrorCategory::validation, "state.no_handover"));

  TEST_CHECK(expect_tick_failure(
      SimulationPhase::prepare,
      [](SimulationContext& context) -> Status
      {
        return context.stage_handover(SyntheticHandover{context.tick_index(), 1, 5});
      },
      ErrorCategory::validation, "state.handover_unconsumed"));
  return true;
}

Status configure_rollback_scenario(Simulation& simulation, bool* fail_flag)
{
  Status status = simulation.add_rng_stream("rollback-stream", 99);
  if (!status)
    return status;

  status = simulation.register_system(
      SimulationPhase::prepare, "prepare",
      [](SimulationContext& context) -> Status
      {
        EntityId entity;
        Status step = context.entities().create(entity);
        if (!step)
          return step;
        step = context.entities().set_payload(entity, EntityPayload{11, 22});
        if (!step)
          return step;
        return context.state().apply_delta(5);
      });
  if (!status)
    return status;

  return simulation.register_system(
      SimulationPhase::simulate, "simulate",
      [fail_flag](SimulationContext& context) -> Status
      {
        Status step = context.state().apply_delta(7);
        if (!step)
          return step;
        std::uint64_t draw = 0;
        step = context.draw_u64("rollback-stream", draw);
        if (!step)
          return step;
        if (fail_flag != nullptr && *fail_flag)
          return Status::error(ErrorCategory::validation, "test.injected_failure",
                               "Injected failure after mutation");
        context.observe("counter", context.state().counter());
        context.observe("alive", static_cast<std::int64_t>(context.entities().alive_count()));
        return Status::ok();
      });
}

bool test_overflow_reentrancy_and_rollback()
{
  Simulation overflow;
  TEST_OK(overflow.initialize(ResolvedContent("overflow-rev", 0)));
  SimulationSnapshot snapshot;
  TEST_OK(overflow.snapshot(snapshot));
  snapshot.completed_ticks = ct::sim::kMaxTick;
  TEST_OK(overflow.restore(snapshot));
  SimulationSnapshot before_failed_advance;
  TEST_OK(overflow.snapshot(before_failed_advance));
  const std::uint64_t fingerprint_before = overflow.state_fingerprint();
  TEST_ERROR(overflow.advance_tick(), ErrorCategory::resource_exhausted, "time.tick_overflow");
  SimulationSnapshot after_failed_advance;
  TEST_OK(overflow.snapshot(after_failed_advance));
  TEST_CHECK(after_failed_advance == before_failed_advance);
  TEST_CHECK(overflow.state_fingerprint() == fingerprint_before);
  TEST_CHECK(overflow.trace().empty());

  Simulation reentrant;
  const Status nested_advance =
      reentrant.register_system(SimulationPhase::prepare, "nested",
                                [&reentrant](SimulationContext&) { return reentrant.advance_tick(); });
  TEST_OK(nested_advance);
  TEST_OK(reentrant.initialize(ResolvedContent("reentrant-rev", 0)));
  TEST_ERROR(reentrant.advance_tick(), ErrorCategory::refused, "simulation.reentrant");
  TEST_CHECK(reentrant.current_tick() == 0);
  TEST_CHECK(reentrant.trace().empty());

  Simulation reentrant_pause;
  TEST_OK(reentrant_pause.register_system(
      SimulationPhase::simulate, "nested-pause",
      [&reentrant_pause](SimulationContext&) { return reentrant_pause.pause(); }));
  TEST_OK(reentrant_pause.initialize(ResolvedContent("reentrant-pause-rev", 0)));
  TEST_ERROR(reentrant_pause.advance_tick(), ErrorCategory::refused, "simulation.reentrant");
  TEST_CHECK(reentrant_pause.current_tick() == 0);
  TEST_CHECK(!reentrant_pause.is_paused());
  TEST_CHECK(reentrant_pause.trace().empty());

  bool control_fail = false;
  Simulation control;
  TEST_OK(configure_rollback_scenario(control, &control_fail));
  TEST_OK(control.initialize(ResolvedContent("rollback-rev", 0)));
  TEST_OK(control.advance_tick());
  SimulationSnapshot control_snapshot;
  TEST_OK(control.snapshot(control_snapshot));
  const std::vector<ct::sim::TraceEvent> control_trace = control.trace();
  const std::uint64_t control_fingerprint = control.state_fingerprint();
  TEST_CHECK(control.state().counter() == 12);
  TEST_CHECK(control.state().updates() == 2);
  TEST_CHECK(control.entities().alive_count() == 1);

  bool tested_fail = true;
  Simulation tested;
  TEST_OK(configure_rollback_scenario(tested, &tested_fail));
  TEST_OK(tested.initialize(ResolvedContent("rollback-rev", 0)));
  SimulationSnapshot before_failure;
  TEST_OK(tested.snapshot(before_failure));
  TEST_ERROR(tested.advance_tick(), ErrorCategory::validation, "test.injected_failure");
  SimulationSnapshot after_failure;
  TEST_OK(tested.snapshot(after_failure));
  TEST_CHECK(after_failure == before_failure);
  TEST_CHECK(tested.current_tick() == 0);
  TEST_CHECK(tested.trace().empty());
  TEST_CHECK(tested.state().counter() == 0);
  TEST_CHECK(tested.state().updates() == 0);
  TEST_CHECK(tested.entities().alive_count() == 0);

  tested_fail = false;
  TEST_OK(tested.advance_tick());
  SimulationSnapshot tested_snapshot;
  TEST_OK(tested.snapshot(tested_snapshot));
  TEST_CHECK(tested_snapshot == control_snapshot);
  TEST_CHECK(tested.trace() == control_trace);
  TEST_CHECK(tested.state_fingerprint() == control_fingerprint);
  return true;
}

}  // namespace

int main()
{
  if (!test_logical_clock_and_lifecycle())
    return 1;
  if (!test_registration_and_phase_order())
    return 2;
  if (!test_handover_contract())
    return 3;
  if (!test_overflow_reentrancy_and_rollback())
    return 4;
  return 0;
}
