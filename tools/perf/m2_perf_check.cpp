// Bounded M2 Release performance/scalability observation tool.
//
// This is a diagnostic check, not a benchmark framework or acceptance gate.
// It measures representative synthetic scenarios using <chrono> steady_clock
// and optional global allocation counting. It makes no production-game
// performance claims and applies no pass/fail timing thresholds.

#include <ct/content/package.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/content/resolver.hpp>
#include <ct/core/status.hpp>
#include <ct/sim/entity_store.hpp>
#include <ct/sim/rng.hpp>
#include <ct/sim/simulation.hpp>
#include <ct/sim/trace.hpp>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <memory>
#include <new>
#include <string_view>
#include <utility>
#include <vector>

#if defined(_MSC_VER)
#  include <malloc.h>
#endif

#ifdef CT_PERF_COUNT_ALLOCATIONS
namespace
{
std::uint64_t g_perf_allocations = 0;
}
#endif

#if defined(CT_PERF_COUNT_ALLOCATIONS)
void* operator new(std::size_t size)
{
  const std::size_t requested = size == 0u ? 1u : size;
  void* pointer = std::malloc(requested);
  if (pointer == nullptr)
    throw std::bad_alloc();
  ++g_perf_allocations;
  return pointer;
}

void* operator new[](std::size_t size)
{
  return ::operator new(size);
}

void* operator new(std::size_t size, const std::nothrow_t&) noexcept
{
  const std::size_t requested = size == 0u ? 1u : size;
  void* pointer = std::malloc(requested);
  if (pointer != nullptr)
    ++g_perf_allocations;
  return pointer;
}

void* operator new[](std::size_t size, const std::nothrow_t&) noexcept
{
  return ::operator new(size, std::nothrow);
}

void operator delete(void* pointer) noexcept
{
  std::free(pointer);
}

void operator delete[](void* pointer) noexcept
{
  std::free(pointer);
}

void operator delete(void* pointer, std::size_t) noexcept
{
  std::free(pointer);
}

void operator delete[](void* pointer, std::size_t) noexcept
{
  std::free(pointer);
}

void* allocate_aligned(std::size_t size, std::size_t alignment)
{
  const std::size_t requested = size == 0u ? alignment : size;
#  if defined(_MSC_VER)
  void* pointer = _aligned_malloc(requested, alignment);
#  else
  void* pointer = nullptr;
  if (posix_memalign(&pointer, alignment, requested) != 0)
    pointer = nullptr;
#  endif
  if (pointer == nullptr)
    throw std::bad_alloc();
  ++g_perf_allocations;
  return pointer;
}

void free_aligned(void* pointer) noexcept
{
#  if defined(_MSC_VER)
  _aligned_free(pointer);
#  else
  std::free(pointer);
#  endif
}

void* operator new(std::size_t size, std::align_val_t alignment)
{
  return allocate_aligned(size, static_cast<std::size_t>(alignment));
}

void* operator new[](std::size_t size, std::align_val_t alignment)
{
  return allocate_aligned(size, static_cast<std::size_t>(alignment));
}

void* operator new(std::size_t size, std::align_val_t alignment, const std::nothrow_t&) noexcept
{
  try
  {
    return allocate_aligned(size, static_cast<std::size_t>(alignment));
  }
  catch (const std::bad_alloc&)
  {
    return nullptr;
  }
}

void* operator new[](std::size_t size, std::align_val_t alignment, const std::nothrow_t&) noexcept
{
  try
  {
    return allocate_aligned(size, static_cast<std::size_t>(alignment));
  }
  catch (const std::bad_alloc&)
  {
    return nullptr;
  }
}

void operator delete(void* pointer, std::align_val_t) noexcept
{
  free_aligned(pointer);
}

void operator delete[](void* pointer, std::align_val_t) noexcept
{
  free_aligned(pointer);
}

void operator delete(void* pointer, std::size_t, std::align_val_t) noexcept
{
  free_aligned(pointer);
}

void operator delete[](void* pointer, std::size_t, std::align_val_t) noexcept
{
  free_aligned(pointer);
}
#endif

namespace
{

using ct::core::Status;
using ct::sim::EntityId;
using ct::sim::EntityPayload;
using ct::sim::EntityStore;
using ct::sim::RngService;
using ct::sim::Simulation;
using ct::sim::SimulationContext;
using ct::sim::SimulationPhase;
using ct::sim::SimulationSnapshot;

struct Options final
{
  bool quick{false};
};

struct Measurement final
{
  double elapsed_microseconds{0.0};
  std::uint64_t allocations{0};
  bool allocation_counting{false};
};

std::uint64_t allocation_snapshot() noexcept
{
#ifdef CT_PERF_COUNT_ALLOCATIONS
  return g_perf_allocations;
#else
  return 0u;
#endif
}

bool allocation_counting_enabled() noexcept
{
#ifdef CT_PERF_COUNT_ALLOCATIONS
  return true;
#else
  return false;
#endif
}

std::shared_ptr<const ct::content::ResolvedContent> make_perf_content()
{
  const auto report = [](const Status& status) -> std::shared_ptr<const ct::content::ResolvedContent>
  {
    if (!status)
    {
      const auto& diagnostic = status.diagnostics().front();
      std::cerr << "ct_m2_perf_check: fixture " << diagnostic.code << ": " << diagnostic.message << '\n';
    }
    return nullptr;
  };

  ct::content::PackageId package_id;
  Status status = ct::content::parse_package_id("perf_fixture", package_id);
  if (!status)
    return report(status);
  ct::content::PackageVersion version;
  status = ct::content::PackageVersion::parse("1.0.0", version);
  if (!status)
    return report(status);
  ct::content::ContributorId contributor;
  status = ct::content::parse_contributor_id("perf", contributor);
  if (!status)
    return report(status);
  ct::content::ContentNamespace name_space;
  status = ct::content::parse_content_namespace("perf.fixture", name_space);
  if (!status)
    return report(status);
  ct::content::ContentId trait_id;
  status = ct::content::ContentId::parse("perf.fixture:synthetic.trait/fixture", trait_id);
  if (!status)
    return report(status);

  ct::content::ContentPackage package;
  package.id = package_id;
  package.version = version;
  package.contributor = contributor;
  package.owned_namespaces.push_back(name_space);
  package.definitions.push_back(ct::content::SyntheticTraitDefinition{trait_id, "Perf fixture trait", 0});

  ct::content::PackageCatalog catalog;
  status = catalog.add(std::move(package));
  if (!status)
    return report(status);
  ct::content::ContentProfile profile;
  profile.name = "perf_profile";
  profile.packages.push_back(package_id);
  std::shared_ptr<const ct::content::ResolvedContent> content;
  status = ct::content::resolve_content(catalog, profile, content);
  if (!status)
    return report(status);
  return content;
}

template <typename Fn>
Measurement measure(Fn&& function)
{
  const std::uint64_t before_allocations = allocation_snapshot();
  const auto start = std::chrono::steady_clock::now();
  function();
  const auto finish = std::chrono::steady_clock::now();
  const std::uint64_t after_allocations = allocation_snapshot();
  Measurement result;
  result.elapsed_microseconds = std::chrono::duration<double, std::micro>(finish - start).count();
  result.allocation_counting = allocation_counting_enabled();
  result.allocations = result.allocation_counting ? after_allocations - before_allocations : 0u;
  return result;
}

bool report_status(const Status& status, std::string_view context)
{
  if (status)
    return true;
  const auto diagnostic = status.diagnostics().empty() ? ct::core::Diagnostic{ct::core::ErrorCategory::internal_defect,
                                                                              "perf.status", "unknown error"}
                                                       : status.diagnostics().front();
  std::cerr << "ct_m2_perf_check: " << context << " failed: " << ct::core::to_string(diagnostic.category) << '/'
            << diagnostic.code << ": " << diagnostic.message << '\n';
  return false;
}

const char* trace_mode(bool enabled)
{
#if defined(CT_PERF_BASELINE_COMPAT)
  (void)enabled;
  return "implicit-unbounded";
#else
  return enabled ? "enabled-bounded" : "disabled";
#endif
}

const char* ordinary_tick_snapshot()
{
#if defined(CT_PERF_BASELINE_COMPAT)
  return "every-tick";
#else
  return "none";
#endif
}

std::size_t trace_dropped(const Simulation& simulation)
{
#if defined(CT_PERF_BASELINE_COMPAT)
  (void)simulation;
  return 0u;
#else
  return simulation.trace_dropped();
#endif
}

bool configure_trace_for_perf(Simulation& simulation, bool enabled, std::size_t max_events)
{
#if defined(CT_PERF_BASELINE_COMPAT)
  (void)simulation;
  (void)enabled;
  (void)max_events;
  return true;
#else
  return report_status(simulation.configure_trace(ct::sim::TraceOptions{enabled, max_events}), "configure_trace");
#endif
}

void print_row(std::string_view scenario, std::uint64_t entities, std::uint64_t ticks, std::uint64_t operations,
               std::string_view trace_label, const Measurement& measurement, std::size_t trace_events,
               std::size_t dropped)
{
  std::cout << "scenario=" << scenario << " entities=" << entities << " ticks=" << ticks << " ops=" << operations
            << " trace_mode=" << trace_label << " elapsed_us=" << std::fixed << std::setprecision(1)
            << measurement.elapsed_microseconds << " allocations=";
  if (measurement.allocation_counting)
    std::cout << measurement.allocations;
  else
    std::cout << "n/a";
  std::cout << " trace_events=" << trace_events << " trace_dropped=" << dropped
            << " ordinary_tick_snapshot=" << ordinary_tick_snapshot() << '\n';
}

bool run_empty_ticks(std::uint64_t tick_count, bool trace_enabled, std::size_t trace_limit)
{
  Simulation simulation;
  if (!configure_trace_for_perf(simulation, trace_enabled, trace_limit))
    return false;
  const auto content = make_perf_content();
  if (content == nullptr || !report_status(simulation.initialize(content, 0), "empty init"))
    return false;

  bool failed = false;
  const Measurement measurement = measure(
    [&]()
    {
      for (std::uint64_t tick = 0; tick < tick_count; ++tick)
        if (!simulation.advance_tick())
          failed = true;
    });
  if (failed)
  {
    std::cerr << "ct_m2_perf_check: empty tick failed\n";
    return false;
  }
  print_row("empty_ticks", 0u, simulation.current_tick(), 0u, trace_mode(trace_enabled), measurement,
            simulation.trace().size(), trace_dropped(simulation));
  return true;
}

Status add_work_scenario(Simulation& simulation, std::uint64_t entity_target)
{
  Status status = simulation.add_rng_stream("alpha", 1234);
  if (!status)
    return status;
  status = simulation.add_rng_stream("beta", 5678);
  if (!status)
    return status;

  status = simulation.register_system(
    SimulationPhase::prepare, "populate",
    [entity_target](SimulationContext& context) -> Status
    {
      if (context.tick_index() != 0u)
        return Status::ok();
      for (std::uint64_t index = 0; index < entity_target; ++index)
      {
        EntityId entity;
        Status step = context.entities().create(entity);
        if (!step)
          return step;
        step = context.entities().set_payload(
          entity, EntityPayload{static_cast<std::uint64_t>(index), static_cast<std::int64_t>(index)});
        if (!step)
          return step;
      }
      return Status::ok();
    });
  if (!status)
    return status;

  return simulation.register_system(SimulationPhase::simulate, "work",
                                    [](SimulationContext& context) -> Status
                                    {
                                      std::uint64_t first_draw = 0;
                                      Status step = context.draw_bounded("alpha", 6, first_draw);
                                      if (!step)
                                        return step;
                                      std::uint64_t second_draw = 0;
                                      step = context.draw_bounded("beta", 4, second_draw);
                                      if (!step)
                                        return step;
                                      context.observe("tick", static_cast<std::int64_t>(context.tick_index()));
                                      const auto alive = context.entities().alive_entities();
                                      if (!alive.empty())
                                      {
                                        const EntityId first = alive.front();
                                        EntityPayload payload{};
                                        step = context.entities().get_payload(first, payload);
                                        if (!step)
                                          return step;
                                        payload.value += static_cast<std::int64_t>(first_draw + second_draw);
                                        step = context.entities().set_payload(first, payload);
                                        if (!step)
                                          return step;
                                      }
                                      return context.state().apply_delta(1);
                                    });
}

bool run_repeated_ticks(std::uint64_t tick_count, std::uint64_t entity_count, bool trace_enabled,
                        std::size_t trace_limit)
{
  Simulation simulation;
  if (!configure_trace_for_perf(simulation, trace_enabled, trace_limit))
    return false;
  if (!report_status(add_work_scenario(simulation, entity_count), "work scenario"))
    return false;
  const auto content = make_perf_content();
  if (content == nullptr || !report_status(simulation.initialize(content, 0), "repeated init"))
    return false;

  // Populate entities before measurement so creation cost is not mixed with
  // ordinary tick cost.
  if (!report_status(simulation.advance_tick(), "populate tick"))
    return false;

  bool failed = false;
  const Measurement measurement = measure(
    [&]()
    {
      for (std::uint64_t tick = 0; tick < tick_count; ++tick)
        if (!simulation.advance_tick())
          failed = true;
    });
  if (failed)
  {
    std::cerr << "ct_m2_perf_check: repeated tick failed\n";
    return false;
  }
  print_row("repeated_ticks", entity_count, tick_count, 0u, trace_mode(trace_enabled), measurement,
            simulation.trace().size(), trace_dropped(simulation));
  return true;
}

bool run_entity_scaling(std::uint64_t tick_count, std::uint64_t entity_count)
{
  // Entity scaling measures ordinary empty ticks while N entities stay alive.
  Simulation simulation;
  if (!configure_trace_for_perf(simulation, false, 0))
    return false;
  Status status = simulation.register_system(
    SimulationPhase::prepare, "populate",
    [entity_count](SimulationContext& context) -> Status
    {
      if (context.tick_index() != 0u)
        return Status::ok();
      for (std::uint64_t index = 0; index < entity_count; ++index)
      {
        EntityId entity;
        Status step = context.entities().create(entity);
        if (!step)
          return step;
        step = context.entities().set_payload(
          entity, EntityPayload{static_cast<std::uint64_t>(index), static_cast<std::int64_t>(index)});
        if (!step)
          return step;
      }
      return Status::ok();
    });
  if (!report_status(status, "scaling scenario"))
    return false;
  const auto content = make_perf_content();
  if (content == nullptr || !report_status(simulation.initialize(content, 0), "scaling init"))
    return false;
  if (!report_status(simulation.advance_tick(), "scaling populate tick"))
    return false;

  bool failed = false;
  const Measurement measurement = measure(
    [&]()
    {
      for (std::uint64_t tick = 0; tick < tick_count; ++tick)
        if (!simulation.advance_tick())
          failed = true;
    });
  if (failed)
  {
    std::cerr << "ct_m2_perf_check: scaling tick failed\n";
    return false;
  }
  print_row("entity_scaling", simulation.entities().alive_count(), tick_count, 0u, trace_mode(false), measurement,
            simulation.trace().size(), trace_dropped(simulation));
  return true;
}

bool run_create_destroy_reuse(std::uint64_t count)
{
  EntityStore store;
  std::vector<EntityId> entities;
  bool failed = false;

  const Measurement measurement = measure(
    [&]()
    {
      entities.reserve(static_cast<std::size_t>(count));
      for (std::uint64_t index = 0; index < count; ++index)
      {
        EntityId entity;
        if (!store.create(entity))
        {
          failed = true;
          return;
        }
        entities.push_back(entity);
      }
      for (const EntityId entity : entities)
      {
        if (!store.destroy(entity))
        {
          failed = true;
          return;
        }
      }
      entities.clear();
      for (std::uint64_t index = 0; index < count; ++index)
      {
        EntityId entity;
        if (!store.create(entity))
        {
          failed = true;
          return;
        }
        entities.push_back(entity);
      }
    });

  if (failed || store.alive_count() != static_cast<std::size_t>(count))
  {
    std::cerr << "ct_m2_perf_check: create/destroy/reuse failed\n";
    return false;
  }
  print_row("create_destroy_reuse", count, 0u, count * 3u, "off", measurement, 0u, 0u);
  return true;
}

bool run_named_rng_draws(std::uint64_t draw_count)
{
  RngService service;
  bool failed = false;
  if (!report_status(service.add_stream("field", 42), "rng add stream"))
    return false;
  if (!report_status(service.add_stream("battle", 99), "rng add stream"))
    return false;

  const Measurement measurement = measure(
    [&]()
    {
      for (std::uint64_t draw = 0; draw < draw_count; ++draw)
      {
        std::uint64_t value = 0;
        const char* stream = (draw % 2u == 0u) ? "field" : "battle";
        if (!service.next_bounded(stream, 6, value))
          failed = true;
      }
    });
  if (failed)
  {
    std::cerr << "ct_m2_perf_check: named rng draw failed\n";
    return false;
  }
  print_row("named_rng_draws", 0u, 0u, draw_count, "off", measurement, 0u, 0u);
  return true;
}

bool run_snapshot_restore(std::uint64_t entity_count, std::uint64_t iterations)
{
  Simulation simulation;
  if (!configure_trace_for_perf(simulation, false, 0))
    return false;
  if (!report_status(add_work_scenario(simulation, entity_count), "snapshot scenario"))
    return false;
  const auto content = make_perf_content();
  if (content == nullptr || !report_status(simulation.initialize(content, 0), "snapshot init"))
    return false;
  if (!report_status(simulation.advance_tick(), "snapshot populate tick"))
    return false;

  SimulationSnapshot baseline;
  if (!report_status(simulation.snapshot(baseline), "baseline snapshot"))
    return false;

  bool failed = false;
  SimulationSnapshot restored;
  const Measurement measurement = measure(
    [&]()
    {
      for (std::uint64_t iteration = 0; iteration < iterations; ++iteration)
      {
        if (!simulation.restore(baseline))
        {
          failed = true;
          return;
        }
        if (!simulation.snapshot(restored))
        {
          failed = true;
          return;
        }
      }
    });
  if (failed || !(restored == baseline))
  {
    std::cerr << "ct_m2_perf_check: snapshot/restore failed\n";
    return false;
  }
  print_row("snapshot_restore", entity_count, 0u, iterations * 2u, "off", measurement, simulation.trace().size(),
            trace_dropped(simulation));
  (void)restored;
  return true;
}

} // namespace

int main(int argc, char** argv)
{
  Options options;
  for (int index = 1; index < argc; ++index)
  {
    const std::string_view argument(argv[index]);
    if (argument == "--quick")
    {
      options.quick = true;
      continue;
    }
    if (argument == "--help" || argument == "-h")
    {
      std::cout << "Usage: ct_m2_perf_check [--quick] [--help]\n";
      return 0;
    }
    std::cerr << "ct_m2_perf_check: unknown option: " << argument << '\n';
    return 2;
  }

  const std::uint64_t ticks = options.quick ? 20u : 500u;
  const std::uint64_t scaling_ticks = options.quick ? 10u : 100u;
  const std::uint64_t rng_draws = options.quick ? 2000u : 200000u;
  const std::uint64_t reuse_count = options.quick ? 100u : 5000u;
  const std::uint64_t snapshot_entities = options.quick ? 20u : 500u;
  const std::uint64_t snapshot_iterations = options.quick ? 5u : 200u;
  const std::size_t trace_limit = 1024u;

  std::cout << "ct_m2_perf_check: configuration build="
#if defined(NDEBUG)
            << "Release"
#else
            << "non-Release"
#endif
            << " allocation_counting=" << (allocation_counting_enabled() ? "enabled" : "disabled")
            << " quick=" << (options.quick ? "yes" : "no") << '\n';

  if (!run_empty_ticks(ticks, false, trace_limit))
    return 1;
#ifndef CT_PERF_BASELINE_COMPAT
  if (!run_empty_ticks(ticks, true, trace_limit))
    return 1;
#endif
  if (!run_repeated_ticks(ticks, 1u, false, trace_limit))
    return 1;
  if (!run_repeated_ticks(ticks, 1u, true, trace_limit))
    return 1;

  for (const std::uint64_t entity_count : {std::uint64_t{100}, std::uint64_t{1000}, std::uint64_t{10000}})
  {
    const std::uint64_t count = options.quick ? (entity_count == 10000u ? 200u : entity_count) : entity_count;
    if (!run_entity_scaling(scaling_ticks, count))
      return 1;
  }

  if (!run_create_destroy_reuse(reuse_count))
    return 1;
  if (!run_named_rng_draws(rng_draws))
    return 1;
  if (!run_snapshot_restore(snapshot_entities, snapshot_iterations))
    return 1;

  std::cout << "summary=ok\n";
  return 0;
}
