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

using ct::content::ResolvedContent;
using ct::core::ErrorCategory;
using ct::core::Status;
using ct::sim::EntityId;
using ct::sim::EntityPayload;
using ct::sim::Simulation;
using ct::sim::SimulationContext;
using ct::sim::SimulationPhase;
using ct::sim::SimulationSnapshot;
using ct::sim::SyntheticHandover;
using ct::sim::TraceOptions;
using test_m3_support::make_fixture_content;

void register_deterministic_scenario(Simulation& simulation, std::uint64_t seed)
{
  test_m3_support::require_ok(simulation.add_rng_stream("alpha", seed), "add alpha stream");
  test_m3_support::require_ok(simulation.add_rng_stream("beta", seed ^ 0x9E3779B97F4A7C15ULL), "add beta stream");
  test_m3_support::require_ok(simulation.register_system(SimulationPhase::prepare, "stage",
                                                         [](SimulationContext& context) -> Status
                                                         {
                                                           const std::uint64_t tick = context.tick_index();
                                                           const std::int64_t delta = (tick % 3u == 0u) ? 2 : -1;
                                                           return context.stage_handover(
                                                             SyntheticHandover{tick, tick + 1u, delta});
                                                         }),
                              "register stage system");
  test_m3_support::require_ok(
    simulation.register_system(
      SimulationPhase::simulate, "simulate",
      [](SimulationContext& context) -> Status
      {
        SyntheticHandover handover;
        Status step = context.consume_handover(handover);
        if (!step)
          return step;
        step = context.state().apply_delta(handover.value);
        if (!step)
          return step;
        std::uint64_t alpha_draw = 0;
        step = context.draw_bounded("alpha", 6, alpha_draw);
        if (!step)
          return step;
        std::uint64_t beta_draw = 0;
        step = context.draw_bounded("beta", 4, beta_draw);
        if (!step)
          return step;
        step =
          context.state().apply_delta(static_cast<std::int64_t>(alpha_draw) - static_cast<std::int64_t>(beta_draw));
        if (!step)
          return step;

        EntityId entity;
        step = context.entities().create(entity);
        if (!step)
          return step;
        step = context.entities().set_payload(
          entity, EntityPayload{context.tick_index(), static_cast<std::int64_t>(alpha_draw * 10u + beta_draw)});
        if (!step)
          return step;
        context.observe("integration_tick", static_cast<std::int64_t>(context.tick_index()));
        context.observe("integration_alpha", static_cast<std::int64_t>(alpha_draw));
        return Status::ok();
      }),
    "register simulate system");
  test_m3_support::require_ok(
    simulation.register_system(SimulationPhase::finalize, "observe",
                               [](SimulationContext& context) -> Status
                               {
                                 context.observe("integration_counter", context.state().counter());
                                 context.observe("integration_entities",
                                                 static_cast<std::int64_t>(context.entities().alive_count()));
                                 return Status::ok();
                               }),
    "register finalize system");
}

bool test_bound_content_tick_trace_and_lifetime()
{
  std::weak_ptr<const ResolvedContent> observer;
  std::string expected_revision;
  {
    std::shared_ptr<const ResolvedContent> content = make_fixture_content("m2_integration");
    observer = content;
    expected_revision = content->revision();

    std::vector<int> phase_order;
    Simulation simulation;
    TEST_CHECK(simulation.resolved_content() == nullptr);
    TEST_OK(simulation.add_rng_stream("integration", 12345));
    TEST_OK(simulation.register_system(SimulationPhase::prepare, "record-prepare",
                                       [&phase_order](SimulationContext& context) -> Status
                                       {
                                         phase_order.push_back(0);
                                         return context.stage_handover(
                                           SyntheticHandover{context.tick_index(), context.tick_index() + 1u, 2});
                                       }));
    TEST_OK(simulation.register_system(
      SimulationPhase::simulate, "record-simulate",
      [&phase_order](SimulationContext& context) -> Status
      {
        phase_order.push_back(1);
        SyntheticHandover handover;
        Status step = context.consume_handover(handover);
        if (!step)
          return step;
        step = context.state().apply_delta(handover.value);
        if (!step)
          return step;
        std::uint64_t draw = 0;
        step = context.draw_bounded("integration", 5, draw);
        if (!step)
          return step;
        step = context.state().apply_delta(static_cast<std::int64_t>(draw));
        if (!step)
          return step;

        EntityId entity;
        step = context.entities().create(entity);
        if (!step)
          return step;
        step =
          context.entities().set_payload(entity, EntityPayload{context.tick_index(), static_cast<std::int64_t>(draw)});
        if (!step)
          return step;
        context.observe("integration_tick", static_cast<std::int64_t>(context.tick_index()));
        return Status::ok();
      }));
    TEST_OK(simulation.register_system(SimulationPhase::finalize, "record-finalize",
                                       [&phase_order](SimulationContext& context) -> Status
                                       {
                                         phase_order.push_back(2);
                                         context.observe("integration_state", context.state().counter());
                                         return Status::ok();
                                       }));
    TEST_OK(simulation.configure_trace(TraceOptions{true, 128}));
    TEST_OK(simulation.initialize(content, 5));
    TEST_CHECK(simulation.resolved_content() == content.get());
    TEST_CHECK(simulation.resolved_content()->revision() == expected_revision);
    TEST_CHECK(simulation.state().counter() == 5);
    TEST_CHECK(simulation.current_tick() == 0);

    const ResolvedContent* raw_content = simulation.resolved_content();
    const std::string semantic_before = raw_content->semantic_text();
    const std::string provenance_before = raw_content->provenance_text();
    content.reset();
    TEST_CHECK(!observer.expired());
    TEST_CHECK(simulation.resolved_content() == raw_content);
    TEST_CHECK(simulation.resolved_content()->revision() == expected_revision);

    for (std::uint64_t tick = 0; tick < 4u; ++tick)
      TEST_OK(simulation.advance_tick());
    TEST_CHECK(simulation.current_tick() == 4u);
    TEST_CHECK(simulation.state().updates() == 8u);
    TEST_CHECK(simulation.state().counter() != 5);
    TEST_CHECK(simulation.entities().alive_count() == 4u);
    TEST_CHECK(phase_order == (std::vector<int>{0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2}));
    TEST_CHECK(raw_content->revision() == expected_revision);
    TEST_CHECK(raw_content->semantic_text() == semantic_before);
    TEST_CHECK(raw_content->provenance_text() == provenance_before);
    TEST_CHECK(!observer.expired());

    // Ordinary gameplay mutations and tracing do not modify shared resolved content.
    TEST_CHECK(!simulation.trace().empty());
    TEST_CHECK(simulation.trace_dropped() == 0u);
    const std::string trace = simulation.trace_text();
    TEST_CHECK(trace.find("integration_tick") != std::string::npos);
    TEST_CHECK(simulation.trace_fingerprint() != 0u);
    TEST_CHECK(raw_content->semantic_text() == semantic_before);
    TEST_CHECK(!observer.expired());

    SimulationSnapshot snapshot;
    TEST_OK(simulation.snapshot(snapshot));
    TEST_CHECK(snapshot.content_revision == expected_revision);
    TEST_CHECK(snapshot.completed_ticks == 4u);
    TEST_CHECK(simulation.resolved_content() == raw_content);
    TEST_CHECK(!observer.expired());
  }
  TEST_CHECK(observer.expired());
  return true;
}

bool test_content_binding_failure_and_mismatch()
{
  Simulation uninitialized;
  TEST_ERROR(uninitialized.initialize(nullptr, 3), ErrorCategory::validation, "content.missing");
  TEST_CHECK(!uninitialized.is_initialized());
  TEST_CHECK(uninitialized.resolved_content() == nullptr);
  TEST_OK(
    uninitialized.register_system(SimulationPhase::prepare, "retry", [](SimulationContext&) { return Status::ok(); }));
  SimulationSnapshot no_snapshot;
  TEST_ERROR(uninitialized.snapshot(no_snapshot), ErrorCategory::refused, "simulation.not_initialized");
  const auto content_a = make_fixture_content("binding_a");
  const auto content_b = make_fixture_content("binding_b");
  TEST_CHECK(content_a->revision() != content_b->revision());
  TEST_OK(uninitialized.initialize(content_a, 2));
  TEST_CHECK(uninitialized.resolved_content() == content_a.get());
  TEST_CHECK(uninitialized.state().counter() == 2);
  TEST_ERROR(uninitialized.initialize(content_b, 9), ErrorCategory::refused, "simulation.already_initialized");
  TEST_CHECK(uninitialized.resolved_content() == content_a.get());

  Simulation simulation_a;
  TEST_OK(simulation_a.register_system(
    SimulationPhase::prepare, "stage-a", [](SimulationContext& context) -> Status
    { return context.stage_handover(SyntheticHandover{context.tick_index(), context.tick_index() + 1u, 1}); }));
  TEST_OK(simulation_a.register_system(SimulationPhase::simulate, "consume-a",
                                       [](SimulationContext& context) -> Status
                                       {
                                         SyntheticHandover handover;
                                         const Status status = context.consume_handover(handover);
                                         if (!status)
                                           return status;
                                         return context.state().apply_delta(handover.value);
                                       }));
  TEST_OK(simulation_a.initialize(content_a, 7));
  TEST_OK(simulation_a.advance_tick());
  SimulationSnapshot snapshot_a;
  TEST_OK(simulation_a.snapshot(snapshot_a));
  TEST_CHECK(snapshot_a.content_revision == content_a->revision());

  Simulation simulation_b;
  TEST_OK(simulation_b.initialize(content_b, 7));
  TEST_CHECK(simulation_b.state_fingerprint() != simulation_a.state_fingerprint());
  const std::uint64_t fingerprint_b = simulation_b.state_fingerprint();
  TEST_ERROR(simulation_b.restore(snapshot_a), ErrorCategory::validation, "snapshot.content_mismatch");
  TEST_CHECK(simulation_b.current_tick() == 0);
  TEST_CHECK(simulation_b.state().counter() == 7);
  TEST_CHECK(simulation_b.state_fingerprint() == fingerprint_b);
  TEST_CHECK(simulation_b.resolved_content() == content_b.get());
  TEST_CHECK(simulation_b.resolved_content()->revision() == content_b->revision());
  TEST_CHECK(simulation_b.trace().empty());

  TEST_OK(simulation_b.shutdown());
  TEST_ERROR(simulation_b.initialize(content_a, 0), ErrorCategory::refused, "simulation.stopped");
  TEST_CHECK(simulation_b.resolved_content() == content_b.get());
  return true;
}

bool test_deterministic_rng_snapshot_and_trace_with_equivalent_content()
{
  const auto content_first = make_fixture_content("equivalent_integration");
  const auto content_second = make_fixture_content("equivalent_integration");
  TEST_CHECK(content_first != content_second);
  TEST_CHECK(content_first->revision() == content_second->revision());
  TEST_CHECK(content_first->semantic_fingerprint() == content_second->semantic_fingerprint());

  Simulation first;
  Simulation second;
  register_deterministic_scenario(first, 99);
  register_deterministic_scenario(second, 99);
  TEST_OK(first.configure_trace(TraceOptions{true, 256}));
  TEST_OK(second.configure_trace(TraceOptions{true, 256}));
  TEST_OK(first.initialize(content_first, 7));
  TEST_OK(second.initialize(content_second, 7));
  TEST_CHECK(first.resolved_content() != second.resolved_content());
  TEST_CHECK(first.resolved_content()->revision() == second.resolved_content()->revision());
  TEST_CHECK(first.state_fingerprint() == second.state_fingerprint());

  for (std::uint64_t tick = 0; tick < 3u; ++tick)
  {
    TEST_OK(first.advance_tick());
    TEST_OK(second.advance_tick());
  }
  TEST_CHECK(first.current_tick() == 3u);
  TEST_CHECK(second.current_tick() == 3u);
  TEST_CHECK(first.state_fingerprint() == second.state_fingerprint());
  TEST_CHECK(first.trace_text() == second.trace_text());
  TEST_CHECK(first.trace_fingerprint() == second.trace_fingerprint());

  SimulationSnapshot first_snapshot;
  SimulationSnapshot second_snapshot;
  TEST_OK(first.snapshot(first_snapshot));
  TEST_OK(second.snapshot(second_snapshot));
  TEST_CHECK(first_snapshot == second_snapshot);
  TEST_CHECK(first_snapshot.content_revision == content_first->revision());

  for (std::uint64_t tick = 0; tick < 3u; ++tick)
  {
    TEST_OK(first.advance_tick());
    TEST_OK(second.advance_tick());
  }
  TEST_CHECK(first.current_tick() == 6u);
  TEST_CHECK(first.trace_text() == second.trace_text());
  TEST_CHECK(first.trace_fingerprint() == second.trace_fingerprint());

  TEST_OK(first.restore(first_snapshot));
  TEST_OK(second.restore(second_snapshot));
  TEST_CHECK(first.current_tick() == 3u);
  TEST_CHECK(second.current_tick() == 3u);
  TEST_CHECK(first.state().counter() == second.state().counter());
  TEST_CHECK(first.state().updates() == second.state().updates());
  TEST_CHECK(first.state_fingerprint() == second.state_fingerprint());
  TEST_CHECK(first.trace().empty());
  TEST_CHECK(second.trace().empty());
  TEST_CHECK(first.resolved_content()->revision() == content_first->revision());
  TEST_CHECK(second.resolved_content()->revision() == content_second->revision());

  // Continuing after restore reproduces equivalent RNG, entity, state and trace output.
  for (std::uint64_t tick = 0; tick < 2u; ++tick)
  {
    TEST_OK(first.advance_tick());
    TEST_OK(second.advance_tick());
  }
  TEST_CHECK(first.state_fingerprint() == second.state_fingerprint());
  TEST_CHECK(first.trace_text() == second.trace_text());
  TEST_CHECK(first.trace_fingerprint() == second.trace_fingerprint());
  TEST_CHECK(first.entities().alive_count() == second.entities().alive_count());
  TEST_CHECK(first.entities().capture() == second.entities().capture());
  return true;
}

bool test_entity_handle_lifetime_across_restore_with_immutable_content()
{
  const auto content = make_fixture_content("entity_restore");
  std::optional<EntityId> first_entity;
  Simulation simulation;
  TEST_OK(simulation.register_system(SimulationPhase::simulate, "entities",
                                     [&first_entity](SimulationContext& context) -> Status
                                     {
                                       EntityId entity;
                                       Status status = context.entities().create(entity);
                                       if (!status)
                                         return status;
                                       status = context.entities().set_payload(
                                         entity, EntityPayload{context.tick_index(),
                                                               static_cast<std::int64_t>(context.tick_index()) * 10});
                                       if (!status)
                                         return status;
                                       if (context.tick_index() == 0u)
                                         first_entity = entity;
                                       context.observe("entity_index", static_cast<std::int64_t>(entity.index()));
                                       return Status::ok();
                                     }));
  TEST_OK(simulation.initialize(content, 0));
  TEST_OK(simulation.advance_tick());
  TEST_CHECK(first_entity.has_value());
  TEST_CHECK(first_entity->valid());
  TEST_CHECK(simulation.entities().is_alive(*first_entity));
  TEST_CHECK(simulation.entities().alive_count() == 1u);

  SimulationSnapshot snapshot;
  TEST_OK(simulation.snapshot(snapshot));
  TEST_CHECK(snapshot.content_revision == content->revision());
  TEST_CHECK(snapshot.entities.records.size() == 1u);
  TEST_OK(simulation.advance_tick());
  TEST_CHECK(simulation.entities().alive_count() == 2u);
  TEST_CHECK(simulation.entities().is_alive(*first_entity));
  const std::string semantic_before = content->semantic_text();

  TEST_OK(simulation.restore(snapshot));
  TEST_CHECK(simulation.current_tick() == 1u);
  TEST_CHECK(simulation.resolved_content() == content.get());
  TEST_CHECK(simulation.resolved_content()->revision() == snapshot.content_revision);
  TEST_CHECK(content->semantic_text() == semantic_before);
  TEST_CHECK(simulation.entities().alive_count() == 1u);
  TEST_CHECK(!simulation.entities().is_alive(*first_entity));
  EntityPayload stale_payload;
  TEST_ERROR(simulation.entities().get_payload(*first_entity, stale_payload), ErrorCategory::validation,
             "entity.stale_handle");

  const auto alive = simulation.entities().alive_entities();
  TEST_CHECK(alive.size() == 1u);
  TEST_CHECK(simulation.entities().is_alive(alive.front()));
  EntityPayload payload;
  TEST_OK(simulation.entities().get_payload(alive.front(), payload));
  TEST_CHECK(payload == (EntityPayload{0, 0}));

  TEST_OK(simulation.advance_tick());
  TEST_CHECK(simulation.entities().alive_count() == 2u);
  TEST_CHECK(simulation.resolved_content() == content.get());
  TEST_CHECK(content->revision() == snapshot.content_revision);
  return true;
}

} // namespace

int main()
{
  if (!test_bound_content_tick_trace_and_lifetime())
    return 1;
  if (!test_content_binding_failure_and_mismatch())
    return 2;
  if (!test_deterministic_rng_snapshot_and_trace_with_equivalent_content())
    return 3;
  if (!test_entity_handle_lifetime_across_restore_with_immutable_content())
    return 4;
  return 0;
}
