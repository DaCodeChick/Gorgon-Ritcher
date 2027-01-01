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

static_assert(ct::sim::kEntityIndexMask == 0xFFFFFu, "EnTT usable index mask must be 20 bits");
static_assert(ct::sim::kEntityVersionMask == 0xFFFu, "EnTT version mask must be 12 bits");
static_assert(ct::sim::kEntityVersionShift == 20u, "EnTT version shift must be 20 bits");
static_assert(ct::sim::kEntityCapacity == 1048575u, "usable EnTT entity index capacity must be 0xFFFFF");
static_assert(!ct::sim::EntityId{}.valid());
static_assert(ct::sim::EntityId{}.index() == ct::sim::kEntityIndexMask);
static_assert(ct::sim::EntityId{}.generation() == ct::sim::kEntityVersionMask);
constexpr bool synthetic_state_snapshot_is_constant_evaluable()
{
  ct::sim::SyntheticState state(9);
  const ct::sim::SyntheticStateSnapshot snapshot = state.capture();
  state.restore(ct::sim::SyntheticStateSnapshot{1, 2});
  const bool restored = state.counter() == 1 && state.updates() == 2;
  state.restore(snapshot);
  return restored && state.counter() == 9 && state.updates() == 0;
}
static_assert(synthetic_state_snapshot_is_constant_evaluable());

namespace
{

using ct::core::ErrorCategory;
using ct::core::Status;
using ct::sim::EntityId;
using ct::sim::EntityPayload;
using ct::sim::EntityStore;
using ct::sim::EntityStoreSnapshot;
using ct::sim::Simulation;
using ct::sim::SimulationContext;
using ct::sim::SimulationPhase;
using ct::sim::SimulationSnapshot;
using ct::sim::SyntheticState;
using ct::sim::SyntheticStateSnapshot;

bool test_synthetic_state_and_resolved_content()
{
  SyntheticState state(5);
  TEST_CHECK(state.counter() == 5);
  TEST_CHECK(state.updates() == 0);
  TEST_OK(state.apply_delta(7));
  TEST_CHECK(state.counter() == 12);
  TEST_CHECK(state.updates() == 1);
  TEST_OK(state.apply_delta(-2));
  TEST_CHECK(state.counter() == 10);
  TEST_CHECK(state.updates() == 2);
  const SyntheticStateSnapshot captured = state.capture();
  TEST_OK(state.apply_delta(100));
  state.restore(captured);
  TEST_CHECK(state.capture() == captured);
  TEST_CHECK(state.counter() == 10);
  TEST_CHECK(state.updates() == 2);

  SyntheticState max_state(std::numeric_limits<std::int64_t>::max());
  TEST_ERROR(max_state.apply_delta(1), ErrorCategory::validation, "state.overflow");
  TEST_CHECK(max_state.counter() == std::numeric_limits<std::int64_t>::max());
  TEST_CHECK(max_state.updates() == 0);
  SyntheticState min_state(std::numeric_limits<std::int64_t>::min());
  TEST_ERROR(min_state.apply_delta(-1), ErrorCategory::validation, "state.overflow");
  TEST_CHECK(min_state.counter() == std::numeric_limits<std::int64_t>::min());
  TEST_CHECK(min_state.updates() == 0);

  const auto content_a = test_m3_support::make_fixture_content("rev_a");
  const auto content_b = test_m3_support::make_fixture_content("rev_b");
  TEST_CHECK(!content_a->revision().empty());
  TEST_CHECK(content_a->revision() != content_b->revision());

  Simulation sim_a;
  TEST_OK(sim_a.initialize(content_a, 10));
  TEST_CHECK(sim_a.state().counter() == 10);
  TEST_CHECK(sim_a.resolved_content() != nullptr);
  TEST_CHECK(sim_a.resolved_content()->revision() == content_a->revision());
  TEST_CHECK(!sim_a.trace_options().enabled);
  SimulationSnapshot snapshot_a;
  TEST_OK(sim_a.snapshot(snapshot_a));

  Simulation sim_b;
  TEST_OK(sim_b.initialize(content_b, 10));
  TEST_CHECK(sim_b.state().counter() == 10);
  TEST_CHECK(sim_b.state_fingerprint() != sim_a.state_fingerprint());
  const std::uint64_t fingerprint_b = sim_b.state_fingerprint();
  TEST_ERROR(sim_b.restore(snapshot_a), ErrorCategory::validation, "snapshot.content_mismatch");
  SimulationSnapshot snapshot_b;
  TEST_OK(sim_b.snapshot(snapshot_b));
  TEST_CHECK(sim_b.current_tick() == 0);
  TEST_CHECK(sim_b.state_fingerprint() == fingerprint_b);
  TEST_CHECK(sim_b.trace().empty());

  Simulation failed_init;
  const Status init_status = failed_init.initialize(nullptr, 1);
  TEST_ERROR(init_status, ErrorCategory::validation, "content.missing");
  TEST_CHECK(!failed_init.is_initialized());
  TEST_OK(failed_init.register_system(SimulationPhase::prepare, "after-failed-init",
                                      [](SimulationContext&) { return Status::ok(); }));
  TEST_OK(failed_init.initialize(test_m3_support::make_fixture_content("retry_rev"), 2));
  TEST_CHECK(failed_init.state().counter() == 2);
  TEST_OK(failed_init.advance_tick());
  TEST_CHECK(failed_init.current_tick() == 1);
  TEST_CHECK(failed_init.trace().empty());
  return true;
}

bool test_entity_lifecycle_and_limits()
{
  EntityStore store;
  EntityId id0;
  TEST_OK(store.create(id0));
  TEST_CHECK(id0.valid());
  TEST_CHECK(id0.index() == 0);
  TEST_CHECK(id0.generation() == 0);
  TEST_CHECK(store.is_alive(id0));
  TEST_CHECK(store.alive_count() == 1);
  TEST_CHECK(store.alive_entities().size() == 1);
  TEST_CHECK(store.alive_entities()[0] == id0);

  EntityPayload payload;
  TEST_ERROR(store.get_payload(id0, payload), ErrorCategory::validation, "entity.missing_payload");
  TEST_CHECK(!store.has_payload(id0));
  TEST_OK(store.set_payload(id0, EntityPayload{7, 42}));
  TEST_CHECK(store.has_payload(id0));
  TEST_OK(store.get_payload(id0, payload));
  TEST_CHECK(payload == (EntityPayload{7, 42}));
  TEST_OK(store.set_payload(id0, EntityPayload{8, 43}));
  TEST_OK(store.get_payload(id0, payload));
  TEST_CHECK(payload == (EntityPayload{8, 43}));
  TEST_OK(store.remove_payload(id0));
  TEST_CHECK(!store.has_payload(id0));
  TEST_ERROR(store.remove_payload(id0), ErrorCategory::validation, "entity.missing_payload");
  TEST_OK(store.set_payload(id0, EntityPayload{9, 44}));

  const EntityId invalid;
  TEST_CHECK(!invalid.valid());
  TEST_ERROR(store.destroy(invalid), ErrorCategory::validation, "entity.invalid_handle");
  TEST_ERROR(store.get_payload(invalid, payload), ErrorCategory::validation, "entity.invalid_handle");
  TEST_ERROR(store.set_payload(invalid, EntityPayload{1, 1}), ErrorCategory::validation, "entity.invalid_handle");
  TEST_CHECK(!store.is_alive(invalid));
  TEST_CHECK(!store.has_payload(invalid));

  TEST_OK(store.destroy(id0));
  TEST_CHECK(!store.is_alive(id0));
  TEST_CHECK(store.alive_count() == 0);
  TEST_ERROR(store.destroy(id0), ErrorCategory::validation, "entity.stale_handle");
  TEST_ERROR(store.get_payload(id0, payload), ErrorCategory::validation, "entity.stale_handle");
  TEST_ERROR(store.set_payload(id0, EntityPayload{1, 1}), ErrorCategory::validation, "entity.stale_handle");
  TEST_ERROR(store.remove_payload(id0), ErrorCategory::validation, "entity.stale_handle");

  EntityId id1;
  TEST_OK(store.create(id1));
  TEST_CHECK(id1.index() == 0);
  TEST_CHECK(id1.generation() == 1);
  TEST_CHECK(id1 != id0);
  TEST_CHECK(store.is_alive(id1));
  TEST_CHECK(!store.is_alive(id0));
  TEST_CHECK(!store.has_payload(id1));
  TEST_ERROR(store.get_payload(id1, payload), ErrorCategory::validation, "entity.missing_payload");

  // EnTT's 12-bit version field skips 0xFFF and wraps to 0 after 4,095
  // generations. Snapshot restoration epochs and cross-store owner tokens are
  // separate, non-semantic validity layers.
  EntityStore rotation;
  EntityId previous;
  for (std::uint32_t cycle = 0; cycle <= 4096u; ++cycle)
  {
    EntityId current;
    TEST_OK(rotation.create(current));
    TEST_CHECK(current.valid());
    TEST_CHECK(current.index() == 0);
    TEST_CHECK(current.generation() == (cycle % ct::sim::kEntityGenerationPeriod));
    TEST_CHECK(rotation.is_alive(current));
    if (cycle != 0u)
    {
      TEST_CHECK(!rotation.is_alive(previous));
      TEST_ERROR(rotation.destroy(previous), ErrorCategory::validation, "entity.stale_handle");
    }
    TEST_OK(rotation.destroy(current));
    TEST_CHECK(!rotation.is_alive(current));
    previous = current;
  }
  TEST_CHECK(rotation.alive_count() == 0);
  return true;
}

bool test_entity_ordering_snapshot_and_ownership()
{
  EntityPayload payload;
  EntityStore first;
  EntityId a0;
  EntityId a1;
  EntityId a2;
  EntityId a3;
  TEST_OK(first.create(a0));
  TEST_OK(first.create(a1));
  TEST_OK(first.create(a2));
  TEST_OK(first.create(a3));
  TEST_OK(first.set_payload(a0, EntityPayload{10, 100}));
  TEST_OK(first.set_payload(a1, EntityPayload{11, 101}));
  TEST_OK(first.set_payload(a2, EntityPayload{12, 102}));
  TEST_OK(first.set_payload(a3, EntityPayload{13, 103}));

  // Destruction uses O(1) swap-remove of the explicit live-order vector.
  TEST_OK(first.destroy(a1));
  TEST_CHECK(first.alive_count() == 3);
  TEST_CHECK(first.alive_entities()[0] == a0);
  TEST_CHECK(first.alive_entities()[1] == a3);
  TEST_CHECK(first.alive_entities()[2] == a2);

  EntityId recycled;
  TEST_OK(first.create(recycled));
  TEST_CHECK(recycled.index() == a1.index());
  TEST_CHECK(recycled.generation() == a1.generation() + 1u);
  TEST_CHECK(first.alive_entities()[3] == recycled);
  TEST_OK(first.set_payload(recycled, EntityPayload{14, 104}));
  TEST_CHECK(!first.is_alive(a1));
  TEST_ERROR(first.destroy(a1), ErrorCategory::validation, "entity.stale_handle");

  const EntityStoreSnapshot snapshot = first.capture();
  TEST_CHECK(snapshot.version == ct::sim::kEntitySnapshotVersion);
  TEST_CHECK(snapshot.records.size() == 4);
  TEST_CHECK(snapshot.records[0].payload == (EntityPayload{10, 100}));
  TEST_CHECK(snapshot.records[1].payload == (EntityPayload{13, 103}));
  TEST_CHECK(snapshot.records[2].payload == (EntityPayload{12, 102}));
  TEST_CHECK(snapshot.records[3].payload == (EntityPayload{14, 104}));

  EntityStore second;
  EntityId b1;
  EntityId b2;
  EntityId b3;
  EntityId b4;
  TEST_OK(second.create(b1));
  TEST_OK(second.create(b2));
  TEST_OK(second.create(b3));
  TEST_OK(second.create(b4));
  TEST_OK(second.set_payload(b1, EntityPayload{10, 100}));
  TEST_OK(second.set_payload(b2, EntityPayload{11, 101}));
  TEST_OK(second.set_payload(b3, EntityPayload{12, 102}));
  TEST_OK(second.set_payload(b4, EntityPayload{13, 103}));
  TEST_OK(second.destroy(b2));
  EntityId b5;
  TEST_OK(second.create(b5));
  TEST_OK(second.set_payload(b5, EntityPayload{14, 104}));
  TEST_CHECK(second.capture() == snapshot);
  TEST_CHECK(second.alive_entities()[0] != a0);

  // Cross-store handles are rejected by runtime ownership validation.
  TEST_CHECK(first.is_alive(a0));
  TEST_CHECK(!second.is_alive(a0));
  TEST_ERROR(second.destroy(a0), ErrorCategory::validation, "entity.foreign_handle");
  TEST_ERROR(second.get_payload(a0, payload), ErrorCategory::validation, "entity.foreign_handle");
  TEST_ERROR(second.set_payload(a0, EntityPayload{99, 99}), ErrorCategory::validation, "entity.foreign_handle");
  TEST_ERROR(second.remove_payload(a0), ErrorCategory::validation, "entity.foreign_handle");
  TEST_CHECK(second.alive_count() == 4);
  TEST_CHECK(second.capture() == snapshot);

  // Snapshot restore into another store validates before mutation and issues
  // new valid runtime handles without transferring first-store handles.
  EntityStore restored;
  TEST_OK(restored.restore(snapshot));
  TEST_CHECK(restored.capture() == snapshot);
  TEST_CHECK(restored.alive_count() == 4);
  TEST_CHECK(!restored.is_alive(a0));
  TEST_CHECK(!restored.is_alive(recycled));
  TEST_ERROR(restored.destroy(a0), ErrorCategory::validation, "entity.foreign_handle");
  for (const EntityId id : restored.alive_entities())
  {
    TEST_CHECK(restored.is_alive(id));
    TEST_CHECK(restored.has_payload(id));
  }

  // Restoring an earlier snapshot in the same store bumps its restoration epoch,
  // invalidating every prior handle, including handles issued after the snapshot.
  EntityId future_handle;
  TEST_OK(first.create(future_handle));
  const EntityId live_before_restore = first.alive_entities().front();
  TEST_OK(first.restore(snapshot));
  TEST_CHECK(first.capture() == snapshot);
  TEST_CHECK(!first.is_alive(live_before_restore));
  TEST_CHECK(!first.is_alive(future_handle));
  TEST_ERROR(first.destroy(live_before_restore), ErrorCategory::validation, "entity.stale_handle");
  TEST_ERROR(first.destroy(future_handle), ErrorCategory::validation, "entity.stale_handle");
  TEST_ERROR(first.destroy(a0), ErrorCategory::validation, "entity.stale_handle");
  TEST_CHECK(first.alive_count() == 4);
  const EntityId restored_live = first.alive_entities().front();
  TEST_CHECK(first.is_alive(restored_live));
  TEST_OK(first.get_payload(restored_live, payload));
  TEST_CHECK(payload == (EntityPayload{10, 100}));

  EntityStoreSnapshot invalid = snapshot;
  invalid.version = ct::sim::kEntitySnapshotVersion + 1u;
  TEST_ERROR(first.restore(invalid), ErrorCategory::validation, "entity.invalid_snapshot");
  TEST_CHECK(first.is_alive(restored_live));
  TEST_CHECK(first.capture() == snapshot);

  TEST_OK(first.restore(snapshot));
  TEST_CHECK(!first.is_alive(restored_live));
  TEST_CHECK(first.capture() == snapshot);
  return true;
}

bool test_simulation_isolation()
{
  auto make_sim = [](Simulation& simulation, std::uint64_t seed, bool create_two_entities) -> Status
  {
    Status status = simulation.add_rng_stream("isolated", seed);
    if (!status)
      return status;
    status = simulation.register_system(SimulationPhase::prepare, "prepare",
                                        [create_two_entities](SimulationContext& context) -> Status
                                        {
                                          std::uint64_t draw = 0;
                                          Status step = context.draw_u64("isolated", draw);
                                          if (!step)
                                            return step;
                                          EntityId first;
                                          step = context.entities().create(first);
                                          if (!step)
                                            return step;
                                          step = context.entities().set_payload(first, EntityPayload{1, 1});
                                          if (!step)
                                            return step;
                                          if (create_two_entities)
                                          {
                                            EntityId second;
                                            step = context.entities().create(second);
                                            if (!step)
                                              return step;
                                            step = context.entities().set_payload(second, EntityPayload{2, 2});
                                            if (!step)
                                              return step;
                                          }
                                          return context.state().apply_delta(create_two_entities ? 2 : 1);
                                        });
    return status;
  };

  Simulation first;
  Simulation second;
  TEST_OK(make_sim(first, 5, false));
  TEST_OK(make_sim(second, 5, true));
  const auto isolation_content = test_m3_support::make_fixture_content("isolation_rev");
  TEST_OK(first.initialize(isolation_content, 0));
  TEST_OK(second.initialize(isolation_content, 0));
  TEST_OK(first.advance_tick());
  TEST_OK(second.advance_tick());
  TEST_CHECK(first.current_tick() == 1);
  TEST_CHECK(second.current_tick() == 1);
  TEST_CHECK(first.entities().alive_count() == 1);
  TEST_CHECK(second.entities().alive_count() == 2);
  TEST_CHECK(first.state().counter() == 1);
  TEST_CHECK(second.state().counter() == 2);

  const EntityId first_handle = first.entities().alive_entities().front();
  TEST_CHECK(first.entities().is_alive(first_handle));
  TEST_CHECK(!second.entities().is_alive(first_handle));

  SimulationSnapshot first_snapshot;
  TEST_OK(first.snapshot(first_snapshot));
  TEST_OK(first.advance_tick());
  TEST_CHECK(first.current_tick() == 2);
  TEST_CHECK(first.entities().alive_count() == 2);
  TEST_CHECK(second.current_tick() == 1);
  TEST_CHECK(second.entities().alive_count() == 2);
  SimulationSnapshot second_snapshot;
  TEST_OK(second.snapshot(second_snapshot));
  TEST_CHECK(second_snapshot.state.counter == 2);
  TEST_CHECK(first_snapshot.state.counter == 1);
  return true;
}

} // namespace

int main()
{
  if (!test_synthetic_state_and_resolved_content())
    return 1;
  if (!test_entity_lifecycle_and_limits())
    return 2;
  if (!test_entity_ordering_snapshot_and_ownership())
    return 3;
  if (!test_simulation_isolation())
    return 4;
  return 0;
}
