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
    Input,
    Event,
    EventActor,
    Advance,
    FieldMove,
    FieldHandover,
    FieldInteractActor,
    FieldInteractObject,
    FieldLeaveActor,
    FieldLeaveObject,
  };
  Kind kind{Kind::Input};
  std::string text{};
  std::uint64_t count{0};
};

struct Options final
{
  std::uint64_t ticks{8};
  std::uint64_t seed{42};
  bool ticksGiven{false};
  bool dumpTrace{false};
  bool dumpPresentation{false};
  std::string campaignRoot{};
  std::string campaignID{};
  std::string battleProvider{};
  std::string battleEncounter{};
  std::uint64_t battleTicks{200};
  bool battleTicksGiven{false};
  std::string presentationLocale{};
  std::vector<std::string> presentationCapabilities{};
  std::vector<Action> actions{};
  std::vector<CT::Scripting::CapabilityGrant> grants{};
};

struct ScenarioResult final
{
  std::uint64_t ticks{0};
  std::size_t traceEvents{0};
  std::size_t traceDropped{0};
  std::size_t entities{0};
  std::int64_t counter{0};
  std::uint64_t stateFingerprint{0};
  std::uint64_t traceFingerprint{0};
  std::string contentRevision;
  std::string traceText;
};

void PrintUsage(std::ostream& out)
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

bool SplitGrant(std::string_view text, CT::Scripting::CapabilityGrant& out)
{
  const std::size_t equals = text.find('=');
  if (equals == std::string_view::npos || equals == 0)
    return false;
  CT::Content::ContentID script;
  if (!CT::Content::ContentID::Parse(text.substr(0, equals), script))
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

bool ParseU64(std::string_view text, std::uint64_t& out)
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

bool ReportStatus(const CT::Core::Status& status)
{
  if (status)
    return true;
  const auto& diagnostic = status.Diagnostics().front();
  std::cerr << "gorgon-ritcher-headless: " << diagnostic.code << ": " << diagnostic.message << '\n';
  return false;
}

CT::Core::Status RegisterScenario(CT::Sim::Simulation& simulation, std::uint64_t seed)
{
  using CT::Core::Status;
  using CT::Sim::EntityPayload;
  using CT::Sim::SimulationContext;
  using CT::Sim::SimulationPhase;
  using CT::Sim::SyntheticHandover;

  Status status = simulation.AddRNGStream("field", seed);
  if (!status)
    return status;
  status = simulation.AddRNGStream("battle", seed ^ 0x9E3779B97F4A7C15ULL);
  if (!status)
    return status;

  status = simulation.RegisterSystem(SimulationPhase::Prepare, "stage-input",
                                     [](SimulationContext& context) -> Status
                                     {
                                       const std::uint64_t tick = context.TickIndex();
                                       const std::int64_t delta = (tick % 5u == 0u) ? 3 : ((tick % 3u == 0u) ? -2 : 1);
                                       return context.StageHandover(SyntheticHandover{tick, tick + 1u, delta});
                                     });
  if (!status)
    return status;

  status = simulation.RegisterSystem(
    SimulationPhase::Simulate, "apply-input",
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
      if (tick % 4u == 3u)
      {
        const auto alive = context.Entities().AliveEntities();
        if (!alive.empty())
        {
          const CT::Sim::EntityID destroyed = alive.front();
          step = context.Entities().Destroy(destroyed);
          if (!step)
            return step;
          context.Observe("entity_destroyed_index", static_cast<std::int64_t>(destroyed.Index()));
          context.Observe("entity_destroyed_generation", static_cast<std::int64_t>(destroyed.Generation()));
        }
      }
      else
      {
        CT::Sim::EntityID created;
        step = context.Entities().Create(created);
        if (!step)
          return step;
        const EntityPayload payload{handover.sequence,
                                    static_cast<std::int64_t>(fieldDraw) * 10 + static_cast<std::int64_t>(battleDraw)};
        step = context.Entities().SetPayload(created, payload);
        if (!step)
          return step;
        context.Observe("entity_created_index", static_cast<std::int64_t>(created.Index()));
        context.Observe("entity_created_generation", static_cast<std::int64_t>(created.Generation()));
      }

      context.Observe("alive_entities", static_cast<std::int64_t>(context.Entities().AliveCount()));
      context.Observe("field_draw", static_cast<std::int64_t>(fieldDraw));
      context.Observe("battle_draw", static_cast<std::int64_t>(battleDraw));
      return Status::Ok();
    });
  if (!status)
    return status;

  return simulation.RegisterSystem(
    SimulationPhase::Finalize, "observe-state",
    [](SimulationContext& context) -> Status
    {
      context.Observe("state_counter", context.State().Counter());
      context.Observe("state_updates", static_cast<std::int64_t>(context.State().Updates()));
      context.Observe("entity_count", static_cast<std::int64_t>(context.Entities().AliveCount()));
      return Status::Ok();
    });
}

CT::Core::Status MakeHeadlessContent(std::shared_ptr<const CT::Content::ResolvedContent>& out)
{
  using CT::Core::Status;
  CT::Content::PackageID packageID;
  Status status = CT::Content::ParsePackageID("headless_scenario", packageID);
  if (!status)
    return status;
  CT::Content::PackageVersion version;
  status = CT::Content::PackageVersion::Parse("1.0.0", version);
  if (!status)
    return status;
  CT::Content::ContributorID contributor;
  status = CT::Content::ParseContributorID("headless", contributor);
  if (!status)
    return status;
  CT::Content::ContentNamespace nameSpace;
  status = CT::Content::ParseContentNamespace("headless.fixture", nameSpace);
  if (!status)
    return status;
  CT::Content::ContentID traitID;
  status = CT::Content::ContentID::Parse("headless.fixture:synthetic.trait/fixture_trait", traitID);
  if (!status)
    return status;
  CT::Content::ContentID optionID;
  status = CT::Content::ContentID::Parse("headless.fixture:synthetic.option/fixture_option", optionID);
  if (!status)
    return status;
  CT::Content::ContentFamily traitFamily;
  status = CT::Content::ParseContentFamily("synthetic.trait", traitFamily);
  if (!status)
    return status;

  CT::Content::ContentPackage package;
  package.id = packageID;
  package.version = version;
  package.contributor = contributor;
  package.ownedNamespaces.push_back(nameSpace);
  package.definitions.push_back(CT::Content::SyntheticTraitDefinition{traitID, "Headless fixture trait", 10});
  package.definitions.push_back(CT::Content::SyntheticOptionDefinition{
    optionID, "Headless fixture option", 10, CT::Content::ContentReference{traitFamily, traitID}});

  CT::Content::PackageCatalog catalog;
  status = catalog.Add(std::move(package));
  if (!status)
    return status;
  CT::Content::ContentProfile profile;
  profile.name = "headless_profile";
  profile.packages.push_back(packageID);
  return CT::Content::ResolveContent(catalog, profile, out);
}

std::optional<ScenarioResult> RunScenario(std::uint64_t ticks, std::uint64_t seed)
{
  using CT::Core::Status;
  std::shared_ptr<const CT::Content::ResolvedContent> content;
  if (!ReportStatus(MakeHeadlessContent(content)))
    return std::nullopt;
  CT::Sim::Simulation simulation;
  if (!ReportStatus(RegisterScenario(simulation, seed)))
    return std::nullopt;
  if (!ReportStatus(simulation.ConfigureTrace(CT::Sim::TraceOptions{true, 1024})))
    return std::nullopt;
  if (!ReportStatus(simulation.Initialize(content, 10)))
    return std::nullopt;

  for (std::uint64_t tick = 0; tick < ticks; ++tick)
    if (!ReportStatus(simulation.AdvanceTick()))
      return std::nullopt;

  ScenarioResult result;
  result.ticks = simulation.CurrentTick();
  result.traceEvents = simulation.Trace().size();
  result.traceDropped = simulation.TraceDropped();
  result.entities = simulation.Entities().AliveCount();
  result.counter = simulation.State().Counter();
  result.stateFingerprint = simulation.StateFingerprint();
  result.traceFingerprint = simulation.TraceFingerprint();
  result.contentRevision = simulation.ResolvedContent()->Revision();
  result.traceText = simulation.TraceText();
  return result;
}

int RunCampaign(const Options& options)
{
  CT::ContentIO::AuthoredContentSet set;
  if (!ReportStatus(CT::ContentIO::IngestAuthoredContentDirectory(std::filesystem::path(options.campaignRoot), set)))
    return 1;
  CT::Content::ContentID campaignID;
  if (!ReportStatus(CT::Content::ContentID::Parse(options.campaignID, campaignID)))
    return 1;
  std::shared_ptr<const CT::Content::ResolvedContent> content;
  if (!ReportStatus(CT::ContentIO::ResolveAuthoredCampaign(set.catalog, campaignID, content)))
    return 1;
  CT::Presentation::ProviderDeclaration providerDeclaration;
  providerDeclaration.name = "headless_full";
  const auto addCapability = [&providerDeclaration](std::string token, std::uint32_t version)
  { providerDeclaration.capabilities.push_back(CT::Presentation::ProviderCapability{std::move(token), version}); };
  addCapability("core.color", 1);
  addCapability("core.layers", 1);
  addCapability("core.text", 1);
  addCapability("core.ui", 1);
  addCapability("core.audio_cue", 1);
  addCapability("standard.true_color", 1);
  addCapability("standard.utf8_text", 1);
  addCapability("standard.proportional_text", 1);
  addCapability("standard.clip_region", 1);
  addCapability("standard.camera", 1);
  addCapability("standard.transitions", 1);
  addCapability("standard.sequence_audio", 1);
  addCapability("modern.high_resolution", 2);
  addCapability("modern.widescreen", 1);
  addCapability("modern.additional_layers", 1);
  addCapability("modern.parallax", 1);
  addCapability("modern.palette_animation", 1);
  addCapability("modern.particles", 1);
  addCapability("modern.dynamic_lighting", 1);
  addCapability("modern.programmable_effects", 1);
  addCapability("modern.multi_locale", 1);
  addCapability("modern.high_gain_mixing", 1);
  addCapability("studio.parallax_boost", 1);
  if (!options.presentationCapabilities.empty())
  {
    providerDeclaration.name = "headless_custom";
    providerDeclaration.capabilities.clear();
    for (const std::string& entry : options.presentationCapabilities)
    {
      const std::size_t at = entry.find('@');
      const std::string token = entry.substr(0, at);
      std::uint64_t version = 1;
      if (at != std::string::npos && !ParseU64(entry.substr(at + 1), version))
      {
        std::cerr << "gorgon-ritcher-headless: invalid presentation capability: " << entry << '\n';
        return 2;
      }
      if (version == 0 || version > std::numeric_limits<std::uint32_t>::max() ||
          !CT::Presentation::ValidateCapabilityToken(token))
      {
        std::cerr << "gorgon-ritcher-headless: invalid presentation capability: " << entry << '\n';
        return 2;
      }
      providerDeclaration.capabilities.push_back(
        CT::Presentation::ProviderCapability{token, static_cast<std::uint32_t>(version)});
    }
  }
  CT::Presentation::HeadlessRecordingProvider presentationProvider(std::move(providerDeclaration), 4096);
  std::unique_ptr<CT::Campaign::CampaignSession> session;
  CT::Campaign::CampaignOptions campaignOptions;
  campaignOptions.enableTrace = options.dumpTrace;
  campaignOptions.maxTraceEvents = 1024;
  campaignOptions.scriptSources = set.scriptSources;
  campaignOptions.scriptGrants = options.grants;
  campaignOptions.presentationProvider = &presentationProvider;
  campaignOptions.presentationLocale = options.presentationLocale;
  if (!ReportStatus(CT::Campaign::CampaignSession::Create(content, campaignID, options.seed, session, campaignOptions)))
    return 1;

  std::uint64_t acceptedInputs = 0;
  std::uint64_t refusedInputs = 0;
  std::uint64_t inputStep = 0;
  std::uint64_t actorSerial = 0;
  for (const Action& action : options.actions)
  {
    const std::uint64_t tick = session->Simulation().CurrentTick();
    if (action.kind == Action::Kind::Input)
    {
      ++inputStep;
      const CT::Core::Status status = session->SubmitInput(action.text);
      if (status)
      {
        ++acceptedInputs;
        std::cout << "step=" << inputStep << " tick=" << tick << " input=" << action.text
                  << " result=accepted stage=" << session->CurrentStage().Canonical() << " outcome="
                  << (session->Outcome().has_value() ? session->Outcome()->Canonical() : std::string("none"))
                  << " transitions=" << session->TransitionCount() << '\n';
      }
      else
      {
        ++refusedInputs;
        const auto& diagnostic = status.Diagnostics().front();
        std::cout << "step=" << inputStep << " tick=" << tick << " input=" << action.text
                  << " result=refused code=" << diagnostic.code << " diagnostic=" << diagnostic.message << '\n';
      }
      continue;
    }
    if (action.kind == Action::Kind::Advance)
    {
      for (std::uint64_t step = 0; step < action.count; ++step)
      {
        const CT::Core::Status status = session->Advance();
        if (!status)
        {
          ReportStatus(status);
          return 1;
        }
      }
      std::cout << "advance count=" << action.count << " from_tick=" << tick
                << " to_tick=" << session->Simulation().CurrentTick() << '\n';
      continue;
    }
    if (action.kind == Action::Kind::FieldMove)
    {
      CT::Content::FieldDirection direction = CT::Content::FieldDirection::North;
      bool valid = true;
      if (action.text == "north")
        direction = CT::Content::FieldDirection::North;
      else if (action.text == "east")
        direction = CT::Content::FieldDirection::East;
      else if (action.text == "south")
        direction = CT::Content::FieldDirection::South;
      else if (action.text == "west")
        direction = CT::Content::FieldDirection::West;
      else
        valid = false;
      if (!valid)
      {
        std::cout << "field_move direction=" << action.text << " result=refused code=field.invalid_direction\n";
        continue;
      }
      const CT::Core::Status status = session->PrepareFieldMove(direction);
      if (!status)
      {
        const auto& diagnostic = status.Diagnostics().front();
        std::cout << "field_move direction=" << action.text << " result=refused code=" << diagnostic.code
                  << " diagnostic=\"" << diagnostic.message << "\"\n";
        continue;
      }
      if (!ReportStatus(session->Advance()))
        return 1;
      const CT::Field::FieldMoveOutcome& outcome = session->FieldRuntime()->LastMoveOutcome();
      std::cout << "field_move direction=" << action.text << " result=" << outcome.reason
                << " moved=" << (outcome.moved ? 1 : 0) << " transitioned=" << (outcome.transitioned ? 1 : 0)
                << " place=" << outcome.place.Value() << " leader=" << outcome.x << ',' << outcome.y
                << " facing=" << CT::Content::ToString(outcome.facing) << " steps=" << outcome.steps << '\n';
      continue;
    }
    if (action.kind == Action::Kind::FieldHandover)
    {
      const std::size_t first = action.text.find(' ');
      const std::size_t second = first == std::string::npos ? std::string::npos : action.text.find(' ', first + 1);
      const std::size_t third = second == std::string::npos ? std::string::npos : action.text.find(' ', second + 1);
      CT::Field::FieldPlaceID place;
      std::int32_t x = 0;
      std::int32_t y = 0;
      bool valid =
        first != std::string::npos && second != std::string::npos && third == std::string::npos &&
        CT::Field::FieldPlaceID::Parse(action.text.substr(0, first), place) &&
        std::from_chars(action.text.data() + first + 1, action.text.data() + second, x).ec == std::errc{} &&
        std::from_chars(action.text.data() + second + 1, action.text.data() + action.text.size(), y).ec == std::errc{};
      if (!valid || first == 0 || second == first + 1 || second + 1 >= action.text.size())
      {
        std::cout << "field_handover result=refused code=field.invalid_identity\n";
        continue;
      }
      const CT::Core::Status status = session->PrepareFieldHandover(place, x, y);
      if (!status)
      {
        const auto& diagnostic = status.Diagnostics().front();
        std::cout << "field_handover place=" << place.Value() << " at=" << x << ',' << y
                  << " result=refused code=" << diagnostic.code << " diagnostic=\"" << diagnostic.message << "\"\n";
        continue;
      }
      if (!ReportStatus(session->Advance()))
        return 1;
      const CT::Field::FieldHandoverOutcome& outcome = session->FieldRuntime()->LastHandoverOutcome();
      std::cout << "field_handover source=" << outcome.source.Value() << " destination=" << outcome.destination.Value()
                << " result=" << outcome.reason << " transitioned=" << (outcome.transitioned ? 1 : 0)
                << " at=" << outcome.x << ',' << outcome.y << '\n';
      continue;
    }
    if (action.kind == Action::Kind::FieldInteractActor || action.kind == Action::Kind::FieldInteractObject)
    {
      const bool actorTarget = action.kind == Action::Kind::FieldInteractActor;
      CT::Core::Status status;
      if (actorTarget)
      {
        CT::Field::FieldActorID id;
        status = CT::Field::FieldActorID::Parse(action.text, id);
        if (status)
          status = session->FieldInteractActor(id);
      }
      else
      {
        CT::Field::FieldObjectID id;
        status = CT::Field::FieldObjectID::Parse(action.text, id);
        if (status)
          status = session->FieldInteractObject(id);
      }
      if (status)
      {
        const CT::Field::FieldInteractionOutcome& outcome = session->LastFieldInteractionOutcome();
        std::cout << "field_interact kind=" << (actorTarget ? "actor" : "object") << " target=" << action.text
                  << " result=" << outcome.reason << " accepted=" << (outcome.accepted ? 1 : 0)
                  << " context=" << outcome.context << '\n';
      }
      else
      {
        const auto& diagnostic = status.Diagnostics().front();
        std::cout << "field_interact kind=" << (actorTarget ? "actor" : "object") << " target=" << action.text
                  << " result=refused code=" << diagnostic.code << " diagnostic=\"" << diagnostic.message << "\"\n";
      }
      continue;
    }
    if (action.kind == Action::Kind::FieldLeaveActor || action.kind == Action::Kind::FieldLeaveObject)
    {
      const bool actorTarget = action.kind == Action::Kind::FieldLeaveActor;
      CT::Core::Status status;
      if (actorTarget)
      {
        CT::Field::FieldActorID id;
        status = CT::Field::FieldActorID::Parse(action.text, id);
        if (status)
          status = session->PrepareFieldLeaveActor(id);
      }
      else
      {
        CT::Field::FieldObjectID id;
        status = CT::Field::FieldObjectID::Parse(action.text, id);
        if (status)
          status = session->PrepareFieldLeaveObject(id);
      }
      if (!status)
      {
        const auto& diagnostic = status.Diagnostics().front();
        std::cout << "field_leave kind=" << (actorTarget ? "actor" : "object") << " target=" << action.text
                  << " result=refused code=" << diagnostic.code << " diagnostic=\"" << diagnostic.message << "\"\n";
        continue;
      }
      if (!ReportStatus(session->Advance()))
        return 1;
      const CT::Field::FieldRemovalOutcome& outcome = session->FieldRuntime()->LastRemovalOutcome();
      std::cout << "field_leave kind=" << (actorTarget ? "actor" : "object") << " target=" << action.text
                << " result=" << outcome.reason << " removed=" << (outcome.removed ? 1 : 0)
                << " place=" << session->FieldRuntime()->ActivePlaceName() << '\n';
      continue;
    }
    std::optional<CT::Sim::EntityID> actor;
    if (action.kind == Action::Kind::EventActor)
    {
      CT::Sim::EntityID created;
      const CT::Core::Status actorStatus =
        session->CreateActor(actorSerial + 1u, static_cast<std::int64_t>(100u + actorSerial), created);
      if (!actorStatus)
      {
        ReportStatus(actorStatus);
        return 1;
      }
      ++actorSerial;
      actor = created;
    }
    CT::Scripting::ContextID contextID = 0;
    const CT::Core::Status status = session->SubmitEvent(action.text, actor, &contextID);
    if (status)
      std::cout << "event=" << action.text << " context=" << contextID << " result=accepted\n";
    else
    {
      const auto& diagnostic = status.Diagnostics().front();
      std::cout << "event=" << action.text << " result=refused code=" << diagnostic.code
                << " diagnostic=" << diagnostic.message << '\n';
    }
  }

  std::cout << "gorgon-ritcher-headless: campaign"
            << " campaign_id=" << session->CampaignID().Canonical()
            << " content_revision=" << session->ContentRevision() << " seed=" << session->Seed()
            << " lifecycle=" << CT::Campaign::ToString(session->Lifecycle())
            << " stage=" << session->CurrentStage().Canonical()
            << " outcome=" << (session->Outcome().has_value() ? session->Outcome()->Canonical() : std::string("none"))
            << " outcome_success="
            << (session->OutcomeSuccess().has_value() ? (*session->OutcomeSuccess() ? "true" : "false") : "none")
            << " transitions=" << session->TransitionCount() << " accepted_inputs=" << acceptedInputs
            << " refused_inputs=" << refusedInputs << " entities=" << session->Entities().AliveCount()
            << " campaign_fingerprint=" << CT::Sim::HexU64(session->SemanticFingerprint())
            << " simulation_fingerprint=" << CT::Sim::HexU64(session->Simulation().StateFingerprint())
            << " trace_events=" << session->Trace().size() << " trace_dropped=" << session->Simulation().TraceDropped()
            << " trace_fingerprint=" << CT::Sim::HexU64(session->TraceFingerprint()) << '\n';
  if (session->EventRuntime() != nullptr)
  {
    for (const CT::Scripting::EventContextInfo& context : session->EventContexts())
    {
      std::cout << "event_context id=" << context.id << " state=" << CT::Scripting::ToString(context.state)
                << " trigger=" << context.trigger << " event=" << context.eventID.Canonical()
                << " script=" << context.scriptID.Canonical() << " actor_scope=" << (context.hasActor ? 1 : 0)
                << " capabilities=" << context.capabilities << " resumes=" << context.resumes
                << " host_calls=" << context.hostCalls << " safepoints=" << context.safepointsTotal
                << " diagnostic_code=" << context.diagnosticCode << " diagnostic_line=" << context.diagnosticLine
                << " diagnostic_message=\"" << context.diagnosticMessage << "\"\n";
    }
  }
  if (session->EventRuntime() != nullptr || session->FieldRuntime() != nullptr)
  {
    for (const CT::Campaign::CampaignStateCounter& counter : session->Counters())
      std::cout << "campaign_state counter=" << counter.id.Canonical() << " value=" << counter.value << '\n';
    for (const CT::Campaign::CampaignStateFlag& flag : session->Flags())
      std::cout << "campaign_state flag=" << flag.id.Canonical() << " value=" << (flag.value ? 1 : 0) << '\n';
  }
  if (session->FieldRuntime() != nullptr)
  {
    const CT::Field::FieldRuntime& runtime = *session->FieldRuntime();
    std::int32_t leaderX = 0;
    std::int32_t leaderY = 0;
    CT::Content::FieldDirection facing = CT::Content::FieldDirection::South;
    std::uint64_t leaderSteps = 0;
    if (ReportStatus(runtime.LeaderInfo(leaderX, leaderY, facing, leaderSteps)))
    {
      CT::Field::FieldSnapshot snapshot;
      if (!ReportStatus(runtime.CaptureSnapshot(snapshot)))
        return 1;
      std::cout << "field_state place=" << runtime.ActivePlaceName() << " leader=" << leaderX << ',' << leaderY
                << " facing=" << CT::Content::ToString(facing) << " steps=" << leaderSteps
                << " field_fingerprint=" << CT::Sim::HexU64(runtime.SemanticFingerprint()) << '\n';
      for (const CT::Field::FieldActorSnapshot& actor : snapshot.actors)
        std::cout << "field_actor id=" << actor.id.Value() << " x=" << actor.x << " y=" << actor.y
                  << " facing=" << CT::Content::ToString(actor.facing) << " steps=" << actor.steps << '\n';
      for (const CT::Field::FieldObjectSnapshot& object : snapshot.objects)
        std::cout << "field_object id=" << object.id.Value() << " x=" << object.x << " y=" << object.y
                  << " solid=" << (object.solid ? 1 : 0) << '\n';
      for (const CT::Field::FieldPersistentActorSnapshot& actor : snapshot.persistentActors)
        std::cout << "field_retained_actor id=" << actor.id.Value() << " left_play=" << (actor.leftPlay ? 1 : 0)
                  << '\n';
      for (const CT::Field::FieldPersistentObjectSnapshot& object : snapshot.persistentObjects)
        std::cout << "field_retained_object id=" << object.id.Value() << " solid=" << (object.solid ? 1 : 0)
                  << " left_play=" << (object.leftPlay ? 1 : 0) << '\n';
    }
  }
  if (session->PresentationSession() != nullptr)
  {
    const CT::Presentation::PresentationSession& presentation = *session->PresentationSession();
    const CT::Presentation::NegotiationResult& negotiation = presentation.Negotiation();
    std::size_t fallbackCount = 0;
    for (const CT::Presentation::NegotiationEntry& entry : negotiation.entries)
      if (entry.status == CT::Presentation::NegotiationStatus::Fallback)
        ++fallbackCount;
    std::cout << "presentation_negotiation provider=" << presentation.ProviderName()
              << " accepted=" << (negotiation.accepted ? 1 : 0) << " locale=" << presentation.Locale()
              << " requirements=" << negotiation.entries.size() << " fallbacks=" << fallbackCount
              << " fingerprint=" << CT::Sim::HexU64(CT::Presentation::NegotiationFingerprint(negotiation)) << '\n';
    for (const CT::Presentation::NegotiationEntry& entry : negotiation.entries)
      std::cout << "presentation_capability capability=" << entry.requirement.capability
                << " min=" << entry.requirement.minVersion << " status=" << CT::Presentation::ToString(entry.status)
                << " resolved=" << (entry.resolvedToken.empty() ? std::string("none") : entry.resolvedToken)
                << " version=" << entry.resolvedVersion << '\n';
    if (session->LastPresentationFrame().has_value())
    {
      const CT::Presentation::PresentationFrame& frame = *session->LastPresentationFrame();
      std::cout << "presentation_frame tick=" << frame.presentationTick << " logical_tick=" << frame.logicalTick
                << " scene=" << frame.scene << " scene_key=" << frame.sceneKey << " epoch=" << frame.sceneEpoch
                << " items=" << frame.displayList.size() << " texts=" << frame.texts.size()
                << " focus=" << (frame.ui.focus.empty() ? std::string("none") : frame.ui.focus)
                << " music=" << (frame.audio.activeMusic.empty() ? std::string("none") : frame.audio.activeMusic)
                << " sfx=" << (frame.audio.activeSfx.empty() ? std::string("none") : frame.audio.activeSfx)
                << " signals=" << frame.signals.size()
                << " frame_fingerprint=" << CT::Sim::HexU64(CT::Presentation::FrameFingerprint(frame)) << '\n';
      for (const CT::Presentation::ResolvedText& text : frame.texts)
        std::cout << "presentation_text key=" << text.key << " family=" << text.family << " locale=" << text.locale
                  << " fallback=" << (text.fallbackUsed ? 1 : 0) << " font_fallback=" << (text.fontFallbackUsed ? 1 : 0)
                  << " lines=" << text.lines.size() << " value=\"" << text.text << "\"\n";
      for (const CT::Presentation::DisplayItem& item : frame.displayList)
        if (item.kind == CT::Presentation::DisplayItemKind::SceneLayer ||
            item.kind == CT::Presentation::DisplayItemKind::ObservationEntity)
          std::cout << "presentation_item kind=" << CT::Presentation::ToString(item.kind) << " source=" << item.source
                    << " order=" << item.order << " resource=" << item.resource << " x=" << item.position.x
                    << " y=" << item.position.y << " visible=" << (item.visible ? 1 : 0)
                    << " focused=" << (item.focused ? 1 : 0) << " frame=" << item.animationFrame << " state=\""
                    << item.state << "\"\n";
      for (const CT::Presentation::AudioTimelineEvent& event : frame.timeline)
        std::cout << "presentation_audio_cue tick=" << event.tick << " action=" << event.action
                  << " audio=" << event.audio << " gain=" << event.gain << " applied=" << (event.applied ? 1 : 0)
                  << '\n';
    }
    std::cout << "presentation_retirements count=" << presentation.SceneHistory().size() << " fingerprint="
              << CT::Sim::HexU64(CT::Presentation::RetirementFingerprint(presentation.SceneHistory())) << '\n';
    std::cout << "presentation_provider frames=" << presentationProvider.Frames().size()
              << " digest=" << CT::Sim::HexU64(presentationProvider.Digest()) << '\n';
    if (options.dumpPresentation)
    {
      std::cout << CT::Presentation::NegotiationText(negotiation);
      const auto& recorded = presentationProvider.Frames();
      for (std::size_t index = 0; index < recorded.size(); ++index)
      {
        std::cout << "presentation_recorded index=" << index << '\n';
        std::cout << CT::Presentation::FrameText(recorded[index]);
      }
      std::cout << CT::Presentation::RetirementText(presentation.SceneHistory());
    }
  }
  else if (options.dumpPresentation)
  {
    std::cout << "presentation_state none\n";
  }
  if (options.dumpTrace)
    std::cout << session->TraceText();
  return 0;
}

} // namespace

int RunBattle(const Options& options)
{
  CT::ContentIO::AuthoredContentSet set;
  if (!ReportStatus(CT::ContentIO::IngestAuthoredContentDirectory(std::filesystem::path(options.campaignRoot), set)))
    return 1;
  CT::Content::ContentID campaignID;
  if (!ReportStatus(CT::Content::ContentID::Parse(options.campaignID, campaignID)))
    return 1;
  std::shared_ptr<const CT::Content::ResolvedContent> content;
  if (!ReportStatus(CT::ContentIO::ResolveAuthoredCampaign(set.catalog, campaignID, content)))
    return 1;
  CT::Content::ContentID providerID;
  CT::Content::ContentID encounterID;
  if (!ReportStatus(CT::Content::ContentID::Parse(options.battleProvider, providerID)))
    return 1;
  if (!ReportStatus(CT::Content::ContentID::Parse(options.battleEncounter, encounterID)))
    return 1;
  CT::Battle::BattleOptions battleOptions;
  battleOptions.seed = options.seed;
  battleOptions.battleID = "headless";
  battleOptions.scriptSources = set.scriptSources;
  battleOptions.scriptGrants = options.grants;
  battleOptions.enableTrace = options.dumpTrace;
  battleOptions.maxTraceEvents = 4096;
  battleOptions.limits.maxTicks = static_cast<std::size_t>(options.battleTicks + 1u);
  std::unique_ptr<CT::Battle::BattleSession> session;
  if (!ReportStatus(CT::Battle::BattleSession::Create(content, providerID, encounterID, battleOptions, session)))
    return 1;
  std::cout << "battle_provider id=" << session->ProviderID().Canonical() << " version=" << session->ProviderVersion()
            << " tag=" << session->ProviderTag() << " encounter=" << session->EncounterID().Canonical()
            << " seed=" << options.seed << '\n';
  for (const auto& participant : session->Participants())
    std::cout << "battle_participant slot=" << participant.slot << " team=" << participant.team
              << " controller=" << CT::Content::ToString(participant.controller)
              << " character=" << participant.character.Canonical() << " x=" << participant.x << " y=" << participant.y
              << " readiness=" << participant.readiness << '\n';
  for (const auto& observation : session->Observations())
    std::cout << "battle_observation kind=" << observation.kind << " subject=" << observation.subject
              << " key=" << observation.key << " value=" << observation.value << '\n';
  std::size_t printedObservations = session->Observations().size();
  for (std::size_t step = 0; step < options.battleTicks && session->Lifecycle() == CT::Battle::BattleLifecycle::Active;
       ++step)
  {
    for (const auto& participant : session->Participants())
    {
      if (!participant.alive || participant.actionPending ||
          participant.controller != CT::Content::BattleController::Manual || participant.actions.empty())
        continue;
      for (const auto& actionID : participant.actions)
        if (session->SubmitAction(participant.handle, actionID))
          break;
    }
    if (!ReportStatus(session->AdvanceTick()))
      return 1;
    std::cout << "battle_tick tick=" << session->Tick() << " round=" << session->Round()
              << " lifecycle=" << CT::Battle::ToString(session->Lifecycle()) << '\n';
    for (const auto& participant : session->Participants())
    {
      std::cout << "battle_state slot=" << participant.slot << " alive=" << (participant.alive ? 1 : 0)
                << " x=" << participant.x << " y=" << participant.y << " readiness=" << participant.readiness
                << " acted=" << (participant.acted ? 1 : 0);
      for (const auto& attribute : participant.attributes)
        std::cout << ' ' << attribute.id.LocalName().Value() << '=' << attribute.value;
      for (const auto& status : participant.statuses)
        std::cout << " status_" << status.id.LocalName().Value() << '=' << status.remaining;
      std::cout << '\n';
    }
    const auto& observations = session->Observations();
    for (; printedObservations < observations.size(); ++printedObservations)
    {
      const auto& observation = observations[printedObservations];
      std::cout << "battle_observation kind=" << observation.kind << " subject=" << observation.subject
                << " key=" << observation.key << " value=" << observation.value << '\n';
    }
  }
  const CT::Scripting::RuleHookStats stats = session->HookStats();
  std::cout << "battle_result lifecycle=" << CT::Battle::ToString(session->Lifecycle()) << " ticks=" << session->Tick()
            << " round=" << session->Round() << " participants=" << session->ParticipantCount()
            << " hook_calls=" << stats.invocations << " compiled_bytes=" << stats.compiledBytes
            << " semantic_fingerprint=" << CT::Sim::HexU64(session->SemanticFingerprint()) << '\n';
  if (session->Outcome().has_value())
  {
    const auto& outcome = *session->Outcome();
    std::cout << "battle_outcome token=" << outcome.outcome << " success=" << (outcome.success ? 1 : 0)
              << " battle_token=" << outcome.battleToken << '\n';
    for (const auto& reward : outcome.rewards)
      std::cout << "battle_reward token=" << reward.token << " counter=" << reward.counter.target.Canonical()
                << " amount=" << reward.amount << '\n';
    for (const auto& consequence : outcome.consequences)
      std::cout << "battle_consequence token=" << consequence.token << " flag=" << consequence.flag.target.Canonical()
                << " value=" << (consequence.value ? 1 : 0) << '\n';
    for (const auto& grant : outcome.progression)
      std::cout << "battle_progression character=" << grant.character.Canonical() << " experience=" << grant.experience
                << '\n';
  }
  if (options.dumpTrace)
    std::cout << session->Simulation().TraceText();
  return session->Lifecycle() == CT::Battle::BattleLifecycle::Completed ? 0 : 3;
}

int main(int argc, char** argv)
{
  Options options;

  for (int index = 1; index < argc; ++index)
  {
    const std::string_view argument(argv[index]);
    if (argument == "--help" || argument == "-h")
    {
      PrintUsage(std::cout);
      return 0;
    }
    if (argument == "--dump-trace")
    {
      options.dumpTrace = true;
      continue;
    }
    if (argument == "--dump-presentation")
    {
      options.dumpPresentation = true;
      continue;
    }
    if (argument == "--field-handover")
    {
      if (index + 3 >= argc)
      {
        std::cerr << "gorgon-ritcher-headless: --field-handover requires PLACE X Y\n";
        PrintUsage(std::cerr);
        return 2;
      }
      const std::string_view place(argv[++index]);
      const std::string_view xText(argv[++index]);
      const std::string_view yText(argv[++index]);
      options.actions.push_back(Action{Action::Kind::FieldHandover,
                                       std::string(place) + " " + std::string(xText) + " " + std::string(yText), 0});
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
        PrintUsage(std::cerr);
        return 2;
      }
      const std::string_view value(argv[++index]);
      if (argument == "--campaign-root")
      {
        options.campaignRoot.assign(value);
        continue;
      }
      if (argument == "--campaign-id")
      {
        options.campaignID.assign(value);
        continue;
      }
      if (argument == "--presentation-locale")
      {
        options.presentationLocale.assign(value);
        continue;
      }
      if (argument == "--presentation-capability")
      {
        options.presentationCapabilities.emplace_back(value);
        continue;
      }
      if (argument == "--battle-provider")
      {
        options.battleProvider.assign(value);
        continue;
      }
      if (argument == "--battle-encounter")
      {
        options.battleEncounter.assign(value);
        continue;
      }
      if (argument == "--battle-ticks")
      {
        std::uint64_t parsedTicks = 0;
        if (!ParseU64(value, parsedTicks) || parsedTicks == 0 || parsedTicks > 100000)
        {
          std::cerr << "gorgon-ritcher-headless: invalid value for --battle-ticks: " << value << '\n';
          PrintUsage(std::cerr);
          return 2;
        }
        options.battleTicks = parsedTicks;
        options.battleTicksGiven = true;
        continue;
      }
      if (argument == "--input")
      {
        options.actions.push_back(Action{Action::Kind::Input, std::string(value), 0});
        continue;
      }
      if (argument == "--event")
      {
        options.actions.push_back(Action{Action::Kind::Event, std::string(value), 0});
        continue;
      }
      if (argument == "--event-actor")
      {
        options.actions.push_back(Action{Action::Kind::EventActor, std::string(value), 0});
        continue;
      }
      if (argument == "--field-move")
      {
        options.actions.push_back(Action{Action::Kind::FieldMove, std::string(value), 0});
        continue;
      }
      if (argument == "--field-interact-actor")
      {
        options.actions.push_back(Action{Action::Kind::FieldInteractActor, std::string(value), 0});
        continue;
      }
      if (argument == "--field-interact-object")
      {
        options.actions.push_back(Action{Action::Kind::FieldInteractObject, std::string(value), 0});
        continue;
      }
      if (argument == "--field-leave-actor")
      {
        options.actions.push_back(Action{Action::Kind::FieldLeaveActor, std::string(value), 0});
        continue;
      }
      if (argument == "--field-leave-object")
      {
        options.actions.push_back(Action{Action::Kind::FieldLeaveObject, std::string(value), 0});
        continue;
      }
      if (argument == "--grant")
      {
        CT::Scripting::CapabilityGrant grant;
        if (!SplitGrant(value, grant))
        {
          std::cerr << "gorgon-ritcher-headless: invalid grant: " << value << '\n';
          PrintUsage(std::cerr);
          return 2;
        }
        options.grants.push_back(std::move(grant));
        continue;
      }
      std::uint64_t parsed = 0;
      if (!ParseU64(value, parsed))
      {
        std::cerr << "gorgon-ritcher-headless: invalid value for " << argument << ": " << value << '\n';
        PrintUsage(std::cerr);
        return 2;
      }
      if (argument == "--ticks")
      {
        options.ticks = parsed;
        options.ticksGiven = true;
      }
      else if (argument == "--advance")
      {
        options.actions.push_back(Action{Action::Kind::Advance, {}, parsed});
      }
      else
      {
        options.seed = parsed;
      }
      continue;
    }

    std::cerr << "gorgon-ritcher-headless: unknown option: " << argument << '\n';
    PrintUsage(std::cerr);
    return 2;
  }

  if (!options.battleProvider.empty() || !options.battleEncounter.empty() || options.battleTicksGiven)
  {
    if (options.battleProvider.empty() || options.battleEncounter.empty() || options.campaignRoot.empty() ||
        options.campaignID.empty())
    {
      std::cerr << "gorgon-ritcher-headless: --battle-provider, --battle-encounter, --campaign-root and "
                   "--campaign-id are required together\n";
      PrintUsage(std::cerr);
      return 2;
    }
    if (options.ticksGiven || !options.actions.empty() || options.dumpPresentation ||
        !options.presentationLocale.empty() || !options.presentationCapabilities.empty())
    {
      std::cerr << "gorgon-ritcher-headless: battle options cannot be combined with campaign action options\n";
      PrintUsage(std::cerr);
      return 2;
    }
    return RunBattle(options);
  }
  const bool campaignMode = !options.campaignRoot.empty() || !options.campaignID.empty() || !options.actions.empty() ||
                            !options.grants.empty() || !options.presentationLocale.empty() ||
                            !options.presentationCapabilities.empty() || options.dumpPresentation;
  if (campaignMode)
  {
    if (options.campaignRoot.empty() || options.campaignID.empty())
    {
      std::cerr << "gorgon-ritcher-headless: --campaign-root and --campaign-id are required together\n";
      PrintUsage(std::cerr);
      return 2;
    }
    if (options.ticksGiven)
    {
      std::cerr << "gorgon-ritcher-headless: --ticks is not valid with campaign options\n";
      PrintUsage(std::cerr);
      return 2;
    }
    return RunCampaign(options);
  }

  const std::optional<ScenarioResult> result = RunScenario(options.ticks, options.seed);
  if (!result.has_value())
    return 1;

  std::cout << "gorgon-ritcher-headless: deterministic core"
            << " content_revision=" << result->contentRevision << " ticks=" << result->ticks
            << " trace_events=" << result->traceEvents << " trace_dropped=" << result->traceDropped
            << " entities=" << result->entities << " counter=" << result->counter
            << " state_fingerprint=" << CT::Sim::HexU64(result->stateFingerprint)
            << " trace_fingerprint=" << CT::Sim::HexU64(result->traceFingerprint) << '\n';
  if (options.dumpTrace)
    std::cout << result->traceText;
  return 0;
}
