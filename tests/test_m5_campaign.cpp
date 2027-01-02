#include "test_file_support.hpp"
#include "test_m3_common.hpp"

#include <ct/campaign/campaign_session.hpp>
#include <ct/content/campaign_definition.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/content/script_definition.hpp>
#include <ct/content_io/authored_content.hpp>
#include <ct/scripting/event_runtime.hpp>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using TestSupport::CopyTree;
using TestSupport::ReadText;
using TestSupport::ReplaceOnce;
using TestSupport::TemporaryDirectory;
using TestSupport::WriteText;

namespace
{

using CT::Campaign::CampaignLifecycle;
using CT::Campaign::CampaignOptions;
using CT::Campaign::CampaignSession;
using CT::Campaign::CampaignSessionSnapshot;
using CT::Content::ContentID;
using CT::Content::ResolvedContent;
using CT::Core::ErrorCategory;
using CT::Core::Status;
using CT::Scripting::CapabilityGrant;
using CT::Scripting::ContextID;
using CT::Scripting::ContextState;
using CT::Scripting::EventContextInfo;

constexpr std::string_view CampaignID = "scripted.expedition:campaign.definition/expedition";

std::filesystem::path ScriptedRoot()
{
  return std::filesystem::path(CT_M5_CAMPAIGN_ROOT);
}

Status ParseID(std::string_view text, ContentID& out)
{
  return ContentID::Parse(text, out);
}

CapabilityGrant MakeGrant(std::string_view scriptID, std::vector<std::string> capabilities)
{
  CapabilityGrant grant;
  (void)ParseID(scriptID, grant.script);
  grant.capabilities = std::move(capabilities);
  return grant;
}

std::vector<CapabilityGrant> DemoGrants()
{
  return {MakeGrant("scripted.expedition:script.definition/beacon_ritual",
                    {"state.read", "state.write", "actor.inspect", "rng.draw", "wait.request", "time.read"}),
          MakeGrant("scripted.expedition:script.definition/tide_probe", {"state.read"}),
          MakeGrant("scripted.expedition:script.definition/echo_parent", {"state.read", "event.emit"}),
          MakeGrant("scripted.expedition:script.definition/echo_child", {"state.write"})};
}

Status CreateDemoSession(const std::filesystem::path& root, std::uint64_t seed, std::unique_ptr<CampaignSession>& out,
                         std::vector<CapabilityGrant> grants = DemoGrants())
{
  CT::ContentIO::AuthoredContentSet set;
  Status status = CT::ContentIO::IngestAuthoredContentDirectory(root, set);
  if (!status)
    return status;
  ContentID campaignID;
  status = ParseID(CampaignID, campaignID);
  if (!status)
    return status;
  std::shared_ptr<const ResolvedContent> content;
  status = CT::ContentIO::ResolveAuthoredCampaign(set.catalog, campaignID, content);
  if (!status)
    return status;
  CampaignOptions options;
  options.scriptSources = set.scriptSources;
  options.scriptGrants = std::move(grants);
  return CampaignSession::Create(content, campaignID, seed, out, std::move(options));
}

std::optional<EventContextInfo> FindContext(const CampaignSession& session, ContextID id)
{
  for (const EventContextInfo& info : session.EventContexts())
    if (info.id == id)
      return info;
  return std::nullopt;
}

bool ReadCounter(const CampaignSession& session, std::string_view idText, std::int64_t& out)
{
  ContentID id;
  if (!ParseID(idText, id))
    return false;
  return session.Counter(id, out).IsOk();
}

bool ReadFlag(const CampaignSession& session, std::string_view idText, bool& out)
{
  ContentID id;
  if (!ParseID(idText, id))
    return false;
  return session.Flag(id, out).IsOk();
}

struct ScenarioResult final
{
  std::uint64_t fingerprint{0};
  std::int64_t supplies{0};
  bool ritualComplete{false};
  bool actorBlessed{false};
  bool echoSeen{false};
  std::uint64_t ritualResumes{0};
  std::string deniedCode{};
  std::string faultCode{};
};

bool RunDemoScenario(const std::filesystem::path& root, ScenarioResult& result)
{
  std::unique_ptr<CampaignSession> session;
  if (!CreateDemoSession(root, 42, session))
    return false;
  CT::Sim::EntityID actor;
  if (!session->CreateActor(7, 5, actor).IsOk())
    return false;
  ContextID ritual = 0;
  ContextID denied = 0;
  ContextID fault = 0;
  ContextID echo = 0;
  if (!session->SubmitEvent("scripted_ritual", actor, &ritual).IsOk() ||
      !session->SubmitEvent("scripted_denied", std::nullopt, &denied).IsOk() ||
      !session->SubmitEvent("scripted_fault", std::nullopt, &fault).IsOk() ||
      !session->SubmitEvent("scripted_echo", std::nullopt, &echo).IsOk())
    return false;
  if (!session->Advance().IsOk() || !session->Advance().IsOk() || !session->Advance().IsOk())
    return false;
  const std::optional<EventContextInfo> ritualInfo = FindContext(*session, ritual);
  const std::optional<EventContextInfo> deniedInfo = FindContext(*session, denied);
  const std::optional<EventContextInfo> faultInfo = FindContext(*session, fault);
  if (!ritualInfo.has_value() || !deniedInfo.has_value() || !faultInfo.has_value())
    return false;
  if (ritualInfo->state != ContextState::Completed || deniedInfo->state != ContextState::Failed ||
      faultInfo->state != ContextState::Failed)
    return false;
  const std::vector<EventContextInfo> contexts = session->EventContexts();
  if (contexts.size() != 5u || contexts[4].state != ContextState::Completed || contexts[4].nestingDepth != 1u)
    return false;
  if (!session->SubmitInput("scout").IsOk() || !session->SubmitInput("pack").IsOk())
    return false;
  result.fingerprint = session->SemanticFingerprint();
  if (!ReadCounter(*session, "scripted.expedition:campaign.counter/supplies", result.supplies) ||
      !ReadFlag(*session, "scripted.expedition:campaign.flag/ritual_complete", result.ritualComplete) ||
      !ReadFlag(*session, "scripted.expedition:campaign.flag/actor_blessed", result.actorBlessed) ||
      !ReadFlag(*session, "scripted.expedition:campaign.flag/echo_seen", result.echoSeen))
    return false;
  result.ritualResumes = ritualInfo->resumes;
  result.deniedCode = deniedInfo->diagnosticCode;
  result.faultCode = faultInfo->diagnosticCode;
  return true;
}

bool TestDemoIntegrationAndDeterminism()
{
  ScenarioResult first;
  ScenarioResult second;
  TEST_CHECK(RunDemoScenario(ScriptedRoot(), first));
  TEST_CHECK(RunDemoScenario(ScriptedRoot(), second));
  TEST_CHECK(first.supplies == 5);
  TEST_CHECK(first.ritualComplete);
  TEST_CHECK(first.actorBlessed);
  TEST_CHECK(first.echoSeen);
  TEST_CHECK(first.ritualResumes == 2u);
  TEST_CHECK(first.deniedCode == "capability.denied");
  TEST_CHECK(first.faultCode == "script.runtime_error");
  TEST_CHECK(first.fingerprint == second.fingerprint);
  TEST_CHECK(first.supplies == second.supplies);

  std::unique_ptr<CampaignSession> independent;
  TEST_OK(CreateDemoSession(ScriptedRoot(), 42, independent));
  TEST_CHECK(independent->EventContexts().empty());
  std::int64_t supplies = 0;
  TEST_CHECK(ReadCounter(*independent, "scripted.expedition:campaign.counter/supplies", supplies));
  TEST_CHECK(supplies == 1);
  TEST_CHECK(independent->EventRuntime() != nullptr);
  return true;
}

bool TestActorInvalidationAndCancel()
{
  std::unique_ptr<CampaignSession> session;
  TEST_OK(CreateDemoSession(ScriptedRoot(), 42, session));
  CT::Sim::EntityID actor;
  TEST_OK(session->CreateActor(1, 1, actor));
  ContextID waiting = 0;
  TEST_OK(session->SubmitEvent("scripted_ritual", actor, &waiting));
  TEST_OK(session->Advance());
  std::optional<EventContextInfo> info = FindContext(*session, waiting);
  TEST_CHECK(info.has_value() && info->state == ContextState::Waiting);
  TEST_OK(session->DestroyActor(actor));
  info = FindContext(*session, waiting);
  TEST_CHECK(info.has_value() && info->state == ContextState::Invalidated);
  TEST_CHECK(info->diagnosticCode == "actor.invalidated");
  TEST_OK(session->Advance());
  TEST_OK(session->Advance());
  info = FindContext(*session, waiting);
  TEST_CHECK(info.has_value() && info->state == ContextState::Invalidated);
  std::int64_t supplies = 0;
  bool ritualComplete = true;
  TEST_CHECK(ReadCounter(*session, "scripted.expedition:campaign.counter/supplies", supplies));
  TEST_CHECK(ReadFlag(*session, "scripted.expedition:campaign.flag/ritual_complete", ritualComplete));
  TEST_CHECK(supplies == 1);
  TEST_CHECK(!ritualComplete);

  std::unique_ptr<CampaignSession> cancelledSession;
  TEST_OK(CreateDemoSession(ScriptedRoot(), 42, cancelledSession));
  CT::Sim::EntityID cancelledActor;
  TEST_OK(cancelledSession->CreateActor(2, 2, cancelledActor));
  ContextID cancelled = 0;
  TEST_OK(cancelledSession->SubmitEvent("scripted_ritual", cancelledActor, &cancelled));
  TEST_OK(cancelledSession->CancelEvent(cancelled));
  TEST_OK(cancelledSession->Advance());
  const std::optional<EventContextInfo> cancelledInfo = FindContext(*cancelledSession, cancelled);
  TEST_CHECK(cancelledInfo.has_value() && cancelledInfo->state == ContextState::Cancelled);
  TEST_CHECK(cancelledInfo->diagnosticCode == "event.cancelled");
  TEST_ERROR(cancelledSession->CancelEvent(cancelled), ErrorCategory::Refused, "event.context_terminal");
  TEST_ERROR(cancelledSession->CancelEvent(9999), ErrorCategory::Validation, "event.invalid_context");
  return true;
}

bool TestLifecycleInvalidationAndSnapshotRefusal()
{
  std::unique_ptr<CampaignSession> session;
  TEST_OK(CreateDemoSession(ScriptedRoot(), 42, session));
  CampaignSessionSnapshot snapshot;
  TEST_ERROR(session->Snapshot(snapshot), ErrorCategory::Refused, "campaign.execution_state_unsupported");
  TEST_ERROR(session->Restore(CampaignSessionSnapshot{}), ErrorCategory::Refused,
             "campaign.execution_state_unsupported");
  TEST_CHECK(snapshot.campaignID.Valid() == false);

  CT::Sim::EntityID actor;
  TEST_OK(session->CreateActor(1, 1, actor));
  TEST_OK(session->Pause());
  TEST_ERROR(session->SubmitEvent("scripted_ritual", actor), ErrorCategory::Refused, "campaign.paused");
  TEST_ERROR(session->Advance(), ErrorCategory::Refused, "campaign.paused");
  TEST_ERROR(session->CreateActor(2, 2, actor), ErrorCategory::Refused, "campaign.paused");
  TEST_OK(session->Resume());
  ContextID waiting = 0;
  TEST_OK(session->SubmitEvent("scripted_ritual", actor, &waiting));
  TEST_OK(session->Advance());
  TEST_OK(session->Terminate());
  std::optional<EventContextInfo> info = FindContext(*session, waiting);
  TEST_CHECK(info.has_value() && info->state == ContextState::Invalidated);
  TEST_CHECK(info->diagnosticCode == "session.terminated");
  TEST_ERROR(session->SubmitEvent("scripted_ritual", actor), ErrorCategory::Refused, "campaign.terminated");
  TEST_ERROR(session->Advance(), ErrorCategory::Refused, "campaign.terminated");
  TEST_ERROR(session->CancelEvent(waiting), ErrorCategory::Refused, "campaign.terminated");
  TEST_ERROR(session->Snapshot(snapshot), ErrorCategory::Refused, "campaign.terminated");
  TEST_CHECK(session->Lifecycle() == CampaignLifecycle::Terminated);
  return true;
}

bool TestGrantIntersectionOnTideProbe()
{
  std::unique_ptr<CampaignSession> session;
  std::vector<CapabilityGrant> grants = {
    MakeGrant("scripted.expedition:script.definition/tide_probe", {"time.read", "state.read"})};
  TEST_OK(CreateDemoSession(ScriptedRoot(), 7, session, std::move(grants)));
  ContextID context = 0;
  TEST_OK(session->SubmitEvent("scripted_denied", std::nullopt, &context));
  TEST_OK(session->Advance());
  std::optional<EventContextInfo> info = FindContext(*session, context);
  TEST_CHECK(info.has_value() && info->state == ContextState::Completed);
  TEST_CHECK(info->capabilities == (CT::Scripting::CapabilityBit(CT::Scripting::Capability::TimeRead) |
                                    CT::Scripting::CapabilityBit(CT::Scripting::Capability::StateRead)));
  return true;
}

bool TestEditableSourceAndUnauthorizedEdit()
{
  TemporaryDirectory copy("ct_m5_campaign", "edit");
  std::error_code ec;
  std::filesystem::copy(ScriptedRoot(), copy.path, std::filesystem::copy_options::recursive, ec);
  TEST_CHECK(!ec);
  ScenarioResult baseline;
  ScenarioResult edited;
  TEST_CHECK(RunDemoScenario(ScriptedRoot(), baseline));
  const std::filesystem::path beacon = copy.path / "scripts" / "beacon_ritual.luau";
  std::string beaconText = ReadText(beacon);
  const std::string increment = "local after = before + 1";
  const std::size_t incrementPosition = beaconText.find(increment);
  TEST_CHECK(incrementPosition != std::string::npos);
  beaconText.replace(incrementPosition, increment.size(), "local after = before + 2");
  WriteText(beacon, beaconText);

  std::unique_ptr<CampaignSession> session;
  TEST_OK(CreateDemoSession(copy.path, 42, session));
  CT::Sim::EntityID actor;
  TEST_OK(session->CreateActor(7, 5, actor));
  ContextID context = 0;
  TEST_OK(session->SubmitEvent("scripted_ritual", actor, &context));
  TEST_OK(session->Advance());
  TEST_OK(session->Advance());
  TEST_OK(session->Advance());
  std::int64_t supplies = 0;
  TEST_CHECK(ReadCounter(*session, "scripted.expedition:campaign.counter/supplies", supplies));
  TEST_CHECK(supplies == 3);
  TEST_CHECK(session->SemanticFingerprint() != baseline.fingerprint);

  const std::filesystem::path denied = copy.path / "scripts" / "tide_probe.luau";
  WriteText(denied,
            "function tide_probe()\n"
            "  host.set_counter(\"scripted.expedition:campaign.counter/supplies\", 9)\n"
            "end\n");
  std::unique_ptr<CampaignSession> deniedSession;
  TEST_OK(CreateDemoSession(copy.path, 42, deniedSession));
  ContextID deniedContext = 0;
  TEST_OK(deniedSession->SubmitEvent("scripted_denied", std::nullopt, &deniedContext));
  TEST_OK(deniedSession->Advance());
  std::optional<EventContextInfo> info = FindContext(*deniedSession, deniedContext);
  TEST_CHECK(info.has_value() && info->state == ContextState::Failed);
  TEST_CHECK(info->diagnosticCode == "capability.denied");
  TEST_CHECK(ReadCounter(*deniedSession, "scripted.expedition:campaign.counter/supplies", supplies));
  TEST_CHECK(supplies == 1);
  return true;
}

bool TestNonScriptedSessionUnchanged()
{
  CT::ContentIO::AuthoredContentSet set;
  TEST_OK(CT::ContentIO::IngestAuthoredContentDirectory(std::filesystem::path(CT_M4_CAMPAIGN_ROOT), set));
  ContentID campaignID;
  const Status parsed = ParseID("aurora.expedition:campaign.definition/aurora_expedition", campaignID);
  TEST_OK(parsed);
  std::shared_ptr<const ResolvedContent> content;
  TEST_OK(CT::ContentIO::ResolveAuthoredCampaign(set.catalog, campaignID, content));
  std::unique_ptr<CampaignSession> session;
  CampaignOptions options;
  TEST_OK(CampaignSession::Create(content, campaignID, 42, session, options));
  TEST_CHECK(session->EventRuntime() == nullptr);
  TEST_CHECK(session->EventContexts().empty());
  TEST_ERROR(session->SubmitEvent("scripted_ritual", std::nullopt), ErrorCategory::Refused,
             "campaign.event_runtime_unavailable");
  CampaignSessionSnapshot start;
  TEST_OK(session->Snapshot(start));
  TEST_OK(session->SubmitInput("scout_tide"));
  CampaignSessionSnapshot later;
  TEST_OK(session->Snapshot(later));
  TEST_CHECK(later.transitionCount == 1u);
  TEST_OK(session->Restore(start));
  TEST_CHECK(session->TransitionCount() == 0u);
  TEST_CHECK(session->CurrentStage() == start.currentStage);
  TEST_OK(session->Restore(later));
  TEST_CHECK(session->TransitionCount() == 1u);
  return true;
}

} // namespace

int main()
{
  if (!TestDemoIntegrationAndDeterminism())
    return 1;
  if (!TestActorInvalidationAndCancel())
    return 1;
  if (!TestLifecycleInvalidationAndSnapshotRefusal())
    return 1;
  if (!TestGrantIntersectionOnTideProbe())
    return 1;
  if (!TestEditableSourceAndUnauthorizedEdit())
    return 1;
  if (!TestNonScriptedSessionUnchanged())
    return 1;
  std::println("m5-campaign: all checks passed");
  return 0;
}
