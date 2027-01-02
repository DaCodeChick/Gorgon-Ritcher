// Bounded performance/scalability observation tool.
//
// This is a diagnostic check, not a benchmark framework or performance gate.
// It measures representative synthetic scenarios using <chrono> steady_clock
// and optional global allocation counting. It makes no production performance
// claims and applies no pass/fail timing thresholds.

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
#include <memory>
#include <new>
#include <print>
#include <string_view>
#include <utility>
#include <vector>

#if defined(_MSC_VER)
#  include <malloc.h>
#endif

#ifdef CT_PERF_COUNT_ALLOCATIONS
namespace
{
std::uint64_t gPerfAllocations = 0;
}
#endif

#if defined(CT_PERF_COUNT_ALLOCATIONS)
void* operator new(std::size_t size)
{
  const std::size_t requested = size == 0u ? 1u : size;
  void* pointer = std::malloc(requested);
  if (pointer == nullptr)
    throw std::bad_alloc();
  ++gPerfAllocations;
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
    ++gPerfAllocations;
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

void* AllocateAligned(std::size_t size, std::size_t alignment)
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
  ++gPerfAllocations;
  return pointer;
}

void FreeAligned(void* pointer) noexcept
{
#  if defined(_MSC_VER)
  _aligned_free(pointer);
#  else
  std::free(pointer);
#  endif
}

void* operator new(std::size_t size, std::align_val_t alignment)
{
  return AllocateAligned(size, static_cast<std::size_t>(alignment));
}

void* operator new[](std::size_t size, std::align_val_t alignment)
{
  return AllocateAligned(size, static_cast<std::size_t>(alignment));
}

void* operator new(std::size_t size, std::align_val_t alignment, const std::nothrow_t&) noexcept
{
  try
  {
    return AllocateAligned(size, static_cast<std::size_t>(alignment));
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
    return AllocateAligned(size, static_cast<std::size_t>(alignment));
  }
  catch (const std::bad_alloc&)
  {
    return nullptr;
  }
}

void operator delete(void* pointer, std::align_val_t) noexcept
{
  FreeAligned(pointer);
}

void operator delete[](void* pointer, std::align_val_t) noexcept
{
  FreeAligned(pointer);
}

void operator delete(void* pointer, std::size_t, std::align_val_t) noexcept
{
  FreeAligned(pointer);
}

void operator delete[](void* pointer, std::size_t, std::align_val_t) noexcept
{
  FreeAligned(pointer);
}
#endif

namespace
{

using CT::Core::Status;
using CT::Sim::EntityID;
using CT::Sim::EntityPayload;
using CT::Sim::EntityStore;
using CT::Sim::RNGService;
using CT::Sim::Simulation;
using CT::Sim::SimulationContext;
using CT::Sim::SimulationPhase;
using CT::Sim::SimulationSnapshot;

struct Options final
{
  bool quick{false};
};

struct Measurement final
{
  double elapsedMicroseconds{0.0};
  std::uint64_t allocations{0};
  bool allocationCounting{false};
};

std::uint64_t AllocationSnapshot() noexcept
{
#ifdef CT_PERF_COUNT_ALLOCATIONS
  return gPerfAllocations;
#else
  return 0u;
#endif
}

bool AllocationCountingEnabled() noexcept
{
#ifdef CT_PERF_COUNT_ALLOCATIONS
  return true;
#else
  return false;
#endif
}

std::shared_ptr<const CT::Content::ResolvedContent> MakePerfContent()
{
  const auto report = [](const Status& status) -> std::shared_ptr<const CT::Content::ResolvedContent>
  {
    if (!status)
    {
      const auto& diagnostic = status.Diagnostics().front();
      std::println(stderr, "ct_m2_perf_check: fixture {}: {}", diagnostic.code, diagnostic.message);
    }
    return nullptr;
  };

  CT::Content::PackageID packageID;
  Status status = CT::Content::ParsePackageID("perf_fixture", packageID);
  if (!status)
    return report(status);
  CT::Content::PackageVersion version;
  status = CT::Content::PackageVersion::Parse("1.0.0", version);
  if (!status)
    return report(status);
  CT::Content::ContributorID contributor;
  status = CT::Content::ParseContributorID("perf", contributor);
  if (!status)
    return report(status);
  CT::Content::ContentNamespace nameSpace;
  status = CT::Content::ParseContentNamespace("perf.fixture", nameSpace);
  if (!status)
    return report(status);
  CT::Content::ContentID traitID;
  status = CT::Content::ContentID::Parse("perf.fixture:synthetic.trait/fixture", traitID);
  if (!status)
    return report(status);

  CT::Content::ContentPackage package;
  package.id = packageID;
  package.version = version;
  package.contributor = contributor;
  package.ownedNamespaces.push_back(nameSpace);
  package.definitions.push_back(CT::Content::SyntheticTraitDefinition{traitID, "Perf fixture trait", 0});

  CT::Content::PackageCatalog catalog;
  status = catalog.Add(std::move(package));
  if (!status)
    return report(status);
  CT::Content::ContentProfile profile;
  profile.name = "perf_profile";
  profile.packages.push_back(packageID);
  std::shared_ptr<const CT::Content::ResolvedContent> content;
  status = CT::Content::ResolveContent(catalog, profile, content);
  if (!status)
    return report(status);
  return content;
}

template <typename Fn>
Measurement Measure(Fn&& function)
{
  const std::uint64_t beforeAllocations = AllocationSnapshot();
  const auto start = std::chrono::steady_clock::now();
  function();
  const auto finish = std::chrono::steady_clock::now();
  const std::uint64_t afterAllocations = AllocationSnapshot();
  Measurement result;
  result.elapsedMicroseconds = std::chrono::duration<double, std::micro>(finish - start).count();
  result.allocationCounting = AllocationCountingEnabled();
  result.allocations = result.allocationCounting ? afterAllocations - beforeAllocations : 0u;
  return result;
}

bool ReportStatus(const Status& status, std::string_view context)
{
  if (status)
    return true;
  const auto diagnostic = status.Diagnostics().empty() ? CT::Core::Diagnostic{CT::Core::ErrorCategory::InternalDefect,
                                                                              "perf.status", "unknown error"}
                                                       : status.Diagnostics().front();
  std::println(stderr, "ct_m2_perf_check: {} failed: {}/{}: {}", context, CT::Core::ToString(diagnostic.category),
               diagnostic.code, diagnostic.message);
  return false;
}

const char* TraceMode(bool enabled)
{
#if defined(CT_PERF_BASELINE_COMPAT)
  (void)enabled;
  return "implicit-unbounded";
#else
  return enabled ? "enabled-bounded" : "disabled";
#endif
}

const char* OrdinaryTickSnapshot()
{
#if defined(CT_PERF_BASELINE_COMPAT)
  return "every-tick";
#else
  return "none";
#endif
}

std::size_t TraceDropped(const Simulation& simulation)
{
#if defined(CT_PERF_BASELINE_COMPAT)
  (void)simulation;
  return 0u;
#else
  return simulation.TraceDropped();
#endif
}

bool ConfigureTraceForPerf(Simulation& simulation, bool enabled, std::size_t maxEvents)
{
#if defined(CT_PERF_BASELINE_COMPAT)
  (void)simulation;
  (void)enabled;
  (void)maxEvents;
  return true;
#else
  return ReportStatus(simulation.ConfigureTrace(CT::Sim::TraceOptions{enabled, maxEvents}), "configure_trace");
#endif
}

void PrintRow(std::string_view scenario, std::uint64_t entities, std::uint64_t ticks, std::uint64_t operations,
              std::string_view traceLabel, const Measurement& measurement, std::size_t traceEvents, std::size_t dropped)
{
  if (measurement.allocationCounting)
    std::println(
      "scenario={} entities={} ticks={} ops={} trace_mode={} elapsed_us={:.1f} allocations={} trace_events={} "
      "trace_dropped={} ordinary_tick_snapshot={}",
      scenario, entities, ticks, operations, traceLabel, measurement.elapsedMicroseconds, measurement.allocations,
      traceEvents, dropped, OrdinaryTickSnapshot());
  else
    std::println(
      "scenario={} entities={} ticks={} ops={} trace_mode={} elapsed_us={:.1f} allocations=n/a trace_events={} "
      "trace_dropped={} ordinary_tick_snapshot={}",
      scenario, entities, ticks, operations, traceLabel, measurement.elapsedMicroseconds, traceEvents, dropped,
      OrdinaryTickSnapshot());
}

bool RunEmptyTicks(std::uint64_t tickCount, bool traceEnabled, std::size_t traceLimit)
{
  Simulation simulation;
  if (!ConfigureTraceForPerf(simulation, traceEnabled, traceLimit))
    return false;
  const auto content = MakePerfContent();
  if (content == nullptr || !ReportStatus(simulation.Initialize(content, 0), "empty init"))
    return false;

  bool failed = false;
  const Measurement measurement = Measure(
    [&]()
    {
      for (std::uint64_t tick = 0; tick < tickCount; ++tick)
        if (!simulation.AdvanceTick())
          failed = true;
    });
  if (failed)
  {
    std::println(stderr, "ct_m2_perf_check: empty tick failed");
    return false;
  }
  PrintRow("empty_ticks", 0u, simulation.CurrentTick(), 0u, TraceMode(traceEnabled), measurement,
           simulation.Trace().size(), TraceDropped(simulation));
  return true;
}

Status AddWorkScenario(Simulation& simulation, std::uint64_t entityTarget)
{
  Status status = simulation.AddRNGStream("alpha", 1234);
  if (!status)
    return status;
  status = simulation.AddRNGStream("beta", 5678);
  if (!status)
    return status;

  status = simulation.RegisterSystem(
    SimulationPhase::Prepare, "populate",
    [entityTarget](SimulationContext& context) -> Status
    {
      if (context.TickIndex() != 0u)
        return Status::Ok();
      for (std::uint64_t index = 0; index < entityTarget; ++index)
      {
        EntityID entity;
        Status step = context.Entities().Create(entity);
        if (!step)
          return step;
        step = context.Entities().SetPayload(
          entity, EntityPayload{static_cast<std::uint64_t>(index), static_cast<std::int64_t>(index)});
        if (!step)
          return step;
      }
      return Status::Ok();
    });
  if (!status)
    return status;

  return simulation.RegisterSystem(SimulationPhase::Simulate, "work",
                                   [](SimulationContext& context) -> Status
                                   {
                                     std::uint64_t firstDraw = 0;
                                     Status step = context.DrawBounded("alpha", 6, firstDraw);
                                     if (!step)
                                       return step;
                                     std::uint64_t secondDraw = 0;
                                     step = context.DrawBounded("beta", 4, secondDraw);
                                     if (!step)
                                       return step;
                                     context.Observe("tick", static_cast<std::int64_t>(context.TickIndex()));
                                     const auto alive = context.Entities().AliveEntities();
                                     if (!alive.empty())
                                     {
                                       const EntityID first = alive.front();
                                       EntityPayload payload{};
                                       step = context.Entities().GetPayload(first, payload);
                                       if (!step)
                                         return step;
                                       payload.value += static_cast<std::int64_t>(firstDraw + secondDraw);
                                       step = context.Entities().SetPayload(first, payload);
                                       if (!step)
                                         return step;
                                     }
                                     return context.State().ApplyDelta(1);
                                   });
}

bool RunRepeatedTicks(std::uint64_t tickCount, std::uint64_t entityCount, bool traceEnabled, std::size_t traceLimit)
{
  Simulation simulation;
  if (!ConfigureTraceForPerf(simulation, traceEnabled, traceLimit))
    return false;
  if (!ReportStatus(AddWorkScenario(simulation, entityCount), "work scenario"))
    return false;
  const auto content = MakePerfContent();
  if (content == nullptr || !ReportStatus(simulation.Initialize(content, 0), "repeated init"))
    return false;

  // Populate entities before measurement so creation cost is not mixed with
  // ordinary tick cost.
  if (!ReportStatus(simulation.AdvanceTick(), "populate tick"))
    return false;

  bool failed = false;
  const Measurement measurement = Measure(
    [&]()
    {
      for (std::uint64_t tick = 0; tick < tickCount; ++tick)
        if (!simulation.AdvanceTick())
          failed = true;
    });
  if (failed)
  {
    std::println(stderr, "ct_m2_perf_check: repeated tick failed");
    return false;
  }
  PrintRow("repeated_ticks", entityCount, tickCount, 0u, TraceMode(traceEnabled), measurement,
           simulation.Trace().size(), TraceDropped(simulation));
  return true;
}

bool RunEntityScaling(std::uint64_t tickCount, std::uint64_t entityCount)
{
  // Entity scaling measures ordinary empty ticks while N entities stay alive.
  Simulation simulation;
  if (!ConfigureTraceForPerf(simulation, false, 0))
    return false;
  Status status = simulation.RegisterSystem(
    SimulationPhase::Prepare, "populate",
    [entityCount](SimulationContext& context) -> Status
    {
      if (context.TickIndex() != 0u)
        return Status::Ok();
      for (std::uint64_t index = 0; index < entityCount; ++index)
      {
        EntityID entity;
        Status step = context.Entities().Create(entity);
        if (!step)
          return step;
        step = context.Entities().SetPayload(
          entity, EntityPayload{static_cast<std::uint64_t>(index), static_cast<std::int64_t>(index)});
        if (!step)
          return step;
      }
      return Status::Ok();
    });
  if (!ReportStatus(status, "scaling scenario"))
    return false;
  const auto content = MakePerfContent();
  if (content == nullptr || !ReportStatus(simulation.Initialize(content, 0), "scaling init"))
    return false;
  if (!ReportStatus(simulation.AdvanceTick(), "scaling populate tick"))
    return false;

  bool failed = false;
  const Measurement measurement = Measure(
    [&]()
    {
      for (std::uint64_t tick = 0; tick < tickCount; ++tick)
        if (!simulation.AdvanceTick())
          failed = true;
    });
  if (failed)
  {
    std::println(stderr, "ct_m2_perf_check: scaling tick failed");
    return false;
  }
  PrintRow("entity_scaling", simulation.Entities().AliveCount(), tickCount, 0u, TraceMode(false), measurement,
           simulation.Trace().size(), TraceDropped(simulation));
  return true;
}

bool RunCreateDestroyReuse(std::uint64_t count)
{
  EntityStore store;
  std::vector<EntityID> entities;
  bool failed = false;

  const Measurement measurement = Measure(
    [&]()
    {
      entities.reserve(static_cast<std::size_t>(count));
      for (std::uint64_t index = 0; index < count; ++index)
      {
        EntityID entity;
        if (!store.Create(entity))
        {
          failed = true;
          return;
        }
        entities.push_back(entity);
      }
      for (const EntityID entity : entities)
      {
        if (!store.Destroy(entity))
        {
          failed = true;
          return;
        }
      }
      entities.clear();
      for (std::uint64_t index = 0; index < count; ++index)
      {
        EntityID entity;
        if (!store.Create(entity))
        {
          failed = true;
          return;
        }
        entities.push_back(entity);
      }
    });

  if (failed || store.AliveCount() != static_cast<std::size_t>(count))
  {
    std::println(stderr, "ct_m2_perf_check: create/destroy/reuse failed");
    return false;
  }
  PrintRow("create_destroy_reuse", count, 0u, count * 3u, "off", measurement, 0u, 0u);
  return true;
}

bool RunNamedRNGDraws(std::uint64_t drawCount)
{
  RNGService service;
  bool failed = false;
  if (!ReportStatus(service.AddStream("field", 42), "rng add stream"))
    return false;
  if (!ReportStatus(service.AddStream("battle", 99), "rng add stream"))
    return false;

  const Measurement measurement = Measure(
    [&]()
    {
      for (std::uint64_t draw = 0; draw < drawCount; ++draw)
      {
        std::uint64_t value = 0;
        const char* stream = (draw % 2u == 0u) ? "field" : "battle";
        if (!service.NextBounded(stream, 6, value))
          failed = true;
      }
    });
  if (failed)
  {
    std::println(stderr, "ct_m2_perf_check: named rng draw failed");
    return false;
  }
  PrintRow("named_rng_draws", 0u, 0u, drawCount, "off", measurement, 0u, 0u);
  return true;
}

bool RunSnapshotRestore(std::uint64_t entityCount, std::uint64_t iterations)
{
  Simulation simulation;
  if (!ConfigureTraceForPerf(simulation, false, 0))
    return false;
  if (!ReportStatus(AddWorkScenario(simulation, entityCount), "snapshot scenario"))
    return false;
  const auto content = MakePerfContent();
  if (content == nullptr || !ReportStatus(simulation.Initialize(content, 0), "snapshot init"))
    return false;
  if (!ReportStatus(simulation.AdvanceTick(), "snapshot populate tick"))
    return false;

  SimulationSnapshot baseline;
  if (!ReportStatus(simulation.Snapshot(baseline), "baseline snapshot"))
    return false;

  bool failed = false;
  SimulationSnapshot restored;
  const Measurement measurement = Measure(
    [&]()
    {
      for (std::uint64_t iteration = 0; iteration < iterations; ++iteration)
      {
        if (!simulation.Restore(baseline))
        {
          failed = true;
          return;
        }
        if (!simulation.Snapshot(restored))
        {
          failed = true;
          return;
        }
      }
    });
  if (failed || !(restored == baseline))
  {
    std::println(stderr, "ct_m2_perf_check: snapshot/restore failed");
    return false;
  }
  PrintRow("snapshot_restore", entityCount, 0u, iterations * 2u, "off", measurement, simulation.Trace().size(),
           TraceDropped(simulation));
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
      std::println("Usage: ct_m2_perf_check [--quick] [--help]");
      return 0;
    }
    std::println(stderr, "ct_m2_perf_check: unknown option: {}", argument);
    return 2;
  }

  const std::uint64_t ticks = options.quick ? 20u : 500u;
  const std::uint64_t scalingTicks = options.quick ? 10u : 100u;
  const std::uint64_t rngDraws = options.quick ? 2000u : 200000u;
  const std::uint64_t reuseCount = options.quick ? 100u : 5000u;
  const std::uint64_t snapshotEntities = options.quick ? 20u : 500u;
  const std::uint64_t snapshotIterations = options.quick ? 5u : 200u;
  const std::size_t traceLimit = 1024u;

  std::println("ct_m2_perf_check: configuration build={} allocation_counting={} quick={}",
#if defined(NDEBUG)
               "Release",
#else
               "non-Release",
#endif
               AllocationCountingEnabled() ? "enabled" : "disabled", options.quick ? "yes" : "no");

  if (!RunEmptyTicks(ticks, false, traceLimit))
    return 1;
#ifndef CT_PERF_BASELINE_COMPAT
  if (!RunEmptyTicks(ticks, true, traceLimit))
    return 1;
#endif
  if (!RunRepeatedTicks(ticks, 1u, false, traceLimit))
    return 1;
  if (!RunRepeatedTicks(ticks, 1u, true, traceLimit))
    return 1;

  for (const std::uint64_t entityCount : {std::uint64_t{100}, std::uint64_t{1000}, std::uint64_t{10000}})
  {
    const std::uint64_t count = options.quick ? (entityCount == 10000u ? 200u : entityCount) : entityCount;
    if (!RunEntityScaling(scalingTicks, count))
      return 1;
  }

  if (!RunCreateDestroyReuse(reuseCount))
    return 1;
  if (!RunNamedRNGDraws(rngDraws))
    return 1;
  if (!RunSnapshotRestore(snapshotEntities, snapshotIterations))
    return 1;

  std::println("summary=ok");
  return 0;
}
