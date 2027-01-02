#include "test_file_support.hpp"
#include "test_m3_common.hpp"

#include <ct/campaign/campaign_session.hpp>
#include <ct/content/campaign_definition.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/content/script_definition.hpp>
#include <ct/content_io/authored_content.hpp>
#include <ct/field/field_world.hpp>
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

using CT::Campaign::CampaignOptions;
using CT::Campaign::CampaignSession;
using CT::Campaign::CampaignSessionSnapshot;
using CT::Content::ContentID;
using CT::Content::FieldDirection;
using CT::Content::ResolvedContent;
using CT::Core::ErrorCategory;
using CT::Core::Status;
using CT::Field::FieldActorID;
using CT::Field::FieldObjectID;
using CT::Field::FieldPlaceID;
using CT::Field::FieldRuntime;
using CT::Field::FieldSnapshot;
using CT::Scripting::CapabilityGrant;
using CT::Scripting::ContextID;
using CT::Scripting::ContextState;
using CT::Scripting::EventContextInfo;

constexpr std::string_view SliceCampaignID = "field.slice:campaign.definition/expedition";
constexpr std::string_view FixtureCampaignID = "test.field:campaign.definition/fixture";

constexpr std::string_view FixturePackage = R"PKG(# Non-scripted field fixture.
format ct-authored-content-v1
package field_fixture
version 1.0.0
contributor fixture_team
namespace test.field

definition test.field:campaign.definition/fixture
  label "Field fixture"
  description "Non-scripted field session fixture for semantic snapshot verification."
  profile "field_fixture"
  root field_fixture
  bootstrap test.field:campaign.bootstrap/start
end

definition test.field:campaign.bootstrap/start
  label "Fixture start"
  stage test.field:campaign.stage/trail
  field test.field:field.world/two_room
end

definition test.field:campaign.stage/trail
  label "Trail"
  description "Field-driven fixture stage."
end

definition test.field:field.world/two_room
  label "Two room fixture"
  description "Two places with a persistent actor, persistent object and scene-local object."
  start alpha 1 1
  leader hero
  map alpha_map
    label "Alpha map"
    width 7
    height 3
    row "#######"
    row "#.....#"
    row "#######"
  end
  map beta_map
    label "Beta map"
    width 7
    height 3
    row "#######"
    row "#.....#"
    row "#######"
  end
  place alpha
    label "Alpha"
    map alpha_map
    connect 5 1 to beta at 1 1
  end
  place beta
    label "Beta"
    map beta_map
    connect 5 1 to alpha at 1 1
  end
  actor hero
    label "Hero"
    role leader
    persistent true
    place none
    position none
    facing east
    interact none
  end
  actor scout
    label "Scout"
    role npc
    persistent true
    place alpha
    position 3 1
    facing south
    interact none
  end
  object door
    label "Door"
    place alpha
    position 2 1
    blocking true
    persistent true
    interact none
  end
  object stone
    label "Stone"
    place alpha
    position 4 1
    blocking false
    persistent false
    interact none
  end
end
)PKG";

std::filesystem::path SliceRoot()
{
  return std::filesystem::path(CT_M6_CAMPAIGN_ROOT);
}

CapabilityGrant MakeGrant(std::string_view scriptID, std::vector<std::string> capabilities)
{
  CapabilityGrant grant;
  (void)ContentID::Parse(scriptID, grant.script);
  grant.capabilities = std::move(capabilities);
  return grant;
}

std::vector<CapabilityGrant> SliceGrants()
{
  return {
    MakeGrant("field.slice:script.definition/guide_talk",
              {"field.read", "state.read", "state.write", "actor.inspect", "time.read", "wait.request"}),
    MakeGrant("field.slice:script.definition/barrier_toggle",
              {"field.read", "field.write", "state.write", "actor.inspect"}),
    MakeGrant("field.slice:script.definition/crate_toggle", {"field.read", "field.write"}),
    MakeGrant("field.slice:script.definition/keeper_talk", {"field.read", "state.write", "time.read", "wait.request"}),
    MakeGrant("field.slice:script.definition/bell_ring", {"field.read", "state.write", "time.read", "wait.request"}),
  };
}

Status CreateSession(const std::filesystem::path& root, std::string_view campaignText, std::uint64_t seed, bool trace,
                     std::vector<CapabilityGrant> grants, std::unique_ptr<CampaignSession>& out,
                     std::shared_ptr<const ResolvedContent>* contentOut = nullptr)
{
  CT::ContentIO::AuthoredContentSet set;
  if (Status status = CT::ContentIO::IngestAuthoredContentDirectory(root, set); !status)
    return status;
  ContentID campaignID;
  if (Status status = ContentID::Parse(campaignText, campaignID); !status)
    return status;
  std::shared_ptr<const ResolvedContent> content;
  if (Status status = CT::ContentIO::ResolveAuthoredCampaign(set.catalog, campaignID, content); !status)
    return status;
  if (contentOut != nullptr)
    *contentOut = content;
  CampaignOptions options;
  options.enableTrace = trace;
  options.scriptSources = std::move(set.scriptSources);
  options.scriptGrants = std::move(grants);
  return CampaignSession::Create(content, campaignID, seed, out, options);
}

Status ResolvePackageText(const std::filesystem::path& root, std::string_view text,
                          std::shared_ptr<const ResolvedContent>& content)
{
  WriteText(root / "fixture.ctpkg", text);
  CT::ContentIO::AuthoredContentSet set;
  if (Status status = CT::ContentIO::IngestAuthoredContentDirectory(root, set); !status)
    return status;
  ContentID id;
  if (Status status = ContentID::Parse(FixtureCampaignID, id); !status)
    return status;
  return CT::ContentIO::ResolveAuthoredCampaign(set.catalog, id, content);
}

Status IngestPackageText(const std::filesystem::path& root, std::string_view text,
                         CT::ContentIO::AuthoredContentSet& set)
{
  WriteText(root / "fixture.ctpkg", text);
  return CT::ContentIO::IngestAuthoredContentDirectory(root, set);
}

bool MoveAndCheck(CampaignSession& session, FieldDirection direction, std::string_view reason, std::string_view place,
                  std::int32_t x, std::int32_t y)
{
  TEST_OK(session.PrepareFieldMove(direction));
  TEST_OK(session.Advance());
  const CT::Field::FieldMoveOutcome& outcome = session.FieldRuntime()->LastMoveOutcome();
  TEST_CHECK(outcome.reason == reason);
  TEST_CHECK(outcome.place.Value() == place);
  TEST_CHECK(outcome.x == x);
  TEST_CHECK(outcome.y == y);
  return true;
}

bool HandoverAndCheck(CampaignSession& session, std::string_view placeText, std::int32_t x, std::int32_t y,
                      bool transitioned, std::string_view reason)
{
  FieldPlaceID place;
  TEST_OK(FieldPlaceID::Parse(placeText, place));
  TEST_OK(session.PrepareFieldHandover(place, x, y));
  TEST_OK(session.Advance());
  const CT::Field::FieldHandoverOutcome& outcome = session.FieldRuntime()->LastHandoverOutcome();
  TEST_CHECK(outcome.transitioned == transitioned);
  TEST_CHECK(outcome.reason == reason);
  TEST_CHECK(outcome.x == x);
  TEST_CHECK(outcome.y == y);
  return true;
}

bool InteractObject(CampaignSession& session, std::string_view name, ContextID& context)
{
  FieldObjectID object;
  TEST_OK(FieldObjectID::Parse(name, object));
  TEST_OK(session.FieldInteractObject(object));
  context = session.LastFieldInteractionOutcome().context;
  TEST_CHECK(context != 0u);
  return true;
}

bool InteractActor(CampaignSession& session, std::string_view name, ContextID& context)
{
  FieldActorID actor;
  TEST_OK(FieldActorID::Parse(name, actor));
  TEST_OK(session.FieldInteractActor(actor));
  context = session.LastFieldInteractionOutcome().context;
  TEST_CHECK(context != 0u);
  return true;
}

bool ReadFlag(CampaignSession& session, std::string_view text, bool& out)
{
  ContentID id;
  TEST_OK(ContentID::Parse(text, id));
  TEST_OK(session.Flag(id, out));
  return true;
}

bool ReadCounter(CampaignSession& session, std::string_view text, std::int64_t& out)
{
  ContentID id;
  TEST_OK(ContentID::Parse(text, id));
  TEST_OK(session.Counter(id, out));
  return true;
}

bool TestAuthoredTraversalAndInteractions()
{
  std::unique_ptr<CampaignSession> session;
  TEST_OK(CreateSession(SliceRoot(), SliceCampaignID, 42, false, SliceGrants(), session));
  TEST_CHECK(session->FieldRuntime() != nullptr);
  TEST_CHECK(session->FieldRuntime()->Initialized());
  TEST_CHECK(session->FieldRuntime()->ActivePlaceName() == "camp");
  TEST_CHECK(session->Entities().AliveCount() == 4u);
  std::int32_t leaderX = 0;
  std::int32_t leaderY = 0;
  FieldDirection facing = FieldDirection::South;
  std::uint64_t steps = 0;
  TEST_OK(session->FieldRuntime()->LeaderInfo(leaderX, leaderY, facing, steps));
  TEST_CHECK(leaderX == 1 && leaderY == 1 && facing == FieldDirection::East && steps == 0u);
  TEST_CHECK(!session->FieldRuntime()->CommandPending());

  TEST_CHECK(MoveAndCheck(*session, FieldDirection::East, "blocked_object", "camp", 1, 1));
  TEST_CHECK(MoveAndCheck(*session, FieldDirection::North, "blocked_tile", "camp", 1, 1));

  ContextID context = 0;
  TEST_CHECK(InteractObject(*session, "crate", context));
  const auto crateContext = session->EventContext(context);
  TEST_CHECK(crateContext.has_value());
  TEST_CHECK(crateContext->state == ContextState::Completed);
  bool solid = true;
  TEST_OK(session->FieldRuntime()->ObjectSolid("crate", solid));
  TEST_CHECK(!solid);
  TEST_CHECK(MoveAndCheck(*session, FieldDirection::East, "moved", "camp", 2, 1));
  TEST_CHECK(MoveAndCheck(*session, FieldDirection::East, "blocked_actor", "camp", 2, 1));
  TEST_CHECK(MoveAndCheck(*session, FieldDirection::North, "blocked_tile", "camp", 2, 1));
  TEST_CHECK(MoveAndCheck(*session, FieldDirection::West, "moved", "camp", 1, 1));
  TEST_CHECK(MoveAndCheck(*session, FieldDirection::South, "moved", "camp", 1, 2));
  TEST_CHECK(MoveAndCheck(*session, FieldDirection::South, "moved", "camp", 1, 3));
  TEST_CHECK(MoveAndCheck(*session, FieldDirection::East, "moved", "camp", 2, 3));
  TEST_CHECK(MoveAndCheck(*session, FieldDirection::East, "blocked_object", "camp", 2, 3));
  TEST_CHECK(InteractObject(*session, "barrier", context));
  TEST_CHECK(session->EventContext(context)->state == ContextState::Completed);
  bool bridgeOpen = false;
  TEST_CHECK(ReadFlag(*session, "field.slice:campaign.flag/bridge_open", bridgeOpen));
  TEST_CHECK(bridgeOpen);
  TEST_OK(session->FieldRuntime()->ObjectSolid("barrier", solid));
  TEST_CHECK(!solid);
  TEST_CHECK(MoveAndCheck(*session, FieldDirection::East, "moved", "camp", 3, 3));
  TEST_CHECK(MoveAndCheck(*session, FieldDirection::East, "moved", "camp", 4, 3));
  TEST_CHECK(MoveAndCheck(*session, FieldDirection::East, "moved", "camp", 5, 3));
  TEST_CHECK(MoveAndCheck(*session, FieldDirection::North, "moved", "camp", 5, 2));
  TEST_CHECK(MoveAndCheck(*session, FieldDirection::North, "transitioned", "shrine", 1, 1));
  const auto transitionOutcome = session->FieldRuntime()->LastMoveOutcome();
  TEST_CHECK(transitionOutcome.transitioned);
  TEST_CHECK(transitionOutcome.facing == FieldDirection::North);
  TEST_CHECK(transitionOutcome.steps == 10u);
  TEST_CHECK(session->FieldRuntime()->ActivePlaceName() == "shrine");
  TEST_CHECK(session->Entities().AliveCount() == 3u);
  bool present = true;
  TEST_OK(session->FieldRuntime()->ActorPresent("guide", present));
  TEST_CHECK(!present);
  TEST_OK(session->FieldRuntime()->ActorPresent("keeper", present));
  TEST_CHECK(present);
  TEST_OK(session->FieldRuntime()->ObjectPresent("barrier", present));
  TEST_CHECK(!present);
  TEST_OK(session->FieldRuntime()->ObjectPresent("bell", present));
  TEST_CHECK(present);

  FieldActorID guideID;
  TEST_OK(FieldActorID::Parse("guide", guideID));
  TEST_ERROR(session->FieldInteractActor(guideID), ErrorCategory::Validation, "field.actor_not_present");

  FieldSnapshot shrineSnapshot;
  TEST_OK(session->FieldRuntime()->CaptureSnapshot(shrineSnapshot));
  TEST_CHECK(shrineSnapshot.place.Value() == "shrine");
  TEST_CHECK(shrineSnapshot.leader.x == 1 && shrineSnapshot.leader.y == 1);
  TEST_CHECK(shrineSnapshot.leader.facing == FieldDirection::North);
  TEST_CHECK(shrineSnapshot.leader.steps == 10u);
  TEST_CHECK(shrineSnapshot.actors.size() == 1u);
  TEST_CHECK(shrineSnapshot.actors[0].id.Value() == "keeper");
  TEST_CHECK(shrineSnapshot.objects.size() == 1u);
  TEST_CHECK(shrineSnapshot.objects[0].id.Value() == "bell");
  TEST_CHECK(shrineSnapshot.persistentActors.size() == 2u);
  TEST_CHECK(shrineSnapshot.persistentObjects.size() == 2u);
  bool barrierRetained = true;
  bool bellRetained = false;
  bool crateRetained = false;
  for (const auto& record : shrineSnapshot.persistentObjects)
  {
    if (record.id.Value() == "barrier")
      barrierRetained = record.solid;
    if (record.id.Value() == "bell")
      bellRetained = record.solid;
    if (record.id.Value() == "crate")
      crateRetained = true;
  }
  TEST_CHECK(!barrierRetained);
  TEST_CHECK(!bellRetained);
  TEST_CHECK(!crateRetained);
  TEST_OK(session->FieldRuntime()->ValidateSnapshot(shrineSnapshot));

  TEST_CHECK(HandoverAndCheck(*session, "camp", 1, 1, true, "handover"));
  TEST_CHECK(session->FieldRuntime()->ActivePlaceName() == "camp");
  TEST_CHECK(session->Entities().AliveCount() == 4u);
  TEST_OK(session->FieldRuntime()->ObjectSolid("crate", solid));
  TEST_CHECK(solid);
  TEST_OK(session->FieldRuntime()->ObjectSolid("barrier", solid));
  TEST_CHECK(!solid);
  TEST_OK(session->FieldRuntime()->ActorPresent("guide", present));
  TEST_CHECK(present);

  TEST_CHECK(HandoverAndCheck(*session, "shrine", 3, 1, false, "blocked_actor"));
  TEST_CHECK(session->FieldRuntime()->ActivePlaceName() == "camp");
  FieldPlaceID same;
  TEST_OK(FieldPlaceID::Parse("camp", same));
  TEST_ERROR(session->PrepareFieldHandover(same, 1, 1), ErrorCategory::Refused, "field.handover_same_place");
  FieldPlaceID unknown;
  TEST_OK(FieldPlaceID::Parse("gamma", unknown));
  TEST_ERROR(session->PrepareFieldHandover(unknown, 1, 1), ErrorCategory::Validation, "field.unknown_place");
  TEST_ERROR(session->PrepareFieldHandover(FieldPlaceID{}, 1, 1), ErrorCategory::Validation, "field.unknown_place");
  TEST_CHECK(!session->FieldRuntime()->CommandPending());
  return true;
}

bool TestFieldWaitsPendingAndCapabilities()
{
  {
    std::unique_ptr<CampaignSession> session;
    TEST_OK(CreateSession(SliceRoot(), SliceCampaignID, 42, false, SliceGrants(), session));
    TEST_OK(session->PrepareFieldMove(FieldDirection::East));
    TEST_CHECK(session->FieldRuntime()->CommandPending());
    TEST_ERROR(session->PrepareFieldMove(FieldDirection::North), ErrorCategory::Refused, "field.command_pending");
    FieldPlaceID shrine;
    TEST_OK(FieldPlaceID::Parse("shrine", shrine));
    TEST_ERROR(session->PrepareFieldHandover(shrine, 1, 1), ErrorCategory::Refused, "field.command_pending");
    TEST_OK(session->Advance());
    TEST_CHECK(!session->FieldRuntime()->CommandPending());
    TEST_CHECK(session->FieldRuntime()->LastMoveOutcome().reason == "blocked_object");

    ContextID crateContext = 0;
    TEST_CHECK(InteractObject(*session, "crate", crateContext));
    TEST_CHECK(MoveAndCheck(*session, FieldDirection::East, "moved", "camp", 2, 1));
    TEST_CHECK(MoveAndCheck(*session, FieldDirection::West, "moved", "camp", 1, 1));
    TEST_CHECK(MoveAndCheck(*session, FieldDirection::South, "moved", "camp", 1, 2));
    TEST_CHECK(MoveAndCheck(*session, FieldDirection::South, "moved", "camp", 1, 3));
    TEST_CHECK(MoveAndCheck(*session, FieldDirection::East, "moved", "camp", 2, 3));
    TEST_CHECK(MoveAndCheck(*session, FieldDirection::East, "blocked_object", "camp", 2, 3));
    ContextID barrierContext = 0;
    TEST_CHECK(InteractObject(*session, "barrier", barrierContext));
    TEST_CHECK(barrierContext > crateContext);
    ContextID guideContext = 0;
    TEST_CHECK(InteractActor(*session, "guide", guideContext));
    const auto waiting = session->EventContext(guideContext);
    TEST_CHECK(waiting.has_value());
    TEST_CHECK(waiting->state == ContextState::Waiting);
    TEST_CHECK(waiting->waitDeadline > session->Simulation().CurrentTick());
    TEST_OK(session->Advance());
    TEST_CHECK(session->EventContext(guideContext)->state == ContextState::Waiting);
    TEST_OK(session->Advance());
    const auto completed = session->EventContext(guideContext);
    TEST_CHECK(completed.has_value());
    TEST_CHECK(completed->state == ContextState::Completed);
    TEST_CHECK(completed->resumes == 2u);
    bool guideSpoke = false;
    TEST_CHECK(ReadFlag(*session, "field.slice:campaign.flag/guide_spoke", guideSpoke));
    TEST_CHECK(guideSpoke);
    std::int64_t keys = 0;
    TEST_CHECK(ReadCounter(*session, "field.slice:campaign.counter/keys", keys));
    TEST_CHECK(keys == 1);

    TEST_OK(session->Pause());
    TEST_ERROR(session->PrepareFieldMove(FieldDirection::East), ErrorCategory::Refused, "campaign.paused");
    TEST_OK(session->Resume());
    TEST_OK(session->Terminate());
    TEST_ERROR(session->PrepareFieldMove(FieldDirection::East), ErrorCategory::Refused, "campaign.terminated");
    FieldObjectID crateID;
    TEST_OK(FieldObjectID::Parse("crate", crateID));
    TEST_ERROR(session->FieldInteractObject(crateID), ErrorCategory::Refused, "campaign.terminated");
  }

  {
    std::vector<CapabilityGrant> grants = SliceGrants();
    for (CapabilityGrant& grant : grants)
      if (grant.script.Canonical() == "field.slice:script.definition/barrier_toggle")
        grant.capabilities = {"field.read", "state.write", "actor.inspect"};
    std::unique_ptr<CampaignSession> session;
    TEST_OK(CreateSession(SliceRoot(), SliceCampaignID, 42, false, grants, session));
    ContextID context = 0;
    TEST_CHECK(InteractObject(*session, "barrier", context));
    const auto info = session->EventContext(context);
    TEST_CHECK(info.has_value());
    TEST_CHECK(info->state == ContextState::Failed);
    TEST_CHECK(info->diagnosticCode == "capability.denied");
    bool solid = false;
    TEST_OK(session->FieldRuntime()->ObjectSolid("barrier", solid));
    TEST_CHECK(solid);
    bool bridgeOpen = true;
    TEST_CHECK(ReadFlag(*session, "field.slice:campaign.flag/bridge_open", bridgeOpen));
    TEST_CHECK(!bridgeOpen);
  }
  return true;
}

bool TestLeavePlayAndInvalidation()
{
  {
    std::unique_ptr<CampaignSession> session;
    TEST_OK(CreateSession(SliceRoot(), SliceCampaignID, 42, true, SliceGrants(), session));
    ContextID context = 0;
    TEST_CHECK(InteractActor(*session, "guide", context));
    TEST_CHECK(session->EventContext(context)->state == ContextState::Waiting);
    FieldActorID guideID;
    TEST_OK(FieldActorID::Parse("guide", guideID));
    CT::Sim::EntityID guideEntity;
    TEST_OK(session->FieldRuntime()->ActorEntity(guideID, guideEntity));
    TEST_CHECK(session->Entities().IsAlive(guideEntity));
    TEST_OK(session->PrepareFieldLeaveActor(guideID));
    TEST_OK(session->Advance());
    TEST_CHECK(!session->Entities().IsAlive(guideEntity));
    const auto invalidated = session->EventContext(context);
    TEST_CHECK(invalidated.has_value());
    TEST_CHECK(invalidated->state == ContextState::Invalidated);
    TEST_CHECK(invalidated->diagnosticCode == "actor.invalidated");
    TEST_CHECK(session->FieldRuntime()->LastRemovalOutcome().removed);
    TEST_CHECK(session->FieldRuntime()->LastRemovalOutcome().reason == "removed");
    TEST_OK(session->Advance());
    TEST_CHECK(session->EventContext(context)->state == ContextState::Invalidated);
    TEST_ERROR(session->PrepareFieldLeaveActor(guideID), ErrorCategory::Validation, "field.actor_not_present");
    FieldActorID heroID;
    TEST_OK(FieldActorID::Parse("hero", heroID));
    TEST_ERROR(session->PrepareFieldLeaveActor(heroID), ErrorCategory::Refused, "field.leader_cannot_leave");
    FieldActorID missingID;
    TEST_OK(FieldActorID::Parse("missing", missingID));
    TEST_ERROR(session->PrepareFieldLeaveActor(missingID), ErrorCategory::Validation, "field.unknown_actor");

    FieldSnapshot snapshot;
    TEST_OK(session->FieldRuntime()->CaptureSnapshot(snapshot));
    for (const auto& record : snapshot.persistentActors)
      if (record.id.Value() == "guide")
        TEST_CHECK(record.leftPlay);
    TEST_CHECK(HandoverAndCheck(*session, "shrine", 1, 1, true, "handover"));
    TEST_CHECK(HandoverAndCheck(*session, "camp", 1, 1, true, "handover"));
    bool present = true;
    TEST_OK(session->FieldRuntime()->ActorPresent("guide", present));
    TEST_CHECK(!present);
    TEST_CHECK(session->Entities().AliveCount() == 3u);
  }

  {
    std::unique_ptr<CampaignSession> session;
    TEST_OK(CreateSession(SliceRoot(), SliceCampaignID, 42, false, SliceGrants(), session));
    TEST_CHECK(HandoverAndCheck(*session, "shrine", 1, 1, true, "handover"));
    ContextID context = 0;
    TEST_CHECK(InteractObject(*session, "bell", context));
    TEST_CHECK(session->EventContext(context)->state == ContextState::Waiting);
    FieldObjectID bellID;
    TEST_OK(FieldObjectID::Parse("bell", bellID));
    CT::Sim::EntityID bellEntity;
    TEST_OK(session->FieldRuntime()->ObjectEntity(bellID, bellEntity));
    TEST_OK(session->PrepareFieldLeaveObject(bellID));
    TEST_OK(session->Advance());
    TEST_CHECK(!session->Entities().IsAlive(bellEntity));
    TEST_CHECK(session->EventContext(context)->state == ContextState::Invalidated);
    TEST_OK(session->Advance());
    TEST_CHECK(session->EventContext(context)->state == ContextState::Invalidated);
    TEST_ERROR(session->PrepareFieldLeaveObject(bellID), ErrorCategory::Validation, "field.object_not_present");
    TEST_CHECK(HandoverAndCheck(*session, "camp", 1, 1, true, "handover"));
    TEST_CHECK(HandoverAndCheck(*session, "shrine", 1, 1, true, "handover"));
    bool present = true;
    TEST_OK(session->FieldRuntime()->ObjectPresent("bell", present));
    TEST_CHECK(!present);
    FieldSnapshot snapshot;
    TEST_OK(session->FieldRuntime()->CaptureSnapshot(snapshot));
    bool found = false;
    for (const auto& record : snapshot.persistentObjects)
      if (record.id.Value() == "bell")
      {
        found = true;
        TEST_CHECK(record.leftPlay);
      }
    TEST_CHECK(found);
  }

  {
    std::unique_ptr<CampaignSession> session;
    TEST_OK(CreateSession(SliceRoot(), SliceCampaignID, 42, false, SliceGrants(), session));
    ContextID context = 0;
    TEST_CHECK(InteractObject(*session, "crate", context));
    FieldObjectID crateID;
    TEST_OK(FieldObjectID::Parse("crate", crateID));
    TEST_OK(session->PrepareFieldLeaveObject(crateID));
    TEST_OK(session->Advance());
    bool present = true;
    TEST_OK(session->FieldRuntime()->ObjectPresent("crate", present));
    TEST_CHECK(!present);
    TEST_CHECK(HandoverAndCheck(*session, "shrine", 1, 1, true, "handover"));
    TEST_CHECK(HandoverAndCheck(*session, "camp", 1, 1, true, "handover"));
    TEST_OK(session->FieldRuntime()->ObjectPresent("crate", present));
    TEST_CHECK(present);
    bool solid = false;
    TEST_OK(session->FieldRuntime()->ObjectSolid("crate", solid));
    TEST_CHECK(solid);
  }
  return true;
}

bool TestSnapshotRestoreAndTraceEquivalence()
{
  TemporaryDirectory dir("ct_m6_field", "fixture");
  std::shared_ptr<const ResolvedContent> content;
  TEST_OK(ResolvePackageText(dir.path, FixturePackage, content));
  ContentID campaignID;
  TEST_OK(ContentID::Parse(FixtureCampaignID, campaignID));
  std::unique_ptr<CampaignSession> session;
  TEST_OK(CampaignSession::Create(content, campaignID, 42, session));
  TEST_CHECK(session->FieldRuntime() != nullptr);
  TEST_CHECK(session->EventRuntime() == nullptr);

  const std::uint64_t initialFingerprint = session->SemanticFingerprint();
  CampaignSessionSnapshot initial;
  TEST_OK(session->Snapshot(initial));
  TEST_CHECK(initial.field.has_value());
  TEST_CHECK(initial.field->place.Value() == "alpha");
  TEST_CHECK(initial.field->actors.size() == 1u);
  TEST_CHECK(initial.field->objects.size() == 2u);
  TEST_CHECK(initial.field->persistentActors.size() == 1u);
  TEST_CHECK(initial.field->persistentObjects.size() == 1u);
  TEST_OK(session->FieldRuntime()->ValidateSnapshot(*initial.field));

  TEST_CHECK(MoveAndCheck(*session, FieldDirection::East, "blocked_object", "alpha", 1, 1));
  TEST_CHECK(HandoverAndCheck(*session, "beta", 1, 1, true, "handover"));
  CampaignSessionSnapshot beta;
  TEST_OK(session->Snapshot(beta));
  TEST_CHECK(beta.field.has_value());
  TEST_CHECK(beta.field->place.Value() == "beta");
  TEST_CHECK(beta.field->actors.empty());
  TEST_CHECK(beta.field->objects.empty());
  const std::uint64_t betaFingerprint = session->SemanticFingerprint();
  TEST_CHECK(HandoverAndCheck(*session, "alpha", 1, 1, true, "handover"));
  TEST_CHECK(MoveAndCheck(*session, FieldDirection::East, "blocked_object", "alpha", 1, 1));
  const std::vector<CT::Sim::EntityID> oldHandles(session->Entities().AliveEntities().begin(),
                                                  session->Entities().AliveEntities().end());

  TEST_OK(session->Restore(initial));
  TEST_CHECK(session->SemanticFingerprint() == initialFingerprint);
  CampaignSessionSnapshot restoredInitial;
  TEST_OK(session->Snapshot(restoredInitial));
  TEST_CHECK(restoredInitial.field == initial.field);
  TEST_CHECK(session->Entities().AliveCount() == 4u);
  for (const CT::Sim::EntityID old : oldHandles)
    TEST_CHECK(!session->Entities().IsAlive(old));
  FieldSnapshot restoredField;
  TEST_OK(session->FieldRuntime()->CaptureSnapshot(restoredField));
  TEST_CHECK(restoredField == *initial.field);
  std::int32_t leaderX = 0;
  std::int32_t leaderY = 0;
  FieldDirection facing = FieldDirection::South;
  std::uint64_t steps = 0;
  TEST_OK(session->FieldRuntime()->LeaderInfo(leaderX, leaderY, facing, steps));
  TEST_CHECK(leaderX == 1 && leaderY == 1 && facing == FieldDirection::East && steps == 0u);

  TEST_OK(session->Restore(beta));
  TEST_CHECK(session->FieldRuntime()->ActivePlaceName() == "beta");
  TEST_CHECK(session->SemanticFingerprint() == betaFingerprint);

  const std::uint64_t betaBeforeFailures = session->SemanticFingerprint();
  CampaignSessionSnapshot missingField = beta;
  missingField.field.reset();
  TEST_ERROR(session->Restore(missingField), ErrorCategory::Validation, "campaign.invalid_snapshot");
  TEST_CHECK(session->SemanticFingerprint() == betaBeforeFailures);
  CampaignSessionSnapshot unknownPlace = initial;
  TEST_OK(FieldPlaceID::Parse("gamma", unknownPlace.field->place));
  TEST_ERROR(session->Restore(unknownPlace), ErrorCategory::Validation, "field.invalid_snapshot");
  TEST_CHECK(session->SemanticFingerprint() == betaBeforeFailures);
  CampaignSessionSnapshot missingActor = initial;
  missingActor.field->persistentActors[0].leftPlay = true;
  TEST_ERROR(session->Restore(missingActor), ErrorCategory::Validation, "field.invalid_snapshot");
  TEST_CHECK(session->SemanticFingerprint() == betaBeforeFailures);
  CampaignSessionSnapshot wallPlacement = initial;
  wallPlacement.field->leader.y = 2;
  TEST_ERROR(session->Restore(wallPlacement), ErrorCategory::Validation, "field.invalid_snapshot");
  CampaignSessionSnapshot missingStore = initial;
  TEST_CHECK(!missingStore.simulation.entities.records.empty());
  missingStore.simulation.entities.records.pop_back();
  TEST_ERROR(session->Restore(missingStore), ErrorCategory::Validation, "field.invalid_snapshot");
  TEST_CHECK(session->SemanticFingerprint() == betaBeforeFailures);
  TEST_CHECK(session->Entities().AliveCount() == 1u);

  std::unique_ptr<CampaignSession> traced;
  TEST_OK(CampaignSession::Create(content, campaignID, 42, traced, CampaignOptions{true, 1024, {}, {}, {}}));
  TEST_CHECK(session->SemanticFingerprint() == betaBeforeFailures);
  TEST_OK(traced->Restore(initial));
  TEST_CHECK(MoveAndCheck(*traced, FieldDirection::East, "blocked_object", "alpha", 1, 1));
  TEST_CHECK(HandoverAndCheck(*traced, "beta", 1, 1, true, "handover"));
  TEST_CHECK(HandoverAndCheck(*traced, "alpha", 1, 1, true, "handover"));
  TEST_CHECK(MoveAndCheck(*traced, FieldDirection::East, "blocked_object", "alpha", 1, 1));
  TEST_CHECK(session->Restore(initial));
  TEST_OK(session->Restore(initial));
  TEST_CHECK(MoveAndCheck(*session, FieldDirection::East, "blocked_object", "alpha", 1, 1));
  TEST_CHECK(HandoverAndCheck(*session, "beta", 1, 1, true, "handover"));
  TEST_CHECK(HandoverAndCheck(*session, "alpha", 1, 1, true, "handover"));
  TEST_CHECK(MoveAndCheck(*session, FieldDirection::East, "blocked_object", "alpha", 1, 1));
  TEST_CHECK(session->SemanticFingerprint() == traced->SemanticFingerprint());
  TEST_CHECK(session->Simulation().StateFingerprint() == traced->Simulation().StateFingerprint());
  CampaignSessionSnapshot plainSnapshot;
  CampaignSessionSnapshot tracedSnapshot;
  TEST_OK(session->Snapshot(plainSnapshot));
  TEST_OK(traced->Snapshot(tracedSnapshot));
  TEST_CHECK(plainSnapshot.field == tracedSnapshot.field);
  TEST_CHECK(session->Trace().empty());
  TEST_CHECK(!traced->Trace().empty());
  const std::string tracedText = traced->TraceText();
  TEST_CHECK(tracedText.find("field_handover:alpha->beta") != std::string::npos);
  TEST_CHECK(tracedText.find("field_move_result:east:blocked_object:2,1") != std::string::npos);
  TEST_CHECK(tracedText.find("field_passability:blocked_object") != std::string::npos);
  return true;
}

bool RunScriptedSequence(CampaignSession& session)
{
  ContextID context = 0;
  TEST_CHECK(InteractObject(session, "crate", context));
  TEST_CHECK(MoveAndCheck(session, FieldDirection::East, "moved", "camp", 2, 1));
  TEST_CHECK(MoveAndCheck(session, FieldDirection::West, "moved", "camp", 1, 1));
  TEST_CHECK(MoveAndCheck(session, FieldDirection::South, "moved", "camp", 1, 2));
  TEST_CHECK(MoveAndCheck(session, FieldDirection::South, "moved", "camp", 1, 3));
  TEST_CHECK(MoveAndCheck(session, FieldDirection::East, "moved", "camp", 2, 3));
  TEST_CHECK(MoveAndCheck(session, FieldDirection::East, "blocked_object", "camp", 2, 3));
  TEST_CHECK(InteractObject(session, "barrier", context));
  TEST_CHECK(InteractActor(session, "guide", context));
  TEST_OK(session.Advance());
  TEST_OK(session.Advance());
  TEST_CHECK(HandoverAndCheck(session, "shrine", 1, 1, true, "handover"));
  TEST_CHECK(InteractActor(session, "keeper", context));
  TEST_OK(session.Advance());
  return true;
}

bool TestDeterministicExecutionIsolationAndTraceOrder()
{
  std::unique_ptr<CampaignSession> first;
  std::unique_ptr<CampaignSession> second;
  TEST_OK(CreateSession(SliceRoot(), SliceCampaignID, 42, true, SliceGrants(), first));
  TEST_OK(CreateSession(SliceRoot(), SliceCampaignID, 42, true, SliceGrants(), second));
  TEST_CHECK(RunScriptedSequence(*first));
  TEST_CHECK(RunScriptedSequence(*second));
  TEST_CHECK(first->SemanticFingerprint() == second->SemanticFingerprint());
  TEST_CHECK(first->TraceText() == second->TraceText());
  TEST_CHECK(first->EventContexts().size() == second->EventContexts().size());
  for (std::size_t index = 0; index < first->EventContexts().size(); ++index)
  {
    const std::vector<EventContextInfo> firstContexts = first->EventContexts();
    const std::vector<EventContextInfo> secondContexts = second->EventContexts();
    const EventContextInfo& left = firstContexts[index];
    const EventContextInfo& right = secondContexts[index];
    TEST_CHECK(left.id == right.id);
    TEST_CHECK(left.state == right.state);
    TEST_CHECK(left.capabilities == right.capabilities);
    TEST_CHECK(left.resumes == right.resumes);
    TEST_CHECK(left.diagnosticCode == right.diagnosticCode);
  }
  FieldSnapshot leftSnapshot;
  FieldSnapshot rightSnapshot;
  TEST_OK(first->FieldRuntime()->CaptureSnapshot(leftSnapshot));
  TEST_OK(second->FieldRuntime()->CaptureSnapshot(rightSnapshot));
  TEST_CHECK(leftSnapshot == rightSnapshot);

  const std::string traceText = first->TraceText();
  const std::size_t progression = traceText.find("label=campaign-progression");
  const std::size_t fieldSystem = traceText.find("label=field-runtime");
  const std::size_t eventSystem = traceText.find("label=campaign-event-execution");
  TEST_CHECK(progression != std::string::npos);
  TEST_CHECK(fieldSystem != std::string::npos);
  TEST_CHECK(eventSystem != std::string::npos);
  TEST_CHECK(progression < fieldSystem && fieldSystem < eventSystem);
  TEST_CHECK(traceText.find("field_interaction:actor:guide") != std::string::npos);
  TEST_CHECK(traceText.find("field_interaction:object:barrier") != std::string::npos);
  TEST_CHECK(traceText.find("field_handover:camp->shrine") != std::string::npos);
  TEST_CHECK(traceText.find("wait:2") != std::string::npos);

  std::unique_ptr<CampaignSession> untraced;
  TEST_OK(CreateSession(SliceRoot(), SliceCampaignID, 42, false, SliceGrants(), untraced));
  TEST_CHECK(RunScriptedSequence(*untraced));
  TEST_CHECK(untraced->SemanticFingerprint() == first->SemanticFingerprint());
  TEST_CHECK(untraced->Simulation().StateFingerprint() == first->Simulation().StateFingerprint());
  TEST_CHECK(untraced->Trace().empty());
  FieldSnapshot untracedSnapshot;
  TEST_OK(untraced->FieldRuntime()->CaptureSnapshot(untracedSnapshot));
  TEST_CHECK(untracedSnapshot == leftSnapshot);
  TEST_CHECK(untraced->EventContexts().size() == first->EventContexts().size());
  for (std::size_t index = 0; index < untraced->EventContexts().size(); ++index)
  {
    TEST_CHECK(untraced->EventContexts()[index].state == first->EventContexts()[index].state);
    TEST_CHECK(untraced->EventContexts()[index].resumes == first->EventContexts()[index].resumes);
    TEST_CHECK(untraced->EventContexts()[index].capabilities == first->EventContexts()[index].capabilities);
  }

  std::unique_ptr<CampaignSession> isolated;
  TEST_OK(CreateSession(SliceRoot(), SliceCampaignID, 99, false, SliceGrants(), isolated));
  const std::uint64_t isolatedBefore = isolated->SemanticFingerprint();
  const CT::Sim::EntityID foreignHandle = first->Entities().AliveEntities().front();
  TEST_CHECK(!isolated->Entities().IsAlive(foreignHandle));
  TEST_CHECK(first->SemanticFingerprint() != isolatedBefore);
  TEST_CHECK(isolated->FieldRuntime()->ActivePlaceName() == "camp");
  TEST_CHECK(isolated->Entities().AliveCount() == 4u);
  bool bridgeOpen = true;
  TEST_CHECK(ReadFlag(*isolated, "field.slice:campaign.flag/bridge_open", bridgeOpen));
  TEST_CHECK(!bridgeOpen);
  std::int32_t x = 0;
  std::int32_t y = 0;
  FieldDirection facing = FieldDirection::South;
  std::uint64_t steps = 0;
  TEST_OK(isolated->FieldRuntime()->LeaderInfo(x, y, facing, steps));
  TEST_CHECK(x == 1 && y == 1 && facing == FieldDirection::East && steps == 0u);
  TEST_CHECK(isolated->SemanticFingerprint() == isolatedBefore);
  return true;
}

bool ExpectInvalidPackage(std::string_view name, std::string_view text)
{
  TemporaryDirectory dir("ct_m6_field", name);
  CT::ContentIO::AuthoredContentSet set;
  const Status status = IngestPackageText(dir.path, text, set);
  TEST_CHECK(!status.IsOk());
  TEST_CHECK(!status.Diagnostics().empty());
  TEST_CHECK(status.Diagnostics().front().category == ErrorCategory::Validation);
  return true;
}

bool TestInvalidContentReferencesAndHostAPI()
{
  const std::string base(FixturePackage);
  TEST_CHECK(ExpectInvalidPackage("row_width", ReplaceOnce(base, R"(row "#.....#")", R"(row "#....#")")));
  TEST_CHECK(ExpectInvalidPackage("tile", ReplaceOnce(base, R"(row "#.....#")", R"(row "#..x..#")")));
  TEST_CHECK(ExpectInvalidPackage("wall_actor", ReplaceOnce(base, "position 3 1", "position 3 2")));
  TEST_CHECK(ExpectInvalidPackage("overlap", ReplaceOnce(base, "position 2 1", "position 1 1")));
  TEST_CHECK(ExpectInvalidPackage("unknown_connection", ReplaceOnce(base, "to beta at 1 1", "to gamma at 1 1")));
  TEST_CHECK(ExpectInvalidPackage("unknown_start", ReplaceOnce(base, "start alpha 1 1", "start gamma 1 1")));
  TEST_CHECK(ExpectInvalidPackage("missing_leader", ReplaceOnce(base, "leader hero", "leader nobody")));

  {
    TemporaryDirectory dir("ct_m6_field", "bad_bootstrap");
    std::shared_ptr<const ResolvedContent> content;
    const std::string text =
      ReplaceOnce(base, "field test.field:field.world/two_room", "field test.field:field.world/missing");
    TEST_ERROR(ResolvePackageText(dir.path, text, content), ErrorCategory::Validation, "content.reference_unresolved");
  }
  {
    TemporaryDirectory dir("ct_m6_field", "bad_interaction_ref");
    const std::string original = ReadText(SliceRoot() / "field_slice.ctpkg");
    const std::string text = ReplaceOnce(original, "interact field.slice:event.definition/barrier_toggle",
                                         "interact field.slice:event.definition/missing");
    CopyTree(SliceRoot(), dir.path);
    WriteText(dir.path / "field_slice.ctpkg", text);
    CT::ContentIO::AuthoredContentSet set;
    const Status ingest = CT::ContentIO::IngestAuthoredContentDirectory(dir.path, set);
    if (ingest.IsOk())
    {
      ContentID campaignID;
      TEST_OK(ContentID::Parse(SliceCampaignID, campaignID));
      std::shared_ptr<const ResolvedContent> content;
      TEST_ERROR(CT::ContentIO::ResolveAuthoredCampaign(set.catalog, campaignID, content), ErrorCategory::Validation,
                 "content.reference_unresolved");
    }
    else
    {
      TEST_CHECK(ingest.Diagnostics().front().category == ErrorCategory::Validation);
    }
  }
  {
    TemporaryDirectory dir("ct_m6_field", "campaign_scoped_interaction");
    const std::string original = ReadText(SliceRoot() / "field_slice.ctpkg");
    const std::string text = ReplaceOnce(original, "trigger field_barrier_toggle\n  context actor",
                                         "trigger field_barrier_toggle\n  context campaign");
    CopyTree(SliceRoot(), dir.path);
    WriteText(dir.path / "field_slice.ctpkg", text);
    std::unique_ptr<CampaignSession> session;
    TEST_ERROR(CreateSession(dir.path, SliceCampaignID, 42, false, SliceGrants(), session), ErrorCategory::Validation,
               "field.invalid_interaction");
  }
  {
    TemporaryDirectory dir("ct_m6_field", "host_api_one_field");
    const std::string original = ReadText(SliceRoot() / "field_slice.ctpkg");
    const std::string text = ReplaceOnce(original, "host_api 2", "host_api 1");
    CopyTree(SliceRoot(), dir.path);
    WriteText(dir.path / "field_slice.ctpkg", text);
    std::unique_ptr<CampaignSession> session;
    const Status status = CreateSession(dir.path, SliceCampaignID, 42, false, SliceGrants(), session);
    TEST_CHECK(!status.IsOk());
    TEST_CHECK(status.Diagnostics().front().category == ErrorCategory::Validation);
    TEST_CHECK(status.Diagnostics().front().code == "script.invalid_content");
  }
  {
    TEST_CHECK(CT::Scripting::CapabilityFromToken("field.read") == CT::Scripting::Capability::FieldRead);
    TEST_CHECK(CT::Scripting::CapabilityFromToken("field.write") == CT::Scripting::Capability::FieldWrite);
    TEST_CHECK(std::string_view(CT::Scripting::ToString(CT::Scripting::Capability::FieldRead)) == "field.read");
    TEST_CHECK(std::string_view(CT::Scripting::ToString(CT::Scripting::Capability::FieldWrite)) == "field.write");
    TEST_CHECK(CT::Scripting::AllCapabilityBits() == 2047u);
    TEST_CHECK(CT::Content::MinScriptHostAPIVersion == 1u);
    TEST_CHECK(CT::Content::ScriptHostAPIVersion == 4u);
  }
  return true;
}

bool TestAuthoredEditsWithoutRecompilation()
{
  std::unique_ptr<CampaignSession> original;
  TEST_OK(CreateSession(SliceRoot(), SliceCampaignID, 42, false, SliceGrants(), original));
  TemporaryDirectory dir("ct_m6_field", "edited_slice");
  CopyTree(SliceRoot(), dir.path);
  const std::filesystem::path packagePath = dir.path / "field_slice.ctpkg";
  std::string packageText = ReadText(packagePath);
  packageText = ReplaceOnce(packageText, "position 2 1", "position 4 1");
  TEST_CHECK(!packageText.empty());
  WriteText(packagePath, packageText);
  const std::filesystem::path scriptPath = dir.path / "scripts" / "guide_talk.luau";
  std::string scriptText = ReadText(scriptPath);
  scriptText = ReplaceOnce(scriptText, "host.wait(2)", "host.wait(1)");
  TEST_CHECK(!scriptText.empty());
  WriteText(scriptPath, scriptText);

  std::unique_ptr<CampaignSession> edited;
  TEST_OK(CreateSession(dir.path, SliceCampaignID, 42, false, SliceGrants(), edited));
  TEST_CHECK(MoveAndCheck(*edited, FieldDirection::East, "moved", "camp", 2, 1));
  TEST_CHECK(MoveAndCheck(*original, FieldDirection::East, "blocked_object", "camp", 1, 1));

  ContextID editedContext = 0;
  ContextID originalContext = 0;
  TEST_CHECK(InteractActor(*edited, "guide", editedContext));
  TEST_CHECK(InteractActor(*original, "guide", originalContext));
  TEST_OK(edited->Advance());
  TEST_OK(original->Advance());
  TEST_CHECK(edited->EventContext(editedContext)->state == ContextState::Completed);
  TEST_CHECK(original->EventContext(originalContext)->state == ContextState::Waiting);
  TEST_OK(original->Advance());
  TEST_CHECK(original->EventContext(originalContext)->state == ContextState::Completed);
  return true;
}

} // namespace

int main()
{
  if (!TestAuthoredTraversalAndInteractions())
    return 1;
  if (!TestFieldWaitsPendingAndCapabilities())
    return 1;
  if (!TestLeavePlayAndInvalidation())
    return 1;
  if (!TestSnapshotRestoreAndTraceEquivalence())
    return 1;
  if (!TestDeterministicExecutionIsolationAndTraceOrder())
    return 1;
  if (!TestInvalidContentReferencesAndHostAPI())
    return 1;
  if (!TestAuthoredEditsWithoutRecompilation())
    return 1;
  std::println("m6-field: all checks passed");
  return 0;
}
