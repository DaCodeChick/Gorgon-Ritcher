#include <ct/battle/battle_session.hpp>
#include <ct/campaign/campaign_session.hpp>
#include <ct/content/package.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/content/resolver.hpp>
#include <ct/content_io/authored_content.hpp>
#include <ct/core/status.hpp>
#include <ct/field/field_world.hpp>
#include <ct/presentation/presentation.hpp>
#include <ct/sim/entity_store.hpp>
#include <ct/sim/simulation.hpp>
#include <ct/sim/trace.hpp>

#include <charconv>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{

struct Action final
{
  enum class Kind : std::uint8_t
  {
    input,
    event,
    event_actor,
    advance,
    field_move,
    field_handover,
    field_interact_actor,
    field_interact_object,
    field_leave_actor,
    field_leave_object,
  };
  Kind kind{Kind::input};
  std::string text{};
  std::uint64_t count{0};
};

struct Options final
{
  std::uint64_t ticks{8};
  std::uint64_t seed{42};
  bool ticks_given{false};
  bool dump_trace{false};
  bool dump_presentation{false};
  std::string campaign_root{};
  std::string campaign_id{};
  std::string battle_provider{};
  std::string battle_encounter{};
  std::uint64_t battle_ticks{200};
  bool battle_ticks_given{false};
  std::string presentation_locale{};
  std::vector<std::string> presentation_capabilities{};
  std::vector<Action> actions{};
  std::vector<ct::scripting::CapabilityGrant> grants{};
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
  std::string content_revision;
  std::string trace_text;
};

void print_usage(std::ostream& out)
{
  out
    << "Usage: gorgon-ritcher-headless [--ticks N] [--seed N] [--dump-trace] [--help]\n"
    << "       gorgon-ritcher-headless --campaign-root DIR --campaign-id ID [--seed N] [--grant SCRIPT_ID=CAP,...]...\n"
       "              [--input TOKEN] [--event TRIGGER] [--event-actor TRIGGER] [--advance N]...\n"
       "              [--field-move DIR] [--field-handover PLACE X Y] [--field-interact-actor NAME]\n"
       "              [--field-interact-object NAME] [--field-leave-actor NAME] [--field-leave-object NAME]\n"
       "              [--presentation-locale LOCALE] [--presentation-capability TOKEN@VERSION]...\n"
       "              [--dump-presentation] [--dump-trace]\n"
    << "       gorgon-ritcher-headless --campaign-root DIR --campaign-id ID --battle-provider ID --battle-encounter "
       "ID\n"
       "              [--seed N] [--battle-ticks N] [--grant SCRIPT_ID=CAP,...]... [--dump-trace]\n";
}

bool split_grant(std::string_view text, ct::scripting::CapabilityGrant& out)
{
  const std::size_t equals = text.find('=');
  if (equals == std::string_view::npos || equals == 0)
    return false;
  ct::content::ContentId script;
  if (!ct::content::ContentId::parse(text.substr(0, equals), script))
    return false;
  out.script = script;
  const std::string_view tokens = text.substr(equals + 1);
  if (tokens.empty())
    return true;
  std::size_t start = 0;
  while (start <= tokens.size())
  {
    const std::size_t comma = tokens.find(',', start);
    const std::size_t end = comma == std::string_view::npos ? tokens.size() : comma;
    if (end == start)
      return false;
    out.capabilities.emplace_back(tokens.substr(start, end - start));
    if (comma == std::string_view::npos)
      break;
    start = comma + 1;
  }
  return true;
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

  status = simulation.register_system(SimulationPhase::prepare, "stage-input",
                                      [](SimulationContext& context) -> Status
                                      {
                                        const std::uint64_t tick = context.tick_index();
                                        const std::int64_t delta = (tick % 5u == 0u) ? 3 : ((tick % 3u == 0u) ? -2 : 1);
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

      step =
        context.state().apply_delta(static_cast<std::int64_t>(field_draw) - static_cast<std::int64_t>(battle_draw));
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
          context.observe("entity_destroyed_index", static_cast<std::int64_t>(destroyed.index()));
          context.observe("entity_destroyed_generation", static_cast<std::int64_t>(destroyed.generation()));
        }
      }
      else
      {
        ct::sim::EntityId created;
        step = context.entities().create(created);
        if (!step)
          return step;
        const EntityPayload payload{handover.sequence, static_cast<std::int64_t>(field_draw) * 10 +
                                                         static_cast<std::int64_t>(battle_draw)};
        step = context.entities().set_payload(created, payload);
        if (!step)
          return step;
        context.observe("entity_created_index", static_cast<std::int64_t>(created.index()));
        context.observe("entity_created_generation", static_cast<std::int64_t>(created.generation()));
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

ct::core::Status make_headless_content(std::shared_ptr<const ct::content::ResolvedContent>& out)
{
  using ct::core::Status;
  ct::content::PackageId package_id;
  Status status = ct::content::parse_package_id("headless_scenario", package_id);
  if (!status)
    return status;
  ct::content::PackageVersion version;
  status = ct::content::PackageVersion::parse("1.0.0", version);
  if (!status)
    return status;
  ct::content::ContributorId contributor;
  status = ct::content::parse_contributor_id("headless", contributor);
  if (!status)
    return status;
  ct::content::ContentNamespace name_space;
  status = ct::content::parse_content_namespace("headless.fixture", name_space);
  if (!status)
    return status;
  ct::content::ContentId trait_id;
  status = ct::content::ContentId::parse("headless.fixture:synthetic.trait/fixture_trait", trait_id);
  if (!status)
    return status;
  ct::content::ContentId option_id;
  status = ct::content::ContentId::parse("headless.fixture:synthetic.option/fixture_option", option_id);
  if (!status)
    return status;
  ct::content::ContentFamily trait_family;
  status = ct::content::parse_content_family("synthetic.trait", trait_family);
  if (!status)
    return status;

  ct::content::ContentPackage package;
  package.id = package_id;
  package.version = version;
  package.contributor = contributor;
  package.owned_namespaces.push_back(name_space);
  package.definitions.push_back(ct::content::SyntheticTraitDefinition{trait_id, "Headless fixture trait", 10});
  package.definitions.push_back(ct::content::SyntheticOptionDefinition{
    option_id, "Headless fixture option", 10, ct::content::ContentReference{trait_family, trait_id}});

  ct::content::PackageCatalog catalog;
  status = catalog.add(std::move(package));
  if (!status)
    return status;
  ct::content::ContentProfile profile;
  profile.name = "headless_profile";
  profile.packages.push_back(package_id);
  return ct::content::resolve_content(catalog, profile, out);
}

std::optional<ScenarioResult> run_scenario(std::uint64_t ticks, std::uint64_t seed)
{
  using ct::core::Status;
  std::shared_ptr<const ct::content::ResolvedContent> content;
  if (!report_status(make_headless_content(content)))
    return std::nullopt;
  ct::sim::Simulation simulation;
  if (!report_status(register_scenario(simulation, seed)))
    return std::nullopt;
  if (!report_status(simulation.configure_trace(ct::sim::TraceOptions{true, 1024})))
    return std::nullopt;
  if (!report_status(simulation.initialize(content, 10)))
    return std::nullopt;

  for (std::uint64_t tick = 0; tick < ticks; ++tick)
    if (!report_status(simulation.advance_tick()))
      return std::nullopt;

  ScenarioResult result;
  result.ticks = simulation.current_tick();
  result.trace_events = simulation.trace().size();
  result.trace_dropped = simulation.trace_dropped();
  result.entities = simulation.entities().alive_count();
  result.counter = simulation.state().counter();
  result.state_fingerprint = simulation.state_fingerprint();
  result.trace_fingerprint = simulation.trace_fingerprint();
  result.content_revision = simulation.resolved_content()->revision();
  result.trace_text = simulation.trace_text();
  return result;
}

int run_campaign(const Options& options)
{
  ct::content_io::AuthoredContentSet set;
  if (!report_status(
        ct::content_io::ingest_authored_content_directory(std::filesystem::path(options.campaign_root), set)))
    return 1;
  ct::content::ContentId campaign_id;
  if (!report_status(ct::content::ContentId::parse(options.campaign_id, campaign_id)))
    return 1;
  std::shared_ptr<const ct::content::ResolvedContent> content;
  if (!report_status(ct::content_io::resolve_authored_campaign(set.catalog, campaign_id, content)))
    return 1;
  ct::presentation::ProviderDeclaration provider_declaration;
  provider_declaration.name = "headless_full";
  const auto add_capability = [&provider_declaration](std::string token, std::uint32_t version)
  { provider_declaration.capabilities.push_back(ct::presentation::ProviderCapability{std::move(token), version}); };
  add_capability("core.color", 1);
  add_capability("core.layers", 1);
  add_capability("core.text", 1);
  add_capability("core.ui", 1);
  add_capability("core.audio_cue", 1);
  add_capability("standard.true_color", 1);
  add_capability("standard.utf8_text", 1);
  add_capability("standard.proportional_text", 1);
  add_capability("standard.clip_region", 1);
  add_capability("standard.camera", 1);
  add_capability("standard.transitions", 1);
  add_capability("standard.sequence_audio", 1);
  add_capability("modern.high_resolution", 2);
  add_capability("modern.widescreen", 1);
  add_capability("modern.additional_layers", 1);
  add_capability("modern.parallax", 1);
  add_capability("modern.palette_animation", 1);
  add_capability("modern.particles", 1);
  add_capability("modern.dynamic_lighting", 1);
  add_capability("modern.programmable_effects", 1);
  add_capability("modern.multi_locale", 1);
  add_capability("modern.high_gain_mixing", 1);
  add_capability("studio.parallax_boost", 1);
  if (!options.presentation_capabilities.empty())
  {
    provider_declaration.name = "headless_custom";
    provider_declaration.capabilities.clear();
    for (const std::string& entry : options.presentation_capabilities)
    {
      const std::size_t at = entry.find('@');
      const std::string token = entry.substr(0, at);
      std::uint64_t version = 1;
      if (at != std::string::npos && !parse_u64(entry.substr(at + 1), version))
      {
        std::cerr << "gorgon-ritcher-headless: invalid presentation capability: " << entry << '\n';
        return 2;
      }
      if (version == 0 || version > std::numeric_limits<std::uint32_t>::max() ||
          !ct::presentation::validate_capability_token(token))
      {
        std::cerr << "gorgon-ritcher-headless: invalid presentation capability: " << entry << '\n';
        return 2;
      }
      provider_declaration.capabilities.push_back(
        ct::presentation::ProviderCapability{token, static_cast<std::uint32_t>(version)});
    }
  }
  ct::presentation::HeadlessRecordingProvider presentation_provider(std::move(provider_declaration), 4096);
  std::unique_ptr<ct::campaign::CampaignSession> session;
  ct::campaign::CampaignOptions campaign_options;
  campaign_options.enable_trace = options.dump_trace;
  campaign_options.max_trace_events = 1024;
  campaign_options.script_sources = set.script_sources;
  campaign_options.script_grants = options.grants;
  campaign_options.presentation_provider = &presentation_provider;
  campaign_options.presentation_locale = options.presentation_locale;
  if (!report_status(
        ct::campaign::CampaignSession::create(content, campaign_id, options.seed, session, campaign_options)))
    return 1;

  std::uint64_t accepted_inputs = 0;
  std::uint64_t refused_inputs = 0;
  std::uint64_t input_step = 0;
  std::uint64_t actor_serial = 0;
  for (const Action& action : options.actions)
  {
    const std::uint64_t tick = session->simulation().current_tick();
    if (action.kind == Action::Kind::input)
    {
      ++input_step;
      const ct::core::Status status = session->submit_input(action.text);
      if (status)
      {
        ++accepted_inputs;
        std::cout << "step=" << input_step << " tick=" << tick << " input=" << action.text
                  << " result=accepted stage=" << session->current_stage().canonical() << " outcome="
                  << (session->outcome().has_value() ? session->outcome()->canonical() : std::string("none"))
                  << " transitions=" << session->transition_count() << '\n';
      }
      else
      {
        ++refused_inputs;
        const auto& diagnostic = status.diagnostics().front();
        std::cout << "step=" << input_step << " tick=" << tick << " input=" << action.text
                  << " result=refused code=" << diagnostic.code << " diagnostic=" << diagnostic.message << '\n';
      }
      continue;
    }
    if (action.kind == Action::Kind::advance)
    {
      for (std::uint64_t step = 0; step < action.count; ++step)
      {
        const ct::core::Status status = session->advance();
        if (!status)
        {
          report_status(status);
          return 1;
        }
      }
      std::cout << "advance count=" << action.count << " from_tick=" << tick
                << " to_tick=" << session->simulation().current_tick() << '\n';
      continue;
    }
    if (action.kind == Action::Kind::field_move)
    {
      ct::content::FieldDirection direction = ct::content::FieldDirection::north;
      bool valid = true;
      if (action.text == "north")
        direction = ct::content::FieldDirection::north;
      else if (action.text == "east")
        direction = ct::content::FieldDirection::east;
      else if (action.text == "south")
        direction = ct::content::FieldDirection::south;
      else if (action.text == "west")
        direction = ct::content::FieldDirection::west;
      else
        valid = false;
      if (!valid)
      {
        std::cout << "field_move direction=" << action.text << " result=refused code=field.invalid_direction\n";
        continue;
      }
      const ct::core::Status status = session->prepare_field_move(direction);
      if (!status)
      {
        const auto& diagnostic = status.diagnostics().front();
        std::cout << "field_move direction=" << action.text << " result=refused code=" << diagnostic.code
                  << " diagnostic=\"" << diagnostic.message << "\"\n";
        continue;
      }
      if (!report_status(session->advance()))
        return 1;
      const ct::field::FieldMoveOutcome& outcome = session->field_runtime()->last_move_outcome();
      std::cout << "field_move direction=" << action.text << " result=" << outcome.reason
                << " moved=" << (outcome.moved ? 1 : 0) << " transitioned=" << (outcome.transitioned ? 1 : 0)
                << " place=" << outcome.place.value() << " leader=" << outcome.x << ',' << outcome.y
                << " facing=" << ct::content::to_string(outcome.facing) << " steps=" << outcome.steps << '\n';
      continue;
    }
    if (action.kind == Action::Kind::field_handover)
    {
      const std::size_t first = action.text.find(' ');
      const std::size_t second = first == std::string::npos ? std::string::npos : action.text.find(' ', first + 1);
      const std::size_t third = second == std::string::npos ? std::string::npos : action.text.find(' ', second + 1);
      ct::field::FieldPlaceId place;
      std::int32_t x = 0;
      std::int32_t y = 0;
      bool valid =
        first != std::string::npos && second != std::string::npos && third == std::string::npos &&
        ct::field::FieldPlaceId::parse(action.text.substr(0, first), place) &&
        std::from_chars(action.text.data() + first + 1, action.text.data() + second, x).ec == std::errc{} &&
        std::from_chars(action.text.data() + second + 1, action.text.data() + action.text.size(), y).ec == std::errc{};
      if (!valid || first == 0 || second == first + 1 || second + 1 >= action.text.size())
      {
        std::cout << "field_handover result=refused code=field.invalid_identity\n";
        continue;
      }
      const ct::core::Status status = session->prepare_field_handover(place, x, y);
      if (!status)
      {
        const auto& diagnostic = status.diagnostics().front();
        std::cout << "field_handover place=" << place.value() << " at=" << x << ',' << y
                  << " result=refused code=" << diagnostic.code << " diagnostic=\"" << diagnostic.message << "\"\n";
        continue;
      }
      if (!report_status(session->advance()))
        return 1;
      const ct::field::FieldHandoverOutcome& outcome = session->field_runtime()->last_handover_outcome();
      std::cout << "field_handover source=" << outcome.source.value() << " destination=" << outcome.destination.value()
                << " result=" << outcome.reason << " transitioned=" << (outcome.transitioned ? 1 : 0)
                << " at=" << outcome.x << ',' << outcome.y << '\n';
      continue;
    }
    if (action.kind == Action::Kind::field_interact_actor || action.kind == Action::Kind::field_interact_object)
    {
      const bool actor_target = action.kind == Action::Kind::field_interact_actor;
      ct::core::Status status;
      if (actor_target)
      {
        ct::field::FieldActorId id;
        status = ct::field::FieldActorId::parse(action.text, id);
        if (status)
          status = session->field_interact_actor(id);
      }
      else
      {
        ct::field::FieldObjectId id;
        status = ct::field::FieldObjectId::parse(action.text, id);
        if (status)
          status = session->field_interact_object(id);
      }
      if (status)
      {
        const ct::field::FieldInteractionOutcome& outcome = session->last_field_interaction_outcome();
        std::cout << "field_interact kind=" << (actor_target ? "actor" : "object") << " target=" << action.text
                  << " result=" << outcome.reason << " accepted=" << (outcome.accepted ? 1 : 0)
                  << " context=" << outcome.context << '\n';
      }
      else
      {
        const auto& diagnostic = status.diagnostics().front();
        std::cout << "field_interact kind=" << (actor_target ? "actor" : "object") << " target=" << action.text
                  << " result=refused code=" << diagnostic.code << " diagnostic=\"" << diagnostic.message << "\"\n";
      }
      continue;
    }
    if (action.kind == Action::Kind::field_leave_actor || action.kind == Action::Kind::field_leave_object)
    {
      const bool actor_target = action.kind == Action::Kind::field_leave_actor;
      ct::core::Status status;
      if (actor_target)
      {
        ct::field::FieldActorId id;
        status = ct::field::FieldActorId::parse(action.text, id);
        if (status)
          status = session->prepare_field_leave_actor(id);
      }
      else
      {
        ct::field::FieldObjectId id;
        status = ct::field::FieldObjectId::parse(action.text, id);
        if (status)
          status = session->prepare_field_leave_object(id);
      }
      if (!status)
      {
        const auto& diagnostic = status.diagnostics().front();
        std::cout << "field_leave kind=" << (actor_target ? "actor" : "object") << " target=" << action.text
                  << " result=refused code=" << diagnostic.code << " diagnostic=\"" << diagnostic.message << "\"\n";
        continue;
      }
      if (!report_status(session->advance()))
        return 1;
      const ct::field::FieldRemovalOutcome& outcome = session->field_runtime()->last_removal_outcome();
      std::cout << "field_leave kind=" << (actor_target ? "actor" : "object") << " target=" << action.text
                << " result=" << outcome.reason << " removed=" << (outcome.removed ? 1 : 0)
                << " place=" << session->field_runtime()->active_place_name() << '\n';
      continue;
    }
    std::optional<ct::sim::EntityId> actor;
    if (action.kind == Action::Kind::event_actor)
    {
      ct::sim::EntityId created;
      const ct::core::Status actor_status =
        session->create_actor(actor_serial + 1u, static_cast<std::int64_t>(100u + actor_serial), created);
      if (!actor_status)
      {
        report_status(actor_status);
        return 1;
      }
      ++actor_serial;
      actor = created;
    }
    ct::scripting::ContextId context_id = 0;
    const ct::core::Status status = session->submit_event(action.text, actor, &context_id);
    if (status)
      std::cout << "event=" << action.text << " context=" << context_id << " result=accepted\n";
    else
    {
      const auto& diagnostic = status.diagnostics().front();
      std::cout << "event=" << action.text << " result=refused code=" << diagnostic.code
                << " diagnostic=" << diagnostic.message << '\n';
    }
  }

  std::cout << "gorgon-ritcher-headless: campaign"
            << " campaign_id=" << session->campaign_id().canonical()
            << " content_revision=" << session->content_revision() << " seed=" << session->seed()
            << " lifecycle=" << ct::campaign::to_string(session->lifecycle())
            << " stage=" << session->current_stage().canonical()
            << " outcome=" << (session->outcome().has_value() ? session->outcome()->canonical() : std::string("none"))
            << " outcome_success="
            << (session->outcome_success().has_value() ? (*session->outcome_success() ? "true" : "false") : "none")
            << " transitions=" << session->transition_count() << " accepted_inputs=" << accepted_inputs
            << " refused_inputs=" << refused_inputs << " entities=" << session->entities().alive_count()
            << " campaign_fingerprint=" << ct::sim::hex_u64(session->semantic_fingerprint())
            << " simulation_fingerprint=" << ct::sim::hex_u64(session->simulation().state_fingerprint())
            << " trace_events=" << session->trace().size() << " trace_dropped=" << session->simulation().trace_dropped()
            << " trace_fingerprint=" << ct::sim::hex_u64(session->trace_fingerprint()) << '\n';
  if (session->event_runtime() != nullptr)
  {
    for (const ct::scripting::EventContextInfo& context : session->event_contexts())
    {
      std::cout << "event_context id=" << context.id << " state=" << ct::scripting::to_string(context.state)
                << " trigger=" << context.trigger << " event=" << context.event_id.canonical()
                << " script=" << context.script_id.canonical() << " actor_scope=" << (context.has_actor ? 1 : 0)
                << " capabilities=" << context.capabilities << " resumes=" << context.resumes
                << " host_calls=" << context.host_calls << " safepoints=" << context.safepoints_total
                << " diagnostic_code=" << context.diagnostic_code << " diagnostic_line=" << context.diagnostic_line
                << " diagnostic_message=\"" << context.diagnostic_message << "\"\n";
    }
  }
  if (session->event_runtime() != nullptr || session->field_runtime() != nullptr)
  {
    for (const ct::campaign::CampaignStateCounter& counter : session->counters())
      std::cout << "campaign_state counter=" << counter.id.canonical() << " value=" << counter.value << '\n';
    for (const ct::campaign::CampaignStateFlag& flag : session->flags())
      std::cout << "campaign_state flag=" << flag.id.canonical() << " value=" << (flag.value ? 1 : 0) << '\n';
  }
  if (session->field_runtime() != nullptr)
  {
    const ct::field::FieldRuntime& runtime = *session->field_runtime();
    std::int32_t leader_x = 0;
    std::int32_t leader_y = 0;
    ct::content::FieldDirection facing = ct::content::FieldDirection::south;
    std::uint64_t leader_steps = 0;
    if (report_status(runtime.leader_info(leader_x, leader_y, facing, leader_steps)))
    {
      ct::field::FieldSnapshot snapshot;
      if (!report_status(runtime.capture_snapshot(snapshot)))
        return 1;
      std::cout << "field_state place=" << runtime.active_place_name() << " leader=" << leader_x << ',' << leader_y
                << " facing=" << ct::content::to_string(facing) << " steps=" << leader_steps
                << " field_fingerprint=" << ct::sim::hex_u64(runtime.semantic_fingerprint()) << '\n';
      for (const ct::field::FieldActorSnapshot& actor : snapshot.actors)
        std::cout << "field_actor id=" << actor.id.value() << " x=" << actor.x << " y=" << actor.y
                  << " facing=" << ct::content::to_string(actor.facing) << " steps=" << actor.steps << '\n';
      for (const ct::field::FieldObjectSnapshot& object : snapshot.objects)
        std::cout << "field_object id=" << object.id.value() << " x=" << object.x << " y=" << object.y
                  << " solid=" << (object.solid ? 1 : 0) << '\n';
      for (const ct::field::FieldPersistentActorSnapshot& actor : snapshot.persistent_actors)
        std::cout << "field_retained_actor id=" << actor.id.value() << " left_play=" << (actor.left_play ? 1 : 0)
                  << '\n';
      for (const ct::field::FieldPersistentObjectSnapshot& object : snapshot.persistent_objects)
        std::cout << "field_retained_object id=" << object.id.value() << " solid=" << (object.solid ? 1 : 0)
                  << " left_play=" << (object.left_play ? 1 : 0) << '\n';
    }
  }
  if (session->presentation_session() != nullptr)
  {
    const ct::presentation::PresentationSession& presentation = *session->presentation_session();
    const ct::presentation::NegotiationResult& negotiation = presentation.negotiation();
    std::size_t fallback_count = 0;
    for (const ct::presentation::NegotiationEntry& entry : negotiation.entries)
      if (entry.status == ct::presentation::NegotiationStatus::fallback)
        ++fallback_count;
    std::cout << "presentation_negotiation provider=" << presentation.provider_name()
              << " accepted=" << (negotiation.accepted ? 1 : 0) << " locale=" << presentation.locale()
              << " requirements=" << negotiation.entries.size() << " fallbacks=" << fallback_count
              << " fingerprint=" << ct::sim::hex_u64(ct::presentation::negotiation_fingerprint(negotiation)) << '\n';
    for (const ct::presentation::NegotiationEntry& entry : negotiation.entries)
      std::cout << "presentation_capability capability=" << entry.requirement.capability
                << " min=" << entry.requirement.min_version << " status=" << ct::presentation::to_string(entry.status)
                << " resolved=" << (entry.resolved_token.empty() ? std::string("none") : entry.resolved_token)
                << " version=" << entry.resolved_version << '\n';
    if (session->last_presentation_frame().has_value())
    {
      const ct::presentation::PresentationFrame& frame = *session->last_presentation_frame();
      std::cout << "presentation_frame tick=" << frame.presentation_tick << " logical_tick=" << frame.logical_tick
                << " scene=" << frame.scene << " scene_key=" << frame.scene_key << " epoch=" << frame.scene_epoch
                << " items=" << frame.display_list.size() << " texts=" << frame.texts.size()
                << " focus=" << (frame.ui.focus.empty() ? std::string("none") : frame.ui.focus)
                << " music=" << (frame.audio.active_music.empty() ? std::string("none") : frame.audio.active_music)
                << " sfx=" << (frame.audio.active_sfx.empty() ? std::string("none") : frame.audio.active_sfx)
                << " signals=" << frame.signals.size()
                << " frame_fingerprint=" << ct::sim::hex_u64(ct::presentation::frame_fingerprint(frame)) << '\n';
      for (const ct::presentation::ResolvedText& text : frame.texts)
        std::cout << "presentation_text key=" << text.key << " family=" << text.family << " locale=" << text.locale
                  << " fallback=" << (text.fallback_used ? 1 : 0)
                  << " font_fallback=" << (text.font_fallback_used ? 1 : 0) << " lines=" << text.lines.size()
                  << " value=\"" << text.text << "\"\n";
      for (const ct::presentation::DisplayItem& item : frame.display_list)
        if (item.kind == ct::presentation::DisplayItemKind::scene_layer ||
            item.kind == ct::presentation::DisplayItemKind::observation_entity)
          std::cout << "presentation_item kind=" << ct::presentation::to_string(item.kind) << " source=" << item.source
                    << " order=" << item.order << " resource=" << item.resource << " x=" << item.position.x
                    << " y=" << item.position.y << " visible=" << (item.visible ? 1 : 0)
                    << " focused=" << (item.focused ? 1 : 0) << " frame=" << item.animation_frame << " state=\""
                    << item.state << "\"\n";
      for (const ct::presentation::AudioTimelineEvent& event : frame.timeline)
        std::cout << "presentation_audio_cue tick=" << event.tick << " action=" << event.action
                  << " audio=" << event.audio << " gain=" << event.gain << " applied=" << (event.applied ? 1 : 0)
                  << '\n';
    }
    std::cout << "presentation_retirements count=" << presentation.scene_history().size() << " fingerprint="
              << ct::sim::hex_u64(ct::presentation::retirement_fingerprint(presentation.scene_history())) << '\n';
    std::cout << "presentation_provider frames=" << presentation_provider.frames().size()
              << " digest=" << ct::sim::hex_u64(presentation_provider.digest()) << '\n';
    if (options.dump_presentation)
    {
      std::cout << ct::presentation::negotiation_text(negotiation);
      const auto& recorded = presentation_provider.frames();
      for (std::size_t index = 0; index < recorded.size(); ++index)
      {
        std::cout << "presentation_recorded index=" << index << '\n';
        std::cout << ct::presentation::frame_text(recorded[index]);
      }
      std::cout << ct::presentation::retirement_text(presentation.scene_history());
    }
  }
  else if (options.dump_presentation)
  {
    std::cout << "presentation_state none\n";
  }
  if (options.dump_trace)
    std::cout << session->trace_text();
  return 0;
}

} // namespace

int run_battle(const Options& options)
{
  ct::content_io::AuthoredContentSet set;
  if (!report_status(
        ct::content_io::ingest_authored_content_directory(std::filesystem::path(options.campaign_root), set)))
    return 1;
  ct::content::ContentId campaign_id;
  if (!report_status(ct::content::ContentId::parse(options.campaign_id, campaign_id)))
    return 1;
  std::shared_ptr<const ct::content::ResolvedContent> content;
  if (!report_status(ct::content_io::resolve_authored_campaign(set.catalog, campaign_id, content)))
    return 1;
  ct::content::ContentId provider_id;
  ct::content::ContentId encounter_id;
  if (!report_status(ct::content::ContentId::parse(options.battle_provider, provider_id)))
    return 1;
  if (!report_status(ct::content::ContentId::parse(options.battle_encounter, encounter_id)))
    return 1;
  ct::battle::BattleOptions battle_options;
  battle_options.seed = options.seed;
  battle_options.battle_id = "headless";
  battle_options.script_sources = set.script_sources;
  battle_options.script_grants = options.grants;
  battle_options.enable_trace = options.dump_trace;
  battle_options.max_trace_events = 4096;
  battle_options.limits.max_ticks = static_cast<std::size_t>(options.battle_ticks + 1u);
  std::unique_ptr<ct::battle::BattleSession> session;
  if (!report_status(ct::battle::BattleSession::create(content, provider_id, encounter_id, battle_options, session)))
    return 1;
  std::cout << "battle_provider id=" << session->provider_id().canonical() << " version=" << session->provider_version()
            << " tag=" << session->provider_tag() << " encounter=" << session->encounter_id().canonical()
            << " seed=" << options.seed << '\n';
  for (const auto& participant : session->participants())
    std::cout << "battle_participant slot=" << participant.slot << " team=" << participant.team
              << " controller=" << ct::content::to_string(participant.controller)
              << " character=" << participant.character.canonical() << " x=" << participant.x << " y=" << participant.y
              << " readiness=" << participant.readiness << '\n';
  for (const auto& observation : session->observations())
    std::cout << "battle_observation kind=" << observation.kind << " subject=" << observation.subject
              << " key=" << observation.key << " value=" << observation.value << '\n';
  std::size_t printed_observations = session->observations().size();
  for (std::size_t step = 0; step < options.battle_ticks && session->lifecycle() == ct::battle::BattleLifecycle::active;
       ++step)
  {
    for (const auto& participant : session->participants())
    {
      if (!participant.alive || participant.action_pending ||
          participant.controller != ct::content::BattleController::manual || participant.actions.empty())
        continue;
      for (const auto& action_id : participant.actions)
        if (session->submit_action(participant.handle, action_id))
          break;
    }
    if (!report_status(session->advance_tick()))
      return 1;
    std::cout << "battle_tick tick=" << session->tick() << " round=" << session->round()
              << " lifecycle=" << ct::battle::to_string(session->lifecycle()) << '\n';
    for (const auto& participant : session->participants())
    {
      std::cout << "battle_state slot=" << participant.slot << " alive=" << (participant.alive ? 1 : 0)
                << " x=" << participant.x << " y=" << participant.y << " readiness=" << participant.readiness
                << " acted=" << (participant.acted ? 1 : 0);
      for (const auto& attribute : participant.attributes)
        std::cout << ' ' << attribute.id.local_name().value() << '=' << attribute.value;
      for (const auto& status : participant.statuses)
        std::cout << " status_" << status.id.local_name().value() << '=' << status.remaining;
      std::cout << '\n';
    }
    const auto& observations = session->observations();
    for (; printed_observations < observations.size(); ++printed_observations)
    {
      const auto& observation = observations[printed_observations];
      std::cout << "battle_observation kind=" << observation.kind << " subject=" << observation.subject
                << " key=" << observation.key << " value=" << observation.value << '\n';
    }
  }
  const ct::scripting::RuleHookStats stats = session->hook_stats();
  std::cout << "battle_result lifecycle=" << ct::battle::to_string(session->lifecycle()) << " ticks=" << session->tick()
            << " round=" << session->round() << " participants=" << session->participant_count()
            << " hook_calls=" << stats.invocations << " compiled_bytes=" << stats.compiled_bytes
            << " semantic_fingerprint=" << ct::sim::hex_u64(session->semantic_fingerprint()) << '\n';
  if (session->outcome().has_value())
  {
    const auto& outcome = *session->outcome();
    std::cout << "battle_outcome token=" << outcome.outcome << " success=" << (outcome.success ? 1 : 0)
              << " battle_token=" << outcome.battle_token << '\n';
    for (const auto& reward : outcome.rewards)
      std::cout << "battle_reward token=" << reward.token << " counter=" << reward.counter.target.canonical()
                << " amount=" << reward.amount << '\n';
    for (const auto& consequence : outcome.consequences)
      std::cout << "battle_consequence token=" << consequence.token << " flag=" << consequence.flag.target.canonical()
                << " value=" << (consequence.value ? 1 : 0) << '\n';
    for (const auto& grant : outcome.progression)
      std::cout << "battle_progression character=" << grant.character.canonical() << " experience=" << grant.experience
                << '\n';
  }
  if (options.dump_trace)
    std::cout << session->simulation().trace_text();
  return session->lifecycle() == ct::battle::BattleLifecycle::completed ? 0 : 3;
}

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
    if (argument == "--dump-presentation")
    {
      options.dump_presentation = true;
      continue;
    }
    if (argument == "--field-handover")
    {
      if (index + 3 >= argc)
      {
        std::cerr << "gorgon-ritcher-headless: --field-handover requires PLACE X Y\n";
        print_usage(std::cerr);
        return 2;
      }
      const std::string_view place(argv[++index]);
      const std::string_view x_text(argv[++index]);
      const std::string_view y_text(argv[++index]);
      options.actions.push_back(Action{Action::Kind::field_handover,
                                       std::string(place) + " " + std::string(x_text) + " " + std::string(y_text), 0});
      continue;
    }
    if (argument == "--ticks" || argument == "--seed" || argument == "--campaign-root" || argument == "--campaign-id" ||
        argument == "--input" || argument == "--event" || argument == "--event-actor" || argument == "--advance" ||
        argument == "--grant" || argument == "--field-move" || argument == "--field-interact-actor" ||
        argument == "--field-interact-object" || argument == "--field-leave-actor" ||
        argument == "--field-leave-object" || argument == "--presentation-locale" ||
        argument == "--presentation-capability" || argument == "--battle-provider" ||
        argument == "--battle-encounter" || argument == "--battle-ticks")
    {
      if (index + 1 >= argc)
      {
        std::cerr << "gorgon-ritcher-headless: missing value for " << argument << '\n';
        print_usage(std::cerr);
        return 2;
      }
      const std::string_view value(argv[++index]);
      if (argument == "--campaign-root")
      {
        options.campaign_root.assign(value);
        continue;
      }
      if (argument == "--campaign-id")
      {
        options.campaign_id.assign(value);
        continue;
      }
      if (argument == "--presentation-locale")
      {
        options.presentation_locale.assign(value);
        continue;
      }
      if (argument == "--presentation-capability")
      {
        options.presentation_capabilities.emplace_back(value);
        continue;
      }
      if (argument == "--battle-provider")
      {
        options.battle_provider.assign(value);
        continue;
      }
      if (argument == "--battle-encounter")
      {
        options.battle_encounter.assign(value);
        continue;
      }
      if (argument == "--battle-ticks")
      {
        std::uint64_t parsed_ticks = 0;
        if (!parse_u64(value, parsed_ticks) || parsed_ticks == 0 || parsed_ticks > 100000)
        {
          std::cerr << "gorgon-ritcher-headless: invalid value for --battle-ticks: " << value << '\n';
          print_usage(std::cerr);
          return 2;
        }
        options.battle_ticks = parsed_ticks;
        options.battle_ticks_given = true;
        continue;
      }
      if (argument == "--input")
      {
        options.actions.push_back(Action{Action::Kind::input, std::string(value), 0});
        continue;
      }
      if (argument == "--event")
      {
        options.actions.push_back(Action{Action::Kind::event, std::string(value), 0});
        continue;
      }
      if (argument == "--event-actor")
      {
        options.actions.push_back(Action{Action::Kind::event_actor, std::string(value), 0});
        continue;
      }
      if (argument == "--field-move")
      {
        options.actions.push_back(Action{Action::Kind::field_move, std::string(value), 0});
        continue;
      }
      if (argument == "--field-interact-actor")
      {
        options.actions.push_back(Action{Action::Kind::field_interact_actor, std::string(value), 0});
        continue;
      }
      if (argument == "--field-interact-object")
      {
        options.actions.push_back(Action{Action::Kind::field_interact_object, std::string(value), 0});
        continue;
      }
      if (argument == "--field-leave-actor")
      {
        options.actions.push_back(Action{Action::Kind::field_leave_actor, std::string(value), 0});
        continue;
      }
      if (argument == "--field-leave-object")
      {
        options.actions.push_back(Action{Action::Kind::field_leave_object, std::string(value), 0});
        continue;
      }
      if (argument == "--grant")
      {
        ct::scripting::CapabilityGrant grant;
        if (!split_grant(value, grant))
        {
          std::cerr << "gorgon-ritcher-headless: invalid grant: " << value << '\n';
          print_usage(std::cerr);
          return 2;
        }
        options.grants.push_back(std::move(grant));
        continue;
      }
      std::uint64_t parsed = 0;
      if (!parse_u64(value, parsed))
      {
        std::cerr << "gorgon-ritcher-headless: invalid value for " << argument << ": " << value << '\n';
        print_usage(std::cerr);
        return 2;
      }
      if (argument == "--ticks")
      {
        options.ticks = parsed;
        options.ticks_given = true;
      }
      else if (argument == "--advance")
      {
        options.actions.push_back(Action{Action::Kind::advance, {}, parsed});
      }
      else
      {
        options.seed = parsed;
      }
      continue;
    }

    std::cerr << "gorgon-ritcher-headless: unknown option: " << argument << '\n';
    print_usage(std::cerr);
    return 2;
  }

  if (!options.battle_provider.empty() || !options.battle_encounter.empty() || options.battle_ticks_given)
  {
    if (options.battle_provider.empty() || options.battle_encounter.empty() || options.campaign_root.empty() ||
        options.campaign_id.empty())
    {
      std::cerr << "gorgon-ritcher-headless: --battle-provider, --battle-encounter, --campaign-root and "
                   "--campaign-id are required together\n";
      print_usage(std::cerr);
      return 2;
    }
    if (options.ticks_given || !options.actions.empty() || options.dump_presentation ||
        !options.presentation_locale.empty() || !options.presentation_capabilities.empty())
    {
      std::cerr << "gorgon-ritcher-headless: battle options cannot be combined with campaign action options\n";
      print_usage(std::cerr);
      return 2;
    }
    return run_battle(options);
  }
  const bool campaign_mode = !options.campaign_root.empty() || !options.campaign_id.empty() ||
                             !options.actions.empty() || !options.grants.empty() ||
                             !options.presentation_locale.empty() || !options.presentation_capabilities.empty() ||
                             options.dump_presentation;
  if (campaign_mode)
  {
    if (options.campaign_root.empty() || options.campaign_id.empty())
    {
      std::cerr << "gorgon-ritcher-headless: --campaign-root and --campaign-id are required together\n";
      print_usage(std::cerr);
      return 2;
    }
    if (options.ticks_given)
    {
      std::cerr << "gorgon-ritcher-headless: --ticks is not valid with campaign options\n";
      print_usage(std::cerr);
      return 2;
    }
    return run_campaign(options);
  }

  const std::optional<ScenarioResult> result = run_scenario(options.ticks, options.seed);
  if (!result.has_value())
    return 1;

  std::cout << "gorgon-ritcher-headless: deterministic core"
            << " content_revision=" << result->content_revision << " ticks=" << result->ticks
            << " trace_events=" << result->trace_events << " trace_dropped=" << result->trace_dropped
            << " entities=" << result->entities << " counter=" << result->counter
            << " state_fingerprint=" << ct::sim::hex_u64(result->state_fingerprint)
            << " trace_fingerprint=" << ct::sim::hex_u64(result->trace_fingerprint) << '\n';
  if (options.dump_trace)
    std::cout << result->trace_text;
  return 0;
}
