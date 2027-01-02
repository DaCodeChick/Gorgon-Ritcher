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

using CT::Core::ErrorCategory;
using CT::Core::Status;
using CT::Sim::EntityID;
using CT::Sim::EntityPayload;
using CT::Sim::Simulation;
using CT::Sim::SimulationContext;
using CT::Sim::SimulationPhase;
using CT::Sim::SimulationSnapshot;
using CT::Sim::SyntheticHandover;
using CT::Sim::TraceEvent;
using CT::Sim::TraceEventKind;
using CT::Sim::TraceOptions;

Status ConfigureScenario(Simulation& simulation, std::uint64_t seed)
{
  Status status = simulation.AddRNGStream("field", seed);
  if (!status)
    return status;
  status = simulation.AddRNGStream("battle", seed ^ 0xA5A5A5A5A5A5A5A5ULL);
  if (!status)
    return status;

  status = simulation.RegisterSystem(SimulationPhase::Prepare, "stage",
                                     [](SimulationContext& context) -> Status
                                     {
                                       const std::uint64_t tick = context.TickIndex();
                                       const std::int64_t delta = (tick % 3u == 0u) ? 4 : ((tick % 3u == 1u) ? -1 : 2);
                                       return context.StageHandover(SyntheticHandover{tick, tick + 1u, delta});
                                     });
  if (!status)
    return status;

  status = simulation.RegisterSystem(
    SimulationPhase::Simulate, "apply",
    [](SimulationContext& context) -> Status
    {
      SyntheticHandover handover;
      Status step = context.ConsumeHandover(handover);
      if (!step)
        return step;
      step = context.State().ApplyDelta(handover.value);
      if (!step)
        return step;

      std::uint64_t fieldDraw = 0;
      step = context.DrawBounded("field", 6, fieldDraw);
      if (!step)
        return step;
      std::uint64_t battleDraw = 0;
      step = context.DrawBounded("battle", 4, battleDraw);
      if (!step)
        return step;
      step = context.State().ApplyDelta(static_cast<std::int64_t>(fieldDraw) - static_cast<std::int64_t>(battleDraw));
      if (!step)
        return step;

      const std::uint64_t tick = context.TickIndex();
      if (tick % 3u == 2u)
      {
        const auto alive = context.Entities().AliveEntities();
        if (!alive.empty())
        {
          step = context.Entities().Destroy(alive.back());
          if (!step)
            return step;
        }
      }
      else
      {
        EntityID created;
        step = context.Entities().Create(created);
        if (!step)
          return step;
        const EntityPayload payload{handover.sequence,
                                    static_cast<std::int64_t>(fieldDraw) * 10 + static_cast<std::int64_t>(battleDraw)};
        step = context.Entities().SetPayload(created, payload);
        if (!step)
          return step;
      }

      context.Observe("counter", context.State().Counter());
      context.Observe("alive", static_cast<std::int64_t>(context.Entities().AliveCount()));
      context.Observe("field_draw", static_cast<std::int64_t>(fieldDraw));
      context.Observe("battle_draw", static_cast<std::int64_t>(battleDraw));
      return Status::Ok();
    });
  if (!status)
    return status;

  return simulation.RegisterSystem(
    SimulationPhase::Finalize, "observe",
    [](SimulationContext& context) -> Status
    {
      context.Observe("state_counter", context.State().Counter());
      context.Observe("state_updates", static_cast<std::int64_t>(context.State().Updates()));
      context.Observe("entity_count", static_cast<std::int64_t>(context.Entities().AliveCount()));
      return Status::Ok();
    });
}

Status PrepareSimulation(Simulation& simulation, std::uint64_t seed, TraceOptions traceOptions = TraceOptions{true, 0})
{
  const Status configured = simulation.ConfigureTrace(traceOptions);
  if (!configured)
    return configured;
  const Status status = ConfigureScenario(simulation, seed);
  if (!status)
    return status;
  return simulation.Initialize(TestM3Support::MakeFixtureContent("synthetic_m2_repro_v1"), 10);
}

Status RunTicks(Simulation& simulation, std::uint64_t ticks)
{
  for (std::uint64_t index = 0; index < ticks; ++index)
  {
    const Status status = simulation.AdvanceTick();
    if (!status)
      return status;
  }
  return Status::Ok();
}

bool TestRepeatabilityAndFingerprints()
{
  Simulation first;
  Simulation second;
  TEST_OK(PrepareSimulation(first, 123));
  TEST_OK(PrepareSimulation(second, 123));
  TEST_OK(RunTicks(first, 6));
  TEST_OK(RunTicks(second, 6));

  TEST_CHECK(first.CurrentTick() == 6);
  TEST_CHECK(second.CurrentTick() == 6);
  TEST_CHECK(first.Trace() == second.Trace());
  TEST_CHECK(first.TraceText() == second.TraceText());
  TEST_CHECK(first.TraceFingerprint() == second.TraceFingerprint());
  TEST_CHECK(first.StateFingerprint() == second.StateFingerprint());
  TEST_CHECK(first.State().Counter() == second.State().Counter());
  TEST_CHECK(first.State().Updates() == second.State().Updates());
  TEST_CHECK(first.Entities().Capture() == second.Entities().Capture());

  // Runtime owner tokens differ between stores even when canonical state matches.
  const EntityID firstHandle = first.Entities().AliveEntities().front();
  TEST_CHECK(first.Entities().IsAlive(firstHandle));
  TEST_CHECK(!second.Entities().IsAlive(firstHandle));

  SimulationSnapshot firstSnapshot;
  SimulationSnapshot secondSnapshot;
  TEST_OK(first.Snapshot(firstSnapshot));
  TEST_OK(second.Snapshot(secondSnapshot));
  TEST_CHECK(firstSnapshot == secondSnapshot);

  bool sawFieldDraw = false;
  bool sawBattleDraw = false;
  bool sawHandover = false;
  for (const TraceEvent& event : first.Trace())
  {
    if (event.kind == TraceEventKind::RNGDraw && event.label == "field:bounded:6")
      sawFieldDraw = true;
    if (event.kind == TraceEventKind::RNGDraw && event.label == "battle:bounded:4")
      sawBattleDraw = true;
    if (event.kind == TraceEventKind::HandoverConsumed)
      sawHandover = true;
  }
  TEST_CHECK(sawFieldDraw);
  TEST_CHECK(sawBattleDraw);
  TEST_CHECK(sawHandover);

  Simulation differentSeed;
  TEST_OK(PrepareSimulation(differentSeed, 124));
  TEST_OK(RunTicks(differentSeed, 6));
  TEST_CHECK(differentSeed.StateFingerprint() != first.StateFingerprint());
  TEST_CHECK(differentSeed.Trace() != first.Trace());
  return true;
}

bool TestPauseInvariance()
{
  Simulation baseline;
  TEST_OK(PrepareSimulation(baseline, 42));
  TEST_OK(RunTicks(baseline, 4));
  SimulationSnapshot baselineSnapshot;
  TEST_OK(baseline.Snapshot(baselineSnapshot));
  const std::vector<TraceEvent> baselineTrace = baseline.Trace();
  const std::uint64_t baselineFingerprint = baseline.StateFingerprint();

  Simulation paused;
  TEST_OK(PrepareSimulation(paused, 42));
  TEST_OK(RunTicks(paused, 2));
  TEST_OK(paused.Pause());
  const std::size_t pausedTraceSize = paused.Trace().size();
  const std::uint64_t pausedFingerprint = paused.StateFingerprint();
  TEST_ERROR(paused.AdvanceTick(), ErrorCategory::Refused, "simulation.paused");
  TEST_CHECK(paused.CurrentTick() == 2);
  TEST_CHECK(paused.Trace().size() == pausedTraceSize);
  TEST_CHECK(paused.StateFingerprint() == pausedFingerprint);
  TEST_OK(paused.Resume());
  TEST_OK(RunTicks(paused, 2));

  SimulationSnapshot pausedSnapshot;
  TEST_OK(paused.Snapshot(pausedSnapshot));
  TEST_CHECK(pausedSnapshot == baselineSnapshot);
  TEST_CHECK(paused.Trace() == baselineTrace);
  TEST_CHECK(paused.StateFingerprint() == baselineFingerprint);
  return true;
}

bool TestSnapshotReplayAndRestoreBoundaries()
{
  Simulation simulation;
  TEST_OK(PrepareSimulation(simulation, 777));
  TEST_OK(RunTicks(simulation, 3));
  SimulationSnapshot snapshotAtThree;
  TEST_OK(simulation.Snapshot(snapshotAtThree));
  const std::uint64_t fingerprintAtThree = simulation.StateFingerprint();
  const std::uint64_t nextSequence = snapshotAtThree.nextTraceSequence;
  TEST_CHECK(simulation.Entities().AliveCount() > 0u);
  const EntityID handleAtThree = simulation.Entities().AliveEntities().front();
  TEST_CHECK(simulation.Entities().IsAlive(handleAtThree));

  TEST_OK(RunTicks(simulation, 2));
  SimulationSnapshot snapshotAtFive;
  TEST_OK(simulation.Snapshot(snapshotAtFive));
  std::vector<TraceEvent> continuation;
  for (const TraceEvent& event : simulation.Trace())
    if (event.sequence >= nextSequence)
      continuation.push_back(event);
  TEST_CHECK(!continuation.empty());
  TEST_CHECK(simulation.StateFingerprint() != fingerprintAtThree);
  const EntityID futureHandle = simulation.Entities().AliveEntities().back();
  TEST_CHECK(simulation.Entities().IsAlive(futureHandle));

  // Restoring an earlier snapshot invalidates every handle issued before the
  // restore, including handles issued after the snapshot was captured.
  TEST_OK(simulation.Restore(snapshotAtThree));
  TEST_CHECK(simulation.CurrentTick() == 3);
  TEST_CHECK(simulation.Trace().empty());
  SimulationSnapshot restoredSnapshot;
  TEST_OK(simulation.Snapshot(restoredSnapshot));
  TEST_CHECK(restoredSnapshot == snapshotAtThree);
  TEST_CHECK(simulation.StateFingerprint() == fingerprintAtThree);
  TEST_CHECK(simulation.Entities().Capture() == snapshotAtThree.entities);
  TEST_CHECK(!simulation.Entities().IsAlive(handleAtThree));
  TEST_CHECK(!simulation.Entities().IsAlive(futureHandle));
  TEST_CHECK(simulation.Entities().AliveCount() > 0u);
  const EntityID restoredHandle = simulation.Entities().AliveEntities().front();
  TEST_CHECK(simulation.Entities().IsAlive(restoredHandle));
  TEST_CHECK(restoredHandle != handleAtThree);

  TEST_OK(RunTicks(simulation, 2));
  TEST_CHECK(simulation.Trace() == continuation);
  SimulationSnapshot replaySnapshot;
  TEST_OK(simulation.Snapshot(replaySnapshot));
  TEST_CHECK(replaySnapshot == snapshotAtFive);
  TEST_CHECK(!simulation.Entities().IsAlive(handleAtThree));
  TEST_CHECK(!simulation.Entities().IsAlive(futureHandle));

  const std::uint64_t fingerprintBefore = simulation.StateFingerprint();
  const std::vector<TraceEvent> traceBefore = simulation.Trace();
  const EntityID currentHandle = simulation.Entities().AliveEntities().front();
  SimulationSnapshot bad = snapshotAtFive;
  bad.contentRevision = "different-content";
  TEST_ERROR(simulation.Restore(bad), ErrorCategory::Validation, "snapshot.content_mismatch");
  TEST_CHECK(simulation.StateFingerprint() == fingerprintBefore);
  TEST_CHECK(simulation.Trace() == traceBefore);
  TEST_CHECK(simulation.Entities().IsAlive(currentHandle));

  bad = snapshotAtFive;
  bad.rngStreams[0].seed ^= 1u;
  TEST_ERROR(simulation.Restore(bad), ErrorCategory::Validation, "rng.snapshot_mismatch");
  TEST_CHECK(simulation.StateFingerprint() == fingerprintBefore);
  TEST_CHECK(simulation.Trace() == traceBefore);
  TEST_CHECK(simulation.Entities().IsAlive(currentHandle));

  bad = snapshotAtFive;
  bad.entities.version = CT::Sim::EntitySnapshotVersion + 1u;
  TEST_ERROR(simulation.Restore(bad), ErrorCategory::Validation, "entity.invalid_snapshot");
  TEST_CHECK(simulation.StateFingerprint() == fingerprintBefore);
  TEST_CHECK(simulation.Trace() == traceBefore);
  TEST_CHECK(simulation.Entities().IsAlive(currentHandle));

  TEST_OK(simulation.Restore(snapshotAtFive));
  TEST_CHECK(simulation.Trace().empty());
  TEST_CHECK(simulation.StateFingerprint() == fingerprintBefore);
  TEST_CHECK(!simulation.Entities().IsAlive(currentHandle));

  Simulation baseTwo;
  TEST_OK(PrepareSimulation(baseTwo, 5));
  TEST_OK(RunTicks(baseTwo, 2));
  SimulationSnapshot baseTwoSnapshot;
  TEST_OK(baseTwo.Snapshot(baseTwoSnapshot));

  Simulation paused;
  TEST_OK(PrepareSimulation(paused, 5));
  TEST_OK(RunTicks(paused, 1));
  TEST_OK(paused.Pause());
  SimulationSnapshot pausedSnapshot;
  TEST_OK(paused.Snapshot(pausedSnapshot));
  TEST_CHECK(pausedSnapshot.paused);
  TEST_ERROR(paused.AdvanceTick(), ErrorCategory::Refused, "simulation.paused");
  TEST_OK(paused.Restore(pausedSnapshot));
  TEST_CHECK(paused.IsPaused());
  TEST_ERROR(paused.AdvanceTick(), ErrorCategory::Refused, "simulation.paused");
  TEST_OK(paused.Resume());
  TEST_OK(RunTicks(paused, 1));
  SimulationSnapshot pausedFinal;
  TEST_OK(paused.Snapshot(pausedFinal));
  TEST_CHECK(pausedFinal == baseTwoSnapshot);
  return true;
}

bool TestTraceEnabledDisabledSemanticEquivalence()
{
  Simulation enabled;
  Simulation disabled;
  Simulation bounded;
  TEST_OK(PrepareSimulation(enabled, 31, TraceOptions{true, 0}));
  TEST_OK(PrepareSimulation(disabled, 31, TraceOptions{false, 1024}));
  TEST_OK(PrepareSimulation(bounded, 31, TraceOptions{true, 2}));
  TEST_OK(RunTicks(enabled, 6));
  TEST_OK(RunTicks(disabled, 6));
  TEST_OK(RunTicks(bounded, 6));

  TEST_CHECK(!disabled.GetTraceOptions().enabled);
  TEST_CHECK(disabled.Trace().empty());
  TEST_CHECK(disabled.TraceDropped() == 0u);
  TEST_CHECK(disabled.TraceFingerprint() == 0xCBF29CE484222325ULL);
  TEST_CHECK(!enabled.Trace().empty());
  TEST_CHECK(enabled.TraceDropped() == 0u);
  TEST_CHECK(bounded.Trace().size() == 2u);
  TEST_CHECK(bounded.TraceDropped() > 0u);
  TEST_CHECK(bounded.Trace()[0].sequence == 0u);
  TEST_CHECK(bounded.Trace()[1].sequence == 1u);

  // Trace configuration and bounded retention must not alter semantic state,
  // entity records, RNG progression or semantic state fingerprints.
  TEST_CHECK(enabled.StateFingerprint() == disabled.StateFingerprint());
  TEST_CHECK(enabled.StateFingerprint() == bounded.StateFingerprint());
  TEST_CHECK(enabled.Entities().Capture() == disabled.Entities().Capture());
  TEST_CHECK(enabled.Entities().Capture() == bounded.Entities().Capture());
  TEST_CHECK(enabled.RNG().Capture() == disabled.RNG().Capture());
  TEST_CHECK(enabled.RNG().Capture() == bounded.RNG().Capture());
  TEST_CHECK(enabled.State().Capture() == disabled.State().Capture());
  TEST_CHECK(enabled.TraceFingerprint() != disabled.TraceFingerprint());

  SimulationSnapshot enabledSnapshot;
  SimulationSnapshot disabledSnapshot;
  SimulationSnapshot boundedSnapshot;
  TEST_OK(enabled.Snapshot(enabledSnapshot));
  TEST_OK(disabled.Snapshot(disabledSnapshot));
  TEST_OK(bounded.Snapshot(boundedSnapshot));
  TEST_CHECK(enabledSnapshot.contentRevision == disabledSnapshot.contentRevision);
  TEST_CHECK(enabledSnapshot.completedTicks == disabledSnapshot.completedTicks);
  TEST_CHECK(enabledSnapshot.paused == disabledSnapshot.paused);
  TEST_CHECK(enabledSnapshot.entities == disabledSnapshot.entities);
  TEST_CHECK(enabledSnapshot.rngStreams == disabledSnapshot.rngStreams);
  TEST_CHECK(enabledSnapshot.state == disabledSnapshot.state);
  TEST_CHECK(enabledSnapshot.contentRevision == boundedSnapshot.contentRevision);
  TEST_CHECK(enabledSnapshot.completedTicks == boundedSnapshot.completedTicks);
  TEST_CHECK(enabledSnapshot.entities == boundedSnapshot.entities);
  TEST_CHECK(enabledSnapshot.rngStreams == boundedSnapshot.rngStreams);
  TEST_CHECK(enabledSnapshot.state == boundedSnapshot.state);
  TEST_CHECK(disabledSnapshot.nextTraceSequence == 0u);
  TEST_CHECK(enabledSnapshot.nextTraceSequence == static_cast<std::uint64_t>(enabled.Trace().size()));
  TEST_CHECK(boundedSnapshot.nextTraceSequence == 2u);
  return true;
}

} // namespace

int main()
{
  if (!TestRepeatabilityAndFingerprints())
    return 1;
  if (!TestPauseInvariance())
    return 2;
  if (!TestSnapshotReplayAndRestoreBoundaries())
    return 3;
  if (!TestTraceEnabledDisabledSemanticEquivalence())
    return 4;
  return 0;
}
