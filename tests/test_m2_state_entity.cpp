#include "test_m2_common.hpp"
#include "test_m3_support.hpp"

#include <ct/content/resolved_content.hpp>
#include <ct/sim/entity_store.hpp>
#include <ct/sim/simulation.hpp>
#include <ct/sim/simulation_state.hpp>

#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

static_assert(CT::Sim::EntityIndexMask == 0xFFFFFu, "EnTT usable index mask must be 20 bits");
static_assert(CT::Sim::EntityVersionMask == 0xFFFu, "EnTT version mask must be 12 bits");
static_assert(CT::Sim::EntityVersionShift == 20u, "EnTT version shift must be 20 bits");
static_assert(CT::Sim::EntityCapacity == 1048575u, "usable EnTT entity index capacity must be 0xFFFFF");
static_assert(!CT::Sim::EntityID{}.Valid());
static_assert(CT::Sim::EntityID{}.Index() == CT::Sim::EntityIndexMask);
static_assert(CT::Sim::EntityID{}.Generation() == CT::Sim::EntityVersionMask);
constexpr bool SyntheticStateSnapshotIsConstantEvaluable()
{
  CT::Sim::SyntheticState state(9);
  const CT::Sim::SyntheticStateSnapshot snapshot = state.Capture();
  state.Restore(CT::Sim::SyntheticStateSnapshot{1, 2});
  const bool restored = state.Counter() == 1 && state.Updates() == 2;
  state.Restore(snapshot);
  return restored && state.Counter() == 9 && state.Updates() == 0;
}
static_assert(SyntheticStateSnapshotIsConstantEvaluable());

namespace
{

using CT::Core::ErrorCategory;
using CT::Core::Status;
using CT::Sim::EntityID;
using CT::Sim::EntityPayload;
using CT::Sim::EntityStore;
using CT::Sim::EntityStoreSnapshot;
using CT::Sim::Simulation;
using CT::Sim::SimulationContext;
using CT::Sim::SimulationPhase;
using CT::Sim::SimulationSnapshot;
using CT::Sim::SyntheticState;
using CT::Sim::SyntheticStateSnapshot;

bool TestSyntheticStateAndResolvedContent()
{
  SyntheticState state(5);
  TEST_CHECK(state.Counter() == 5);
  TEST_CHECK(state.Updates() == 0);
  TEST_OK(state.ApplyDelta(7));
  TEST_CHECK(state.Counter() == 12);
  TEST_CHECK(state.Updates() == 1);
  TEST_OK(state.ApplyDelta(-2));
  TEST_CHECK(state.Counter() == 10);
  TEST_CHECK(state.Updates() == 2);
  const SyntheticStateSnapshot captured = state.Capture();
  TEST_OK(state.ApplyDelta(100));
  state.Restore(captured);
  TEST_CHECK(state.Capture() == captured);
  TEST_CHECK(state.Counter() == 10);
  TEST_CHECK(state.Updates() == 2);

  SyntheticState maxState(std::numeric_limits<std::int64_t>::max());
  TEST_ERROR(maxState.ApplyDelta(1), ErrorCategory::Validation, "state.overflow");
  TEST_CHECK(maxState.Counter() == std::numeric_limits<std::int64_t>::max());
  TEST_CHECK(maxState.Updates() == 0);
  SyntheticState minState(std::numeric_limits<std::int64_t>::min());
  TEST_ERROR(minState.ApplyDelta(-1), ErrorCategory::Validation, "state.overflow");
  TEST_CHECK(minState.Counter() == std::numeric_limits<std::int64_t>::min());
  TEST_CHECK(minState.Updates() == 0);

  const auto contentA = TestM3Support::MakeFixtureContent("rev_a");
  const auto contentB = TestM3Support::MakeFixtureContent("rev_b");
  TEST_CHECK(!contentA->Revision().empty());
  TEST_CHECK(contentA->Revision() != contentB->Revision());

  Simulation simA;
  TEST_OK(simA.Initialize(contentA, 10));
  TEST_CHECK(simA.State().Counter() == 10);
  TEST_CHECK(simA.ResolvedContent() != nullptr);
  TEST_CHECK(simA.ResolvedContent()->Revision() == contentA->Revision());
  TEST_CHECK(!simA.GetTraceOptions().enabled);
  SimulationSnapshot snapshotA;
  TEST_OK(simA.Snapshot(snapshotA));

  Simulation simB;
  TEST_OK(simB.Initialize(contentB, 10));
  TEST_CHECK(simB.State().Counter() == 10);
  TEST_CHECK(simB.StateFingerprint() != simA.StateFingerprint());
  const std::uint64_t fingerprintB = simB.StateFingerprint();
  TEST_ERROR(simB.Restore(snapshotA), ErrorCategory::Validation, "snapshot.content_mismatch");
  SimulationSnapshot snapshotB;
  TEST_OK(simB.Snapshot(snapshotB));
  TEST_CHECK(simB.CurrentTick() == 0);
  TEST_CHECK(simB.StateFingerprint() == fingerprintB);
  TEST_CHECK(simB.Trace().empty());

  Simulation failedInit;
  const Status initStatus = failedInit.Initialize(nullptr, 1);
  TEST_ERROR(initStatus, ErrorCategory::Validation, "content.missing");
  TEST_CHECK(!failedInit.IsInitialized());
  TEST_OK(failedInit.RegisterSystem(SimulationPhase::Prepare, "after-failed-init",
                                    [](SimulationContext&) { return Status::Ok(); }));
  TEST_OK(failedInit.Initialize(TestM3Support::MakeFixtureContent("retry_rev"), 2));
  TEST_CHECK(failedInit.State().Counter() == 2);
  TEST_OK(failedInit.AdvanceTick());
  TEST_CHECK(failedInit.CurrentTick() == 1);
  TEST_CHECK(failedInit.Trace().empty());
  return true;
}

bool TestEntityLifecycleAndLimits()
{
  EntityStore store;
  EntityID id0;
  TEST_OK(store.Create(id0));
  TEST_CHECK(id0.Valid());
  TEST_CHECK(id0.Index() == 0);
  TEST_CHECK(id0.Generation() == 0);
  TEST_CHECK(store.IsAlive(id0));
  TEST_CHECK(store.AliveCount() == 1);
  TEST_CHECK(store.AliveEntities().size() == 1);
  TEST_CHECK(store.AliveEntities()[0] == id0);

  EntityPayload payload;
  TEST_ERROR(store.GetPayload(id0, payload), ErrorCategory::Validation, "entity.missing_payload");
  TEST_CHECK(!store.HasPayload(id0));
  TEST_OK(store.SetPayload(id0, EntityPayload{7, 42}));
  TEST_CHECK(store.HasPayload(id0));
  TEST_OK(store.GetPayload(id0, payload));
  TEST_CHECK(payload == (EntityPayload{7, 42}));
  TEST_OK(store.SetPayload(id0, EntityPayload{8, 43}));
  TEST_OK(store.GetPayload(id0, payload));
  TEST_CHECK(payload == (EntityPayload{8, 43}));
  TEST_OK(store.RemovePayload(id0));
  TEST_CHECK(!store.HasPayload(id0));
  TEST_ERROR(store.RemovePayload(id0), ErrorCategory::Validation, "entity.missing_payload");
  TEST_OK(store.SetPayload(id0, EntityPayload{9, 44}));

  const EntityID invalid;
  TEST_CHECK(!invalid.Valid());
  TEST_ERROR(store.Destroy(invalid), ErrorCategory::Validation, "entity.invalid_handle");
  TEST_ERROR(store.GetPayload(invalid, payload), ErrorCategory::Validation, "entity.invalid_handle");
  TEST_ERROR(store.SetPayload(invalid, EntityPayload{1, 1}), ErrorCategory::Validation, "entity.invalid_handle");
  TEST_CHECK(!store.IsAlive(invalid));
  TEST_CHECK(!store.HasPayload(invalid));

  TEST_OK(store.Destroy(id0));
  TEST_CHECK(!store.IsAlive(id0));
  TEST_CHECK(store.AliveCount() == 0);
  TEST_ERROR(store.Destroy(id0), ErrorCategory::Validation, "entity.stale_handle");
  TEST_ERROR(store.GetPayload(id0, payload), ErrorCategory::Validation, "entity.stale_handle");
  TEST_ERROR(store.SetPayload(id0, EntityPayload{1, 1}), ErrorCategory::Validation, "entity.stale_handle");
  TEST_ERROR(store.RemovePayload(id0), ErrorCategory::Validation, "entity.stale_handle");

  EntityID id1;
  TEST_OK(store.Create(id1));
  TEST_CHECK(id1.Index() == 0);
  TEST_CHECK(id1.Generation() == 1);
  TEST_CHECK(id1 != id0);
  TEST_CHECK(store.IsAlive(id1));
  TEST_CHECK(!store.IsAlive(id0));
  TEST_CHECK(!store.HasPayload(id1));
  TEST_ERROR(store.GetPayload(id1, payload), ErrorCategory::Validation, "entity.missing_payload");

  // EnTT's 12-bit version field skips 0xFFF and wraps to 0 after 4,095
  // generations. Snapshot restoration epochs and cross-store owner tokens are
  // separate, non-semantic validity layers.
  EntityStore rotation;
  EntityID previous;
  for (std::uint32_t cycle = 0; cycle <= 4096u; ++cycle)
  {
    EntityID current;
    TEST_OK(rotation.Create(current));
    TEST_CHECK(current.Valid());
    TEST_CHECK(current.Index() == 0);
    TEST_CHECK(current.Generation() == (cycle % CT::Sim::EntityGenerationPeriod));
    TEST_CHECK(rotation.IsAlive(current));
    if (cycle != 0u)
    {
      TEST_CHECK(!rotation.IsAlive(previous));
      TEST_ERROR(rotation.Destroy(previous), ErrorCategory::Validation, "entity.stale_handle");
    }
    TEST_OK(rotation.Destroy(current));
    TEST_CHECK(!rotation.IsAlive(current));
    previous = current;
  }
  TEST_CHECK(rotation.AliveCount() == 0);
  return true;
}

bool TestEntityOrderingSnapshotAndOwnership()
{
  EntityPayload payload;
  EntityStore first;
  EntityID a0;
  EntityID a1;
  EntityID a2;
  EntityID a3;
  TEST_OK(first.Create(a0));
  TEST_OK(first.Create(a1));
  TEST_OK(first.Create(a2));
  TEST_OK(first.Create(a3));
  TEST_OK(first.SetPayload(a0, EntityPayload{10, 100}));
  TEST_OK(first.SetPayload(a1, EntityPayload{11, 101}));
  TEST_OK(first.SetPayload(a2, EntityPayload{12, 102}));
  TEST_OK(first.SetPayload(a3, EntityPayload{13, 103}));

  // Destruction uses O(1) swap-remove of the explicit live-order vector.
  TEST_OK(first.Destroy(a1));
  TEST_CHECK(first.AliveCount() == 3);
  TEST_CHECK(first.AliveEntities()[0] == a0);
  TEST_CHECK(first.AliveEntities()[1] == a3);
  TEST_CHECK(first.AliveEntities()[2] == a2);

  EntityID recycled;
  TEST_OK(first.Create(recycled));
  TEST_CHECK(recycled.Index() == a1.Index());
  TEST_CHECK(recycled.Generation() == a1.Generation() + 1u);
  TEST_CHECK(first.AliveEntities()[3] == recycled);
  TEST_OK(first.SetPayload(recycled, EntityPayload{14, 104}));
  TEST_CHECK(!first.IsAlive(a1));
  TEST_ERROR(first.Destroy(a1), ErrorCategory::Validation, "entity.stale_handle");

  const EntityStoreSnapshot snapshot = first.Capture();
  TEST_CHECK(snapshot.version == CT::Sim::EntitySnapshotVersion);
  TEST_CHECK(snapshot.records.size() == 4);
  TEST_CHECK(snapshot.records[0].payload == (EntityPayload{10, 100}));
  TEST_CHECK(snapshot.records[1].payload == (EntityPayload{13, 103}));
  TEST_CHECK(snapshot.records[2].payload == (EntityPayload{12, 102}));
  TEST_CHECK(snapshot.records[3].payload == (EntityPayload{14, 104}));

  EntityStore second;
  EntityID b1;
  EntityID b2;
  EntityID b3;
  EntityID b4;
  TEST_OK(second.Create(b1));
  TEST_OK(second.Create(b2));
  TEST_OK(second.Create(b3));
  TEST_OK(second.Create(b4));
  TEST_OK(second.SetPayload(b1, EntityPayload{10, 100}));
  TEST_OK(second.SetPayload(b2, EntityPayload{11, 101}));
  TEST_OK(second.SetPayload(b3, EntityPayload{12, 102}));
  TEST_OK(second.SetPayload(b4, EntityPayload{13, 103}));
  TEST_OK(second.Destroy(b2));
  EntityID b5;
  TEST_OK(second.Create(b5));
  TEST_OK(second.SetPayload(b5, EntityPayload{14, 104}));
  TEST_CHECK(second.Capture() == snapshot);
  TEST_CHECK(second.AliveEntities()[0] != a0);

  // Cross-store handles are rejected by runtime ownership validation.
  TEST_CHECK(first.IsAlive(a0));
  TEST_CHECK(!second.IsAlive(a0));
  TEST_ERROR(second.Destroy(a0), ErrorCategory::Validation, "entity.foreign_handle");
  TEST_ERROR(second.GetPayload(a0, payload), ErrorCategory::Validation, "entity.foreign_handle");
  TEST_ERROR(second.SetPayload(a0, EntityPayload{99, 99}), ErrorCategory::Validation, "entity.foreign_handle");
  TEST_ERROR(second.RemovePayload(a0), ErrorCategory::Validation, "entity.foreign_handle");
  TEST_CHECK(second.AliveCount() == 4);
  TEST_CHECK(second.Capture() == snapshot);

  // Snapshot restore into another store validates before mutation and issues
  // new valid runtime handles without transferring first-store handles.
  EntityStore restored;
  TEST_OK(restored.Restore(snapshot));
  TEST_CHECK(restored.Capture() == snapshot);
  TEST_CHECK(restored.AliveCount() == 4);
  TEST_CHECK(!restored.IsAlive(a0));
  TEST_CHECK(!restored.IsAlive(recycled));
  TEST_ERROR(restored.Destroy(a0), ErrorCategory::Validation, "entity.foreign_handle");
  for (const EntityID id : restored.AliveEntities())
  {
    TEST_CHECK(restored.IsAlive(id));
    TEST_CHECK(restored.HasPayload(id));
  }

  // Restoring an earlier snapshot in the same store bumps its restoration epoch,
  // invalidating every prior handle, including handles issued after the snapshot.
  EntityID futureHandle;
  TEST_OK(first.Create(futureHandle));
  const EntityID liveBeforeRestore = first.AliveEntities().front();
  TEST_OK(first.Restore(snapshot));
  TEST_CHECK(first.Capture() == snapshot);
  TEST_CHECK(!first.IsAlive(liveBeforeRestore));
  TEST_CHECK(!first.IsAlive(futureHandle));
  TEST_ERROR(first.Destroy(liveBeforeRestore), ErrorCategory::Validation, "entity.stale_handle");
  TEST_ERROR(first.Destroy(futureHandle), ErrorCategory::Validation, "entity.stale_handle");
  TEST_ERROR(first.Destroy(a0), ErrorCategory::Validation, "entity.stale_handle");
  TEST_CHECK(first.AliveCount() == 4);
  const EntityID restoredLive = first.AliveEntities().front();
  TEST_CHECK(first.IsAlive(restoredLive));
  TEST_OK(first.GetPayload(restoredLive, payload));
  TEST_CHECK(payload == (EntityPayload{10, 100}));

  EntityStoreSnapshot invalid = snapshot;
  invalid.version = CT::Sim::EntitySnapshotVersion + 1u;
  TEST_ERROR(first.Restore(invalid), ErrorCategory::Validation, "entity.invalid_snapshot");
  TEST_CHECK(first.IsAlive(restoredLive));
  TEST_CHECK(first.Capture() == snapshot);

  TEST_OK(first.Restore(snapshot));
  TEST_CHECK(!first.IsAlive(restoredLive));
  TEST_CHECK(first.Capture() == snapshot);
  return true;
}

bool TestSimulationIsolation()
{
  auto makeSim = [](Simulation& simulation, std::uint64_t seed, bool createTwoEntities) -> Status
  {
    Status status = simulation.AddRNGStream("isolated", seed);
    if (!status)
      return status;
    status = simulation.RegisterSystem(SimulationPhase::Prepare, "prepare",
                                       [createTwoEntities](SimulationContext& context) -> Status
                                       {
                                         std::uint64_t draw = 0;
                                         Status step = context.DrawU64("isolated", draw);
                                         if (!step)
                                           return step;
                                         EntityID first;
                                         step = context.Entities().Create(first);
                                         if (!step)
                                           return step;
                                         step = context.Entities().SetPayload(first, EntityPayload{1, 1});
                                         if (!step)
                                           return step;
                                         if (createTwoEntities)
                                         {
                                           EntityID second;
                                           step = context.Entities().Create(second);
                                           if (!step)
                                             return step;
                                           step = context.Entities().SetPayload(second, EntityPayload{2, 2});
                                           if (!step)
                                             return step;
                                         }
                                         return context.State().ApplyDelta(createTwoEntities ? 2 : 1);
                                       });
    return status;
  };

  Simulation first;
  Simulation second;
  TEST_OK(makeSim(first, 5, false));
  TEST_OK(makeSim(second, 5, true));
  const auto isolationContent = TestM3Support::MakeFixtureContent("isolation_rev");
  TEST_OK(first.Initialize(isolationContent, 0));
  TEST_OK(second.Initialize(isolationContent, 0));
  TEST_OK(first.AdvanceTick());
  TEST_OK(second.AdvanceTick());
  TEST_CHECK(first.CurrentTick() == 1);
  TEST_CHECK(second.CurrentTick() == 1);
  TEST_CHECK(first.Entities().AliveCount() == 1);
  TEST_CHECK(second.Entities().AliveCount() == 2);
  TEST_CHECK(first.State().Counter() == 1);
  TEST_CHECK(second.State().Counter() == 2);

  const EntityID firstHandle = first.Entities().AliveEntities().front();
  TEST_CHECK(first.Entities().IsAlive(firstHandle));
  TEST_CHECK(!second.Entities().IsAlive(firstHandle));

  SimulationSnapshot firstSnapshot;
  TEST_OK(first.Snapshot(firstSnapshot));
  TEST_OK(first.AdvanceTick());
  TEST_CHECK(first.CurrentTick() == 2);
  TEST_CHECK(first.Entities().AliveCount() == 2);
  TEST_CHECK(second.CurrentTick() == 1);
  TEST_CHECK(second.Entities().AliveCount() == 2);
  SimulationSnapshot secondSnapshot;
  TEST_OK(second.Snapshot(secondSnapshot));
  TEST_CHECK(secondSnapshot.state.counter == 2);
  TEST_CHECK(firstSnapshot.state.counter == 1);
  return true;
}

} // namespace

int main()
{
  if (!TestSyntheticStateAndResolvedContent())
    return 1;
  if (!TestEntityLifecycleAndLimits())
    return 2;
  if (!TestEntityOrderingSnapshotAndOwnership())
    return 3;
  if (!TestSimulationIsolation())
    return 4;
  return 0;
}
