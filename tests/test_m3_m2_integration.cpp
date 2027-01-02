#include "test_m3_common.hpp"
#include "test_m3_support.hpp"

#include <ct/content/resolved_content.hpp>
#include <ct/sim/entity_store.hpp>
#include <ct/sim/simulation.hpp>
#include <ct/sim/trace.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace
{

using CT::Content::ResolvedContent;
using CT::Core::ErrorCategory;
using CT::Core::Status;
using CT::Sim::EntityID;
using CT::Sim::EntityPayload;
using CT::Sim::Simulation;
using CT::Sim::SimulationContext;
using CT::Sim::SimulationPhase;
using CT::Sim::SimulationSnapshot;
using CT::Sim::SyntheticHandover;
using CT::Sim::TraceOptions;
using TestM3Support::MakeFixtureContent;

void RegisterDeterministicScenario(Simulation& simulation, std::uint64_t seed)
{
  TestM3Support::RequireOk(simulation.AddRNGStream("alpha", seed), "add alpha stream");
  TestM3Support::RequireOk(simulation.AddRNGStream("beta", seed ^ 0x9E3779B97F4A7C15ULL), "add beta stream");
  TestM3Support::RequireOk(simulation.RegisterSystem(SimulationPhase::Prepare, "stage",
                                                     [](SimulationContext& context) -> Status
                                                     {
                                                       const std::uint64_t tick = context.TickIndex();
                                                       const std::int64_t delta = (tick % 3u == 0u) ? 2 : -1;
                                                       return context.StageHandover(
                                                         SyntheticHandover{tick, tick + 1u, delta});
                                                     }),
                           "register stage system");
  TestM3Support::RequireOk(
    simulation.RegisterSystem(
      SimulationPhase::Simulate, "simulate",
      [](SimulationContext& context) -> Status
      {
        SyntheticHandover handover;
        Status step = context.ConsumeHandover(handover);
        if (!step)
          return step;
        step = context.State().ApplyDelta(handover.value);
        if (!step)
          return step;
        std::uint64_t alphaDraw = 0;
        step = context.DrawBounded("alpha", 6, alphaDraw);
        if (!step)
          return step;
        std::uint64_t betaDraw = 0;
        step = context.DrawBounded("beta", 4, betaDraw);
        if (!step)
          return step;
        step = context.State().ApplyDelta(static_cast<std::int64_t>(alphaDraw) - static_cast<std::int64_t>(betaDraw));
        if (!step)
          return step;

        EntityID entity;
        step = context.Entities().Create(entity);
        if (!step)
          return step;
        step = context.Entities().SetPayload(
          entity, EntityPayload{context.TickIndex(), static_cast<std::int64_t>(alphaDraw * 10u + betaDraw)});
        if (!step)
          return step;
        context.Observe("integration_tick", static_cast<std::int64_t>(context.TickIndex()));
        context.Observe("integration_alpha", static_cast<std::int64_t>(alphaDraw));
        return Status::Ok();
      }),
    "register simulate system");
  TestM3Support::RequireOk(
    simulation.RegisterSystem(SimulationPhase::Finalize, "observe",
                              [](SimulationContext& context) -> Status
                              {
                                context.Observe("integration_counter", context.State().Counter());
                                context.Observe("integration_entities",
                                                static_cast<std::int64_t>(context.Entities().AliveCount()));
                                return Status::Ok();
                              }),
    "register finalize system");
}

bool TestBoundContentTickTraceAndLifetime()
{
  std::weak_ptr<const ResolvedContent> observer;
  std::string expectedRevision;
  {
    std::shared_ptr<const ResolvedContent> content = MakeFixtureContent("m2_integration");
    observer = content;
    expectedRevision = content->Revision();

    std::vector<int> phaseOrder;
    Simulation simulation;
    TEST_CHECK(simulation.ResolvedContent() == nullptr);
    TEST_OK(simulation.AddRNGStream("integration", 12345));
    TEST_OK(simulation.RegisterSystem(SimulationPhase::Prepare, "record-prepare",
                                      [&phaseOrder](SimulationContext& context) -> Status
                                      {
                                        phaseOrder.push_back(0);
                                        return context.StageHandover(
                                          SyntheticHandover{context.TickIndex(), context.TickIndex() + 1u, 2});
                                      }));
    TEST_OK(simulation.RegisterSystem(SimulationPhase::Simulate, "record-simulate",
                                      [&phaseOrder](SimulationContext& context) -> Status
                                      {
                                        phaseOrder.push_back(1);
                                        SyntheticHandover handover;
                                        Status step = context.ConsumeHandover(handover);
                                        if (!step)
                                          return step;
                                        step = context.State().ApplyDelta(handover.value);
                                        if (!step)
                                          return step;
                                        std::uint64_t draw = 0;
                                        step = context.DrawBounded("integration", 5, draw);
                                        if (!step)
                                          return step;
                                        step = context.State().ApplyDelta(static_cast<std::int64_t>(draw));
                                        if (!step)
                                          return step;

                                        EntityID entity;
                                        step = context.Entities().Create(entity);
                                        if (!step)
                                          return step;
                                        step = context.Entities().SetPayload(
                                          entity, EntityPayload{context.TickIndex(), static_cast<std::int64_t>(draw)});
                                        if (!step)
                                          return step;
                                        context.Observe("integration_tick",
                                                        static_cast<std::int64_t>(context.TickIndex()));
                                        return Status::Ok();
                                      }));
    TEST_OK(simulation.RegisterSystem(SimulationPhase::Finalize, "record-finalize",
                                      [&phaseOrder](SimulationContext& context) -> Status
                                      {
                                        phaseOrder.push_back(2);
                                        context.Observe("integration_state", context.State().Counter());
                                        return Status::Ok();
                                      }));
    TEST_OK(simulation.ConfigureTrace(TraceOptions{true, 128}));
    TEST_OK(simulation.Initialize(content, 5));
    TEST_CHECK(simulation.ResolvedContent() == content.get());
    TEST_CHECK(simulation.ResolvedContent()->Revision() == expectedRevision);
    TEST_CHECK(simulation.State().Counter() == 5);
    TEST_CHECK(simulation.CurrentTick() == 0);

    const ResolvedContent* rawContent = simulation.ResolvedContent();
    const std::string semanticBefore = rawContent->SemanticText();
    const std::string provenanceBefore = rawContent->ProvenanceText();
    content.reset();
    TEST_CHECK(!observer.expired());
    TEST_CHECK(simulation.ResolvedContent() == rawContent);
    TEST_CHECK(simulation.ResolvedContent()->Revision() == expectedRevision);

    for (std::uint64_t tick = 0; tick < 4u; ++tick)
      TEST_OK(simulation.AdvanceTick());
    TEST_CHECK(simulation.CurrentTick() == 4u);
    TEST_CHECK(simulation.State().Updates() == 8u);
    TEST_CHECK(simulation.State().Counter() != 5);
    TEST_CHECK(simulation.Entities().AliveCount() == 4u);
    TEST_CHECK(phaseOrder == (std::vector<int>{0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2}));
    TEST_CHECK(rawContent->Revision() == expectedRevision);
    TEST_CHECK(rawContent->SemanticText() == semanticBefore);
    TEST_CHECK(rawContent->ProvenanceText() == provenanceBefore);
    TEST_CHECK(!observer.expired());

    // Ordinary gameplay mutations and tracing do not modify shared resolved content.
    TEST_CHECK(!simulation.Trace().empty());
    TEST_CHECK(simulation.TraceDropped() == 0u);
    const std::string trace = simulation.TraceText();
    TEST_CHECK(trace.find("integration_tick") != std::string::npos);
    TEST_CHECK(simulation.TraceFingerprint() != 0u);
    TEST_CHECK(rawContent->SemanticText() == semanticBefore);
    TEST_CHECK(!observer.expired());

    SimulationSnapshot snapshot;
    TEST_OK(simulation.Snapshot(snapshot));
    TEST_CHECK(snapshot.contentRevision == expectedRevision);
    TEST_CHECK(snapshot.completedTicks == 4u);
    TEST_CHECK(simulation.ResolvedContent() == rawContent);
    TEST_CHECK(!observer.expired());
  }
  TEST_CHECK(observer.expired());
  return true;
}

bool TestContentBindingFailureAndMismatch()
{
  Simulation uninitialized;
  TEST_ERROR(uninitialized.Initialize(nullptr, 3), ErrorCategory::Validation, "content.missing");
  TEST_CHECK(!uninitialized.IsInitialized());
  TEST_CHECK(uninitialized.ResolvedContent() == nullptr);
  TEST_OK(
    uninitialized.RegisterSystem(SimulationPhase::Prepare, "retry", [](SimulationContext&) { return Status::Ok(); }));
  SimulationSnapshot noSnapshot;
  TEST_ERROR(uninitialized.Snapshot(noSnapshot), ErrorCategory::Refused, "simulation.not_initialized");
  const auto contentA = MakeFixtureContent("binding_a");
  const auto contentB = MakeFixtureContent("binding_b");
  TEST_CHECK(contentA->Revision() != contentB->Revision());
  TEST_OK(uninitialized.Initialize(contentA, 2));
  TEST_CHECK(uninitialized.ResolvedContent() == contentA.get());
  TEST_CHECK(uninitialized.State().Counter() == 2);
  TEST_ERROR(uninitialized.Initialize(contentB, 9), ErrorCategory::Refused, "simulation.already_initialized");
  TEST_CHECK(uninitialized.ResolvedContent() == contentA.get());

  Simulation simulationA;
  TEST_OK(simulationA.RegisterSystem(
    SimulationPhase::Prepare, "stage-a", [](SimulationContext& context) -> Status
    { return context.StageHandover(SyntheticHandover{context.TickIndex(), context.TickIndex() + 1u, 1}); }));
  TEST_OK(simulationA.RegisterSystem(SimulationPhase::Simulate, "consume-a",
                                     [](SimulationContext& context) -> Status
                                     {
                                       SyntheticHandover handover;
                                       const Status status = context.ConsumeHandover(handover);
                                       if (!status)
                                         return status;
                                       return context.State().ApplyDelta(handover.value);
                                     }));
  TEST_OK(simulationA.Initialize(contentA, 7));
  TEST_OK(simulationA.AdvanceTick());
  SimulationSnapshot snapshotA;
  TEST_OK(simulationA.Snapshot(snapshotA));
  TEST_CHECK(snapshotA.contentRevision == contentA->Revision());

  Simulation simulationB;
  TEST_OK(simulationB.Initialize(contentB, 7));
  TEST_CHECK(simulationB.StateFingerprint() != simulationA.StateFingerprint());
  const std::uint64_t fingerprintB = simulationB.StateFingerprint();
  TEST_ERROR(simulationB.Restore(snapshotA), ErrorCategory::Validation, "snapshot.content_mismatch");
  TEST_CHECK(simulationB.CurrentTick() == 0);
  TEST_CHECK(simulationB.State().Counter() == 7);
  TEST_CHECK(simulationB.StateFingerprint() == fingerprintB);
  TEST_CHECK(simulationB.ResolvedContent() == contentB.get());
  TEST_CHECK(simulationB.ResolvedContent()->Revision() == contentB->Revision());
  TEST_CHECK(simulationB.Trace().empty());

  TEST_OK(simulationB.Shutdown());
  TEST_ERROR(simulationB.Initialize(contentA, 0), ErrorCategory::Refused, "simulation.stopped");
  TEST_CHECK(simulationB.ResolvedContent() == contentB.get());
  return true;
}

bool TestDeterministicRNGSnapshotAndTraceWithEquivalentContent()
{
  const auto contentFirst = MakeFixtureContent("equivalent_integration");
  const auto contentSecond = MakeFixtureContent("equivalent_integration");
  TEST_CHECK(contentFirst != contentSecond);
  TEST_CHECK(contentFirst->Revision() == contentSecond->Revision());
  TEST_CHECK(contentFirst->SemanticFingerprint() == contentSecond->SemanticFingerprint());

  Simulation first;
  Simulation second;
  RegisterDeterministicScenario(first, 99);
  RegisterDeterministicScenario(second, 99);
  TEST_OK(first.ConfigureTrace(TraceOptions{true, 256}));
  TEST_OK(second.ConfigureTrace(TraceOptions{true, 256}));
  TEST_OK(first.Initialize(contentFirst, 7));
  TEST_OK(second.Initialize(contentSecond, 7));
  TEST_CHECK(first.ResolvedContent() != second.ResolvedContent());
  TEST_CHECK(first.ResolvedContent()->Revision() == second.ResolvedContent()->Revision());
  TEST_CHECK(first.StateFingerprint() == second.StateFingerprint());

  for (std::uint64_t tick = 0; tick < 3u; ++tick)
  {
    TEST_OK(first.AdvanceTick());
    TEST_OK(second.AdvanceTick());
  }
  TEST_CHECK(first.CurrentTick() == 3u);
  TEST_CHECK(second.CurrentTick() == 3u);
  TEST_CHECK(first.StateFingerprint() == second.StateFingerprint());
  TEST_CHECK(first.TraceText() == second.TraceText());
  TEST_CHECK(first.TraceFingerprint() == second.TraceFingerprint());

  SimulationSnapshot firstSnapshot;
  SimulationSnapshot secondSnapshot;
  TEST_OK(first.Snapshot(firstSnapshot));
  TEST_OK(second.Snapshot(secondSnapshot));
  TEST_CHECK(firstSnapshot == secondSnapshot);
  TEST_CHECK(firstSnapshot.contentRevision == contentFirst->Revision());

  for (std::uint64_t tick = 0; tick < 3u; ++tick)
  {
    TEST_OK(first.AdvanceTick());
    TEST_OK(second.AdvanceTick());
  }
  TEST_CHECK(first.CurrentTick() == 6u);
  TEST_CHECK(first.TraceText() == second.TraceText());
  TEST_CHECK(first.TraceFingerprint() == second.TraceFingerprint());

  TEST_OK(first.Restore(firstSnapshot));
  TEST_OK(second.Restore(secondSnapshot));
  TEST_CHECK(first.CurrentTick() == 3u);
  TEST_CHECK(second.CurrentTick() == 3u);
  TEST_CHECK(first.State().Counter() == second.State().Counter());
  TEST_CHECK(first.State().Updates() == second.State().Updates());
  TEST_CHECK(first.StateFingerprint() == second.StateFingerprint());
  TEST_CHECK(first.Trace().empty());
  TEST_CHECK(second.Trace().empty());
  TEST_CHECK(first.ResolvedContent()->Revision() == contentFirst->Revision());
  TEST_CHECK(second.ResolvedContent()->Revision() == contentSecond->Revision());

  // Continuing after restore reproduces equivalent RNG, entity, state and trace output.
  for (std::uint64_t tick = 0; tick < 2u; ++tick)
  {
    TEST_OK(first.AdvanceTick());
    TEST_OK(second.AdvanceTick());
  }
  TEST_CHECK(first.StateFingerprint() == second.StateFingerprint());
  TEST_CHECK(first.TraceText() == second.TraceText());
  TEST_CHECK(first.TraceFingerprint() == second.TraceFingerprint());
  TEST_CHECK(first.Entities().AliveCount() == second.Entities().AliveCount());
  TEST_CHECK(first.Entities().Capture() == second.Entities().Capture());
  return true;
}

bool TestEntityHandleLifetimeAcrossRestoreWithImmutableContent()
{
  const auto content = MakeFixtureContent("entity_restore");
  std::optional<EntityID> firstEntity;
  Simulation simulation;
  TEST_OK(simulation.RegisterSystem(SimulationPhase::Simulate, "entities",
                                    [&firstEntity](SimulationContext& context) -> Status
                                    {
                                      EntityID entity;
                                      Status status = context.Entities().Create(entity);
                                      if (!status)
                                        return status;
                                      status = context.Entities().SetPayload(
                                        entity, EntityPayload{context.TickIndex(),
                                                              static_cast<std::int64_t>(context.TickIndex()) * 10});
                                      if (!status)
                                        return status;
                                      if (context.TickIndex() == 0u)
                                        firstEntity = entity;
                                      context.Observe("entity_index", static_cast<std::int64_t>(entity.Index()));
                                      return Status::Ok();
                                    }));
  TEST_OK(simulation.Initialize(content, 0));
  TEST_OK(simulation.AdvanceTick());
  TEST_CHECK(firstEntity.has_value());
  TEST_CHECK(firstEntity->Valid());
  TEST_CHECK(simulation.Entities().IsAlive(*firstEntity));
  TEST_CHECK(simulation.Entities().AliveCount() == 1u);

  SimulationSnapshot snapshot;
  TEST_OK(simulation.Snapshot(snapshot));
  TEST_CHECK(snapshot.contentRevision == content->Revision());
  TEST_CHECK(snapshot.entities.records.size() == 1u);
  TEST_OK(simulation.AdvanceTick());
  TEST_CHECK(simulation.Entities().AliveCount() == 2u);
  TEST_CHECK(simulation.Entities().IsAlive(*firstEntity));
  const std::string semanticBefore = content->SemanticText();

  TEST_OK(simulation.Restore(snapshot));
  TEST_CHECK(simulation.CurrentTick() == 1u);
  TEST_CHECK(simulation.ResolvedContent() == content.get());
  TEST_CHECK(simulation.ResolvedContent()->Revision() == snapshot.contentRevision);
  TEST_CHECK(content->SemanticText() == semanticBefore);
  TEST_CHECK(simulation.Entities().AliveCount() == 1u);
  TEST_CHECK(!simulation.Entities().IsAlive(*firstEntity));
  EntityPayload stalePayload;
  TEST_ERROR(simulation.Entities().GetPayload(*firstEntity, stalePayload), ErrorCategory::Validation,
             "entity.stale_handle");

  const auto alive = simulation.Entities().AliveEntities();
  TEST_CHECK(alive.size() == 1u);
  TEST_CHECK(simulation.Entities().IsAlive(alive.front()));
  EntityPayload payload;
  TEST_OK(simulation.Entities().GetPayload(alive.front(), payload));
  TEST_CHECK(payload == (EntityPayload{0, 0}));

  TEST_OK(simulation.AdvanceTick());
  TEST_CHECK(simulation.Entities().AliveCount() == 2u);
  TEST_CHECK(simulation.ResolvedContent() == content.get());
  TEST_CHECK(content->Revision() == snapshot.contentRevision);
  return true;
}

} // namespace

int main()
{
  if (!TestBoundContentTickTraceAndLifetime())
    return 1;
  if (!TestContentBindingFailureAndMismatch())
    return 2;
  if (!TestDeterministicRNGSnapshotAndTraceWithEquivalentContent())
    return 3;
  if (!TestEntityHandleLifetimeAcrossRestoreWithImmutableContent())
    return 4;
  return 0;
}
