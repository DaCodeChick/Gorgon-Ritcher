#include "test_m2_common.hpp"

#include <gorgon/sim/entity_store.hpp>
#include <gorgon/sim/resolved_content.hpp>
#include <gorgon/sim/simulation.hpp>
#include <gorgon/sim/simulation_state.hpp>

#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

namespace
{

using ct::core::ErrorCategory;
using ct::core::Status;
using ct::sim::EntityId;
using ct::sim::EntityPayload;
using ct::sim::EntitySlotSnapshot;
using ct::sim::EntityStore;
using ct::sim::EntityStoreOptions;
using ct::sim::EntityStoreSnapshot;
using ct::sim::ResolvedContent;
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

  const ResolvedContent content_a("rev-a", 10);
  const ResolvedContent content_b("rev-b", 10);
  TEST_CHECK(content_a.revision() == "rev-a");
  TEST_CHECK(content_a.initial_counter() == 10);
  TEST_CHECK(!(content_a == content_b));

  Simulation sim_a;
  TEST_OK(sim_a.initialize(content_a));
  TEST_CHECK(sim_a.state().counter() == 10);
  TEST_CHECK(sim_a.resolved_content() != nullptr);
  TEST_CHECK(sim_a.resolved_content()->revision() == "rev-a");
  SimulationSnapshot snapshot_a;
  TEST_OK(sim_a.snapshot(snapshot_a));

  Simulation sim_b;
  TEST_OK(sim_b.initialize(content_b));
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
  const Status init_status = failed_init.initialize(ResolvedContent("", 1));
  TEST_ERROR(init_status, ErrorCategory::validation, "content.empty_revision");
  TEST_CHECK(!failed_init.is_initialized());
  TEST_OK(failed_init.register_system(SimulationPhase::prepare, "after-failed-init",
                                      [](SimulationContext&) { return Status::ok(); }));
  TEST_OK(failed_init.initialize(ResolvedContent("retry-rev", 2)));
  TEST_CHECK(failed_init.state().counter() == 2);
  return true;
}

bool test_entity_lifecycle()
{
  EntityStore store;
  EntityId id0;
  TEST_OK(store.create(id0));
  TEST_CHECK(id0.valid());
  TEST_CHECK(id0.index == 0);
  TEST_CHECK(id0.generation == 1);
  TEST_CHECK(store.is_alive(id0));
  TEST_CHECK(store.alive_count() == 1);
  TEST_CHECK(store.alive_entities() == std::vector<EntityId>{id0});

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

  TEST_ERROR(store.destroy(EntityId{0, 0}), ErrorCategory::validation, "entity.invalid_handle");
  TEST_ERROR(store.destroy(EntityId{99, 1}), ErrorCategory::validation, "entity.invalid_handle");
  TEST_ERROR(store.get_payload(EntityId{0, 0}, payload), ErrorCategory::validation,
             "entity.invalid_handle");
  TEST_ERROR(store.get_payload(EntityId{99, 1}, payload), ErrorCategory::validation,
             "entity.invalid_handle");
  TEST_CHECK(!store.is_alive(EntityId{0, 0}));
  TEST_CHECK(!store.is_alive(EntityId{99, 1}));
  TEST_CHECK(!store.has_payload(EntityId{0, 0}));

  TEST_OK(store.destroy(id0));
  TEST_CHECK(!store.is_alive(id0));
  TEST_CHECK(store.alive_count() == 0);
  TEST_ERROR(store.destroy(id0), ErrorCategory::validation, "entity.stale_handle");
  TEST_ERROR(store.get_payload(id0, payload), ErrorCategory::validation, "entity.stale_handle");
  TEST_ERROR(store.set_payload(id0, EntityPayload{1, 1}), ErrorCategory::validation,
             "entity.stale_handle");
  TEST_ERROR(store.remove_payload(id0), ErrorCategory::validation, "entity.stale_handle");

  EntityId id1;
  TEST_OK(store.create(id1));
  TEST_CHECK(id1 == (EntityId{0, 2}));
  TEST_CHECK(id1 != id0);
  TEST_CHECK(store.is_alive(id1));
  TEST_CHECK(!store.is_alive(id0));
  TEST_CHECK(!store.has_payload(id1));
  TEST_ERROR(store.get_payload(id1, payload), ErrorCategory::validation, "entity.missing_payload");

  EntityStore limited(EntityStoreOptions{2});
  EntityId lim0;
  EntityId lim1;
  EntityId lim2;
  TEST_OK(limited.create(lim0));
  TEST_CHECK(lim0 == (EntityId{0, 1}));
  TEST_OK(limited.destroy(lim0));
  TEST_OK(limited.create(lim1));
  TEST_CHECK(lim1 == (EntityId{0, 2}));
  TEST_OK(limited.destroy(lim1));
  TEST_OK(limited.create(lim2));
  TEST_CHECK(lim2 == (EntityId{1, 1}));
  TEST_CHECK(!limited.is_alive(lim0));
  TEST_CHECK(!limited.is_alive(lim1));
  TEST_ERROR(limited.destroy(lim1), ErrorCategory::validation, "entity.stale_handle");

  EntityId lim3;
  TEST_OK(limited.create(lim3));
  TEST_CHECK(lim3 == (EntityId{2, 1}));
  EntityId lim4;
  TEST_OK(limited.create(lim4));
  TEST_CHECK(lim4 == (EntityId{3, 1}));
  TEST_OK(limited.destroy(lim2));
  EntityId lim5;
  TEST_OK(limited.create(lim5));
  TEST_CHECK(lim5 == (EntityId{1, 2}));
  TEST_OK(limited.destroy(lim5));
  TEST_ERROR(limited.destroy(lim5), ErrorCategory::validation, "entity.stale_handle");
  EntityId lim6;
  TEST_OK(limited.create(lim6));
  TEST_CHECK(lim6 == (EntityId{4, 1}));
  TEST_CHECK(limited.is_alive(lim3));
  TEST_CHECK(limited.is_alive(lim4));
  return true;
}

bool test_entity_ordering_and_snapshot()
{
  EntityStore first;
  EntityId a0;
  EntityId a1;
  EntityId a2;
  EntityId a4;
  TEST_OK(first.create(a0));
  TEST_OK(first.create(a1));
  TEST_OK(first.create(a2));
  TEST_OK(first.set_payload(a0, EntityPayload{10, 100}));
  TEST_OK(first.set_payload(a1, EntityPayload{11, 101}));
  TEST_OK(first.set_payload(a2, EntityPayload{12, 102}));
  TEST_OK(first.create(a4));
  TEST_OK(first.destroy(a4));

  EntityStore second;
  EntityId b0;
  EntityId b1;
  EntityId b2;
  TEST_OK(second.create(b0));
  TEST_OK(second.create(b1));
  TEST_OK(second.create(b2));
  TEST_OK(second.set_payload(b2, EntityPayload{12, 102}));
  TEST_OK(second.set_payload(b1, EntityPayload{11, 101}));
  TEST_OK(second.set_payload(b0, EntityPayload{10, 100}));

  TEST_CHECK(first.alive_entities() == second.alive_entities());
  TEST_CHECK(first.alive_entities() ==
             (std::vector<EntityId>{EntityId{0, 1}, EntityId{1, 1}, EntityId{2, 1}}));
  for (const EntityId id : first.alive_entities())
  {
    EntityPayload first_payload;
    EntityPayload second_payload;
    TEST_OK(first.get_payload(id, first_payload));
    TEST_OK(second.get_payload(id, second_payload));
    TEST_CHECK(first_payload == second_payload);
  }

  TEST_OK(first.destroy(a1));
  EntityId recycled;
  TEST_OK(first.create(recycled));
  TEST_CHECK(recycled == (EntityId{1, 2}));
  TEST_OK(first.set_payload(recycled, EntityPayload{13, 103}));
  TEST_CHECK(first.alive_entities() ==
             (std::vector<EntityId>{EntityId{0, 1}, EntityId{1, 2}, EntityId{2, 1}}));
  TEST_CHECK(!first.is_alive(a1));

  const EntityStoreSnapshot snapshot = first.capture();
  EntityStore restored(first.options());
  TEST_OK(restored.validate_snapshot(snapshot));
  TEST_OK(restored.restore(snapshot));
  TEST_CHECK(restored.capture() == snapshot);
  TEST_CHECK(restored.alive_entities() == first.alive_entities());
  for (const EntityId id : restored.alive_entities())
  {
    EntityPayload first_payload;
    EntityPayload restored_payload;
    TEST_OK(first.get_payload(id, first_payload));
    TEST_OK(restored.get_payload(id, restored_payload));
    TEST_CHECK(first_payload == restored_payload);
  }

  const EntityStoreSnapshot before_bad = restored.capture();
  EntityStoreSnapshot bad_options = snapshot;
  bad_options.options.max_generation = 7;
  TEST_ERROR(restored.restore(bad_options), ErrorCategory::validation, "entity.options_mismatch");
  TEST_CHECK(restored.capture() == before_bad);

  EntityStoreSnapshot bad_payload = snapshot;
  bool tampered_payload = false;
  for (EntitySlotSnapshot& slot : bad_payload.slots)
  {
    if (!slot.alive)
    {
      slot.payload = EntityPayload{1, 2};
      tampered_payload = true;
      break;
    }
  }
  TEST_CHECK(tampered_payload);
  TEST_ERROR(restored.restore(bad_payload), ErrorCategory::validation, "entity.invalid_snapshot");
  TEST_CHECK(restored.capture() == before_bad);

  EntityStore snapshot_store(EntityStoreOptions{2});
  EntityId x0;
  EntityId x1;
  EntityId x2;
  TEST_OK(snapshot_store.create(x0));
  TEST_OK(snapshot_store.create(x1));
  TEST_OK(snapshot_store.set_payload(x0, EntityPayload{1, 10}));
  TEST_OK(snapshot_store.set_payload(x1, EntityPayload{2, 20}));
  TEST_OK(snapshot_store.destroy(x0));
  TEST_OK(snapshot_store.destroy(x1));
  TEST_OK(snapshot_store.create(x2));
  TEST_CHECK(x2 == (EntityId{0, 2}));
  TEST_OK(snapshot_store.set_payload(x2, EntityPayload{3, 30}));
  const EntityStoreSnapshot limited_snapshot = snapshot_store.capture();
  EntityStore snapshot_restored(EntityStoreOptions{2});
  TEST_OK(snapshot_restored.restore(limited_snapshot));
  TEST_CHECK(snapshot_restored.capture() == limited_snapshot);
  TEST_OK(snapshot_store.destroy(x2));
  TEST_OK(snapshot_restored.destroy(x2));
  TEST_ERROR(snapshot_restored.destroy(x2), ErrorCategory::validation, "entity.stale_handle");
  EntityId next_original;
  EntityId next_restored;
  TEST_OK(snapshot_store.create(next_original));
  TEST_OK(snapshot_restored.create(next_restored));
  TEST_CHECK(next_original == (EntityId{1, 2}));
  TEST_CHECK(next_restored == next_original);
  TEST_CHECK(snapshot_store.capture() == snapshot_restored.capture());

  EntityStore exhausted_store(EntityStoreOptions{1});
  EntityId exhausted_id;
  TEST_OK(exhausted_store.create(exhausted_id));
  TEST_OK(exhausted_store.destroy(exhausted_id));
  EntityStoreSnapshot exhausted_snapshot = exhausted_store.capture();
  TEST_CHECK(exhausted_snapshot.slots.size() == 1);
  TEST_CHECK(exhausted_snapshot.slots[0].exhausted);
  exhausted_snapshot.slots[0].exhausted = false;
  EntityStore exhausted_restore(EntityStoreOptions{1});
  TEST_ERROR(exhausted_restore.restore(exhausted_snapshot), ErrorCategory::validation,
             "entity.invalid_snapshot");
  TEST_CHECK(exhausted_restore.alive_count() == 0);

  EntityStore isolated_a;
  EntityStore isolated_b;
  EntityId isolated_id;
  TEST_OK(isolated_a.create(isolated_id));
  TEST_CHECK(isolated_b.alive_count() == 0);
  TEST_CHECK(!isolated_b.is_alive(isolated_id));
  return true;
}

bool test_simulation_isolation()
{
  auto make_sim = [](Simulation& simulation, std::uint64_t seed, bool create_two_entities)
      -> Status
  {
    Status status = simulation.add_rng_stream("isolated", seed);
    if (!status)
      return status;
    status = simulation.register_system(
        SimulationPhase::prepare, "prepare",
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
  TEST_OK(first.initialize(ResolvedContent("isolation-rev", 0)));
  TEST_OK(second.initialize(ResolvedContent("isolation-rev", 0)));
  TEST_OK(first.advance_tick());
  TEST_OK(second.advance_tick());
  TEST_CHECK(first.current_tick() == 1);
  TEST_CHECK(second.current_tick() == 1);
  TEST_CHECK(first.entities().alive_count() == 1);
  TEST_CHECK(second.entities().alive_count() == 2);
  TEST_CHECK(first.state().counter() == 1);
  TEST_CHECK(second.state().counter() == 2);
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

}  // namespace

int main()
{
  if (!test_synthetic_state_and_resolved_content())
    return 1;
  if (!test_entity_lifecycle())
    return 2;
  if (!test_entity_ordering_and_snapshot())
    return 3;
  if (!test_simulation_isolation())
    return 4;
  return 0;
}
