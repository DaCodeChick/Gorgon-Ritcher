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

constexpr bool LogicalClockIsConstantEvaluable()
{
  CT::Sim::LogicalClock clock;
  if (clock.CurrentTick() != 0u)
    return false;
  clock.Restore(CT::Sim::MaxTick);
  return clock.CurrentTick() == CT::Sim::MaxTick;
}
static_assert(LogicalClockIsConstantEvaluable());

namespace
{

using CT::Core::ErrorCategory;
using CT::Core::Status;
using CT::Sim::EntityID;
using CT::Sim::EntityPayload;
using CT::Sim::LogicalClock;
using CT::Sim::Simulation;
using CT::Sim::SimulationContext;
using CT::Sim::SimulationPhase;
using CT::Sim::SimulationSnapshot;
using CT::Sim::SyntheticHandover;
using CT::Sim::Tick;
using CT::Sim::TraceEvent;
using CT::Sim::TraceEventKind;
using CT::Sim::TraceOptions;

bool ExpectTickFailure(SimulationPhase phase, Simulation::SystemFn system, ErrorCategory category,
                       std::string_view code)
{
  Simulation simulation;
  TEST_OK(simulation.RegisterSystem(phase, "probe", std::move(system)));
  TEST_OK(simulation.Initialize(TestM3Support::MakeFixtureContent("handover_probe"), 0));
  const Status status = simulation.AdvanceTick();
  TEST_ERROR(status, category, code);
  TEST_CHECK(simulation.CurrentTick() == 0);
  TEST_CHECK(simulation.Trace().empty());
  TEST_CHECK(simulation.State().Counter() == 0);
  TEST_CHECK(simulation.State().Updates() == 0);
  TEST_CHECK(simulation.Entities().AliveCount() == 0);
  return true;
}

bool TestLogicalClockAndLifecycle()
{
  LogicalClock clock;
  TEST_CHECK(clock.CurrentTick() == 0);
  TEST_OK(clock.Advance());
  TEST_CHECK(clock.CurrentTick() == 1);
  TEST_OK(clock.Advance());
  TEST_CHECK(clock.CurrentTick() == 2);
  clock.Restore(CT::Sim::MaxTick);
  TEST_ERROR(clock.Advance(), ErrorCategory::ResourceExhausted, "time.tick_overflow");
  TEST_CHECK(clock.CurrentTick() == CT::Sim::MaxTick);

  Simulation simulation;
  SimulationSnapshot snapshot;
  TEST_CHECK(!simulation.IsInitialized());
  TEST_CHECK(!simulation.IsRunning());
  TEST_CHECK(!simulation.IsPaused());
  TEST_CHECK(!simulation.IsStopped());
  TEST_CHECK(!simulation.GetTraceOptions().enabled);
  TEST_CHECK(simulation.GetTraceOptions().maxEvents == 1024u);
  TEST_ERROR(simulation.AdvanceTick(), ErrorCategory::Refused, "simulation.not_initialized");
  TEST_ERROR(simulation.Pause(), ErrorCategory::Refused, "simulation.not_initialized");
  TEST_ERROR(simulation.Resume(), ErrorCategory::Refused, "simulation.not_initialized");
  TEST_ERROR(simulation.Shutdown(), ErrorCategory::Refused, "simulation.not_initialized");
  TEST_ERROR(simulation.Snapshot(snapshot), ErrorCategory::Refused, "simulation.not_initialized");
  TEST_ERROR(simulation.Restore(snapshot), ErrorCategory::Refused, "simulation.not_initialized");

  const auto content = TestM3Support::MakeFixtureContent("lifecycle_rev");
  TEST_OK(simulation.Initialize(content, 3));
  TEST_CHECK(simulation.IsInitialized());
  TEST_CHECK(simulation.IsRunning());
  TEST_CHECK(simulation.CurrentTick() == 0);
  TEST_CHECK(simulation.State().Counter() == 3);
  TEST_CHECK(simulation.ResolvedContent() != nullptr);
  TEST_CHECK(simulation.ResolvedContent()->Revision() == content->Revision());

  TEST_ERROR(simulation.Initialize(content, 3), ErrorCategory::Refused, "simulation.already_initialized");
  TEST_ERROR(
    simulation.RegisterSystem(SimulationPhase::Prepare, "late", [](SimulationContext&) { return Status::Ok(); }),
    ErrorCategory::Refused, "simulation.registration_closed");
  TEST_ERROR(simulation.AddRNGStream("late", 1), ErrorCategory::Refused, "simulation.registration_closed");
  TEST_ERROR(simulation.Resume(), ErrorCategory::Refused, "simulation.not_paused");

  TEST_OK(simulation.AdvanceTick());
  TEST_CHECK(simulation.CurrentTick() == 1);
  TEST_CHECK(simulation.Trace().empty());
  TEST_CHECK(simulation.TraceDropped() == 0u);
  TEST_CHECK(simulation.TraceFingerprint() == 0xCBF29CE484222325ULL);
  TEST_OK(simulation.Pause());
  TEST_CHECK(simulation.IsPaused());
  TEST_CHECK(simulation.IsInitialized());
  TEST_ERROR(simulation.Pause(), ErrorCategory::Refused, "simulation.already_paused");
  const std::size_t pausedTraceSize = simulation.Trace().size();
  TEST_ERROR(simulation.AdvanceTick(), ErrorCategory::Refused, "simulation.paused");
  TEST_CHECK(simulation.CurrentTick() == 1);
  TEST_CHECK(simulation.Trace().size() == pausedTraceSize);
  TEST_OK(simulation.Resume());
  TEST_OK(simulation.AdvanceTick());
  TEST_CHECK(simulation.CurrentTick() == 2);
  TEST_OK(simulation.Shutdown());
  TEST_CHECK(simulation.IsStopped());
  TEST_CHECK(!simulation.IsInitialized());
  TEST_ERROR(simulation.Shutdown(), ErrorCategory::Refused, "simulation.stopped");
  TEST_ERROR(simulation.AdvanceTick(), ErrorCategory::Refused, "simulation.stopped");
  TEST_ERROR(simulation.Pause(), ErrorCategory::Refused, "simulation.stopped");
  TEST_ERROR(simulation.Resume(), ErrorCategory::Refused, "simulation.stopped");
  TEST_ERROR(simulation.Snapshot(snapshot), ErrorCategory::Refused, "simulation.stopped");
  TEST_ERROR(simulation.Restore(snapshot), ErrorCategory::Refused, "simulation.stopped");
  TEST_ERROR(simulation.Initialize(content, 3), ErrorCategory::Refused, "simulation.stopped");
  return true;
}

bool TestRegistrationAndPhaseOrder()
{
  Simulation simulation;
  TEST_ERROR(simulation.RegisterSystem(SimulationPhase::Prepare, "", [](SimulationContext&) { return Status::Ok(); }),
             ErrorCategory::Validation, "simulation.invalid_system");
  TEST_ERROR(simulation.RegisterSystem(SimulationPhase::Prepare, "empty", Simulation::SystemFn{}),
             ErrorCategory::Validation, "simulation.invalid_system");
  TEST_CHECK(simulation.RegisteredSystemCount() == 0);

  auto add = [&simulation](SimulationPhase phase, std::string name, std::int64_t value) -> Status
  {
    return simulation.RegisterSystem(phase, std::move(name),
                                     [value](SimulationContext& context)
                                     {
                                       context.Observe("order", value);
                                       return Status::Ok();
                                     });
  };

  TEST_OK(add(SimulationPhase::Finalize, "finalize-a", 4));
  TEST_OK(add(SimulationPhase::Prepare, "prepare-a", 1));
  TEST_OK(add(SimulationPhase::Simulate, "simulate-a", 3));
  TEST_OK(add(SimulationPhase::Prepare, "prepare-b", 2));
  TEST_CHECK(simulation.RegisteredSystemCount() == 4);
  TEST_ERROR(add(SimulationPhase::Simulate, "prepare-a", 9), ErrorCategory::Validation, "simulation.duplicate_system");
  TEST_CHECK(simulation.RegisteredSystemCount() == 4);

  TEST_OK(simulation.ConfigureTrace(TraceOptions{true, 0}));
  TEST_OK(simulation.Initialize(TestM3Support::MakeFixtureContent("order_rev"), 0));
  TEST_OK(simulation.AdvanceTick());
  TEST_CHECK(simulation.CurrentTick() == 1);

  const auto& trace = simulation.Trace();
  TEST_CHECK(trace.size() == 13);
  TEST_CHECK(trace[0].kind == TraceEventKind::TickStarted);
  TEST_CHECK(!trace[0].phase.has_value());
  TEST_CHECK(trace[1].kind == TraceEventKind::PhaseStarted);
  TEST_CHECK(trace[1].phase == SimulationPhase::Prepare);
  TEST_CHECK(trace[2].kind == TraceEventKind::Observation);
  TEST_CHECK(trace[2].label == "order");
  TEST_CHECK(trace[2].value == 1);
  TEST_CHECK(trace[3].kind == TraceEventKind::SystemExecuted);
  TEST_CHECK(trace[3].label == "prepare-a");
  TEST_CHECK(trace[4].kind == TraceEventKind::Observation);
  TEST_CHECK(trace[4].value == 2);
  TEST_CHECK(trace[5].kind == TraceEventKind::SystemExecuted);
  TEST_CHECK(trace[5].label == "prepare-b");
  TEST_CHECK(trace[6].kind == TraceEventKind::PhaseStarted);
  TEST_CHECK(trace[6].phase == SimulationPhase::Simulate);
  TEST_CHECK(trace[7].kind == TraceEventKind::Observation);
  TEST_CHECK(trace[7].value == 3);
  TEST_CHECK(trace[8].kind == TraceEventKind::SystemExecuted);
  TEST_CHECK(trace[8].label == "simulate-a");
  TEST_CHECK(trace[9].kind == TraceEventKind::PhaseStarted);
  TEST_CHECK(trace[9].phase == SimulationPhase::Finalize);
  TEST_CHECK(trace[10].kind == TraceEventKind::Observation);
  TEST_CHECK(trace[10].value == 4);
  TEST_CHECK(trace[11].kind == TraceEventKind::SystemExecuted);
  TEST_CHECK(trace[11].label == "finalize-a");
  TEST_CHECK(trace[12].kind == TraceEventKind::TickCompleted);
  for (std::size_t index = 0; index < trace.size(); ++index)
  {
    TEST_CHECK(trace[index].sequence == index);
    TEST_CHECK(trace[index].tick == 0);
  }

  TEST_OK(simulation.AdvanceTick());
  TEST_CHECK(simulation.CurrentTick() == 2);
  TEST_CHECK(simulation.Trace().size() == 26);
  TEST_CHECK(simulation.Trace()[13].sequence == 13);
  TEST_CHECK(simulation.Trace()[13].tick == 1);
  TEST_CHECK(simulation.Trace()[13].kind == TraceEventKind::TickStarted);
  TEST_CHECK(simulation.Trace()[25].kind == TraceEventKind::TickCompleted);
  return true;
}

bool TestHandoverContract()
{
  Simulation simulation;
  TEST_OK(simulation.ConfigureTrace(TraceOptions{true, 0}));
  TEST_OK(simulation.AddRNGStream("unused", 1));
  TEST_OK(simulation.RegisterSystem(SimulationPhase::Prepare, "stage",
                                    [](SimulationContext& context) -> Status
                                    {
                                      const Tick tick = context.TickIndex();
                                      const Status staged = context.StageHandover(
                                        SyntheticHandover{tick, tick + 1, static_cast<std::int64_t>(tick * 10u + 7u)});
                                      if (!staged)
                                        return staged;
                                      return context.State().ApplyDelta(100);
                                    }));
  TEST_OK(simulation.RegisterSystem(SimulationPhase::Simulate, "consume",
                                    [](SimulationContext& context) -> Status
                                    {
                                      SyntheticHandover handover;
                                      const Status consumed = context.ConsumeHandover(handover);
                                      if (!consumed)
                                        return consumed;
                                      context.Observe("handover", handover.value);
                                      return context.State().ApplyDelta(handover.value);
                                    }));
  TEST_OK(simulation.RegisterSystem(SimulationPhase::Finalize, "observe",
                                    [](SimulationContext& context)
                                    {
                                      context.Observe("state_counter", context.State().Counter());
                                      return Status::Ok();
                                    }));
  TEST_OK(simulation.Initialize(TestM3Support::MakeFixtureContent("handover_rev"), 0));
  TEST_OK(simulation.AdvanceTick());
  TEST_OK(simulation.AdvanceTick());
  TEST_CHECK(simulation.CurrentTick() == 2);
  TEST_CHECK(simulation.State().Counter() == 224);
  TEST_CHECK(simulation.State().Updates() == 4);

  bool sawStageZero = false;
  bool sawConsumeZero = false;
  bool sawStageOne = false;
  bool sawConsumeOne = false;
  for (const auto& event : simulation.Trace())
  {
    if (event.kind == TraceEventKind::HandoverStaged && event.label == "0:1" && event.value == 7)
      sawStageZero = true;
    if (event.kind == TraceEventKind::HandoverConsumed && event.label == "0:1" && event.value == 7)
      sawConsumeZero = true;
    if (event.kind == TraceEventKind::HandoverStaged && event.label == "1:2" && event.value == 17)
      sawStageOne = true;
    if (event.kind == TraceEventKind::HandoverConsumed && event.label == "1:2" && event.value == 17)
      sawConsumeOne = true;
  }
  TEST_CHECK(sawStageZero);
  TEST_CHECK(sawConsumeZero);
  TEST_CHECK(sawStageOne);
  TEST_CHECK(sawConsumeOne);

  TEST_CHECK(ExpectTickFailure(
    SimulationPhase::Simulate, [](SimulationContext& context) -> Status
    { return context.StageHandover(SyntheticHandover{context.TickIndex(), 1, 5}); }, ErrorCategory::Refused,
    "state.handover_phase"));

  TEST_CHECK(ExpectTickFailure(
    SimulationPhase::Prepare, [](SimulationContext& context) -> Status
    { return context.StageHandover(SyntheticHandover{context.TickIndex() + 1, 1, 5}); }, ErrorCategory::Validation,
    "state.handover_tick_mismatch"));

  TEST_CHECK(ExpectTickFailure(
    SimulationPhase::Prepare, [](SimulationContext& context) -> Status
    { return context.StageHandover(SyntheticHandover{context.TickIndex(), 0, 5}); }, ErrorCategory::Validation,
    "state.handover_invalid"));

  TEST_CHECK(ExpectTickFailure(
    SimulationPhase::Prepare,
    [](SimulationContext& context) -> Status
    {
      const SyntheticHandover handover{context.TickIndex(), 1, 5};
      const Status first = context.StageHandover(handover);
      if (!first)
        return first;
      return context.StageHandover(SyntheticHandover{context.TickIndex(), 2, 6});
    },
    ErrorCategory::Refused, "state.handover_pending"));

  TEST_CHECK(ExpectTickFailure(
    SimulationPhase::Prepare,
    [](SimulationContext& context) -> Status
    {
      SyntheticHandover handover;
      return context.ConsumeHandover(handover);
    },
    ErrorCategory::Refused, "state.handover_phase"));

  TEST_CHECK(ExpectTickFailure(
    SimulationPhase::Simulate,
    [](SimulationContext& context) -> Status
    {
      SyntheticHandover handover;
      return context.ConsumeHandover(handover);
    },
    ErrorCategory::Validation, "state.no_handover"));

  TEST_CHECK(ExpectTickFailure(
    SimulationPhase::Prepare, [](SimulationContext& context) -> Status
    { return context.StageHandover(SyntheticHandover{context.TickIndex(), 1, 5}); }, ErrorCategory::Validation,
    "state.handover_unconsumed"));

  // The RAII guard clears a pending handover on failure so a retry can stage
  // and consume a new handover normally.
  bool skipConsume = true;
  Simulation handoverRetry;
  TEST_OK(handoverRetry.RegisterSystem(
    SimulationPhase::Prepare, "stage", [](SimulationContext& context) -> Status
    { return context.StageHandover(SyntheticHandover{context.TickIndex(), context.TickIndex() + 1u, 3}); }));
  TEST_OK(handoverRetry.RegisterSystem(SimulationPhase::Simulate, "consume",
                                       [&skipConsume](SimulationContext& context) -> Status
                                       {
                                         if (skipConsume)
                                           return Status::Ok();
                                         SyntheticHandover handover;
                                         const Status consumed = context.ConsumeHandover(handover);
                                         if (!consumed)
                                           return consumed;
                                         return context.State().ApplyDelta(handover.value);
                                       }));
  TEST_OK(handoverRetry.Initialize(TestM3Support::MakeFixtureContent("handover_retry_rev"), 0));
  TEST_ERROR(handoverRetry.AdvanceTick(), ErrorCategory::Validation, "state.handover_unconsumed");
  TEST_CHECK(handoverRetry.CurrentTick() == 0u);
  skipConsume = false;
  TEST_OK(handoverRetry.AdvanceTick());
  TEST_CHECK(handoverRetry.CurrentTick() == 1u);
  TEST_CHECK(handoverRetry.State().Counter() == 3);
  return true;
}

Status ConfigureTraceScenario(Simulation& simulation, std::uint64_t seed)
{
  Status status = simulation.AddRNGStream("trace-stream", seed);
  if (!status)
    return status;
  status = simulation.RegisterSystem(SimulationPhase::Prepare, "observe-prepare",
                                     [](SimulationContext& context)
                                     {
                                       context.Observe("prepare", static_cast<std::int64_t>(context.TickIndex()));
                                       return Status::Ok();
                                     });
  if (!status)
    return status;
  status = simulation.RegisterSystem(SimulationPhase::Simulate, "draw",
                                     [](SimulationContext& context) -> Status
                                     {
                                       std::uint64_t draw = 0;
                                       Status step = context.DrawBounded("trace-stream", 6, draw);
                                       if (!step)
                                         return step;
                                       context.Observe("draw", static_cast<std::int64_t>(draw));
                                       return context.State().ApplyDelta(static_cast<std::int64_t>(draw));
                                     });
  if (!status)
    return status;
  return simulation.RegisterSystem(SimulationPhase::Finalize, "observe-finalize",
                                   [](SimulationContext& context)
                                   {
                                     context.Observe("counter", context.State().Counter());
                                     return Status::Ok();
                                   });
}

bool TestTraceConfigurationAndRetention()
{
  Simulation simulation;
  TEST_OK(ConfigureTraceScenario(simulation, 42));
  TEST_OK(simulation.ConfigureTrace(TraceOptions{true, 5}));
  TEST_OK(simulation.Initialize(TestM3Support::MakeFixtureContent("trace_rev"), 0));

  // 12 events are attempted per tick; only 5 are retained (drop-new).
  TEST_OK(simulation.AdvanceTick());
  TEST_CHECK(simulation.Trace().size() == 5u);
  TEST_CHECK(simulation.TraceDropped() == 7u);
  for (std::size_t index = 0; index < 5u; ++index)
    TEST_CHECK(simulation.Trace()[index].sequence == index);
  TEST_CHECK(simulation.Trace()[4].tick == 0u);

  TEST_OK(simulation.AdvanceTick());
  TEST_CHECK(simulation.Trace().size() == 5u);
  TEST_CHECK(simulation.TraceDropped() == 19u);
  TEST_CHECK(simulation.Trace()[4].sequence == 4u);
  TEST_CHECK(simulation.Trace()[4].tick == 0u);

  // ClearTrace clears events and dropped count but preserves sequence and config.
  TEST_OK(simulation.ClearTrace());
  TEST_CHECK(simulation.Trace().empty());
  TEST_CHECK(simulation.TraceDropped() == 0u);
  TEST_CHECK(simulation.GetTraceOptions() == (TraceOptions{true, 5}));
  TEST_OK(simulation.AdvanceTick());
  TEST_CHECK(simulation.Trace().size() == 5u);
  TEST_CHECK(simulation.TraceDropped() == 7u);
  TEST_CHECK(simulation.Trace()[0].sequence == 5u);
  TEST_CHECK(simulation.Trace()[4].sequence == 9u);
  TEST_CHECK(simulation.Trace()[0].tick == 2u);

  // Reconfiguring clears retained events/dropped count without resetting sequence.
  TEST_OK(simulation.ConfigureTrace(TraceOptions{true, 1024}));
  TEST_CHECK(simulation.Trace().empty());
  TEST_CHECK(simulation.TraceDropped() == 0u);
  TEST_OK(simulation.AdvanceTick());
  TEST_CHECK(simulation.Trace().size() == 12u);
  TEST_CHECK(simulation.TraceDropped() == 0u);
  TEST_CHECK(simulation.Trace()[0].sequence == 10u);
  TEST_CHECK(simulation.Trace()[11].sequence == 21u);

  // Disabled tracing retains and emits nothing and never needs trace strings.
  TEST_OK(simulation.ConfigureTrace(TraceOptions{false, 1024}));
  TEST_CHECK(simulation.Trace().empty());
  const std::uint64_t fingerprintBefore = simulation.StateFingerprint();
  SimulationSnapshot beforeDisabledTick;
  TEST_OK(simulation.Snapshot(beforeDisabledTick));
  TEST_OK(simulation.AdvanceTick());
  TEST_CHECK(simulation.Trace().empty());
  TEST_CHECK(simulation.TraceDropped() == 0u);
  TEST_CHECK(simulation.TraceFingerprint() == 0xCBF29CE484222325ULL);
  TEST_CHECK(simulation.StateFingerprint() != fingerprintBefore);
  SimulationSnapshot afterDisabledTick;
  TEST_OK(simulation.Snapshot(afterDisabledTick));
  TEST_CHECK(afterDisabledTick.nextTraceSequence == 22u);
  TEST_CHECK(afterDisabledTick.rngStreams != beforeDisabledTick.rngStreams);

  // Trace config cannot change from inside a tick.
  Simulation reentrant;
  bool configureRefused = false;
  bool clearRefused = false;
  TEST_OK(reentrant.RegisterSystem(SimulationPhase::Simulate, "trace-reentry",
                                   [&reentrant, &configureRefused, &clearRefused](SimulationContext&) -> Status
                                   {
                                     const Status configure = reentrant.ConfigureTrace(TraceOptions{false, 0});
                                     configureRefused =
                                       !configure && configure.Diagnostics().front().code == "simulation.reentrant";
                                     const Status clear = reentrant.ClearTrace();
                                     clearRefused =
                                       !clear && clear.Diagnostics().front().code == "simulation.reentrant";
                                     return Status::Ok();
                                   }));
  TEST_OK(reentrant.Initialize(TestM3Support::MakeFixtureContent("trace_reentry_rev"), 0));
  TEST_OK(reentrant.AdvanceTick());
  TEST_CHECK(configureRefused);
  TEST_CHECK(clearRefused);
  TEST_CHECK(!reentrant.GetTraceOptions().enabled);
  TEST_CHECK(reentrant.Trace().empty());
  return true;
}

bool TestTraceSemanticEquivalence()
{
  auto run = [](Simulation& simulation, TraceOptions options)
  {
    const Status status = ConfigureTraceScenario(simulation, 99);
    if (!status)
      return status;
    const Status configured = simulation.ConfigureTrace(options);
    if (!configured)
      return configured;
    const Status initialized = simulation.Initialize(TestM3Support::MakeFixtureContent("trace_equivalence"), 3);
    if (!initialized)
      return initialized;
    for (int tick = 0; tick < 4; ++tick)
    {
      const Status advanced = simulation.AdvanceTick();
      if (!advanced)
        return advanced;
    }
    return Status::Ok();
  };

  Simulation disabled;
  Simulation enabled;
  Simulation bounded;
  Simulation cleared;
  TEST_OK(run(disabled, TraceOptions{false, 64}));
  TEST_OK(run(enabled, TraceOptions{true, 0}));
  TEST_OK(run(bounded, TraceOptions{true, 1}));
  TEST_OK(run(cleared, TraceOptions{true, 1024}));
  TEST_OK(cleared.ClearTrace());

  TEST_CHECK(disabled.Trace().empty());
  TEST_CHECK(disabled.TraceDropped() == 0u);
  TEST_CHECK(enabled.Trace().size() == 48u);
  TEST_CHECK(bounded.Trace().size() == 1u);
  TEST_CHECK(bounded.TraceDropped() == 47u);
  TEST_CHECK(cleared.Trace().empty());

  TEST_CHECK(disabled.StateFingerprint() == enabled.StateFingerprint());
  TEST_CHECK(disabled.StateFingerprint() == bounded.StateFingerprint());
  TEST_CHECK(disabled.StateFingerprint() == cleared.StateFingerprint());
  TEST_CHECK(disabled.Entities().Capture() == enabled.Entities().Capture());
  TEST_CHECK(disabled.Entities().Capture() == bounded.Entities().Capture());

  SimulationSnapshot disabledSnapshot;
  SimulationSnapshot enabledSnapshot;
  SimulationSnapshot boundedSnapshot;
  TEST_OK(disabled.Snapshot(disabledSnapshot));
  TEST_OK(enabled.Snapshot(enabledSnapshot));
  TEST_OK(bounded.Snapshot(boundedSnapshot));
  TEST_CHECK(disabledSnapshot.nextTraceSequence == 0u);
  TEST_CHECK(enabledSnapshot.nextTraceSequence == 48u);
  TEST_CHECK(boundedSnapshot.nextTraceSequence == 1u);
  TEST_CHECK(disabledSnapshot.contentRevision == enabledSnapshot.contentRevision);
  TEST_CHECK(disabledSnapshot.completedTicks == enabledSnapshot.completedTicks);
  TEST_CHECK(disabledSnapshot.paused == enabledSnapshot.paused);
  TEST_CHECK(disabledSnapshot.entities == enabledSnapshot.entities);
  TEST_CHECK(disabledSnapshot.rngStreams == enabledSnapshot.rngStreams);
  TEST_CHECK(disabledSnapshot.state == enabledSnapshot.state);
  TEST_CHECK(disabledSnapshot.entities == boundedSnapshot.entities);
  TEST_CHECK(disabledSnapshot.rngStreams == boundedSnapshot.rngStreams);
  TEST_CHECK(disabledSnapshot.state == boundedSnapshot.state);
  return true;
}

Status ConfigureFailureScenario(Simulation& simulation, bool& failReturned, bool& failThrow)
{
  Status status = simulation.AddRNGStream("failure-stream", 99);
  if (!status)
    return status;

  status = simulation.RegisterSystem(SimulationPhase::Prepare, "prepare",
                                     [](SimulationContext& context) -> Status
                                     {
                                       const Tick tick = context.TickIndex();
                                       Status step = context.StageHandover(SyntheticHandover{tick, tick + 1, 7});
                                       if (!step)
                                         return step;
                                       EntityID entity;
                                       step = context.Entities().Create(entity);
                                       if (!step)
                                         return step;
                                       step = context.Entities().SetPayload(entity, EntityPayload{11, 22});
                                       if (!step)
                                         return step;
                                       return context.State().ApplyDelta(5);
                                     });
  if (!status)
    return status;

  status = simulation.RegisterSystem(SimulationPhase::Simulate, "simulate",
                                     [&failReturned, &failThrow](SimulationContext& context) -> Status
                                     {
                                       SyntheticHandover handover;
                                       Status step = context.ConsumeHandover(handover);
                                       if (!step)
                                         return step;
                                       step = context.State().ApplyDelta(handover.value);
                                       if (!step)
                                         return step;
                                       std::uint64_t draw = 0;
                                       step = context.DrawU64("failure-stream", draw);
                                       if (!step)
                                         return step;
                                       context.Observe("counter", context.State().Counter());
                                       if (failThrow)
                                         throw std::runtime_error("injected exception after mutation");
                                       if (failReturned)
                                         return Status::Error(ErrorCategory::Validation, "test.injected_failure",
                                                              "Injected failure after mutation");
                                       return Status::Ok();
                                     });
  if (!status)
    return status;

  return simulation.RegisterSystem(SimulationPhase::Finalize, "observe-final",
                                   [](SimulationContext& context)
                                   {
                                     context.Observe("final_counter", context.State().Counter());
                                     return Status::Ok();
                                   });
}

bool TestFailureContractAndRetry()
{
  // Control successful run with tracing explicitly enabled.
  auto prepare = [](Simulation& simulation, bool& failReturned, bool& failThrow)
  {
    const Status configured = simulation.ConfigureTrace(TraceOptions{true, 0});
    if (!configured)
      return configured;
    const Status scenario = ConfigureFailureScenario(simulation, failReturned, failThrow);
    if (!scenario)
      return scenario;
    return simulation.Initialize(TestM3Support::MakeFixtureContent("failure_rev"), 0);
  };

  bool controlReturn = false;
  bool controlThrow = false;
  Simulation control;
  TEST_OK(prepare(control, controlReturn, controlThrow));
  const std::uint64_t initialFingerprint = control.StateFingerprint();
  const std::size_t fullTickTraceEvents = 13u;
  TEST_OK(control.AdvanceTick());
  SimulationSnapshot controlSnapshot;
  TEST_OK(control.Snapshot(controlSnapshot));
  const std::vector<TraceEvent> controlTrace = control.Trace();
  const std::uint64_t controlFingerprint = control.StateFingerprint();
  TEST_CHECK(control.State().Counter() == 12);
  TEST_CHECK(control.State().Updates() == 2);
  TEST_CHECK(control.Entities().AliveCount() == 1);
  TEST_CHECK(control.Trace().size() == fullTickTraceEvents);

  // Returned system failures retain partial semantic/trace mutations, do not
  // advance the clock and clear active execution/pending handover via RAII.
  bool failReturned = true;
  bool failThrow = false;
  Simulation returnedFailure;
  TEST_OK(prepare(returnedFailure, failReturned, failThrow));
  SimulationSnapshot beforeFailure;
  TEST_OK(returnedFailure.Snapshot(beforeFailure));
  TEST_ERROR(returnedFailure.AdvanceTick(), ErrorCategory::Validation, "test.injected_failure");
  TEST_CHECK(returnedFailure.CurrentTick() == 0u);
  TEST_CHECK(returnedFailure.IsRunning());
  TEST_CHECK(returnedFailure.State().Counter() == 12);
  TEST_CHECK(returnedFailure.State().Updates() == 2);
  TEST_CHECK(returnedFailure.Entities().AliveCount() == 1);
  const EntityID partialEntity = returnedFailure.Entities().AliveEntities().front();
  EntityPayload payload;
  TEST_OK(returnedFailure.Entities().GetPayload(partialEntity, payload));
  TEST_CHECK(payload == (EntityPayload{11, 22}));
  TEST_CHECK(!returnedFailure.Trace().empty());
  TEST_CHECK(returnedFailure.Trace().size() < fullTickTraceEvents);
  TEST_CHECK(returnedFailure.Trace().back().kind == TraceEventKind::Observation);
  SimulationSnapshot afterFailure;
  TEST_OK(returnedFailure.Snapshot(afterFailure));
  TEST_CHECK(afterFailure.rngStreams != beforeFailure.rngStreams);

  // The simulation remains usable after a returned failure: continuation from
  // the retained partial state succeeds without a hidden rollback.
  failReturned = false;
  TEST_OK(returnedFailure.AdvanceTick());
  TEST_CHECK(returnedFailure.CurrentTick() == 1u);
  TEST_CHECK(returnedFailure.State().Counter() == 24);
  TEST_CHECK(returnedFailure.State().Updates() == 4);
  TEST_CHECK(returnedFailure.Entities().AliveCount() == 2);
  TEST_CHECK(returnedFailure.Entities().IsAlive(partialEntity));

  // Explicit snapshot restoration recovers the pre-failure semantic state.
  bool restoreReturn = true;
  bool restoreThrow = false;
  Simulation recovered;
  TEST_OK(prepare(recovered, restoreReturn, restoreThrow));
  SimulationSnapshot preFailure;
  TEST_OK(recovered.Snapshot(preFailure));
  TEST_ERROR(recovered.AdvanceTick(), ErrorCategory::Validation, "test.injected_failure");
  TEST_CHECK(recovered.State().Counter() == 12);
  TEST_OK(recovered.Restore(preFailure));
  TEST_CHECK(recovered.CurrentTick() == 0u);
  TEST_CHECK(recovered.State().Counter() == 0);
  TEST_CHECK(recovered.State().Updates() == 0);
  TEST_CHECK(recovered.Entities().AliveCount() == 0);
  TEST_CHECK(recovered.Trace().empty());
  TEST_CHECK(recovered.StateFingerprint() == initialFingerprint);
  restoreReturn = false;
  TEST_OK(recovered.AdvanceTick());
  SimulationSnapshot recoveredSnapshot;
  TEST_OK(recovered.Snapshot(recoveredSnapshot));
  TEST_CHECK(recoveredSnapshot == controlSnapshot);
  TEST_CHECK(recovered.Trace() == controlTrace);
  TEST_CHECK(recovered.StateFingerprint() == controlFingerprint);

  // Thrown exceptions propagate, retain partial mutations, and RAII clears
  // active execution so the simulation can continue.
  bool throwReturn = false;
  bool throwThrow = true;
  Simulation thrown;
  TEST_OK(prepare(thrown, throwReturn, throwThrow));
  bool caught = false;
  try
  {
    static_cast<void>(thrown.AdvanceTick());
  }
  catch (const std::runtime_error&)
  {
    caught = true;
  }
  TEST_CHECK(caught);
  TEST_CHECK(thrown.CurrentTick() == 0u);
  TEST_CHECK(thrown.IsRunning());
  TEST_CHECK(thrown.State().Counter() == 12);
  TEST_CHECK(thrown.Entities().AliveCount() == 1);
  TEST_CHECK(!thrown.Trace().empty());
  throwThrow = false;
  TEST_OK(thrown.AdvanceTick());
  TEST_CHECK(thrown.CurrentTick() == 1u);
  TEST_CHECK(thrown.State().Counter() == 24);
  TEST_CHECK(thrown.Entities().AliveCount() == 2);

  // Invalid restore validation occurs before mutation: existing state and
  // handles remain intact.
  SimulationSnapshot invalidControl = controlSnapshot;
  invalidControl.entities.version = CT::Sim::EntitySnapshotVersion + 1u;
  const EntityID liveHandle = control.Entities().AliveEntities().front();
  const std::uint64_t beforeInvalidFingerprint = control.StateFingerprint();
  const std::vector<TraceEvent> beforeInvalidTrace = control.Trace();
  TEST_ERROR(control.Restore(invalidControl), ErrorCategory::Validation, "entity.invalid_snapshot");
  TEST_CHECK(control.StateFingerprint() == beforeInvalidFingerprint);
  TEST_CHECK(control.Trace() == beforeInvalidTrace);
  TEST_CHECK(control.Entities().IsAlive(liveHandle));
  return true;
}

bool TestOverflowAndReentrancy()
{
  Simulation overflow;
  TEST_OK(overflow.Initialize(TestM3Support::MakeFixtureContent("overflow_rev"), 0));
  SimulationSnapshot snapshot;
  TEST_OK(overflow.Snapshot(snapshot));
  snapshot.completedTicks = CT::Sim::MaxTick;
  TEST_OK(overflow.Restore(snapshot));
  SimulationSnapshot beforeFailedAdvance;
  TEST_OK(overflow.Snapshot(beforeFailedAdvance));
  const std::uint64_t fingerprintBefore = overflow.StateFingerprint();
  TEST_ERROR(overflow.AdvanceTick(), ErrorCategory::ResourceExhausted, "time.tick_overflow");
  SimulationSnapshot afterFailedAdvance;
  TEST_OK(overflow.Snapshot(afterFailedAdvance));
  TEST_CHECK(afterFailedAdvance == beforeFailedAdvance);
  TEST_CHECK(overflow.StateFingerprint() == fingerprintBefore);
  TEST_CHECK(overflow.Trace().empty());

  bool attempt = true;
  Simulation reentrant;
  TEST_OK(reentrant.RegisterSystem(SimulationPhase::Prepare, "nested",
                                   [&reentrant, &attempt](SimulationContext&) -> Status
                                   {
                                     if (!attempt)
                                       return Status::Ok();
                                     attempt = false;
                                     return reentrant.AdvanceTick();
                                   }));
  TEST_OK(reentrant.Initialize(TestM3Support::MakeFixtureContent("reentrant_rev"), 0));
  TEST_ERROR(reentrant.AdvanceTick(), ErrorCategory::Refused, "simulation.reentrant");
  TEST_CHECK(reentrant.CurrentTick() == 0u);
  TEST_CHECK(reentrant.Trace().empty());
  // RAII cleared execution state; a later tick is accepted.
  TEST_OK(reentrant.AdvanceTick());
  TEST_CHECK(reentrant.CurrentTick() == 1u);

  bool pauseAttempt = true;
  Simulation reentrantPause;
  TEST_OK(reentrantPause.RegisterSystem(SimulationPhase::Simulate, "nested-pause",
                                        [&reentrantPause, &pauseAttempt](SimulationContext&) -> Status
                                        {
                                          if (!pauseAttempt)
                                            return Status::Ok();
                                          pauseAttempt = false;
                                          return reentrantPause.Pause();
                                        }));
  TEST_OK(reentrantPause.Initialize(TestM3Support::MakeFixtureContent("reentrant_pause_rev"), 0));
  TEST_ERROR(reentrantPause.AdvanceTick(), ErrorCategory::Refused, "simulation.reentrant");
  TEST_CHECK(reentrantPause.CurrentTick() == 0u);
  TEST_CHECK(!reentrantPause.IsPaused());
  TEST_CHECK(reentrantPause.Trace().empty());
  TEST_OK(reentrantPause.AdvanceTick());
  TEST_CHECK(reentrantPause.CurrentTick() == 1u);
  TEST_OK(reentrantPause.Pause());
  TEST_CHECK(reentrantPause.IsPaused());
  return true;
}

} // namespace

int main()
{
  if (!TestLogicalClockAndLifecycle())
    return 1;
  if (!TestRegistrationAndPhaseOrder())
    return 2;
  if (!TestHandoverContract())
    return 3;
  if (!TestTraceConfigurationAndRetention())
    return 4;
  if (!TestTraceSemanticEquivalence())
    return 5;
  if (!TestFailureContractAndRetry())
    return 6;
  if (!TestOverflowAndReentrancy())
    return 7;
  return 0;
}
