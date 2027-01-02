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
#include <cstdio>
#include <filesystem>
#include <limits>
#include <memory>
#include <optional>
#include <print>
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

void PrintUsage(std::FILE* out)
{
  std::println(out,
               "Usage: gorgon-ritcher-headless [--ticks N] [--seed N] [--dump-trace] [--help]\n"
               "       gorgon-ritcher-headless --campaign-root DIR --campaign-id ID [--seed N] [--grant "
               "SCRIPT_ID=CAP,...]...\n"
               "              [--input TOKEN] [--event TRIGGER] [--event-actor TRIGGER] [--advance N]...\n"
               "              [--field-move DIR] [--field-handover PLACE X Y] [--field-interact-actor NAME]\n"
               "              [--field-interact-object NAME] [--field-leave-actor NAME] [--field-leave-object "
               "NAME]\n"
               "              [--presentation-locale LOCALE] [--presentation-capability TOKEN@VERSION]...\n"
               "              [--dump-presentation] [--dump-trace]\n"
               "       gorgon-ritcher-headless --campaign-root DIR --campaign-id ID --battle-provider ID "
               "--battle-encounter ID\n"
               "              [--seed N] [--battle-ticks N] [--grant SCRIPT_ID=CAP,...]... [--dump-trace]");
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
  std::println(stderr, "gorgon-ritcher-headless: {}: {}", diagnostic.code, diagnostic.message);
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
        std::println(stderr, "gorgon-ritcher-headless: invalid presentation capability: {}", entry);
        return 2;
      }
      if (version == 0 || version > std::numeric_limits<std::uint32_t>::max() ||
          !CT::Presentation::ValidateCapabilityToken(token))
      {
        std::println(stderr, "gorgon-ritcher-headless: invalid presentation capability: {}", entry);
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
        std::println("step={} tick={} input={} result=accepted stage={} outcome={} transitions={}", inputStep, tick,
                     action.text, session->CurrentStage().Canonical(),
                     session->Outcome().has_value() ? session->Outcome()->Canonical() : std::string("none"),
                     session->TransitionCount());
      }
      else
      {
        ++refusedInputs;
        const auto& diagnostic = status.Diagnostics().front();
        std::println("step={} tick={} input={} result=refused code={} diagnostic={}", inputStep, tick, action.text,
                     diagnostic.code, diagnostic.message);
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
      std::println("advance count={} from_tick={} to_tick={}", action.count, tick, session->Simulation().CurrentTick());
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
        std::println("field_move direction={} result=refused code=field.invalid_direction", action.text);
        continue;
      }
      const CT::Core::Status status = session->PrepareFieldMove(direction);
      if (!status)
      {
        const auto& diagnostic = status.Diagnostics().front();
        std::println("field_move direction={} result=refused code={} diagnostic=\"{}\"", action.text, diagnostic.code,
                     diagnostic.message);
        continue;
      }
      if (!ReportStatus(session->Advance()))
        return 1;
      const CT::Field::FieldMoveOutcome& outcome = session->FieldRuntime()->LastMoveOutcome();
      std::println(
        "field_move direction={} result={} moved={} transitioned={} place={} leader={},{} facing={} "
        "steps={}",
        action.text, outcome.reason, outcome.moved ? 1 : 0, outcome.transitioned ? 1 : 0, outcome.place.Value(),
        outcome.x, outcome.y, CT::Content::ToString(outcome.facing), outcome.steps);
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
        std::println("field_handover result=refused code=field.invalid_identity");
        continue;
      }
      const CT::Core::Status status = session->PrepareFieldHandover(place, x, y);
      if (!status)
      {
        const auto& diagnostic = status.Diagnostics().front();
        std::println("field_handover place={} at={},{} result=refused code={} diagnostic=\"{}\"", place.Value(), x, y,
                     diagnostic.code, diagnostic.message);
        continue;
      }
      if (!ReportStatus(session->Advance()))
        return 1;
      const CT::Field::FieldHandoverOutcome& outcome = session->FieldRuntime()->LastHandoverOutcome();
      std::println("field_handover source={} destination={} result={} transitioned={} at={},{}", outcome.source.Value(),
                   outcome.destination.Value(), outcome.reason, outcome.transitioned ? 1 : 0, outcome.x, outcome.y);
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
        std::println("field_interact kind={} target={} result={} accepted={} context={}",
                     actorTarget ? "actor" : "object", action.text, outcome.reason, outcome.accepted ? 1 : 0,
                     outcome.context);
      }
      else
      {
        const auto& diagnostic = status.Diagnostics().front();
        std::println("field_interact kind={} target={} result=refused code={} diagnostic=\"{}\"",
                     actorTarget ? "actor" : "object", action.text, diagnostic.code, diagnostic.message);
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
        std::println("field_leave kind={} target={} result=refused code={} diagnostic=\"{}\"",
                     actorTarget ? "actor" : "object", action.text, diagnostic.code, diagnostic.message);
        continue;
      }
      if (!ReportStatus(session->Advance()))
        return 1;
      const CT::Field::FieldRemovalOutcome& outcome = session->FieldRuntime()->LastRemovalOutcome();
      std::println("field_leave kind={} target={} result={} removed={} place={}", actorTarget ? "actor" : "object",
                   action.text, outcome.reason, outcome.removed ? 1 : 0, session->FieldRuntime()->ActivePlaceName());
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
      std::println("event={} context={} result=accepted", action.text, contextID);
    else
    {
      const auto& diagnostic = status.Diagnostics().front();
      std::println("event={} result=refused code={} diagnostic={}", action.text, diagnostic.code, diagnostic.message);
    }
  }

  const std::string outcomeSuccess =
    session->OutcomeSuccess().has_value() ? (*session->OutcomeSuccess() ? "true" : "false") : "none";
  std::println(
    "gorgon-ritcher-headless: campaign campaign_id={} content_revision={} seed={} lifecycle={} stage={} "
    "outcome={} outcome_success={} transitions={} accepted_inputs={} refused_inputs={} entities={} "
    "campaign_fingerprint={} simulation_fingerprint={} trace_events={} trace_dropped={} trace_fingerprint={}",
    session->CampaignID().Canonical(), session->ContentRevision(), session->Seed(),
    CT::Campaign::ToString(session->Lifecycle()), session->CurrentStage().Canonical(),
    session->Outcome().has_value() ? session->Outcome()->Canonical() : std::string("none"), outcomeSuccess,
    session->TransitionCount(), acceptedInputs, refusedInputs, session->Entities().AliveCount(),
    CT::Sim::HexU64(session->SemanticFingerprint()), CT::Sim::HexU64(session->Simulation().StateFingerprint()),
    session->Trace().size(), session->Simulation().TraceDropped(), CT::Sim::HexU64(session->TraceFingerprint()));
  if (session->EventRuntime() != nullptr)
  {
    for (const CT::Scripting::EventContextInfo& context : session->EventContexts())
    {
      std::println(
        "event_context id={} state={} trigger={} event={} script={} actor_scope={} capabilities={} "
        "resumes={} host_calls={} safepoints={} diagnostic_code={} diagnostic_line={} diagnostic_message=\"{}\"",
        context.id, CT::Scripting::ToString(context.state), context.trigger, context.eventID.Canonical(),
        context.scriptID.Canonical(), context.hasActor ? 1 : 0, context.capabilities, context.resumes,
        context.hostCalls, context.safepointsTotal, context.diagnosticCode, context.diagnosticLine,
        context.diagnosticMessage);
    }
  }
  if (session->EventRuntime() != nullptr || session->FieldRuntime() != nullptr)
  {
    for (const CT::Campaign::CampaignStateCounter& counter : session->Counters())
      std::println("campaign_state counter={} value={}", counter.id.Canonical(), counter.value);
    for (const CT::Campaign::CampaignStateFlag& flag : session->Flags())
      std::println("campaign_state flag={} value={}", flag.id.Canonical(), flag.value ? 1 : 0);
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
      std::println("field_state place={} leader={},{} facing={} steps={} field_fingerprint={}",
                   runtime.ActivePlaceName(), leaderX, leaderY, CT::Content::ToString(facing), leaderSteps,
                   CT::Sim::HexU64(runtime.SemanticFingerprint()));
      for (const CT::Field::FieldActorSnapshot& actor : snapshot.actors)
        std::println("field_actor id={} x={} y={} facing={} steps={}", actor.id.Value(), actor.x, actor.y,
                     CT::Content::ToString(actor.facing), actor.steps);
      for (const CT::Field::FieldObjectSnapshot& object : snapshot.objects)
        std::println("field_object id={} x={} y={} solid={}", object.id.Value(), object.x, object.y,
                     object.solid ? 1 : 0);
      for (const CT::Field::FieldPersistentActorSnapshot& actor : snapshot.persistentActors)
        std::println("field_retained_actor id={} left_play={}", actor.id.Value(), actor.leftPlay ? 1 : 0);
      for (const CT::Field::FieldPersistentObjectSnapshot& object : snapshot.persistentObjects)
        std::println("field_retained_object id={} solid={} left_play={}", object.id.Value(), object.solid ? 1 : 0,
                     object.leftPlay ? 1 : 0);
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
    std::println(
      "presentation_negotiation provider={} accepted={} locale={} requirements={} fallbacks={} "
      "fingerprint={}",
      presentation.ProviderName(), negotiation.accepted ? 1 : 0, presentation.Locale(), negotiation.entries.size(),
      fallbackCount, CT::Sim::HexU64(CT::Presentation::NegotiationFingerprint(negotiation)));
    for (const CT::Presentation::NegotiationEntry& entry : negotiation.entries)
      std::println("presentation_capability capability={} min={} status={} resolved={} version={}",
                   entry.requirement.capability, entry.requirement.minVersion, CT::Presentation::ToString(entry.status),
                   entry.resolvedToken.empty() ? std::string("none") : entry.resolvedToken, entry.resolvedVersion);
    if (session->LastPresentationFrame().has_value())
    {
      const CT::Presentation::PresentationFrame& frame = *session->LastPresentationFrame();
      std::println(
        "presentation_frame tick={} logical_tick={} scene={} scene_key={} epoch={} items={} texts={} "
        "focus={} music={} sfx={} signals={} frame_fingerprint={}",
        frame.presentationTick, frame.logicalTick, frame.scene, frame.sceneKey, frame.sceneEpoch,
        frame.displayList.size(), frame.texts.size(), frame.ui.focus.empty() ? std::string("none") : frame.ui.focus,
        frame.audio.activeMusic.empty() ? std::string("none") : frame.audio.activeMusic,
        frame.audio.activeSfx.empty() ? std::string("none") : frame.audio.activeSfx, frame.signals.size(),
        CT::Sim::HexU64(CT::Presentation::FrameFingerprint(frame)));
      for (const CT::Presentation::ResolvedText& text : frame.texts)
        std::println("presentation_text key={} family={} locale={} fallback={} font_fallback={} lines={} value=\"{}\"",
                     text.key, text.family, text.locale, text.fallbackUsed ? 1 : 0, text.fontFallbackUsed ? 1 : 0,
                     text.lines.size(), text.text);
      for (const CT::Presentation::DisplayItem& item : frame.displayList)
        if (item.kind == CT::Presentation::DisplayItemKind::SceneLayer ||
            item.kind == CT::Presentation::DisplayItemKind::ObservationEntity)
          std::println(
            "presentation_item kind={} source={} order={} resource={} x={} y={} visible={} focused={} "
            "frame={} state=\"{}\"",
            CT::Presentation::ToString(item.kind), item.source, item.order, item.resource, item.position.x,
            item.position.y, item.visible ? 1 : 0, item.focused ? 1 : 0, item.animationFrame, item.state);
      for (const CT::Presentation::AudioTimelineEvent& event : frame.timeline)
        std::println("presentation_audio_cue tick={} action={} audio={} gain={} applied={}", event.tick, event.action,
                     event.audio, event.gain, event.applied ? 1 : 0);
    }
    std::println("presentation_retirements count={} fingerprint={}", presentation.SceneHistory().size(),
                 CT::Sim::HexU64(CT::Presentation::RetirementFingerprint(presentation.SceneHistory())));
    std::println("presentation_provider frames={} digest={}", presentationProvider.Frames().size(),
                 CT::Sim::HexU64(presentationProvider.Digest()));
    if (options.dumpPresentation)
    {
      std::print("{}", CT::Presentation::NegotiationText(negotiation));
      const auto& recorded = presentationProvider.Frames();
      for (std::size_t index = 0; index < recorded.size(); ++index)
      {
        std::println("presentation_recorded index={}", index);
        std::print("{}", CT::Presentation::FrameText(recorded[index]));
      }
      std::print("{}", CT::Presentation::RetirementText(presentation.SceneHistory()));
    }
  }
  else if (options.dumpPresentation)
  {
    std::println("presentation_state none");
  }
  if (options.dumpTrace)
    std::print("{}", session->TraceText());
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
  std::println("battle_provider id={} version={} tag={} encounter={} seed={}", session->ProviderID().Canonical(),
               session->ProviderVersion(), session->ProviderTag(), session->EncounterID().Canonical(), options.seed);
  for (const auto& participant : session->Participants())
    std::println("battle_participant slot={} team={} controller={} character={} x={} y={} readiness={}",
                 participant.slot, participant.team, CT::Content::ToString(participant.controller),
                 participant.character.Canonical(), participant.x, participant.y, participant.readiness);
  for (const auto& observation : session->Observations())
    std::println("battle_observation kind={} subject={} key={} value={}", observation.kind, observation.subject,
                 observation.key, observation.value);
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
    std::println("battle_tick tick={} round={} lifecycle={}", session->Tick(), session->Round(),
                 CT::Battle::ToString(session->Lifecycle()));
    for (const auto& participant : session->Participants())
    {
      std::print("battle_state slot={} alive={} x={} y={} readiness={} acted={}", participant.slot,
                 participant.alive ? 1 : 0, participant.x, participant.y, participant.readiness,
                 participant.acted ? 1 : 0);
      for (const auto& attribute : participant.attributes)
        std::print(" {}={}", attribute.id.LocalName().Value(), attribute.value);
      for (const auto& status : participant.statuses)
        std::print(" status_{}={}", status.id.LocalName().Value(), status.remaining);
      std::println("");
    }
    const auto& observations = session->Observations();
    for (; printedObservations < observations.size(); ++printedObservations)
    {
      const auto& observation = observations[printedObservations];
      std::println("battle_observation kind={} subject={} key={} value={}", observation.kind, observation.subject,
                   observation.key, observation.value);
    }
  }
  const CT::Scripting::RuleHookStats stats = session->HookStats();
  std::println(
    "battle_result lifecycle={} ticks={} round={} participants={} hook_calls={} compiled_bytes={} "
    "semantic_fingerprint={}",
    CT::Battle::ToString(session->Lifecycle()), session->Tick(), session->Round(), session->ParticipantCount(),
    stats.invocations, stats.compiledBytes, CT::Sim::HexU64(session->SemanticFingerprint()));
  if (session->Outcome().has_value())
  {
    const auto& outcome = *session->Outcome();
    std::println("battle_outcome token={} success={} battle_token={}", outcome.outcome, outcome.success ? 1 : 0,
                 outcome.battleToken);
    for (const auto& reward : outcome.rewards)
      std::println("battle_reward token={} counter={} amount={}", reward.token, reward.counter.target.Canonical(),
                   reward.amount);
    for (const auto& consequence : outcome.consequences)
      std::println("battle_consequence token={} flag={} value={}", consequence.token,
                   consequence.flag.target.Canonical(), consequence.value ? 1 : 0);
    for (const auto& grant : outcome.progression)
      std::println("battle_progression character={} experience={}", grant.character.Canonical(), grant.experience);
  }
  if (options.dumpTrace)
    std::print("{}", session->Simulation().TraceText());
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
      PrintUsage(stdout);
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
        std::println(stderr, "gorgon-ritcher-headless: --field-handover requires PLACE X Y");
        PrintUsage(stderr);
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
        std::println(stderr, "gorgon-ritcher-headless: missing value for {}", argument);
        PrintUsage(stderr);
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
          std::println(stderr, "gorgon-ritcher-headless: invalid value for --battle-ticks: {}", value);
          PrintUsage(stderr);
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
          std::println(stderr, "gorgon-ritcher-headless: invalid grant: {}", value);
          PrintUsage(stderr);
          return 2;
        }
        options.grants.push_back(std::move(grant));
        continue;
      }
      std::uint64_t parsed = 0;
      if (!ParseU64(value, parsed))
      {
        std::println(stderr, "gorgon-ritcher-headless: invalid value for {}: {}", argument, value);
        PrintUsage(stderr);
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

    std::println(stderr, "gorgon-ritcher-headless: unknown option: {}", argument);
    PrintUsage(stderr);
    return 2;
  }

  if (!options.battleProvider.empty() || !options.battleEncounter.empty() || options.battleTicksGiven)
  {
    if (options.battleProvider.empty() || options.battleEncounter.empty() || options.campaignRoot.empty() ||
        options.campaignID.empty())
    {
      std::println(stderr,
                   "gorgon-ritcher-headless: --battle-provider, --battle-encounter, --campaign-root and "
                   "--campaign-id are required together");
      PrintUsage(stderr);
      return 2;
    }
    if (options.ticksGiven || !options.actions.empty() || options.dumpPresentation ||
        !options.presentationLocale.empty() || !options.presentationCapabilities.empty())
    {
      std::println(stderr, "gorgon-ritcher-headless: battle options cannot be combined with campaign action options");
      PrintUsage(stderr);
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
      std::println(stderr, "gorgon-ritcher-headless: --campaign-root and --campaign-id are required together");
      PrintUsage(stderr);
      return 2;
    }
    if (options.ticksGiven)
    {
      std::println(stderr, "gorgon-ritcher-headless: --ticks is not valid with campaign options");
      PrintUsage(stderr);
      return 2;
    }
    return RunCampaign(options);
  }

  const std::optional<ScenarioResult> result = RunScenario(options.ticks, options.seed);
  if (!result.has_value())
    return 1;

  std::println(
    "gorgon-ritcher-headless: deterministic core content_revision={} ticks={} trace_events={} "
    "trace_dropped={} entities={} counter={} state_fingerprint={} trace_fingerprint={}",
    result->contentRevision, result->ticks, result->traceEvents, result->traceDropped, result->entities,
    result->counter, CT::Sim::HexU64(result->stateFingerprint), CT::Sim::HexU64(result->traceFingerprint));
  if (options.dumpTrace)
    std::print("{}", result->traceText);
  return 0;
}
