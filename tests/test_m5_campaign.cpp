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
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{

using ct::campaign::CampaignLifecycle;
using ct::campaign::CampaignOptions;
using ct::campaign::CampaignSession;
using ct::campaign::CampaignSessionSnapshot;
using ct::content::ContentId;
using ct::content::ResolvedContent;
using ct::core::ErrorCategory;
using ct::core::Status;
using ct::scripting::CapabilityGrant;
using ct::scripting::ContextId;
using ct::scripting::ContextState;
using ct::scripting::EventContextInfo;

constexpr std::string_view kCampaignId = "scripted.expedition:campaign.definition/expedition";

struct TemporaryDirectory final
{
  std::filesystem::path path{};

  explicit TemporaryDirectory(std::string_view name)
  {
    path = std::filesystem::temp_directory_path() / ("ct_m5_campaign_" + std::string(name));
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

std::filesystem::path scripted_root()
{
  return std::filesystem::path(CT_M5_CAMPAIGN_ROOT);
}

std::string read_text(const std::filesystem::path& path)
{
  std::ifstream stream(path, std::ios::binary);
  if (!stream)
    return {};
  std::string content;
  stream.seekg(0, std::ios::end);
  const std::streamoff size = stream.tellg();
  if (size > 0)
    content.resize(static_cast<std::size_t>(size));
  stream.seekg(0, std::ios::beg);
  if (!content.empty())
    stream.read(content.data(), static_cast<std::streamsize>(content.size()));
  return content;
}

void write_text(const std::filesystem::path& path, std::string_view text)
{
  std::ofstream stream(path, std::ios::binary | std::ios::trunc);
  stream.write(text.data(), static_cast<std::streamsize>(text.size()));
}

Status parse_id(std::string_view text, ContentId& out)
{
  return ContentId::parse(text, out);
}

CapabilityGrant make_grant(std::string_view script_id, std::vector<std::string> capabilities)
{
  CapabilityGrant grant;
  (void)parse_id(script_id, grant.script);
  grant.capabilities = std::move(capabilities);
  return grant;
}

std::vector<CapabilityGrant> demo_grants()
{
  return {make_grant("scripted.expedition:script.definition/beacon_ritual",
                     {"state.read", "state.write", "actor.inspect", "rng.draw", "wait.request", "time.read"}),
          make_grant("scripted.expedition:script.definition/tide_probe", {"state.read"}),
          make_grant("scripted.expedition:script.definition/echo_parent", {"state.read", "event.emit"}),
          make_grant("scripted.expedition:script.definition/echo_child", {"state.write"})};
}

Status create_demo_session(const std::filesystem::path& root, std::uint64_t seed, std::unique_ptr<CampaignSession>& out,
                           std::vector<CapabilityGrant> grants = demo_grants())
{
  ct::content_io::AuthoredContentSet set;
  Status status = ct::content_io::ingest_authored_content_directory(root, set);
  if (!status)
    return status;
  ContentId campaign_id;
  status = parse_id(kCampaignId, campaign_id);
  if (!status)
    return status;
  std::shared_ptr<const ResolvedContent> content;
  status = ct::content_io::resolve_authored_campaign(set.catalog, campaign_id, content);
  if (!status)
    return status;
  CampaignOptions options;
  options.script_sources = set.script_sources;
  options.script_grants = std::move(grants);
  return CampaignSession::create(content, campaign_id, seed, out, std::move(options));
}

std::optional<EventContextInfo> find_context(const CampaignSession& session, ContextId id)
{
  for (const EventContextInfo& info : session.event_contexts())
    if (info.id == id)
      return info;
  return std::nullopt;
}

bool read_counter(const CampaignSession& session, std::string_view id_text, std::int64_t& out)
{
  ContentId id;
  if (!parse_id(id_text, id))
    return false;
  return session.counter(id, out).is_ok();
}

bool read_flag(const CampaignSession& session, std::string_view id_text, bool& out)
{
  ContentId id;
  if (!parse_id(id_text, id))
    return false;
  return session.flag(id, out).is_ok();
}

struct ScenarioResult final
{
  std::uint64_t fingerprint{0};
  std::int64_t supplies{0};
  bool ritual_complete{false};
  bool actor_blessed{false};
  bool echo_seen{false};
  std::uint64_t ritual_resumes{0};
  std::string denied_code{};
  std::string fault_code{};
};

bool run_demo_scenario(const std::filesystem::path& root, ScenarioResult& result)
{
  std::unique_ptr<CampaignSession> session;
  if (!create_demo_session(root, 42, session))
    return false;
  ct::sim::EntityId actor;
  if (!session->create_actor(7, 5, actor).is_ok())
    return false;
  ContextId ritual = 0;
  ContextId denied = 0;
  ContextId fault = 0;
  ContextId echo = 0;
  if (!session->submit_event("scripted_ritual", actor, &ritual).is_ok() ||
      !session->submit_event("scripted_denied", std::nullopt, &denied).is_ok() ||
      !session->submit_event("scripted_fault", std::nullopt, &fault).is_ok() ||
      !session->submit_event("scripted_echo", std::nullopt, &echo).is_ok())
    return false;
  if (!session->advance().is_ok() || !session->advance().is_ok() || !session->advance().is_ok())
    return false;
  const std::optional<EventContextInfo> ritual_info = find_context(*session, ritual);
  const std::optional<EventContextInfo> denied_info = find_context(*session, denied);
  const std::optional<EventContextInfo> fault_info = find_context(*session, fault);
  if (!ritual_info.has_value() || !denied_info.has_value() || !fault_info.has_value())
    return false;
  if (ritual_info->state != ContextState::completed || denied_info->state != ContextState::failed ||
      fault_info->state != ContextState::failed)
    return false;
  const std::vector<EventContextInfo> contexts = session->event_contexts();
  if (contexts.size() != 5u || contexts[4].state != ContextState::completed || contexts[4].nesting_depth != 1u)
    return false;
  if (!session->submit_input("scout").is_ok() || !session->submit_input("pack").is_ok())
    return false;
  result.fingerprint = session->semantic_fingerprint();
  if (!read_counter(*session, "scripted.expedition:campaign.counter/supplies", result.supplies) ||
      !read_flag(*session, "scripted.expedition:campaign.flag/ritual_complete", result.ritual_complete) ||
      !read_flag(*session, "scripted.expedition:campaign.flag/actor_blessed", result.actor_blessed) ||
      !read_flag(*session, "scripted.expedition:campaign.flag/echo_seen", result.echo_seen))
    return false;
  result.ritual_resumes = ritual_info->resumes;
  result.denied_code = denied_info->diagnostic_code;
  result.fault_code = fault_info->diagnostic_code;
  return true;
}

bool test_demo_integration_and_determinism()
{
  ScenarioResult first;
  ScenarioResult second;
  TEST_CHECK(run_demo_scenario(scripted_root(), first));
  TEST_CHECK(run_demo_scenario(scripted_root(), second));
  TEST_CHECK(first.supplies == 5);
  TEST_CHECK(first.ritual_complete);
  TEST_CHECK(first.actor_blessed);
  TEST_CHECK(first.echo_seen);
  TEST_CHECK(first.ritual_resumes == 2u);
  TEST_CHECK(first.denied_code == "capability.denied");
  TEST_CHECK(first.fault_code == "script.runtime_error");
  TEST_CHECK(first.fingerprint == second.fingerprint);
  TEST_CHECK(first.supplies == second.supplies);

  std::unique_ptr<CampaignSession> independent;
  TEST_OK(create_demo_session(scripted_root(), 42, independent));
  TEST_CHECK(independent->event_contexts().empty());
  std::int64_t supplies = 0;
  TEST_CHECK(read_counter(*independent, "scripted.expedition:campaign.counter/supplies", supplies));
  TEST_CHECK(supplies == 1);
  TEST_CHECK(independent->event_runtime() != nullptr);
  return true;
}

bool test_actor_invalidation_and_cancel()
{
  std::unique_ptr<CampaignSession> session;
  TEST_OK(create_demo_session(scripted_root(), 42, session));
  ct::sim::EntityId actor;
  TEST_OK(session->create_actor(1, 1, actor));
  ContextId waiting = 0;
  TEST_OK(session->submit_event("scripted_ritual", actor, &waiting));
  TEST_OK(session->advance());
  std::optional<EventContextInfo> info = find_context(*session, waiting);
  TEST_CHECK(info.has_value() && info->state == ContextState::waiting);
  TEST_OK(session->destroy_actor(actor));
  info = find_context(*session, waiting);
  TEST_CHECK(info.has_value() && info->state == ContextState::invalidated);
  TEST_CHECK(info->diagnostic_code == "actor.invalidated");
  TEST_OK(session->advance());
  TEST_OK(session->advance());
  info = find_context(*session, waiting);
  TEST_CHECK(info.has_value() && info->state == ContextState::invalidated);
  std::int64_t supplies = 0;
  bool ritual_complete = true;
  TEST_CHECK(read_counter(*session, "scripted.expedition:campaign.counter/supplies", supplies));
  TEST_CHECK(read_flag(*session, "scripted.expedition:campaign.flag/ritual_complete", ritual_complete));
  TEST_CHECK(supplies == 1);
  TEST_CHECK(!ritual_complete);

  std::unique_ptr<CampaignSession> cancelled_session;
  TEST_OK(create_demo_session(scripted_root(), 42, cancelled_session));
  ct::sim::EntityId cancelled_actor;
  TEST_OK(cancelled_session->create_actor(2, 2, cancelled_actor));
  ContextId cancelled = 0;
  TEST_OK(cancelled_session->submit_event("scripted_ritual", cancelled_actor, &cancelled));
  TEST_OK(cancelled_session->cancel_event(cancelled));
  TEST_OK(cancelled_session->advance());
  const std::optional<EventContextInfo> cancelled_info = find_context(*cancelled_session, cancelled);
  TEST_CHECK(cancelled_info.has_value() && cancelled_info->state == ContextState::cancelled);
  TEST_CHECK(cancelled_info->diagnostic_code == "event.cancelled");
  TEST_ERROR(cancelled_session->cancel_event(cancelled), ErrorCategory::refused, "event.context_terminal");
  TEST_ERROR(cancelled_session->cancel_event(9999), ErrorCategory::validation, "event.invalid_context");
  return true;
}

bool test_lifecycle_invalidation_and_snapshot_refusal()
{
  std::unique_ptr<CampaignSession> session;
  TEST_OK(create_demo_session(scripted_root(), 42, session));
  CampaignSessionSnapshot snapshot;
  TEST_ERROR(session->snapshot(snapshot), ErrorCategory::refused, "campaign.execution_state_unsupported");
  TEST_ERROR(session->restore(CampaignSessionSnapshot{}), ErrorCategory::refused,
             "campaign.execution_state_unsupported");
  TEST_CHECK(snapshot.campaign_id.valid() == false);

  ct::sim::EntityId actor;
  TEST_OK(session->create_actor(1, 1, actor));
  TEST_OK(session->pause());
  TEST_ERROR(session->submit_event("scripted_ritual", actor), ErrorCategory::refused, "campaign.paused");
  TEST_ERROR(session->advance(), ErrorCategory::refused, "campaign.paused");
  TEST_ERROR(session->create_actor(2, 2, actor), ErrorCategory::refused, "campaign.paused");
  TEST_OK(session->resume());
  ContextId waiting = 0;
  TEST_OK(session->submit_event("scripted_ritual", actor, &waiting));
  TEST_OK(session->advance());
  TEST_OK(session->terminate());
  std::optional<EventContextInfo> info = find_context(*session, waiting);
  TEST_CHECK(info.has_value() && info->state == ContextState::invalidated);
  TEST_CHECK(info->diagnostic_code == "session.terminated");
  TEST_ERROR(session->submit_event("scripted_ritual", actor), ErrorCategory::refused, "campaign.terminated");
  TEST_ERROR(session->advance(), ErrorCategory::refused, "campaign.terminated");
  TEST_ERROR(session->cancel_event(waiting), ErrorCategory::refused, "campaign.terminated");
  TEST_ERROR(session->snapshot(snapshot), ErrorCategory::refused, "campaign.terminated");
  TEST_CHECK(session->lifecycle() == CampaignLifecycle::terminated);
  return true;
}

bool test_grant_intersection_on_tide_probe()
{
  std::unique_ptr<CampaignSession> session;
  std::vector<CapabilityGrant> grants = {
    make_grant("scripted.expedition:script.definition/tide_probe", {"time.read", "state.read"})};
  TEST_OK(create_demo_session(scripted_root(), 7, session, std::move(grants)));
  ContextId context = 0;
  TEST_OK(session->submit_event("scripted_denied", std::nullopt, &context));
  TEST_OK(session->advance());
  std::optional<EventContextInfo> info = find_context(*session, context);
  TEST_CHECK(info.has_value() && info->state == ContextState::completed);
  TEST_CHECK(info->capabilities == (ct::scripting::capability_bit(ct::scripting::Capability::time_read) |
                                    ct::scripting::capability_bit(ct::scripting::Capability::state_read)));
  return true;
}

bool test_editable_source_and_unauthorized_edit()
{
  TemporaryDirectory copy("edit");
  std::error_code ec;
  std::filesystem::copy(scripted_root(), copy.path, std::filesystem::copy_options::recursive, ec);
  TEST_CHECK(!ec);
  ScenarioResult baseline;
  ScenarioResult edited;
  TEST_CHECK(run_demo_scenario(scripted_root(), baseline));
  const std::filesystem::path beacon = copy.path / "scripts" / "beacon_ritual.luau";
  std::string beacon_text = read_text(beacon);
  const std::string increment = "local after = before + 1";
  const std::size_t increment_position = beacon_text.find(increment);
  TEST_CHECK(increment_position != std::string::npos);
  beacon_text.replace(increment_position, increment.size(), "local after = before + 2");
  write_text(beacon, beacon_text);

  std::unique_ptr<CampaignSession> session;
  TEST_OK(create_demo_session(copy.path, 42, session));
  ct::sim::EntityId actor;
  TEST_OK(session->create_actor(7, 5, actor));
  ContextId context = 0;
  TEST_OK(session->submit_event("scripted_ritual", actor, &context));
  TEST_OK(session->advance());
  TEST_OK(session->advance());
  TEST_OK(session->advance());
  std::int64_t supplies = 0;
  TEST_CHECK(read_counter(*session, "scripted.expedition:campaign.counter/supplies", supplies));
  TEST_CHECK(supplies == 3);
  TEST_CHECK(session->semantic_fingerprint() != baseline.fingerprint);

  const std::filesystem::path denied = copy.path / "scripts" / "tide_probe.luau";
  write_text(denied,
             "function tide_probe()\n"
             "  host.set_counter(\"scripted.expedition:campaign.counter/supplies\", 9)\n"
             "end\n");
  std::unique_ptr<CampaignSession> denied_session;
  TEST_OK(create_demo_session(copy.path, 42, denied_session));
  ContextId denied_context = 0;
  TEST_OK(denied_session->submit_event("scripted_denied", std::nullopt, &denied_context));
  TEST_OK(denied_session->advance());
  std::optional<EventContextInfo> info = find_context(*denied_session, denied_context);
  TEST_CHECK(info.has_value() && info->state == ContextState::failed);
  TEST_CHECK(info->diagnostic_code == "capability.denied");
  TEST_CHECK(read_counter(*denied_session, "scripted.expedition:campaign.counter/supplies", supplies));
  TEST_CHECK(supplies == 1);
  return true;
}

bool test_non_scripted_session_unchanged()
{
  ct::content_io::AuthoredContentSet set;
  TEST_OK(ct::content_io::ingest_authored_content_directory(std::filesystem::path(CT_M4_CAMPAIGN_ROOT), set));
  ContentId campaign_id;
  const Status parsed = parse_id("aurora.expedition:campaign.definition/aurora_expedition", campaign_id);
  TEST_OK(parsed);
  std::shared_ptr<const ResolvedContent> content;
  TEST_OK(ct::content_io::resolve_authored_campaign(set.catalog, campaign_id, content));
  std::unique_ptr<CampaignSession> session;
  CampaignOptions options;
  TEST_OK(CampaignSession::create(content, campaign_id, 42, session, options));
  TEST_CHECK(session->event_runtime() == nullptr);
  TEST_CHECK(session->event_contexts().empty());
  TEST_ERROR(session->submit_event("scripted_ritual", std::nullopt), ErrorCategory::refused,
             "campaign.event_runtime_unavailable");
  CampaignSessionSnapshot start;
  TEST_OK(session->snapshot(start));
  TEST_OK(session->submit_input("scout_tide"));
  CampaignSessionSnapshot later;
  TEST_OK(session->snapshot(later));
  TEST_CHECK(later.transition_count == 1u);
  TEST_OK(session->restore(start));
  TEST_CHECK(session->transition_count() == 0u);
  TEST_CHECK(session->current_stage() == start.current_stage);
  TEST_OK(session->restore(later));
  TEST_CHECK(session->transition_count() == 1u);
  return true;
}

} // namespace

int main()
{
  if (!test_demo_integration_and_determinism())
    return 1;
  if (!test_actor_invalidation_and_cancel())
    return 1;
  if (!test_lifecycle_invalidation_and_snapshot_refusal())
    return 1;
  if (!test_grant_intersection_on_tide_probe())
    return 1;
  if (!test_editable_source_and_unauthorized_edit())
    return 1;
  if (!test_non_scripted_session_unchanged())
    return 1;
  std::cout << "m5-campaign: all checks passed\n";
  return 0;
}
