#include "test_m2_common.hpp"
#include "test_m3_support.hpp"

#include <ct/content/resolved_content.hpp>
#include <ct/sim/logical_time.hpp>
#include <ct/sim/simulation.hpp>
#include <ct/sim/trace.hpp>

#include <cstdint>
#include <functional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

constexpr bool logical_clock_is_constant_evaluable()
{
  ct::sim::LogicalClock clock;
  if (clock.current_tick() != 0u)
    return false;
  clock.restore(ct::sim::kMaxTick);
  return clock.current_tick() == ct::sim::kMaxTick;
}
static_assert(logical_clock_is_constant_evaluable());

namespace
{

using ct::core::ErrorCategory;
using ct::core::Status;
using ct::sim::EntityId;
using ct::sim::EntityPayload;
using ct::sim::LogicalClock;
using ct::sim::Simulation;
using ct::sim::SimulationContext;
using ct::sim::SimulationPhase;
using ct::sim::SimulationSnapshot;
using ct::sim::SyntheticHandover;
using ct::sim::Tick;
using ct::sim::TraceEvent;
using ct::sim::TraceEventKind;
using ct::sim::TraceOptions;

bool expect_tick_failure(SimulationPhase phase, Simulation::SystemFn system, ErrorCategory category,
                         std::string_view code)
{
  Simulation simulation;
  TEST_OK(simulation.register_system(phase, "probe", std::move(system)));
  TEST_OK(simulation.initialize(test_m3_support::make_fixture_content("handover_probe"), 0));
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
  TEST_CHECK(!simulation.trace_options().enabled);
  TEST_CHECK(simulation.trace_options().max_events == 1024u);
  TEST_ERROR(simulation.advance_tick(), ErrorCategory::refused, "simulation.not_initialized");
  TEST_ERROR(simulation.pause(), ErrorCategory::refused, "simulation.not_initialized");
  TEST_ERROR(simulation.resume(), ErrorCategory::refused, "simulation.not_initialized");
  TEST_ERROR(simulation.shutdown(), ErrorCategory::refused, "simulation.not_initialized");
  TEST_ERROR(simulation.snapshot(snapshot), ErrorCategory::refused, "simulation.not_initialized");
  TEST_ERROR(simulation.restore(snapshot), ErrorCategory::refused, "simulation.not_initialized");

  const auto content = test_m3_support::make_fixture_content("lifecycle_rev");
  TEST_OK(simulation.initialize(content, 3));
  TEST_CHECK(simulation.is_initialized());
  TEST_CHECK(simulation.is_running());
  TEST_CHECK(simulation.current_tick() == 0);
  TEST_CHECK(simulation.state().counter() == 3);
  TEST_CHECK(simulation.resolved_content() != nullptr);
  TEST_CHECK(simulation.resolved_content()->revision() == content->revision());

  TEST_ERROR(simulation.initialize(content, 3), ErrorCategory::refused, "simulation.already_initialized");
  TEST_ERROR(
    simulation.register_system(SimulationPhase::prepare, "late", [](SimulationContext&) { return Status::ok(); }),
    ErrorCategory::refused, "simulation.registration_closed");
  TEST_ERROR(simulation.add_rng_stream("late", 1), ErrorCategory::refused, "simulation.registration_closed");
  TEST_ERROR(simulation.resume(), ErrorCategory::refused, "simulation.not_paused");

  TEST_OK(simulation.advance_tick());
  TEST_CHECK(simulation.current_tick() == 1);
  TEST_CHECK(simulation.trace().empty());
  TEST_CHECK(simulation.trace_dropped() == 0u);
  TEST_CHECK(simulation.trace_fingerprint() == 0xCBF29CE484222325ULL);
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
  TEST_ERROR(simulation.initialize(content, 3), ErrorCategory::refused, "simulation.stopped");
  return true;
}

bool test_registration_and_phase_order()
{
  Simulation simulation;
  TEST_ERROR(simulation.register_system(SimulationPhase::prepare, "", [](SimulationContext&) { return Status::ok(); }),
             ErrorCategory::validation, "simulation.invalid_system");
  TEST_ERROR(simulation.register_system(SimulationPhase::prepare, "empty", Simulation::SystemFn{}),
             ErrorCategory::validation, "simulation.invalid_system");
  TEST_CHECK(simulation.registered_system_count() == 0);

  auto add = [&simulation](SimulationPhase phase, std::string name, std::int64_t value) -> Status
  {
    return simulation.register_system(phase, std::move(name),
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
  TEST_ERROR(add(SimulationPhase::simulate, "prepare-a", 9), ErrorCategory::validation, "simulation.duplicate_system");
  TEST_CHECK(simulation.registered_system_count() == 4);

  TEST_OK(simulation.configure_trace(TraceOptions{true, 0}));
  TEST_OK(simulation.initialize(test_m3_support::make_fixture_content("order_rev"), 0));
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
  TEST_OK(simulation.configure_trace(TraceOptions{true, 0}));
  TEST_OK(simulation.add_rng_stream("unused", 1));
  TEST_OK(simulation.register_system(SimulationPhase::prepare, "stage",
                                     [](SimulationContext& context) -> Status
                                     {
                                       const Tick tick = context.tick_index();
                                       const Status staged = context.stage_handover(
                                         SyntheticHandover{tick, tick + 1, static_cast<std::int64_t>(tick * 10u + 7u)});
                                       if (!staged)
                                         return staged;
                                       return context.state().apply_delta(100);
                                     }));
  TEST_OK(simulation.register_system(SimulationPhase::simulate, "consume",
                                     [](SimulationContext& context) -> Status
                                     {
                                       SyntheticHandover handover;
                                       const Status consumed = context.consume_handover(handover);
                                       if (!consumed)
                                         return consumed;
                                       context.observe("handover", handover.value);
                                       return context.state().apply_delta(handover.value);
                                     }));
  TEST_OK(simulation.register_system(SimulationPhase::finalize, "observe",
                                     [](SimulationContext& context)
                                     {
                                       context.observe("state_counter", context.state().counter());
                                       return Status::ok();
                                     }));
  TEST_OK(simulation.initialize(test_m3_support::make_fixture_content("handover_rev"), 0));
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
    if (event.kind == TraceEventKind::handover_consumed && event.label == "0:1" && event.value == 7)
      saw_consume_zero = true;
    if (event.kind == TraceEventKind::handover_staged && event.label == "1:2" && event.value == 17)
      saw_stage_one = true;
    if (event.kind == TraceEventKind::handover_consumed && event.label == "1:2" && event.value == 17)
      saw_consume_one = true;
  }
  TEST_CHECK(saw_stage_zero);
  TEST_CHECK(saw_consume_zero);
  TEST_CHECK(saw_stage_one);
  TEST_CHECK(saw_consume_one);

  TEST_CHECK(expect_tick_failure(
    SimulationPhase::simulate, [](SimulationContext& context) -> Status
    { return context.stage_handover(SyntheticHandover{context.tick_index(), 1, 5}); }, ErrorCategory::refused,
    "state.handover_phase"));

  TEST_CHECK(expect_tick_failure(
    SimulationPhase::prepare, [](SimulationContext& context) -> Status
    { return context.stage_handover(SyntheticHandover{context.tick_index() + 1, 1, 5}); }, ErrorCategory::validation,
    "state.handover_tick_mismatch"));

  TEST_CHECK(expect_tick_failure(
    SimulationPhase::prepare, [](SimulationContext& context) -> Status
    { return context.stage_handover(SyntheticHandover{context.tick_index(), 0, 5}); }, ErrorCategory::validation,
    "state.handover_invalid"));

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
    SimulationPhase::prepare, [](SimulationContext& context) -> Status
    { return context.stage_handover(SyntheticHandover{context.tick_index(), 1, 5}); }, ErrorCategory::validation,
    "state.handover_unconsumed"));

  // The RAII guard clears a pending handover on failure so a retry can stage
  // and consume a new handover normally.
  bool skip_consume = true;
  Simulation handover_retry;
  TEST_OK(handover_retry.register_system(
    SimulationPhase::prepare, "stage", [](SimulationContext& context) -> Status
    { return context.stage_handover(SyntheticHandover{context.tick_index(), context.tick_index() + 1u, 3}); }));
  TEST_OK(handover_retry.register_system(SimulationPhase::simulate, "consume",
                                         [&skip_consume](SimulationContext& context) -> Status
                                         {
                                           if (skip_consume)
                                             return Status::ok();
                                           SyntheticHandover handover;
                                           const Status consumed = context.consume_handover(handover);
                                           if (!consumed)
                                             return consumed;
                                           return context.state().apply_delta(handover.value);
                                         }));
  TEST_OK(handover_retry.initialize(test_m3_support::make_fixture_content("handover_retry_rev"), 0));
  TEST_ERROR(handover_retry.advance_tick(), ErrorCategory::validation, "state.handover_unconsumed");
  TEST_CHECK(handover_retry.current_tick() == 0u);
  skip_consume = false;
  TEST_OK(handover_retry.advance_tick());
  TEST_CHECK(handover_retry.current_tick() == 1u);
  TEST_CHECK(handover_retry.state().counter() == 3);
  return true;
}

Status configure_trace_scenario(Simulation& simulation, std::uint64_t seed)
{
  Status status = simulation.add_rng_stream("trace-stream", seed);
  if (!status)
    return status;
  status = simulation.register_system(SimulationPhase::prepare, "observe-prepare",
                                      [](SimulationContext& context)
                                      {
                                        context.observe("prepare", static_cast<std::int64_t>(context.tick_index()));
                                        return Status::ok();
                                      });
  if (!status)
    return status;
  status = simulation.register_system(SimulationPhase::simulate, "draw",
                                      [](SimulationContext& context) -> Status
                                      {
                                        std::uint64_t draw = 0;
                                        Status step = context.draw_bounded("trace-stream", 6, draw);
                                        if (!step)
                                          return step;
                                        context.observe("draw", static_cast<std::int64_t>(draw));
                                        return context.state().apply_delta(static_cast<std::int64_t>(draw));
                                      });
  if (!status)
    return status;
  return simulation.register_system(SimulationPhase::finalize, "observe-finalize",
                                    [](SimulationContext& context)
                                    {
                                      context.observe("counter", context.state().counter());
                                      return Status::ok();
                                    });
}

bool test_trace_configuration_and_retention()
{
  Simulation simulation;
  TEST_OK(configure_trace_scenario(simulation, 42));
  TEST_OK(simulation.configure_trace(TraceOptions{true, 5}));
  TEST_OK(simulation.initialize(test_m3_support::make_fixture_content("trace_rev"), 0));

  // 12 events are attempted per tick; only 5 are retained (drop-new).
  TEST_OK(simulation.advance_tick());
  TEST_CHECK(simulation.trace().size() == 5u);
  TEST_CHECK(simulation.trace_dropped() == 7u);
  for (std::size_t index = 0; index < 5u; ++index)
    TEST_CHECK(simulation.trace()[index].sequence == index);
  TEST_CHECK(simulation.trace()[4].tick == 0u);

  TEST_OK(simulation.advance_tick());
  TEST_CHECK(simulation.trace().size() == 5u);
  TEST_CHECK(simulation.trace_dropped() == 19u);
  TEST_CHECK(simulation.trace()[4].sequence == 4u);
  TEST_CHECK(simulation.trace()[4].tick == 0u);

  // clear_trace clears events and dropped count but preserves sequence and config.
  TEST_OK(simulation.clear_trace());
  TEST_CHECK(simulation.trace().empty());
  TEST_CHECK(simulation.trace_dropped() == 0u);
  TEST_CHECK(simulation.trace_options() == (TraceOptions{true, 5}));
  TEST_OK(simulation.advance_tick());
  TEST_CHECK(simulation.trace().size() == 5u);
  TEST_CHECK(simulation.trace_dropped() == 7u);
  TEST_CHECK(simulation.trace()[0].sequence == 5u);
  TEST_CHECK(simulation.trace()[4].sequence == 9u);
  TEST_CHECK(simulation.trace()[0].tick == 2u);

  // Reconfiguring clears retained events/dropped count without resetting sequence.
  TEST_OK(simulation.configure_trace(TraceOptions{true, 1024}));
  TEST_CHECK(simulation.trace().empty());
  TEST_CHECK(simulation.trace_dropped() == 0u);
  TEST_OK(simulation.advance_tick());
  TEST_CHECK(simulation.trace().size() == 12u);
  TEST_CHECK(simulation.trace_dropped() == 0u);
  TEST_CHECK(simulation.trace()[0].sequence == 10u);
  TEST_CHECK(simulation.trace()[11].sequence == 21u);

  // Disabled tracing retains and emits nothing and never needs trace strings.
  TEST_OK(simulation.configure_trace(TraceOptions{false, 1024}));
  TEST_CHECK(simulation.trace().empty());
  const std::uint64_t fingerprint_before = simulation.state_fingerprint();
  SimulationSnapshot before_disabled_tick;
  TEST_OK(simulation.snapshot(before_disabled_tick));
  TEST_OK(simulation.advance_tick());
  TEST_CHECK(simulation.trace().empty());
  TEST_CHECK(simulation.trace_dropped() == 0u);
  TEST_CHECK(simulation.trace_fingerprint() == 0xCBF29CE484222325ULL);
  TEST_CHECK(simulation.state_fingerprint() != fingerprint_before);
  SimulationSnapshot after_disabled_tick;
  TEST_OK(simulation.snapshot(after_disabled_tick));
  TEST_CHECK(after_disabled_tick.next_trace_sequence == 22u);
  TEST_CHECK(after_disabled_tick.rng_streams != before_disabled_tick.rng_streams);

  // Trace config cannot change from inside a tick.
  Simulation reentrant;
  bool configure_refused = false;
  bool clear_refused = false;
  TEST_OK(reentrant.register_system(SimulationPhase::simulate, "trace-reentry",
                                    [&reentrant, &configure_refused, &clear_refused](SimulationContext&) -> Status
                                    {
                                      const Status configure = reentrant.configure_trace(TraceOptions{false, 0});
                                      configure_refused =
                                        !configure && configure.diagnostics().front().code == "simulation.reentrant";
                                      const Status clear = reentrant.clear_trace();
                                      clear_refused =
                                        !clear && clear.diagnostics().front().code == "simulation.reentrant";
                                      return Status::ok();
                                    }));
  TEST_OK(reentrant.initialize(test_m3_support::make_fixture_content("trace_reentry_rev"), 0));
  TEST_OK(reentrant.advance_tick());
  TEST_CHECK(configure_refused);
  TEST_CHECK(clear_refused);
  TEST_CHECK(!reentrant.trace_options().enabled);
  TEST_CHECK(reentrant.trace().empty());
  return true;
}

bool test_trace_semantic_equivalence()
{
  auto run = [](Simulation& simulation, TraceOptions options)
  {
    const Status status = configure_trace_scenario(simulation, 99);
    if (!status)
      return status;
    const Status configured = simulation.configure_trace(options);
    if (!configured)
      return configured;
    const Status initialized = simulation.initialize(test_m3_support::make_fixture_content("trace_equivalence"), 3);
    if (!initialized)
      return initialized;
    for (int tick = 0; tick < 4; ++tick)
    {
      const Status advanced = simulation.advance_tick();
      if (!advanced)
        return advanced;
    }
    return Status::ok();
  };

  Simulation disabled;
  Simulation enabled;
  Simulation bounded;
  Simulation cleared;
  TEST_OK(run(disabled, TraceOptions{false, 64}));
  TEST_OK(run(enabled, TraceOptions{true, 0}));
  TEST_OK(run(bounded, TraceOptions{true, 1}));
  TEST_OK(run(cleared, TraceOptions{true, 1024}));
  TEST_OK(cleared.clear_trace());

  TEST_CHECK(disabled.trace().empty());
  TEST_CHECK(disabled.trace_dropped() == 0u);
  TEST_CHECK(enabled.trace().size() == 48u);
  TEST_CHECK(bounded.trace().size() == 1u);
  TEST_CHECK(bounded.trace_dropped() == 47u);
  TEST_CHECK(cleared.trace().empty());

  TEST_CHECK(disabled.state_fingerprint() == enabled.state_fingerprint());
  TEST_CHECK(disabled.state_fingerprint() == bounded.state_fingerprint());
  TEST_CHECK(disabled.state_fingerprint() == cleared.state_fingerprint());
  TEST_CHECK(disabled.entities().capture() == enabled.entities().capture());
  TEST_CHECK(disabled.entities().capture() == bounded.entities().capture());

  SimulationSnapshot disabled_snapshot;
  SimulationSnapshot enabled_snapshot;
  SimulationSnapshot bounded_snapshot;
  TEST_OK(disabled.snapshot(disabled_snapshot));
  TEST_OK(enabled.snapshot(enabled_snapshot));
  TEST_OK(bounded.snapshot(bounded_snapshot));
  TEST_CHECK(disabled_snapshot.next_trace_sequence == 0u);
  TEST_CHECK(enabled_snapshot.next_trace_sequence == 48u);
  TEST_CHECK(bounded_snapshot.next_trace_sequence == 1u);
  TEST_CHECK(disabled_snapshot.content_revision == enabled_snapshot.content_revision);
  TEST_CHECK(disabled_snapshot.completed_ticks == enabled_snapshot.completed_ticks);
  TEST_CHECK(disabled_snapshot.paused == enabled_snapshot.paused);
  TEST_CHECK(disabled_snapshot.entities == enabled_snapshot.entities);
  TEST_CHECK(disabled_snapshot.rng_streams == enabled_snapshot.rng_streams);
  TEST_CHECK(disabled_snapshot.state == enabled_snapshot.state);
  TEST_CHECK(disabled_snapshot.entities == bounded_snapshot.entities);
  TEST_CHECK(disabled_snapshot.rng_streams == bounded_snapshot.rng_streams);
  TEST_CHECK(disabled_snapshot.state == bounded_snapshot.state);
  return true;
}

Status configure_failure_scenario(Simulation& simulation, bool& fail_returned, bool& fail_throw)
{
  Status status = simulation.add_rng_stream("failure-stream", 99);
  if (!status)
    return status;

  status = simulation.register_system(SimulationPhase::prepare, "prepare",
                                      [](SimulationContext& context) -> Status
                                      {
                                        const Tick tick = context.tick_index();
                                        Status step = context.stage_handover(SyntheticHandover{tick, tick + 1, 7});
                                        if (!step)
                                          return step;
                                        EntityId entity;
                                        step = context.entities().create(entity);
                                        if (!step)
                                          return step;
                                        step = context.entities().set_payload(entity, EntityPayload{11, 22});
                                        if (!step)
                                          return step;
                                        return context.state().apply_delta(5);
                                      });
  if (!status)
    return status;

  status = simulation.register_system(SimulationPhase::simulate, "simulate",
                                      [&fail_returned, &fail_throw](SimulationContext& context) -> Status
                                      {
                                        SyntheticHandover handover;
                                        Status step = context.consume_handover(handover);
                                        if (!step)
                                          return step;
                                        step = context.state().apply_delta(handover.value);
                                        if (!step)
                                          return step;
                                        std::uint64_t draw = 0;
                                        step = context.draw_u64("failure-stream", draw);
                                        if (!step)
                                          return step;
                                        context.observe("counter", context.state().counter());
                                        if (fail_throw)
                                          throw std::runtime_error("injected exception after mutation");
                                        if (fail_returned)
                                          return Status::error(ErrorCategory::validation, "test.injected_failure",
                                                               "Injected failure after mutation");
                                        return Status::ok();
                                      });
  if (!status)
    return status;

  return simulation.register_system(SimulationPhase::finalize, "observe-final",
                                    [](SimulationContext& context)
                                    {
                                      context.observe("final_counter", context.state().counter());
                                      return Status::ok();
                                    });
}

bool test_failure_contract_and_retry()
{
  // Control successful run with tracing explicitly enabled.
  auto prepare = [](Simulation& simulation, bool& fail_returned, bool& fail_throw)
  {
    const Status configured = simulation.configure_trace(TraceOptions{true, 0});
    if (!configured)
      return configured;
    const Status scenario = configure_failure_scenario(simulation, fail_returned, fail_throw);
    if (!scenario)
      return scenario;
    return simulation.initialize(test_m3_support::make_fixture_content("failure_rev"), 0);
  };

  bool control_return = false;
  bool control_throw = false;
  Simulation control;
  TEST_OK(prepare(control, control_return, control_throw));
  const std::uint64_t initial_fingerprint = control.state_fingerprint();
  const std::size_t full_tick_trace_events = 13u;
  TEST_OK(control.advance_tick());
  SimulationSnapshot control_snapshot;
  TEST_OK(control.snapshot(control_snapshot));
  const std::vector<TraceEvent> control_trace = control.trace();
  const std::uint64_t control_fingerprint = control.state_fingerprint();
  TEST_CHECK(control.state().counter() == 12);
  TEST_CHECK(control.state().updates() == 2);
  TEST_CHECK(control.entities().alive_count() == 1);
  TEST_CHECK(control.trace().size() == full_tick_trace_events);

  // Returned system failures retain partial semantic/trace mutations, do not
  // advance the clock and clear active execution/pending handover via RAII.
  bool fail_returned = true;
  bool fail_throw = false;
  Simulation returned_failure;
  TEST_OK(prepare(returned_failure, fail_returned, fail_throw));
  SimulationSnapshot before_failure;
  TEST_OK(returned_failure.snapshot(before_failure));
  TEST_ERROR(returned_failure.advance_tick(), ErrorCategory::validation, "test.injected_failure");
  TEST_CHECK(returned_failure.current_tick() == 0u);
  TEST_CHECK(returned_failure.is_running());
  TEST_CHECK(returned_failure.state().counter() == 12);
  TEST_CHECK(returned_failure.state().updates() == 2);
  TEST_CHECK(returned_failure.entities().alive_count() == 1);
  const EntityId partial_entity = returned_failure.entities().alive_entities().front();
  EntityPayload payload;
  TEST_OK(returned_failure.entities().get_payload(partial_entity, payload));
  TEST_CHECK(payload == (EntityPayload{11, 22}));
  TEST_CHECK(!returned_failure.trace().empty());
  TEST_CHECK(returned_failure.trace().size() < full_tick_trace_events);
  TEST_CHECK(returned_failure.trace().back().kind == TraceEventKind::observation);
  SimulationSnapshot after_failure;
  TEST_OK(returned_failure.snapshot(after_failure));
  TEST_CHECK(after_failure.rng_streams != before_failure.rng_streams);

  // The simulation remains usable after a returned failure: continuation from
  // the retained partial state succeeds without a hidden rollback.
  fail_returned = false;
  TEST_OK(returned_failure.advance_tick());
  TEST_CHECK(returned_failure.current_tick() == 1u);
  TEST_CHECK(returned_failure.state().counter() == 24);
  TEST_CHECK(returned_failure.state().updates() == 4);
  TEST_CHECK(returned_failure.entities().alive_count() == 2);
  TEST_CHECK(returned_failure.entities().is_alive(partial_entity));

  // Explicit snapshot restoration recovers the pre-failure semantic state.
  bool restore_return = true;
  bool restore_throw = false;
  Simulation recovered;
  TEST_OK(prepare(recovered, restore_return, restore_throw));
  SimulationSnapshot pre_failure;
  TEST_OK(recovered.snapshot(pre_failure));
  TEST_ERROR(recovered.advance_tick(), ErrorCategory::validation, "test.injected_failure");
  TEST_CHECK(recovered.state().counter() == 12);
  TEST_OK(recovered.restore(pre_failure));
  TEST_CHECK(recovered.current_tick() == 0u);
  TEST_CHECK(recovered.state().counter() == 0);
  TEST_CHECK(recovered.state().updates() == 0);
  TEST_CHECK(recovered.entities().alive_count() == 0);
  TEST_CHECK(recovered.trace().empty());
  TEST_CHECK(recovered.state_fingerprint() == initial_fingerprint);
  restore_return = false;
  TEST_OK(recovered.advance_tick());
  SimulationSnapshot recovered_snapshot;
  TEST_OK(recovered.snapshot(recovered_snapshot));
  TEST_CHECK(recovered_snapshot == control_snapshot);
  TEST_CHECK(recovered.trace() == control_trace);
  TEST_CHECK(recovered.state_fingerprint() == control_fingerprint);

  // Thrown exceptions propagate, retain partial mutations, and RAII clears
  // active execution so the simulation can continue.
  bool throw_return = false;
  bool throw_throw = true;
  Simulation thrown;
  TEST_OK(prepare(thrown, throw_return, throw_throw));
  bool caught = false;
  try
  {
    static_cast<void>(thrown.advance_tick());
  }
  catch (const std::runtime_error&)
  {
    caught = true;
  }
  TEST_CHECK(caught);
  TEST_CHECK(thrown.current_tick() == 0u);
  TEST_CHECK(thrown.is_running());
  TEST_CHECK(thrown.state().counter() == 12);
  TEST_CHECK(thrown.entities().alive_count() == 1);
  TEST_CHECK(!thrown.trace().empty());
  throw_throw = false;
  TEST_OK(thrown.advance_tick());
  TEST_CHECK(thrown.current_tick() == 1u);
  TEST_CHECK(thrown.state().counter() == 24);
  TEST_CHECK(thrown.entities().alive_count() == 2);

  // Invalid restore validation occurs before mutation: existing state and
  // handles remain intact.
  SimulationSnapshot invalid_control = control_snapshot;
  invalid_control.entities.version = ct::sim::kEntitySnapshotVersion + 1u;
  const EntityId live_handle = control.entities().alive_entities().front();
  const std::uint64_t before_invalid_fingerprint = control.state_fingerprint();
  const std::vector<TraceEvent> before_invalid_trace = control.trace();
  TEST_ERROR(control.restore(invalid_control), ErrorCategory::validation, "entity.invalid_snapshot");
  TEST_CHECK(control.state_fingerprint() == before_invalid_fingerprint);
  TEST_CHECK(control.trace() == before_invalid_trace);
  TEST_CHECK(control.entities().is_alive(live_handle));
  return true;
}

bool test_overflow_and_reentrancy()
{
  Simulation overflow;
  TEST_OK(overflow.initialize(test_m3_support::make_fixture_content("overflow_rev"), 0));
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

  bool attempt = true;
  Simulation reentrant;
  TEST_OK(reentrant.register_system(SimulationPhase::prepare, "nested",
                                    [&reentrant, &attempt](SimulationContext&) -> Status
                                    {
                                      if (!attempt)
                                        return Status::ok();
                                      attempt = false;
                                      return reentrant.advance_tick();
                                    }));
  TEST_OK(reentrant.initialize(test_m3_support::make_fixture_content("reentrant_rev"), 0));
  TEST_ERROR(reentrant.advance_tick(), ErrorCategory::refused, "simulation.reentrant");
  TEST_CHECK(reentrant.current_tick() == 0u);
  TEST_CHECK(reentrant.trace().empty());
  // RAII cleared execution state; a later tick is accepted.
  TEST_OK(reentrant.advance_tick());
  TEST_CHECK(reentrant.current_tick() == 1u);

  bool pause_attempt = true;
  Simulation reentrant_pause;
  TEST_OK(reentrant_pause.register_system(SimulationPhase::simulate, "nested-pause",
                                          [&reentrant_pause, &pause_attempt](SimulationContext&) -> Status
                                          {
                                            if (!pause_attempt)
                                              return Status::ok();
                                            pause_attempt = false;
                                            return reentrant_pause.pause();
                                          }));
  TEST_OK(reentrant_pause.initialize(test_m3_support::make_fixture_content("reentrant_pause_rev"), 0));
  TEST_ERROR(reentrant_pause.advance_tick(), ErrorCategory::refused, "simulation.reentrant");
  TEST_CHECK(reentrant_pause.current_tick() == 0u);
  TEST_CHECK(!reentrant_pause.is_paused());
  TEST_CHECK(reentrant_pause.trace().empty());
  TEST_OK(reentrant_pause.advance_tick());
  TEST_CHECK(reentrant_pause.current_tick() == 1u);
  TEST_OK(reentrant_pause.pause());
  TEST_CHECK(reentrant_pause.is_paused());
  return true;
}

} // namespace

int main()
{
  if (!test_logical_clock_and_lifecycle())
    return 1;
  if (!test_registration_and_phase_order())
    return 2;
  if (!test_handover_contract())
    return 3;
  if (!test_trace_configuration_and_retention())
    return 4;
  if (!test_trace_semantic_equivalence())
    return 5;
  if (!test_failure_contract_and_retry())
    return 6;
  if (!test_overflow_and_reentrancy())
    return 7;
  return 0;
}
