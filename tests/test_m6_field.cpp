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
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{

using ct::campaign::CampaignOptions;
using ct::campaign::CampaignSession;
using ct::campaign::CampaignSessionSnapshot;
using ct::content::ContentId;
using ct::content::FieldDirection;
using ct::content::ResolvedContent;
using ct::core::ErrorCategory;
using ct::core::Status;
using ct::field::FieldActorId;
using ct::field::FieldObjectId;
using ct::field::FieldPlaceId;
using ct::field::FieldRuntime;
using ct::field::FieldSnapshot;
using ct::scripting::CapabilityGrant;
using ct::scripting::ContextId;
using ct::scripting::ContextState;
using ct::scripting::EventContextInfo;

constexpr std::string_view kSliceCampaignId = "field.slice:campaign.definition/expedition";
constexpr std::string_view kFixtureCampaignId = "test.field:campaign.definition/fixture";

constexpr std::string_view kFixturePackage = R"PKG(# Non-scripted field fixture.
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

struct TemporaryDirectory final
{
  std::filesystem::path path{};

  explicit TemporaryDirectory(std::string_view name)
  {
    path = std::filesystem::temp_directory_path() / ("ct_m6_field_" + std::string(name));
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
    std::filesystem::create_directories(path, ec);
  }

  ~TemporaryDirectory()
  {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }

  TemporaryDirectory(const TemporaryDirectory&) = delete;
  TemporaryDirectory& operator=(const TemporaryDirectory&) = delete;
};

std::filesystem::path slice_root()
{
  return std::filesystem::path(CT_M6_CAMPAIGN_ROOT);
}

void write_text(const std::filesystem::path& path, std::string_view text)
{
  std::error_code ec;
  std::filesystem::create_directories(path.parent_path(), ec);
  std::ofstream stream(path, std::ios::binary | std::ios::trunc);
  stream.write(text.data(), static_cast<std::streamsize>(text.size()));
}

std::string read_text(const std::filesystem::path& path)
{
  std::ifstream stream(path, std::ios::binary);
  if (!stream)
    return {};
  std::string text;
  stream.seekg(0, std::ios::end);
  const std::streamoff size = stream.tellg();
  if (size > 0)
    text.resize(static_cast<std::size_t>(size));
  stream.seekg(0, std::ios::beg);
  if (!text.empty())
    stream.read(text.data(), static_cast<std::streamsize>(text.size()));
  return text;
}

void copy_tree(const std::filesystem::path& from, const std::filesystem::path& to)
{
  std::error_code ec;
  std::filesystem::create_directories(to, ec);
  std::filesystem::copy(
    from, to, std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing, ec);
}

CapabilityGrant make_grant(std::string_view script_id, std::vector<std::string> capabilities)
{
  CapabilityGrant grant;
  (void)ContentId::parse(script_id, grant.script);
  grant.capabilities = std::move(capabilities);
  return grant;
}

std::vector<CapabilityGrant> slice_grants()
{
  return {
    make_grant("field.slice:script.definition/guide_talk",
               {"field.read", "state.read", "state.write", "actor.inspect", "time.read", "wait.request"}),
    make_grant("field.slice:script.definition/barrier_toggle",
               {"field.read", "field.write", "state.write", "actor.inspect"}),
    make_grant("field.slice:script.definition/crate_toggle", {"field.read", "field.write"}),
    make_grant("field.slice:script.definition/keeper_talk", {"field.read", "state.write", "time.read", "wait.request"}),
    make_grant("field.slice:script.definition/bell_ring", {"field.read", "state.write", "time.read", "wait.request"}),
  };
}

Status create_session(const std::filesystem::path& root, std::string_view campaign_text, std::uint64_t seed, bool trace,
                      std::vector<CapabilityGrant> grants, std::unique_ptr<CampaignSession>& out,
                      std::shared_ptr<const ResolvedContent>* content_out = nullptr)
{
  ct::content_io::AuthoredContentSet set;
  if (Status status = ct::content_io::ingest_authored_content_directory(root, set); !status)
    return status;
  ContentId campaign_id;
  if (Status status = ContentId::parse(campaign_text, campaign_id); !status)
    return status;
  std::shared_ptr<const ResolvedContent> content;
  if (Status status = ct::content_io::resolve_authored_campaign(set.catalog, campaign_id, content); !status)
    return status;
  if (content_out != nullptr)
    *content_out = content;
  CampaignOptions options;
  options.enable_trace = trace;
  options.script_sources = std::move(set.script_sources);
  options.script_grants = std::move(grants);
  return CampaignSession::create(content, campaign_id, seed, out, options);
}

Status resolve_package_text(const std::filesystem::path& root, std::string_view text,
                            std::shared_ptr<const ResolvedContent>& content)
{
  write_text(root / "fixture.ctpkg", text);
  ct::content_io::AuthoredContentSet set;
  if (Status status = ct::content_io::ingest_authored_content_directory(root, set); !status)
    return status;
  ContentId id;
  if (Status status = ContentId::parse(kFixtureCampaignId, id); !status)
    return status;
  return ct::content_io::resolve_authored_campaign(set.catalog, id, content);
}

Status ingest_package_text(const std::filesystem::path& root, std::string_view text,
                           ct::content_io::AuthoredContentSet& set)
{
  write_text(root / "fixture.ctpkg", text);
  return ct::content_io::ingest_authored_content_directory(root, set);
}

bool move_and_check(CampaignSession& session, FieldDirection direction, std::string_view reason, std::string_view place,
                    std::int32_t x, std::int32_t y)
{
  TEST_OK(session.prepare_field_move(direction));
  TEST_OK(session.advance());
  const ct::field::FieldMoveOutcome& outcome = session.field_runtime()->last_move_outcome();
  TEST_CHECK(outcome.reason == reason);
  TEST_CHECK(outcome.place.value() == place);
  TEST_CHECK(outcome.x == x);
  TEST_CHECK(outcome.y == y);
  return true;
}

bool handover_and_check(CampaignSession& session, std::string_view place_text, std::int32_t x, std::int32_t y,
                        bool transitioned, std::string_view reason)
{
  FieldPlaceId place;
  TEST_OK(FieldPlaceId::parse(place_text, place));
  TEST_OK(session.prepare_field_handover(place, x, y));
  TEST_OK(session.advance());
  const ct::field::FieldHandoverOutcome& outcome = session.field_runtime()->last_handover_outcome();
  TEST_CHECK(outcome.transitioned == transitioned);
  TEST_CHECK(outcome.reason == reason);
  TEST_CHECK(outcome.x == x);
  TEST_CHECK(outcome.y == y);
  return true;
}

bool interact_object(CampaignSession& session, std::string_view name, ContextId& context)
{
  FieldObjectId object;
  TEST_OK(FieldObjectId::parse(name, object));
  TEST_OK(session.field_interact_object(object));
  context = session.last_field_interaction_outcome().context;
  TEST_CHECK(context != 0u);
  return true;
}

bool interact_actor(CampaignSession& session, std::string_view name, ContextId& context)
{
  FieldActorId actor;
  TEST_OK(FieldActorId::parse(name, actor));
  TEST_OK(session.field_interact_actor(actor));
  context = session.last_field_interaction_outcome().context;
  TEST_CHECK(context != 0u);
  return true;
}

bool read_flag(CampaignSession& session, std::string_view text, bool& out)
{
  ContentId id;
  TEST_OK(ContentId::parse(text, id));
  TEST_OK(session.flag(id, out));
  return true;
}

bool read_counter(CampaignSession& session, std::string_view text, std::int64_t& out)
{
  ContentId id;
  TEST_OK(ContentId::parse(text, id));
  TEST_OK(session.counter(id, out));
  return true;
}

bool test_authored_traversal_and_interactions()
{
  std::unique_ptr<CampaignSession> session;
  TEST_OK(create_session(slice_root(), kSliceCampaignId, 42, false, slice_grants(), session));
  TEST_CHECK(session->field_runtime() != nullptr);
  TEST_CHECK(session->field_runtime()->initialized());
  TEST_CHECK(session->field_runtime()->active_place_name() == "camp");
  TEST_CHECK(session->entities().alive_count() == 4u);
  std::int32_t leader_x = 0;
  std::int32_t leader_y = 0;
  FieldDirection facing = FieldDirection::south;
  std::uint64_t steps = 0;
  TEST_OK(session->field_runtime()->leader_info(leader_x, leader_y, facing, steps));
  TEST_CHECK(leader_x == 1 && leader_y == 1 && facing == FieldDirection::east && steps == 0u);
  TEST_CHECK(!session->field_runtime()->command_pending());

  TEST_CHECK(move_and_check(*session, FieldDirection::east, "blocked_object", "camp", 1, 1));
  TEST_CHECK(move_and_check(*session, FieldDirection::north, "blocked_tile", "camp", 1, 1));

  ContextId context = 0;
  TEST_CHECK(interact_object(*session, "crate", context));
  const auto crate_context = session->event_context(context);
  TEST_CHECK(crate_context.has_value());
  TEST_CHECK(crate_context->state == ContextState::completed);
  bool solid = true;
  TEST_OK(session->field_runtime()->object_solid("crate", solid));
  TEST_CHECK(!solid);
  TEST_CHECK(move_and_check(*session, FieldDirection::east, "moved", "camp", 2, 1));
  TEST_CHECK(move_and_check(*session, FieldDirection::east, "blocked_actor", "camp", 2, 1));
  TEST_CHECK(move_and_check(*session, FieldDirection::north, "blocked_tile", "camp", 2, 1));
  TEST_CHECK(move_and_check(*session, FieldDirection::west, "moved", "camp", 1, 1));
  TEST_CHECK(move_and_check(*session, FieldDirection::south, "moved", "camp", 1, 2));
  TEST_CHECK(move_and_check(*session, FieldDirection::south, "moved", "camp", 1, 3));
  TEST_CHECK(move_and_check(*session, FieldDirection::east, "moved", "camp", 2, 3));
  TEST_CHECK(move_and_check(*session, FieldDirection::east, "blocked_object", "camp", 2, 3));
  TEST_CHECK(interact_object(*session, "barrier", context));
  TEST_CHECK(session->event_context(context)->state == ContextState::completed);
  bool bridge_open = false;
  TEST_CHECK(read_flag(*session, "field.slice:campaign.flag/bridge_open", bridge_open));
  TEST_CHECK(bridge_open);
  TEST_OK(session->field_runtime()->object_solid("barrier", solid));
  TEST_CHECK(!solid);
  TEST_CHECK(move_and_check(*session, FieldDirection::east, "moved", "camp", 3, 3));
  TEST_CHECK(move_and_check(*session, FieldDirection::east, "moved", "camp", 4, 3));
  TEST_CHECK(move_and_check(*session, FieldDirection::east, "moved", "camp", 5, 3));
  TEST_CHECK(move_and_check(*session, FieldDirection::north, "moved", "camp", 5, 2));
  TEST_CHECK(move_and_check(*session, FieldDirection::north, "transitioned", "shrine", 1, 1));
  const auto transition_outcome = session->field_runtime()->last_move_outcome();
  TEST_CHECK(transition_outcome.transitioned);
  TEST_CHECK(transition_outcome.facing == FieldDirection::north);
  TEST_CHECK(transition_outcome.steps == 10u);
  TEST_CHECK(session->field_runtime()->active_place_name() == "shrine");
  TEST_CHECK(session->entities().alive_count() == 3u);
  bool present = true;
  TEST_OK(session->field_runtime()->actor_present("guide", present));
  TEST_CHECK(!present);
  TEST_OK(session->field_runtime()->actor_present("keeper", present));
  TEST_CHECK(present);
  TEST_OK(session->field_runtime()->object_present("barrier", present));
  TEST_CHECK(!present);
  TEST_OK(session->field_runtime()->object_present("bell", present));
  TEST_CHECK(present);

  FieldActorId guide_id;
  TEST_OK(FieldActorId::parse("guide", guide_id));
  TEST_ERROR(session->field_interact_actor(guide_id), ErrorCategory::validation, "field.actor_not_present");

  FieldSnapshot shrine_snapshot;
  TEST_OK(session->field_runtime()->capture_snapshot(shrine_snapshot));
  TEST_CHECK(shrine_snapshot.place.value() == "shrine");
  TEST_CHECK(shrine_snapshot.leader.x == 1 && shrine_snapshot.leader.y == 1);
  TEST_CHECK(shrine_snapshot.leader.facing == FieldDirection::north);
  TEST_CHECK(shrine_snapshot.leader.steps == 10u);
  TEST_CHECK(shrine_snapshot.actors.size() == 1u);
  TEST_CHECK(shrine_snapshot.actors[0].id.value() == "keeper");
  TEST_CHECK(shrine_snapshot.objects.size() == 1u);
  TEST_CHECK(shrine_snapshot.objects[0].id.value() == "bell");
  TEST_CHECK(shrine_snapshot.persistent_actors.size() == 2u);
  TEST_CHECK(shrine_snapshot.persistent_objects.size() == 2u);
  bool barrier_retained = true;
  bool bell_retained = false;
  bool crate_retained = false;
  for (const auto& record : shrine_snapshot.persistent_objects)
  {
    if (record.id.value() == "barrier")
      barrier_retained = record.solid;
    if (record.id.value() == "bell")
      bell_retained = record.solid;
    if (record.id.value() == "crate")
      crate_retained = true;
  }
  TEST_CHECK(!barrier_retained);
  TEST_CHECK(!bell_retained);
  TEST_CHECK(!crate_retained);
  TEST_OK(session->field_runtime()->validate_snapshot(shrine_snapshot));

  TEST_CHECK(handover_and_check(*session, "camp", 1, 1, true, "handover"));
  TEST_CHECK(session->field_runtime()->active_place_name() == "camp");
  TEST_CHECK(session->entities().alive_count() == 4u);
  TEST_OK(session->field_runtime()->object_solid("crate", solid));
  TEST_CHECK(solid);
  TEST_OK(session->field_runtime()->object_solid("barrier", solid));
  TEST_CHECK(!solid);
  TEST_OK(session->field_runtime()->actor_present("guide", present));
  TEST_CHECK(present);

  TEST_CHECK(handover_and_check(*session, "shrine", 3, 1, false, "blocked_actor"));
  TEST_CHECK(session->field_runtime()->active_place_name() == "camp");
  FieldPlaceId same;
  TEST_OK(FieldPlaceId::parse("camp", same));
  TEST_ERROR(session->prepare_field_handover(same, 1, 1), ErrorCategory::refused, "field.handover_same_place");
  FieldPlaceId unknown;
  TEST_OK(FieldPlaceId::parse("gamma", unknown));
  TEST_ERROR(session->prepare_field_handover(unknown, 1, 1), ErrorCategory::validation, "field.unknown_place");
  TEST_ERROR(session->prepare_field_handover(FieldPlaceId{}, 1, 1), ErrorCategory::validation, "field.unknown_place");
  TEST_CHECK(!session->field_runtime()->command_pending());
  return true;
}

bool test_field_waits_pending_and_capabilities()
{
  {
    std::unique_ptr<CampaignSession> session;
    TEST_OK(create_session(slice_root(), kSliceCampaignId, 42, false, slice_grants(), session));
    TEST_OK(session->prepare_field_move(FieldDirection::east));
    TEST_CHECK(session->field_runtime()->command_pending());
    TEST_ERROR(session->prepare_field_move(FieldDirection::north), ErrorCategory::refused, "field.command_pending");
    FieldPlaceId shrine;
    TEST_OK(FieldPlaceId::parse("shrine", shrine));
    TEST_ERROR(session->prepare_field_handover(shrine, 1, 1), ErrorCategory::refused, "field.command_pending");
    TEST_OK(session->advance());
    TEST_CHECK(!session->field_runtime()->command_pending());
    TEST_CHECK(session->field_runtime()->last_move_outcome().reason == "blocked_object");

    ContextId crate_context = 0;
    TEST_CHECK(interact_object(*session, "crate", crate_context));
    TEST_CHECK(move_and_check(*session, FieldDirection::east, "moved", "camp", 2, 1));
    TEST_CHECK(move_and_check(*session, FieldDirection::west, "moved", "camp", 1, 1));
    TEST_CHECK(move_and_check(*session, FieldDirection::south, "moved", "camp", 1, 2));
    TEST_CHECK(move_and_check(*session, FieldDirection::south, "moved", "camp", 1, 3));
    TEST_CHECK(move_and_check(*session, FieldDirection::east, "moved", "camp", 2, 3));
    TEST_CHECK(move_and_check(*session, FieldDirection::east, "blocked_object", "camp", 2, 3));
    ContextId barrier_context = 0;
    TEST_CHECK(interact_object(*session, "barrier", barrier_context));
    TEST_CHECK(barrier_context > crate_context);
    ContextId guide_context = 0;
    TEST_CHECK(interact_actor(*session, "guide", guide_context));
    const auto waiting = session->event_context(guide_context);
    TEST_CHECK(waiting.has_value());
    TEST_CHECK(waiting->state == ContextState::waiting);
    TEST_CHECK(waiting->wait_deadline > session->simulation().current_tick());
    TEST_OK(session->advance());
    TEST_CHECK(session->event_context(guide_context)->state == ContextState::waiting);
    TEST_OK(session->advance());
    const auto completed = session->event_context(guide_context);
    TEST_CHECK(completed.has_value());
    TEST_CHECK(completed->state == ContextState::completed);
    TEST_CHECK(completed->resumes == 2u);
    bool guide_spoke = false;
    TEST_CHECK(read_flag(*session, "field.slice:campaign.flag/guide_spoke", guide_spoke));
    TEST_CHECK(guide_spoke);
    std::int64_t keys = 0;
    TEST_CHECK(read_counter(*session, "field.slice:campaign.counter/keys", keys));
    TEST_CHECK(keys == 1);

    TEST_OK(session->pause());
    TEST_ERROR(session->prepare_field_move(FieldDirection::east), ErrorCategory::refused, "campaign.paused");
    TEST_OK(session->resume());
    TEST_OK(session->terminate());
    TEST_ERROR(session->prepare_field_move(FieldDirection::east), ErrorCategory::refused, "campaign.terminated");
    FieldObjectId crate_id;
    TEST_OK(FieldObjectId::parse("crate", crate_id));
    TEST_ERROR(session->field_interact_object(crate_id), ErrorCategory::refused, "campaign.terminated");
  }

  {
    std::vector<CapabilityGrant> grants = slice_grants();
    for (CapabilityGrant& grant : grants)
      if (grant.script.canonical() == "field.slice:script.definition/barrier_toggle")
        grant.capabilities = {"field.read", "state.write", "actor.inspect"};
    std::unique_ptr<CampaignSession> session;
    TEST_OK(create_session(slice_root(), kSliceCampaignId, 42, false, grants, session));
    ContextId context = 0;
    TEST_CHECK(interact_object(*session, "barrier", context));
    const auto info = session->event_context(context);
    TEST_CHECK(info.has_value());
    TEST_CHECK(info->state == ContextState::failed);
    TEST_CHECK(info->diagnostic_code == "capability.denied");
    bool solid = false;
    TEST_OK(session->field_runtime()->object_solid("barrier", solid));
    TEST_CHECK(solid);
    bool bridge_open = true;
    TEST_CHECK(read_flag(*session, "field.slice:campaign.flag/bridge_open", bridge_open));
    TEST_CHECK(!bridge_open);
  }
  return true;
}

bool test_leave_play_and_invalidation()
{
  {
    std::unique_ptr<CampaignSession> session;
    TEST_OK(create_session(slice_root(), kSliceCampaignId, 42, true, slice_grants(), session));
    ContextId context = 0;
    TEST_CHECK(interact_actor(*session, "guide", context));
    TEST_CHECK(session->event_context(context)->state == ContextState::waiting);
    FieldActorId guide_id;
    TEST_OK(FieldActorId::parse("guide", guide_id));
    ct::sim::EntityId guide_entity;
    TEST_OK(session->field_runtime()->actor_entity(guide_id, guide_entity));
    TEST_CHECK(session->entities().is_alive(guide_entity));
    TEST_OK(session->prepare_field_leave_actor(guide_id));
    TEST_OK(session->advance());
    TEST_CHECK(!session->entities().is_alive(guide_entity));
    const auto invalidated = session->event_context(context);
    TEST_CHECK(invalidated.has_value());
    TEST_CHECK(invalidated->state == ContextState::invalidated);
    TEST_CHECK(invalidated->diagnostic_code == "actor.invalidated");
    TEST_CHECK(session->field_runtime()->last_removal_outcome().removed);
    TEST_CHECK(session->field_runtime()->last_removal_outcome().reason == "removed");
    TEST_OK(session->advance());
    TEST_CHECK(session->event_context(context)->state == ContextState::invalidated);
    TEST_ERROR(session->prepare_field_leave_actor(guide_id), ErrorCategory::validation, "field.actor_not_present");
    FieldActorId hero_id;
    TEST_OK(FieldActorId::parse("hero", hero_id));
    TEST_ERROR(session->prepare_field_leave_actor(hero_id), ErrorCategory::refused, "field.leader_cannot_leave");
    FieldActorId missing_id;
    TEST_OK(FieldActorId::parse("missing", missing_id));
    TEST_ERROR(session->prepare_field_leave_actor(missing_id), ErrorCategory::validation, "field.unknown_actor");

    FieldSnapshot snapshot;
    TEST_OK(session->field_runtime()->capture_snapshot(snapshot));
    for (const auto& record : snapshot.persistent_actors)
      if (record.id.value() == "guide")
        TEST_CHECK(record.left_play);
    TEST_CHECK(handover_and_check(*session, "shrine", 1, 1, true, "handover"));
    TEST_CHECK(handover_and_check(*session, "camp", 1, 1, true, "handover"));
    bool present = true;
    TEST_OK(session->field_runtime()->actor_present("guide", present));
    TEST_CHECK(!present);
    TEST_CHECK(session->entities().alive_count() == 3u);
  }

  {
    std::unique_ptr<CampaignSession> session;
    TEST_OK(create_session(slice_root(), kSliceCampaignId, 42, false, slice_grants(), session));
    TEST_CHECK(handover_and_check(*session, "shrine", 1, 1, true, "handover"));
    ContextId context = 0;
    TEST_CHECK(interact_object(*session, "bell", context));
    TEST_CHECK(session->event_context(context)->state == ContextState::waiting);
    FieldObjectId bell_id;
    TEST_OK(FieldObjectId::parse("bell", bell_id));
    ct::sim::EntityId bell_entity;
    TEST_OK(session->field_runtime()->object_entity(bell_id, bell_entity));
    TEST_OK(session->prepare_field_leave_object(bell_id));
    TEST_OK(session->advance());
    TEST_CHECK(!session->entities().is_alive(bell_entity));
    TEST_CHECK(session->event_context(context)->state == ContextState::invalidated);
    TEST_OK(session->advance());
    TEST_CHECK(session->event_context(context)->state == ContextState::invalidated);
    TEST_ERROR(session->prepare_field_leave_object(bell_id), ErrorCategory::validation, "field.object_not_present");
    TEST_CHECK(handover_and_check(*session, "camp", 1, 1, true, "handover"));
    TEST_CHECK(handover_and_check(*session, "shrine", 1, 1, true, "handover"));
    bool present = true;
    TEST_OK(session->field_runtime()->object_present("bell", present));
    TEST_CHECK(!present);
    FieldSnapshot snapshot;
    TEST_OK(session->field_runtime()->capture_snapshot(snapshot));
    bool found = false;
    for (const auto& record : snapshot.persistent_objects)
      if (record.id.value() == "bell")
      {
        found = true;
        TEST_CHECK(record.left_play);
      }
    TEST_CHECK(found);
  }

  {
    std::unique_ptr<CampaignSession> session;
    TEST_OK(create_session(slice_root(), kSliceCampaignId, 42, false, slice_grants(), session));
    ContextId context = 0;
    TEST_CHECK(interact_object(*session, "crate", context));
    FieldObjectId crate_id;
    TEST_OK(FieldObjectId::parse("crate", crate_id));
    TEST_OK(session->prepare_field_leave_object(crate_id));
    TEST_OK(session->advance());
    bool present = true;
    TEST_OK(session->field_runtime()->object_present("crate", present));
    TEST_CHECK(!present);
    TEST_CHECK(handover_and_check(*session, "shrine", 1, 1, true, "handover"));
    TEST_CHECK(handover_and_check(*session, "camp", 1, 1, true, "handover"));
    TEST_OK(session->field_runtime()->object_present("crate", present));
    TEST_CHECK(present);
    bool solid = false;
    TEST_OK(session->field_runtime()->object_solid("crate", solid));
    TEST_CHECK(solid);
  }
  return true;
}

bool test_snapshot_restore_and_trace_equivalence()
{
  TemporaryDirectory dir("fixture");
  std::shared_ptr<const ResolvedContent> content;
  TEST_OK(resolve_package_text(dir.path, kFixturePackage, content));
  ContentId campaign_id;
  TEST_OK(ContentId::parse(kFixtureCampaignId, campaign_id));
  std::unique_ptr<CampaignSession> session;
  TEST_OK(CampaignSession::create(content, campaign_id, 42, session));
  TEST_CHECK(session->field_runtime() != nullptr);
  TEST_CHECK(session->event_runtime() == nullptr);

  const std::uint64_t initial_fingerprint = session->semantic_fingerprint();
  CampaignSessionSnapshot initial;
  TEST_OK(session->snapshot(initial));
  TEST_CHECK(initial.field.has_value());
  TEST_CHECK(initial.field->place.value() == "alpha");
  TEST_CHECK(initial.field->actors.size() == 1u);
  TEST_CHECK(initial.field->objects.size() == 2u);
  TEST_CHECK(initial.field->persistent_actors.size() == 1u);
  TEST_CHECK(initial.field->persistent_objects.size() == 1u);
  TEST_OK(session->field_runtime()->validate_snapshot(*initial.field));

  TEST_CHECK(move_and_check(*session, FieldDirection::east, "blocked_object", "alpha", 1, 1));
  TEST_CHECK(handover_and_check(*session, "beta", 1, 1, true, "handover"));
  CampaignSessionSnapshot beta;
  TEST_OK(session->snapshot(beta));
  TEST_CHECK(beta.field.has_value());
  TEST_CHECK(beta.field->place.value() == "beta");
  TEST_CHECK(beta.field->actors.empty());
  TEST_CHECK(beta.field->objects.empty());
  const std::uint64_t beta_fingerprint = session->semantic_fingerprint();
  TEST_CHECK(handover_and_check(*session, "alpha", 1, 1, true, "handover"));
  TEST_CHECK(move_and_check(*session, FieldDirection::east, "blocked_object", "alpha", 1, 1));
  const std::vector<ct::sim::EntityId> old_handles(session->entities().alive_entities().begin(),
                                                   session->entities().alive_entities().end());

  TEST_OK(session->restore(initial));
  TEST_CHECK(session->semantic_fingerprint() == initial_fingerprint);
  CampaignSessionSnapshot restored_initial;
  TEST_OK(session->snapshot(restored_initial));
  TEST_CHECK(restored_initial.field == initial.field);
  TEST_CHECK(session->entities().alive_count() == 4u);
  for (const ct::sim::EntityId old : old_handles)
    TEST_CHECK(!session->entities().is_alive(old));
  FieldSnapshot restored_field;
  TEST_OK(session->field_runtime()->capture_snapshot(restored_field));
  TEST_CHECK(restored_field == *initial.field);
  std::int32_t leader_x = 0;
  std::int32_t leader_y = 0;
  FieldDirection facing = FieldDirection::south;
  std::uint64_t steps = 0;
  TEST_OK(session->field_runtime()->leader_info(leader_x, leader_y, facing, steps));
  TEST_CHECK(leader_x == 1 && leader_y == 1 && facing == FieldDirection::east && steps == 0u);

  TEST_OK(session->restore(beta));
  TEST_CHECK(session->field_runtime()->active_place_name() == "beta");
  TEST_CHECK(session->semantic_fingerprint() == beta_fingerprint);

  const std::uint64_t beta_before_failures = session->semantic_fingerprint();
  CampaignSessionSnapshot missing_field = beta;
  missing_field.field.reset();
  TEST_ERROR(session->restore(missing_field), ErrorCategory::validation, "campaign.invalid_snapshot");
  TEST_CHECK(session->semantic_fingerprint() == beta_before_failures);
  CampaignSessionSnapshot unknown_place = initial;
  TEST_OK(FieldPlaceId::parse("gamma", unknown_place.field->place));
  TEST_ERROR(session->restore(unknown_place), ErrorCategory::validation, "field.invalid_snapshot");
  TEST_CHECK(session->semantic_fingerprint() == beta_before_failures);
  CampaignSessionSnapshot missing_actor = initial;
  missing_actor.field->persistent_actors[0].left_play = true;
  TEST_ERROR(session->restore(missing_actor), ErrorCategory::validation, "field.invalid_snapshot");
  TEST_CHECK(session->semantic_fingerprint() == beta_before_failures);
  CampaignSessionSnapshot wall_placement = initial;
  wall_placement.field->leader.y = 2;
  TEST_ERROR(session->restore(wall_placement), ErrorCategory::validation, "field.invalid_snapshot");
  CampaignSessionSnapshot missing_store = initial;
  TEST_CHECK(!missing_store.simulation.entities.records.empty());
  missing_store.simulation.entities.records.pop_back();
  TEST_ERROR(session->restore(missing_store), ErrorCategory::validation, "field.invalid_snapshot");
  TEST_CHECK(session->semantic_fingerprint() == beta_before_failures);
  TEST_CHECK(session->entities().alive_count() == 1u);

  std::unique_ptr<CampaignSession> traced;
  TEST_OK(CampaignSession::create(content, campaign_id, 42, traced, CampaignOptions{true, 1024, {}, {}, {}}));
  TEST_CHECK(session->semantic_fingerprint() == beta_before_failures);
  TEST_OK(traced->restore(initial));
  TEST_CHECK(move_and_check(*traced, FieldDirection::east, "blocked_object", "alpha", 1, 1));
  TEST_CHECK(handover_and_check(*traced, "beta", 1, 1, true, "handover"));
  TEST_CHECK(handover_and_check(*traced, "alpha", 1, 1, true, "handover"));
  TEST_CHECK(move_and_check(*traced, FieldDirection::east, "blocked_object", "alpha", 1, 1));
  TEST_CHECK(session->restore(initial));
  TEST_OK(session->restore(initial));
  TEST_CHECK(move_and_check(*session, FieldDirection::east, "blocked_object", "alpha", 1, 1));
  TEST_CHECK(handover_and_check(*session, "beta", 1, 1, true, "handover"));
  TEST_CHECK(handover_and_check(*session, "alpha", 1, 1, true, "handover"));
  TEST_CHECK(move_and_check(*session, FieldDirection::east, "blocked_object", "alpha", 1, 1));
  TEST_CHECK(session->semantic_fingerprint() == traced->semantic_fingerprint());
  TEST_CHECK(session->simulation().state_fingerprint() == traced->simulation().state_fingerprint());
  CampaignSessionSnapshot plain_snapshot;
  CampaignSessionSnapshot traced_snapshot;
  TEST_OK(session->snapshot(plain_snapshot));
  TEST_OK(traced->snapshot(traced_snapshot));
  TEST_CHECK(plain_snapshot.field == traced_snapshot.field);
  TEST_CHECK(session->trace().empty());
  TEST_CHECK(!traced->trace().empty());
  const std::string traced_text = traced->trace_text();
  TEST_CHECK(traced_text.find("field_handover:alpha->beta") != std::string::npos);
  TEST_CHECK(traced_text.find("field_move_result:east:blocked_object:2,1") != std::string::npos);
  TEST_CHECK(traced_text.find("field_passability:blocked_object") != std::string::npos);
  return true;
}

bool run_scripted_sequence(CampaignSession& session)
{
  ContextId context = 0;
  TEST_CHECK(interact_object(session, "crate", context));
  TEST_CHECK(move_and_check(session, FieldDirection::east, "moved", "camp", 2, 1));
  TEST_CHECK(move_and_check(session, FieldDirection::west, "moved", "camp", 1, 1));
  TEST_CHECK(move_and_check(session, FieldDirection::south, "moved", "camp", 1, 2));
  TEST_CHECK(move_and_check(session, FieldDirection::south, "moved", "camp", 1, 3));
  TEST_CHECK(move_and_check(session, FieldDirection::east, "moved", "camp", 2, 3));
  TEST_CHECK(move_and_check(session, FieldDirection::east, "blocked_object", "camp", 2, 3));
  TEST_CHECK(interact_object(session, "barrier", context));
  TEST_CHECK(interact_actor(session, "guide", context));
  TEST_OK(session.advance());
  TEST_OK(session.advance());
  TEST_CHECK(handover_and_check(session, "shrine", 1, 1, true, "handover"));
  TEST_CHECK(interact_actor(session, "keeper", context));
  TEST_OK(session.advance());
  return true;
}

bool test_deterministic_execution_isolation_and_trace_order()
{
  std::unique_ptr<CampaignSession> first;
  std::unique_ptr<CampaignSession> second;
  TEST_OK(create_session(slice_root(), kSliceCampaignId, 42, true, slice_grants(), first));
  TEST_OK(create_session(slice_root(), kSliceCampaignId, 42, true, slice_grants(), second));
  TEST_CHECK(run_scripted_sequence(*first));
  TEST_CHECK(run_scripted_sequence(*second));
  TEST_CHECK(first->semantic_fingerprint() == second->semantic_fingerprint());
  TEST_CHECK(first->trace_text() == second->trace_text());
  TEST_CHECK(first->event_contexts().size() == second->event_contexts().size());
  for (std::size_t index = 0; index < first->event_contexts().size(); ++index)
  {
    const std::vector<EventContextInfo> first_contexts = first->event_contexts();
    const std::vector<EventContextInfo> second_contexts = second->event_contexts();
    const EventContextInfo& left = first_contexts[index];
    const EventContextInfo& right = second_contexts[index];
    TEST_CHECK(left.id == right.id);
    TEST_CHECK(left.state == right.state);
    TEST_CHECK(left.capabilities == right.capabilities);
    TEST_CHECK(left.resumes == right.resumes);
    TEST_CHECK(left.diagnostic_code == right.diagnostic_code);
  }
  FieldSnapshot left_snapshot;
  FieldSnapshot right_snapshot;
  TEST_OK(first->field_runtime()->capture_snapshot(left_snapshot));
  TEST_OK(second->field_runtime()->capture_snapshot(right_snapshot));
  TEST_CHECK(left_snapshot == right_snapshot);

  const std::string trace_text = first->trace_text();
  const std::size_t progression = trace_text.find("label=campaign-progression");
  const std::size_t field_system = trace_text.find("label=field-runtime");
  const std::size_t event_system = trace_text.find("label=campaign-event-execution");
  TEST_CHECK(progression != std::string::npos);
  TEST_CHECK(field_system != std::string::npos);
  TEST_CHECK(event_system != std::string::npos);
  TEST_CHECK(progression < field_system && field_system < event_system);
  TEST_CHECK(trace_text.find("field_interaction:actor:guide") != std::string::npos);
  TEST_CHECK(trace_text.find("field_interaction:object:barrier") != std::string::npos);
  TEST_CHECK(trace_text.find("field_handover:camp->shrine") != std::string::npos);
  TEST_CHECK(trace_text.find("wait:2") != std::string::npos);

  std::unique_ptr<CampaignSession> untraced;
  TEST_OK(create_session(slice_root(), kSliceCampaignId, 42, false, slice_grants(), untraced));
  TEST_CHECK(run_scripted_sequence(*untraced));
  TEST_CHECK(untraced->semantic_fingerprint() == first->semantic_fingerprint());
  TEST_CHECK(untraced->simulation().state_fingerprint() == first->simulation().state_fingerprint());
  TEST_CHECK(untraced->trace().empty());
  FieldSnapshot untraced_snapshot;
  TEST_OK(untraced->field_runtime()->capture_snapshot(untraced_snapshot));
  TEST_CHECK(untraced_snapshot == left_snapshot);
  TEST_CHECK(untraced->event_contexts().size() == first->event_contexts().size());
  for (std::size_t index = 0; index < untraced->event_contexts().size(); ++index)
  {
    TEST_CHECK(untraced->event_contexts()[index].state == first->event_contexts()[index].state);
    TEST_CHECK(untraced->event_contexts()[index].resumes == first->event_contexts()[index].resumes);
    TEST_CHECK(untraced->event_contexts()[index].capabilities == first->event_contexts()[index].capabilities);
  }

  std::unique_ptr<CampaignSession> isolated;
  TEST_OK(create_session(slice_root(), kSliceCampaignId, 99, false, slice_grants(), isolated));
  const std::uint64_t isolated_before = isolated->semantic_fingerprint();
  const ct::sim::EntityId foreign_handle = first->entities().alive_entities().front();
  TEST_CHECK(!isolated->entities().is_alive(foreign_handle));
  TEST_CHECK(first->semantic_fingerprint() != isolated_before);
  TEST_CHECK(isolated->field_runtime()->active_place_name() == "camp");
  TEST_CHECK(isolated->entities().alive_count() == 4u);
  bool bridge_open = true;
  TEST_CHECK(read_flag(*isolated, "field.slice:campaign.flag/bridge_open", bridge_open));
  TEST_CHECK(!bridge_open);
  std::int32_t x = 0;
  std::int32_t y = 0;
  FieldDirection facing = FieldDirection::south;
  std::uint64_t steps = 0;
  TEST_OK(isolated->field_runtime()->leader_info(x, y, facing, steps));
  TEST_CHECK(x == 1 && y == 1 && facing == FieldDirection::east && steps == 0u);
  TEST_CHECK(isolated->semantic_fingerprint() == isolated_before);
  return true;
}

bool expect_invalid_package(std::string_view name, std::string_view text)
{
  TemporaryDirectory dir(name);
  ct::content_io::AuthoredContentSet set;
  const Status status = ingest_package_text(dir.path, text, set);
  TEST_CHECK(!status.is_ok());
  TEST_CHECK(!status.diagnostics().empty());
  TEST_CHECK(status.diagnostics().front().category == ErrorCategory::validation);
  return true;
}

std::string replace_once(std::string text, std::string_view from, std::string_view to)
{
  const std::size_t position = text.find(from);
  if (position == std::string::npos)
    return {};
  text.replace(position, from.size(), to);
  return text;
}

bool test_invalid_content_references_and_host_api()
{
  const std::string base(kFixturePackage);
  TEST_CHECK(expect_invalid_package("row_width", replace_once(base, R"(row "#.....#")", R"(row "#....#")")));
  TEST_CHECK(expect_invalid_package("tile", replace_once(base, R"(row "#.....#")", R"(row "#..x..#")")));
  TEST_CHECK(expect_invalid_package("wall_actor", replace_once(base, "position 3 1", "position 3 2")));
  TEST_CHECK(expect_invalid_package("overlap", replace_once(base, "position 2 1", "position 1 1")));
  TEST_CHECK(expect_invalid_package("unknown_connection", replace_once(base, "to beta at 1 1", "to gamma at 1 1")));
  TEST_CHECK(expect_invalid_package("unknown_start", replace_once(base, "start alpha 1 1", "start gamma 1 1")));
  TEST_CHECK(expect_invalid_package("missing_leader", replace_once(base, "leader hero", "leader nobody")));

  {
    TemporaryDirectory dir("bad_bootstrap");
    std::shared_ptr<const ResolvedContent> content;
    const std::string text =
      replace_once(base, "field test.field:field.world/two_room", "field test.field:field.world/missing");
    TEST_ERROR(resolve_package_text(dir.path, text, content), ErrorCategory::validation,
               "content.reference_unresolved");
  }
  {
    TemporaryDirectory dir("bad_interaction_ref");
    const std::string original = read_text(slice_root() / "field_slice.ctpkg");
    const std::string text = replace_once(original, "interact field.slice:event.definition/barrier_toggle",
                                          "interact field.slice:event.definition/missing");
    copy_tree(slice_root(), dir.path);
    write_text(dir.path / "field_slice.ctpkg", text);
    ct::content_io::AuthoredContentSet set;
    const Status ingest = ct::content_io::ingest_authored_content_directory(dir.path, set);
    if (ingest.is_ok())
    {
      ContentId campaign_id;
      TEST_OK(ContentId::parse(kSliceCampaignId, campaign_id));
      std::shared_ptr<const ResolvedContent> content;
      TEST_ERROR(ct::content_io::resolve_authored_campaign(set.catalog, campaign_id, content),
                 ErrorCategory::validation, "content.reference_unresolved");
    }
    else
    {
      TEST_CHECK(ingest.diagnostics().front().category == ErrorCategory::validation);
    }
  }
  {
    TemporaryDirectory dir("campaign_scoped_interaction");
    const std::string original = read_text(slice_root() / "field_slice.ctpkg");
    const std::string text = replace_once(original, "trigger field_barrier_toggle\n  context actor",
                                          "trigger field_barrier_toggle\n  context campaign");
    copy_tree(slice_root(), dir.path);
    write_text(dir.path / "field_slice.ctpkg", text);
    std::unique_ptr<CampaignSession> session;
    TEST_ERROR(create_session(dir.path, kSliceCampaignId, 42, false, slice_grants(), session),
               ErrorCategory::validation, "field.invalid_interaction");
  }
  {
    TemporaryDirectory dir("host_api_one_field");
    const std::string original = read_text(slice_root() / "field_slice.ctpkg");
    const std::string text = replace_once(original, "host_api 2", "host_api 1");
    copy_tree(slice_root(), dir.path);
    write_text(dir.path / "field_slice.ctpkg", text);
    std::unique_ptr<CampaignSession> session;
    const Status status = create_session(dir.path, kSliceCampaignId, 42, false, slice_grants(), session);
    TEST_CHECK(!status.is_ok());
    TEST_CHECK(status.diagnostics().front().category == ErrorCategory::validation);
    TEST_CHECK(status.diagnostics().front().code == "script.invalid_content");
  }
  {
    TEST_CHECK(ct::scripting::capability_from_token("field.read") == ct::scripting::Capability::field_read);
    TEST_CHECK(ct::scripting::capability_from_token("field.write") == ct::scripting::Capability::field_write);
    TEST_CHECK(std::string_view(ct::scripting::to_string(ct::scripting::Capability::field_read)) == "field.read");
    TEST_CHECK(std::string_view(ct::scripting::to_string(ct::scripting::Capability::field_write)) == "field.write");
    TEST_CHECK(ct::scripting::all_capability_bits() == 2047u);
    TEST_CHECK(ct::content::kMinScriptHostApiVersion == 1u);
    TEST_CHECK(ct::content::kScriptHostApiVersion == 4u);
  }
  return true;
}

bool test_authored_edits_without_recompilation()
{
  std::unique_ptr<CampaignSession> original;
  TEST_OK(create_session(slice_root(), kSliceCampaignId, 42, false, slice_grants(), original));
  TemporaryDirectory dir("edited_slice");
  copy_tree(slice_root(), dir.path);
  const std::filesystem::path package_path = dir.path / "field_slice.ctpkg";
  std::string package_text = read_text(package_path);
  package_text = replace_once(package_text, "position 2 1", "position 4 1");
  TEST_CHECK(!package_text.empty());
  write_text(package_path, package_text);
  const std::filesystem::path script_path = dir.path / "scripts" / "guide_talk.luau";
  std::string script_text = read_text(script_path);
  script_text = replace_once(script_text, "host.wait(2)", "host.wait(1)");
  TEST_CHECK(!script_text.empty());
  write_text(script_path, script_text);

  std::unique_ptr<CampaignSession> edited;
  TEST_OK(create_session(dir.path, kSliceCampaignId, 42, false, slice_grants(), edited));
  TEST_CHECK(move_and_check(*edited, FieldDirection::east, "moved", "camp", 2, 1));
  TEST_CHECK(move_and_check(*original, FieldDirection::east, "blocked_object", "camp", 1, 1));

  ContextId edited_context = 0;
  ContextId original_context = 0;
  TEST_CHECK(interact_actor(*edited, "guide", edited_context));
  TEST_CHECK(interact_actor(*original, "guide", original_context));
  TEST_OK(edited->advance());
  TEST_OK(original->advance());
  TEST_CHECK(edited->event_context(edited_context)->state == ContextState::completed);
  TEST_CHECK(original->event_context(original_context)->state == ContextState::waiting);
  TEST_OK(original->advance());
  TEST_CHECK(original->event_context(original_context)->state == ContextState::completed);
  return true;
}

} // namespace

int main()
{
  if (!test_authored_traversal_and_interactions())
    return 1;
  if (!test_field_waits_pending_and_capabilities())
    return 1;
  if (!test_leave_play_and_invalidation())
    return 1;
  if (!test_snapshot_restore_and_trace_equivalence())
    return 1;
  if (!test_deterministic_execution_isolation_and_trace_order())
    return 1;
  if (!test_invalid_content_references_and_host_api())
    return 1;
  if (!test_authored_edits_without_recompilation())
    return 1;
  std::cout << "m6-field: all checks passed\n";
  return 0;
}
