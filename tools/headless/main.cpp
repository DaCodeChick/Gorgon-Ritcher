#include <ct/core/status.hpp>
#include <ct/sim/entity_store.hpp>
#include <ct/sim/resolved_content.hpp>
#include <ct/sim/simulation.hpp>
#include <ct/sim/trace.hpp>

#include <charconv>
#include <cstdint>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>

namespace
{

struct Options final
{
  std::uint64_t ticks{8};
  std::uint64_t seed{42};
  bool dump_trace{false};
};

struct ScenarioResult final
{
  std::uint64_t ticks{0};
  std::size_t trace_events{0};
  std::size_t trace_dropped{0};
  std::size_t entities{0};
  std::int64_t counter{0};
  std::uint64_t state_fingerprint{0};
  std::uint64_t trace_fingerprint{0};
  std::string trace_text;
};

void print_usage(std::ostream& out)
{
  out << "Usage: gorgon-ritcher-headless [--ticks N] [--seed N] [--dump-trace] [--help]\n";
}

bool parse_u64(std::string_view text, std::uint64_t& out)
{
  if (text.empty())
    return false;
  std::uint64_t value = 0;
  const char* const begin = text.data();
  const char* const end = begin + text.size();
  const auto result = std::from_chars(begin, end, value, 10);
  if (result.ec != std::errc{} || result.ptr != end)
    return false;
  out = value;
  return true;
}

bool report_status(const ct::core::Status& status)
{
  if (status)
    return true;
  const auto& diagnostic = status.diagnostics().front();
  std::cerr << "gorgon-ritcher-headless: " << diagnostic.code << ": " << diagnostic.message << '\n';
  return false;
}

ct::core::Status register_scenario(ct::sim::Simulation& simulation, std::uint64_t seed)
{
  using ct::core::Status;
  using ct::sim::EntityPayload;
  using ct::sim::SimulationContext;
  using ct::sim::SimulationPhase;
  using ct::sim::SyntheticHandover;

  Status status = simulation.add_rng_stream("field", seed);
  if (!status)
    return status;
  status = simulation.add_rng_stream("battle", seed ^ 0x9E3779B97F4A7C15ULL);
  if (!status)
    return status;

  status = simulation.register_system(
      SimulationPhase::prepare, "stage-input",
      [](SimulationContext& context) -> Status
      {
        const std::uint64_t tick = context.tick_index();
        const std::int64_t delta =
            (tick % 5u == 0u) ? 3 : ((tick % 3u == 0u) ? -2 : 1);
        return context.stage_handover(SyntheticHandover{tick, tick + 1u, delta});
      });
  if (!status)
    return status;

  status = simulation.register_system(
      SimulationPhase::simulate, "apply-input",
      [](SimulationContext& context) -> Status
      {
        SyntheticHandover handover;
        Status step = context.consume_handover(handover);
        if (!step)
          return step;
        step = context.state().apply_delta(handover.value);
        if (!step)
          return step;

        std::uint64_t field_draw = 0;
        step = context.draw_bounded("field", 6, field_draw);
        if (!step)
          return step;
        std::uint64_t battle_draw = 0;
        step = context.draw_bounded("battle", 4, battle_draw);
        if (!step)
          return step;

        step = context.state().apply_delta(static_cast<std::int64_t>(field_draw) -
                                           static_cast<std::int64_t>(battle_draw));
        if (!step)
          return step;

        const std::uint64_t tick = context.tick_index();
        if (tick % 4u == 3u)
        {
          const auto alive = context.entities().alive_entities();
          if (!alive.empty())
          {
            const ct::sim::EntityId destroyed = alive.front();
            step = context.entities().destroy(destroyed);
            if (!step)
              return step;
            context.observe("entity_destroyed_index",
                            static_cast<std::int64_t>(destroyed.index()));
            context.observe("entity_destroyed_generation",
                            static_cast<std::int64_t>(destroyed.generation()));
          }
        }
        else
        {
          ct::sim::EntityId created;
          step = context.entities().create(created);
          if (!step)
            return step;
          const EntityPayload payload{
              handover.sequence,
              static_cast<std::int64_t>(field_draw) * 10 + static_cast<std::int64_t>(battle_draw)};
          step = context.entities().set_payload(created, payload);
          if (!step)
            return step;
          context.observe("entity_created_index", static_cast<std::int64_t>(created.index()));
          context.observe("entity_created_generation",
                          static_cast<std::int64_t>(created.generation()));
        }

        context.observe("alive_entities", static_cast<std::int64_t>(context.entities().alive_count()));
        context.observe("field_draw", static_cast<std::int64_t>(field_draw));
        context.observe("battle_draw", static_cast<std::int64_t>(battle_draw));
        return Status::ok();
      });
  if (!status)
    return status;

  return simulation.register_system(
      SimulationPhase::finalize, "observe-state",
      [](SimulationContext& context) -> Status
      {
        context.observe("state_counter", context.state().counter());
        context.observe("state_updates", static_cast<std::int64_t>(context.state().updates()));
        context.observe("entity_count", static_cast<std::int64_t>(context.entities().alive_count()));
        return Status::ok();
      });
}

std::optional<ScenarioResult> run_scenario(std::uint64_t ticks, std::uint64_t seed)
{
  using ct::core::Status;
  ct::sim::ResolvedContent content("synthetic-m2-headless-v1", 10);
  ct::sim::Simulation simulation;
  if (!report_status(register_scenario(simulation, seed)))
    return std::nullopt;
  if (!report_status(simulation.configure_trace(ct::sim::TraceOptions{true, 1024})))
    return std::nullopt;
  if (!report_status(simulation.initialize(content)))
    return std::nullopt;

  for (std::uint64_t tick = 0; tick < ticks; ++tick)
  {
    if (!report_status(simulation.advance_tick()))
      return std::nullopt;
  }

  ScenarioResult result;
  result.ticks = simulation.current_tick();
  result.trace_events = simulation.trace().size();
  result.trace_dropped = simulation.trace_dropped();
  result.entities = simulation.entities().alive_count();
  result.counter = simulation.state().counter();
  result.state_fingerprint = simulation.state_fingerprint();
  result.trace_fingerprint = simulation.trace_fingerprint();
  result.trace_text = simulation.trace_text();
  return result;
}

}  // namespace

int main(int argc, char** argv)
{
  Options options;

  for (int index = 1; index < argc; ++index)
  {
    const std::string_view argument(argv[index]);
    if (argument == "--help" || argument == "-h")
    {
      print_usage(std::cout);
      return 0;
    }
    if (argument == "--dump-trace")
    {
      options.dump_trace = true;
      continue;
    }
    if (argument == "--ticks" || argument == "--seed")
    {
      if (index + 1 >= argc)
      {
        std::cerr << "gorgon-ritcher-headless: missing value for " << argument << '\n';
        print_usage(std::cerr);
        return 2;
      }
      const std::string_view value(argv[++index]);
      std::uint64_t parsed = 0;
      if (!parse_u64(value, parsed))
      {
        std::cerr << "gorgon-ritcher-headless: invalid value for " << argument << ": " << value << '\n';
        print_usage(std::cerr);
        return 2;
      }
      if (argument == "--ticks")
        options.ticks = parsed;
      else
        options.seed = parsed;
      continue;
    }

    std::cerr << "gorgon-ritcher-headless: unknown option: " << argument << '\n';
    print_usage(std::cerr);
    return 2;
  }

  const std::optional<ScenarioResult> result = run_scenario(options.ticks, options.seed);
  if (!result.has_value())
    return 1;

  std::cout << "gorgon-ritcher-headless: deterministic core"
            << " ticks=" << result->ticks
            << " trace_events=" << result->trace_events
            << " trace_dropped=" << result->trace_dropped
            << " entities=" << result->entities
            << " counter=" << result->counter
            << " state_fingerprint=" << ct::sim::hex_u64(result->state_fingerprint)
            << " trace_fingerprint=" << ct::sim::hex_u64(result->trace_fingerprint) << '\n';
  if (options.dump_trace)
    std::cout << result->trace_text;
  return 0;
}
